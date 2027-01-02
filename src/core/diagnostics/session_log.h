#pragma once
#include <windows.h>
#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <memory>
#include <string_view>
#include <thread>
#include <vector>

namespace sessionlog {
namespace fs = std::filesystem;
using Clock = std::chrono::steady_clock;
struct Frame {
    double seconds, wall, gpu, period, update, stream, wait, present;
    double lat, lon, altitude, rain, cover;
    uint64_t missed;
    int width, height, body, clouds, lighting, thermal, bands;
    bool vr, submitted, paused, dynamic, automatic;
};

template<unsigned N> struct Queue {
    static_assert(std::atomic<unsigned>::is_always_lock_free && (N & (N-1)) == 0 && N);
    std::array<Frame,N> data;
    alignas(64) std::atomic<unsigned> head{0};
    alignas(64) std::atomic<unsigned> tail{0};
    bool push(const Frame &f) noexcept {
        unsigned h=head.load(std::memory_order_relaxed);
        if(h-tail.load(std::memory_order_acquire)==N) return false;
        data[h%N]=f;
        head.store(h+1,std::memory_order_release);
        return true;
    }
    bool pop(Frame &f) {
        unsigned t=tail.load(std::memory_order_relaxed);
        if(t==head.load(std::memory_order_acquire)) return false;
        f=data[t%N];
        tail.store(t+1,std::memory_order_release);
        return true;
    }
};

struct Stats {
    uint64_t frames=0, missed=0, over=0, submitted=0, samples=0;
    double wall=0, gpu=0, peak=0, update=0, stream=0, wait=0, present=0;
    Frame worst{};
    void add(const Frame &f) {
        ++frames;
        submitted+=f.submitted;
        missed+=f.missed;
        wall+=f.wall;
        if(f.submitted && f.gpu>0) {
            ++samples;
            gpu+=f.gpu;
            peak=std::max(peak,f.gpu);
            over+=f.vr && f.period>0 && f.gpu>f.period;
        }
        update=std::max(update,f.update);
        stream=std::max(stream,f.stream);
        wait=std::max(wait,f.wait);
        present=std::max(present,f.present);
        if(f.wall>worst.wall || frames==1) worst=f;
    }
    double fps() const { return wall>0 ? 1000.*submitted/wall : 0; }
    double mean() const { return samples ? gpu/samples : 0; }
};

struct Report {
    Stats totals[2][3]{}, bucket{};
    int phase=-1;
    double start=0;
    static constexpr const char *labels[]={"first5s","active","paused"};
    static constexpr const char *header=
        "start_s,mode,phase,frames,submitted,fps,missed_slots,period_ms,gpu_samples,gpu_mean_ms,gpu_peak_ms,gpu_over_period,"
        "update_peak_ms,stream_peak_ms,wait_peak_ms,present_peak_ms,worst_end_s,worst_ms,gpu_ms,update_ms,stream_ms,"
        "wait_ms,present_ms,missed,width,height,body,lat,lon,alt_m,clouds,lighting,cover,dynamic,auto_surface,precipitation,thermal,bands\n";
    void flush(std::ostream &out) {
        auto &b=bucket;
        if(!b.frames) return;
        auto &f=b.worst;
        out<<start<<','<<(f.vr?"VR":"Desktop")<<','<<labels[phase]<<','<<b.frames<<','<<b.submitted<<','<<b.fps()
           <<','<<b.missed<<','<<f.period<<','<<b.samples<<','<<b.mean()<<','<<b.peak<<','<<b.over<<','<<b.update
           <<','<<b.stream<<','<<b.wait<<','<<b.present<<','<<f.seconds<<','<<f.wall<<','<<f.gpu<<','<<f.update
           <<','<<f.stream<<','<<f.wait<<','<<f.present<<','<<f.missed<<','<<f.width<<','<<f.height<<','<<f.body
           <<','<<f.lat<<','<<f.lon<<','<<f.altitude<<','<<f.clouds<<','<<f.lighting<<','<<f.cover<<','<<f.dynamic
           <<','<<f.automatic<<','<<f.rain<<','<<f.thermal<<','<<f.bands<<'\n';
        b={};
    }
    void add(const Frame &f,std::ostream &out) {
        int p=f.paused?2:(f.seconds<5?0:1);
        if(bucket.frames && (p!=phase || bucket.worst.vr!=f.vr || int(f.seconds)!=int(start)))
            flush(out);
        if(!bucket.frames) { start=f.seconds; phase=p; }
        totals[f.vr][p].add(f);
        bucket.add(f);
    }
    void summary(std::ostream &out) const {
        for(int v=0;v<2;++v) for(int p=0;p<3;++p) {
            const auto &s=totals[v][p];
            if(!s.frames) continue;
            out<<"\n"<<(v?"VR ":"Desktop ")<<labels[p]<<"  "<<s.wall/1000<<" s, "<<s.fps()<<" submitted FPS\n";
            if(v) out<<"Missed predicted slots "<<s.missed<<", GPU samples over display period "<<s.over<<"\n";
            out<<"GPU mean / peak "<<s.mean()<<" / "<<s.peak<<" ms ("<<s.samples<<" samples)\n"
               <<"Longest loop "<<s.worst.wall<<" ms ending at "<<s.worst.seconds<<" s\n"
               <<"Peak ms by stage   update "<<s.update<<"   stream "<<s.stream<<"   pacing/WaitFrame "<<s.wait
               <<"   present "<<s.present<<"\n";
        }
    }
};

class Recorder {
    Queue<4096> queue;
    std::atomic<bool> done{false};
    std::atomic<unsigned> lost{0};
    std::thread worker;

    void write(fs::path dir, const std::string &vehicle) {
        SetThreadPriority(GetCurrentThread(),THREAD_PRIORITY_BELOW_NORMAL);
        fs::create_directories(dir);
        SYSTEMTIME time{};
        GetLocalTime(&time);
        char id[96];
        sprintf_s(id,"Flight-%04u%02u%02u-%02u%02u%02u-%010lu",time.wYear,time.wMonth,time.wDay,
                  time.wHour,time.wMinute,time.wSecond,GetCurrentProcessId());
        std::vector<fs::path> old;
        for(auto &e:fs::directory_iterator(dir)) {
            auto name=e.path().filename().wstring();
            if(name.size()==37 && name.starts_with(L"Flight-") && name.ends_with(L".csv") &&
               name[15]=='-' && name[22]=='-' && name.find_first_not_of(L"0123456789-",7)==33 &&
               e.is_regular_file() && !e.is_symlink()) {
                char signature[64]{};
                std::ifstream(e.path()).getline(signature,sizeof signature);
                if(std::string_view(signature).starts_with("start_s,mode,phase,frames,submitted,fps,missed_slots,"))
                    old.push_back(e.path());
            }
        }
        std::sort(old.begin(),old.end());
        for(size_t i=0;i+12<=old.size();++i) {
            std::error_code ec;
            fs::remove(old[i],ec);
            old[i].replace_extension(".txt");
            if(fs::is_regular_file(old[i],ec) && !fs::is_symlink(old[i],ec)) {
                char signature[64]{};
                std::ifstream(old[i]).getline(signature,sizeof signature);
                if(std::string_view(signature).starts_with("Sim2027    "+old[i].stem().string()+"    Vehicle "))
                    fs::remove(old[i],ec);
            }
        }
        std::ofstream csv(dir/(std::string(id)+".csv")), info(dir/(std::string(id)+".txt"));
        if(!csv || !info) return;
        info<<"Sim2027    "<<id<<"    Vehicle "<<vehicle<<"\n"
            <<"Time from start of simulation loop. VR gaps are predicted slots, not compositor or Link drops.\n"
            <<"GPU timing uses existing renderer timestamps. Stage peaks may occur on different frames.\n"<<std::flush;
        csv<<std::fixed<<std::setprecision(5)<<Report::header;
        Report report;
        bool capped=false;
        for(;;) {
            bool final=done.load(std::memory_order_acquire);
            Frame f;
            while(queue.pop(f)) report.add(f,csv);
            if(final) break;
            csv.flush();
            if(!csv || csv.tellp()>=std::streamoff(32*1024*1024)) {
                capped=true;
                break;
            }
            std::this_thread::sleep_for(std::chrono::milliseconds(100));
        }
        report.flush(csv);
        csv.flush();
        info<<std::fixed<<std::setprecision(2);
        report.summary(info);
        info<<"\nQueue drops "<<lost.load()<<"\n";
        if(capped || !csv) info<<"Incomplete timeline (size limit or write failure)\n";
    }
public:
    Recorder(fs::path dir,std::string vehicle)
        :worker([this,dir,vehicle]{try { write(dir,vehicle); } catch(...) {} }) {}
    ~Recorder() {
        done.store(true,std::memory_order_release);
        worker.join();
    }
    void record(const Frame &f) noexcept {
        if(!queue.push(f)) lost.fetch_add(1,std::memory_order_relaxed);
    }
    static std::unique_ptr<Recorder> open(bool utility,const std::string &vehicle) noexcept {
        try {
            wchar_t flag[8]{}, root[32768];
            if(GetEnvironmentVariableW(L"SIM2027_PERF_LOG",flag,8)!=1) flag[0]=0;
            if(utility ? wcscmp(flag,L"1")!=0 : wcscmp(flag,L"0")==0) return {};
            auto n=GetEnvironmentVariableW(L"LOCALAPPDATA",root,32768);
            if(n && n<32768) return std::make_unique<Recorder>(fs::path(root)/"Sim2027"/"Performance",vehicle);
        } catch(...) {}
        return {};
    }
};
}
