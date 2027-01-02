#pragma once
namespace actorEntry {
inline entries::Record capture(const Camera &at,const World &world,string zone){
    if(at.planet!=world.body || (int(at.planet)>=3 && !localWorld(at.planet)))
        throw runtime_error("Choose a surface world before adding an entry.");
    SYSTEMTIME t{};
    GetLocalTime(&t);
    char id[64];
    sprintf_s(id,"entry_%04d%02d%02d_%02d%02d%02d",t.wYear,t.wMonth,t.wDay,t.wHour,t.wMinute,t.wSecond);
    double clearance=max(0.,at.alt-world.startSurface(at.lon,at.lat,false));
    return {id,string(bodyNames[int(at.planet)])+" "+string(id+6),int(at.planet),at.lat,wrap(at.lon),
            clearance,wrap(at.yaw/rad),clamp(at.pitch/rad,-90.,90.),at.planet==Body::Earth?zone:"UTC"};
}
inline Camera location(const pilot::Scene &scene,const Camera &freeView,bool playing){
    if(!playing)return freeView;
    auto s=scene.driver();
    if(!s)return scene.walker;
    auto at=s->origin;
    auto forward=s->vehicle.body.attitude.rotate(dyn::X);
    at.yaw=atan2(forward.x,forward.y);
    at.pitch=atan2(forward.z,hypot(forward.x,forward.y));
    if(s->walking && s->rig){
        auto offset=s->vehicle.body.attitude.rotate(s->rig->seat);
        at.translate(offset.x,offset.y);
        at.alt+=offset.z;
    }
    return at;
}
struct Prompt {
    entries::Record row;
    string snapshot;
    static INT_PTR CALLBACK dialog(HWND w,UINT msg,WPARAM wp,LPARAM lp)try{
        if(msg==WM_INITDIALOG){
            SetWindowLongPtr(w,DWLP_USER,lp);
            auto &r=reinterpret_cast<Prompt*>(lp)->row;
            SetDlgItemTextA(w,101,r.name.c_str());
            SetDlgItemTextA(w,102,r.id.c_str());
            SendDlgItemMessage(w,101,EM_SETLIMITTEXT,120,0);
            SendDlgItemMessage(w,102,EM_SETLIMITTEXT,64,0);
            ostringstream info;
            info<<bodyNames[r.body]<<"    "<<fixed<<setprecision(6)<<r.lat<<", "<<r.lon
                <<"    "<<r.zone<<"\r\nClearance "<<setprecision(1)<<r.clearance*displayUnits::length()
                <<(displayUnits::imperial?" ft":" m")<<"    Heading "<<r.heading<<" deg    Pitch "<<r.pitch
                <<" deg\r\nAvailable next launch. Saves a location only, without vehicle motion.";
            SetDlgItemTextA(w,103,info.str().c_str());
            return TRUE;
        }
        if(msg!=WM_COMMAND)return FALSE;
        if(LOWORD(wp)==IDCANCEL){EndDialog(w,IDCANCEL);return TRUE;}
        if(LOWORD(wp)!=IDOK)return FALSE;
        auto &p=*reinterpret_cast<Prompt*>(GetWindowLongPtr(w,DWLP_USER));
        char name[128]{},id[70]{};
        GetDlgItemTextA(w,101,name,sizeof(name));
        GetDlgItemTextA(w,102,id,sizeof(id));
        p.row.name=name;p.row.id=id;
        for(auto &other:entries::installed)
            if(!_stricmp(id,other.id.c_str()))throw runtime_error("ID already belongs to an installed entry.");
        auto rows=entries::parse(p.snapshot);
        rows.push_back(p.row);
        // The running scene borrows catalogue strings and indices. Publish on next launch.
        entries::writeRecords(rows,p.snapshot);
        EndDialog(w,IDOK);
        return TRUE;
    }catch(const exception &e){
        MessageBoxA(w,e.what(),"Add entry",MB_ICONWARNING);
        return TRUE;
    }
};
inline void show(HWND w,const Camera &at,const World &world,const string &zone){
    Prompt prompt{capture(at,world,zone),entries::readText()};
    if(DialogBoxParamA(GetModuleHandle(nullptr),MAKEINTRESOURCEA(107),w,Prompt::dialog,LPARAM(&prompt))==-1)
        throw runtime_error("Could not open the entry dialog.");
}
}
