// Shared by interactive matches and unattended qualification runs.
struct CompetitionCapture {
    bool attempted=false,automatic=false;
    filesystem::path file;
    double startTime=0;
    bool begin(Tape &t,const filesystem::path &folder,pilot::Scene &scene,double hour,double water){
        if(attempted || !scene.competitionActive() || t.active() || scene.courseCard().finished())return false;
        attempted=true;
        if(t.saving())return false; // An explicit manual recording already includes the referee.
        filesystem::create_directories(folder);
        SYSTEMTIME now{};
        GetSystemTime(&now);
        wchar_t name[128];
        swprintf_s(name,L"Match-%04u%02u%02u-%02u%02u%02u-%03u-%lu",now.wYear,now.wMonth,now.wDay,
                   now.wHour,now.wMinute,now.wSecond,now.wMilliseconds,GetCurrentProcessId());
        for(unsigned suffix=0;;++suffix){
            file=folder/(wstring(name)+L"-"+to_wstring(suffix)+L".simrec");
            HANDLE h=CreateFileW(file.c_str(),GENERIC_WRITE,0,nullptr,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,nullptr);
            if(h!=INVALID_HANDLE_VALUE){CloseHandle(h);break;}
            if(GetLastError()!=ERROR_FILE_EXISTS)throw runtime_error("Cannot create competition recording");
        }
        startTime=scene.courseTime;
        t.start(file.c_str());
        automatic=true;
        t.frame.capture(scene,0,hour,water);
        t.append();
        return true;
    }
    bool sample(Tape &t,pilot::Scene &scene,double hour,double water){
        if(!automatic || !t.saving())return false;
        double time=scene.courseTime-startTime;
        CourseReview next;
        next.capture(scene);
        if(time<=t.frame.time || (time-t.frame.time+1e-9<1./30 && !next.changes(*t.priorReview)))return false;
        t.frame.capture(scene,time,hour,water);
        t.append();
        return next.card.finished();
    }
};
