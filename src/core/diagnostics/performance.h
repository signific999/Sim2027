#pragma once
// Included after the D3D12/DXGI declarations in gpu.h. One writer on the render thread.
#include <psapi.h>
#include <iomanip>
#include <memory>
#pragma comment(lib, "psapi.lib")

namespace simperf {
using Clock = std::chrono::steady_clock;
using Time = Clock::time_point;
inline double ms(Time a,Time b) { return std::chrono::duration<double,std::milli>(b-a).count(); }
inline double mib(UINT64 n) { return double(n)/1048576.; }

struct Trace {
    static constexpr UINT queries=11;
    std::filesystem::path dir;
    std::ofstream memory,passes,frames,uploads,system,ships,desktop;
    Microsoft::WRL::ComPtr<IDXGIAdapter3> adapter;
    Time start=Clock::now(), last=start, frameStart{}, updateEnd{}, streamEnd{}, renderStart{};
    unsigned long long frame=0;
    int view=0;
    double gpu=0,preSubmit=0,wait=0;
    bool measuring=false;
    const char *scene="live";

    explicit Trace(bool bench) {
        auto parent=std::filesystem::path("build")/"profiles";
        std::filesystem::create_directories(parent);
        auto stem=std::to_string(GetCurrentProcessId())+"-"+std::to_string(GetTickCount64());
        dir=parent/stem;
        if(!std::filesystem::create_directory(dir))throw std::runtime_error("Cannot create profile directory");
        auto open=[&](std::ofstream &s,const char *file){
            s.open(dir/file);
            if(!s)throw std::runtime_error("Cannot open performance log");
            s<<std::fixed<<std::setprecision(5);
        };
        open(system,"system.txt");open(memory,"memory.csv");open(uploads,"uploads.csv");
        open(ships,"ships.csv");
        ships<<"frame,tier,forward,port,up,ship_batches,ship_triangles,shadow_batches,shadow_triangles,portal_rejects,detail_rejects,visible_count,visible_cells\n";
        open(passes,"passes.csv");open(frames,"frames.csv");
        std::cerr<<"Performance log: "<<std::filesystem::absolute(dir)<<std::endl;
        MEMORYSTATUSEX ram{sizeof(ram)};
        GlobalMemoryStatusEx(&ram);
        system<<"mode="<<(bench?"benchmark":"live")<<"\nlogical_processors="<<GetActiveProcessorCount(ALL_PROCESSOR_GROUPS)
              <<"\nphysical_ram_mib="<<mib(ram.ullTotalPhys)<<"\n";
        memory<<"event,frame,elapsed_ms,working_mib,peak_working_mib,private_mib,available_ram_mib,local_mib,local_budget_mib,nonlocal_mib,nonlocal_budget_mib,process_cpu_ms,main_thread_cpu_ms\n";
        uploads<<"frame,slot,width,height,slices,mips,dxgi_format,allocation_mib,staging_mib\n";
        frames<<"case,frame,measured,views,wall_ms,update_ms,stream_ms,render_prepare_ms,submit_wait_ms,present_ms,gpu_ms\n";
        passes<<"case,frame,measured,view,width,height,cloud_quality,cloud_active,gpu_ms,setup_ms,shadows_ms,auxiliary_ms,terrain_sky_ms,objects_fields_ms,ao_ms,clutter_lights_ms,clouds_ms,transparent_fx_ms,post_hud_ms\n";
        sample("before_world");
    }
    void attach(IDXGIAdapter1 *a,const DXGI_ADAPTER_DESC1 &desc) {
        a->QueryInterface(IID_PPV_ARGS(&adapter));
        char name[512]={};
        WideCharToMultiByte(CP_UTF8,0,desc.Description,-1,name,sizeof(name),nullptr,nullptr);
        system<<"adapter="<<name<<"\ndedicated_mib="<<mib(desc.DedicatedVideoMemory)
              <<"\nshared_capacity_mib="<<mib(desc.SharedSystemMemory)<<std::endl;
        sample("adapter");
    }
    void sample(const char *event) {
        last=Clock::now();
        PROCESS_MEMORY_COUNTERS_EX info{};
        MEMORYSTATUSEX ram{sizeof(ram)};
        memory<<event<<','<<frame<<','<<ms(start,last);
        if(GetProcessMemoryInfo(GetCurrentProcess(),reinterpret_cast<PROCESS_MEMORY_COUNTERS*>(&info),sizeof(info)))
            memory<<','<<mib(info.WorkingSetSize)<<','<<mib(info.PeakWorkingSetSize)<<','<<mib(info.PrivateUsage);
        else memory<<",,,";
        memory<<',';
        if(GlobalMemoryStatusEx(&ram))memory<<mib(ram.ullAvailPhys);
        for(auto group:{DXGI_MEMORY_SEGMENT_GROUP_LOCAL,DXGI_MEMORY_SEGMENT_GROUP_NON_LOCAL}){
            DXGI_QUERY_VIDEO_MEMORY_INFO q{};
            if(adapter && SUCCEEDED(adapter->QueryVideoMemoryInfo(0,group,&q)))
                memory<<','<<mib(q.CurrentUsage)<<','<<mib(q.Budget);
            else memory<<",,";
        }
        // Windows accounts kernel and user execution in 100 ns units. Read at
        // intervals, not per frame: scheduler accounting is comparatively coarse.
        FILETIME created,exited,kernel,user;
        auto ticks=[](FILETIME t){return (UINT64(t.dwHighDateTime)<<32)|t.dwLowDateTime;};
        memory<<',';
        if(GetProcessTimes(GetCurrentProcess(),&created,&exited,&kernel,&user))
            memory<<(ticks(kernel)+ticks(user))/10000.;
        memory<<',';
        if(GetThreadTimes(GetCurrentThread(),&created,&exited,&kernel,&user))
            memory<<(ticks(kernel)+ticks(user))/10000.;
        memory<<std::endl;
        frames.flush();passes.flush();uploads.flush();
    }
    void upload(ID3D12Device *device,int slot,const D3D12_RESOURCE_DESC &d,UINT64 staging) {
        auto alloc=device->GetResourceAllocationInfo(0,1,&d);
        uploads<<frame<<','<<slot<<','<<d.Width<<','<<d.Height<<','<<d.DepthOrArraySize<<','<<d.MipLevels
               <<','<<int(d.Format)<<','<<mib(alloc.SizeInBytes)<<','<<mib(staging)<<'\n';
        if(!frame && staging>=64ull*1024*1024)sample("large_upload");
    }
    void begin(Time t,const char *label,bool measured) {
        frameStart=updateEnd=streamEnd=t;scene=label;measuring=measured;++frame;
        gpu=wait=preSubmit=0;view=0;
    }
    void record(const UINT64 *ticks,UINT64 freq,UINT w,UINT h,int clouds,bool active,Time ready,Time done) {
        const double scale=1000./freq;
        double total=(ticks[queries-1]-ticks[0])*scale;
        gpu+=total;preSubmit+=ms(renderStart,ready);wait+=ms(ready,done);
        passes<<scene<<','<<frame<<','<<measuring<<','<<++view<<','<<w<<','<<h<<','<<clouds<<','<<active<<','<<total;
        for(UINT i=1;i<queries;++i)passes<<','<<(ticks[i]-ticks[i-1])*scale;
        passes<<'\n';
    }
    // Capture the simulation clock and DXGI's last reported display counters
    // separately. A queued Present need not be visible on the same refresh.
    void desktopFrame(IDXGISwapChain3 *swap,double dt,double pacing,Time now,Time inputEnd,Time physicsEnd,
                      Time drawEnd,bool advanced) {
        if(!desktop.is_open()){
            desktop.open(dir/"desktop.csv");
            desktop<<std::fixed<<std::setprecision(5)
                   <<"frame,dt_ms,pacing_ms,messages_ms,input_ms,physics_ms,scene_ms,other_ms,advanced,"
                     "queued,stats_hr,displayed,refresh\n";
        }
        DXGI_FRAME_STATISTICS stats{};
        UINT queued=0;
        swap->GetLastPresentCount(&queued);
        HRESULT hr=swap->GetFrameStatistics(&stats);
        desktop<<frame<<','<<dt*1000<<','<<pacing<<','<<ms(frameStart,now)-pacing<<','<<ms(now,inputEnd)
               <<','<<ms(inputEnd,physicsEnd)<<','<<ms(physicsEnd,drawEnd)<<','<<ms(drawEnd,updateEnd)
               <<','<<advanced<<','<<queued<<','<<hr<<','<<stats.PresentCount<<','<<stats.PresentRefreshCount<<'\n';
    }
    void end(double present=0,double pacing=0) {
        auto now=Clock::now();
        frames<<scene<<','<<frame<<','<<measuring<<','<<view<<','<<ms(frameStart,now)<<','<<ms(frameStart,updateEnd)-pacing
              <<','<<ms(updateEnd,streamEnd)<<','<<preSubmit<<','<<wait<<','<<present<<','<<gpu<<'\n';
        if(frame==1||ms(last,now)>=1000)sample("periodic");
    }
};
}
