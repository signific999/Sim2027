// From an x64 developer prompt at the repo root:
// cl /std:c++20 /O2 /EHsc /Fo:build/logtest.obj /Fe:build/logtest.exe tests/performance/session_log_test.cpp
#define NOMINMAX
#include "../../src/core/diagnostics/session_log.h"
#include <cassert>
#include <iostream>
#include <sstream>
using namespace sessionlog;
int main(int argc,char **argv) {
    Queue<4> q;
    Frame f{};
    for(int i=0;i<4;++i) { f.seconds=i; assert(q.push(f)); }
    assert(!q.push(f));
    for(int i=0;i<4;++i) { assert(q.pop(f)); assert(f.seconds==i); }
    assert(!q.pop(f));
    Report r;
    std::ostringstream out;
    f.vr=f.submitted=true;
    f.seconds=6; f.gpu=14; f.period=12.5; f.wall=26; f.missed=1;
    r.add(f,out);
    f.paused=true;
    r.add(f,out);
    f.paused=f.vr=false;
    r.add(f,out);
    r.flush(out);
    assert(r.totals[1][1].over==1 && r.totals[1][2].missed==1 && !r.totals[0][1].over);
    if(argc>1) {
        Report replay;
        std::ifstream file(argv[1]);
        std::string line;
        std::getline(file,line);
        while(std::getline(file,line)) {
            std::replace(line.begin(),line.end(),',',' ');
            std::istringstream row(line);
            int stage,variant;
            f.vr=true;
            row>>f.seconds>>stage>>variant>>f.wall>>f.gpu>>f.period>>f.missed;
            assert(row);
            replay.add(f,out);
        }
        replay.summary(std::cout);
        assert(replay.totals[1][0].missed==88 && replay.totals[1][1].missed==1);
    }
    auto dir=fs::path("build")/("perf-test-"+std::to_string(GetCurrentProcessId()));
    fs::create_directories(dir);
    for(int i=10;i<22;++i) {
        auto id="Flight-200001"+std::to_string(i)+"-120000-0000000001";
        std::ofstream(dir/(id+".csv"))<<Report::header;
        std::ofstream(dir/(id+".txt"))<<"Sim2027    "<<id<<"    Vehicle fixture\n";
    }
    std::ofstream(dir/"Flight-19990101-120000-0000000001.csv")<<"unrelated\n";
    {
        auto rec=std::make_unique<Recorder>(dir,"fixture");
        f.missed=2; f.seconds=10; f.vr=true;
        rec->record(f);
    }
    int reports=0;
    for(auto &e:fs::directory_iterator(dir)) if(e.path().extension()==".txt") {
        ++reports;
        if(e.path().filename().string().starts_with("Flight-2000")) continue;
        std::ifstream in(e.path());
        std::ostringstream s;
        s<<in.rdbuf();
        assert(s.str().find("predicted slots 2,")!=std::string::npos);
    }
    assert(reports==12 && fs::exists(dir/"Flight-19990101-120000-0000000001.csv"));
    assert(!fs::exists(dir/"Flight-20000110-120000-0000000001.csv"));
    auto queue=std::make_unique<Queue<4096>>();
    double checksum=0;
    auto start=Clock::now();
    for(int i=0;i<1000000;++i) {
        auto a=Clock::now(), b=Clock::now(), c=Clock::now(), d=Clock::now();
        f.seconds=std::chrono::duration<double>((a-start)+(b-a)+(c-b)+(d-c)).count();
        assert(queue->push(f));
        assert(queue->pop(f));
        checksum+=f.seconds;
    }
    std::cout<<"4 clock reads + queue round trip ns "<<std::chrono::duration<double,std::nano>(Clock::now()-start).count()/1e6
             <<" checksum "<<checksum<<"\n";
}
