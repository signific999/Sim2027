// Explicit, one-shot weather placement. The ordinary view gestures stay available
// until the first left press. Keep the live environment unchanged during a drag.
struct WeatherBrush {
    enum Target { None, Fog, Surface, Storm, Anomaly } target=None;
    int slot=0;
    bool dragging=false,miss=false;
    double lon=0,lat=0,km=0,fade=0;
    POINT down{};
    void begin(Target type,int index){
        if(v.c.planet!=Body::Earth || live::tape.active())
            throw runtime_error("Choose an Earth view outside playback to place weather.");
        *this={};
        slot=index;target=type;
        pickingStart=false;startPreview={};
        live::follow=-1;
        v.zoom=0;
        auto &a=environment.weather;
        if(target==Fog){
            auto &r=a.regions[slot];
            lon=r.mode==1?places[v.c.homeIndex].lon:r.lon;
            lat=r.mode==1?places[v.c.homeIndex].lat:r.lat;
            km=r.radiusKm;fade=r.fadeKm;
        }else if(target==Surface){
            auto &g=a.ground;
            lon=g.lon;lat=g.lat;km=g.radius;fade=g.fade;
        }else if(target==Anomaly){
            auto &t=a.thermal;
            lon=t.lon;lat=t.lat;km=t.radius;fade=t.fade;
        }else{
            auto &d=a.dynamic;
            lon=d.lon;lat=d.lat;km=d.radius;fade=d.fade;
        }
    }
    void press(HWND h,POINT pt,double x,double y){
        auto p=v.pick(*world,x,y);
        miss=!p;
        if(!p)return;
        lon=longitude(*p);lat=latitude(*p);
        if(!km)km=35;
        dragging=true;down=pt;
        SetCapture(h);
    }
    void drag(POINT pt,double x,double y){
        if(abs(pt.x-down.x)+abs(pt.y-down.y)<5)return;
        auto p=v.pick(*world,x,y);
        miss=!p;
        if(!p)return;
        double chord=(p->unit()-Chart(lon,lat).up).length();
        double limit=target==Fog?(environment.weather.regions[slot].mode==3?90.:500.):
                     target==Surface?10000.:target==Anomaly?5000.:2000.;
        km=clamp(12742.*asin(min(1.,chord*.5)),target==Fog?2.:.1,limit);
    }
    void apply(){
        auto next=environment;
        auto &a=next.weather;
        if(target==Fog){
            auto &r=a.regions[slot];
            if(r.mode!=3)r.mode=2;
            r.lat=float(lat);r.lon=float(lon);r.radiusKm=float(km);
            r.fadeKm=min(r.radiusKm,r.fadeKm);
            previewFog=true;
        }else if(target==Surface){
            auto &g=a.ground;
            g.lat=float(lat);g.lon=float(lon);g.radius=float(km);
            g.fade=min(g.radius,g.fade);
        }else if(target==Anomaly){
            auto &t=a.thermal;
            t.lat=float(lat);t.lon=float(lon);t.radius=float(km);
            t.fade=min(t.radius,t.fade);
        }else if(target==Storm){
            auto &d=a.dynamic;
            d.lat=float(lat);d.lon=float(lon);d.radius=float(km);
            d.fade=min(d.radius,d.fade);d.enabled=true;
        }
        updateEnvironment(move(next),true);
    }
} weatherBrush;

void drawWeatherArea(HDC dc,int w,int h,const WeatherBrush &b,bool placing){
    if(!b.target || h<60 || w<90)return;
    int saved=SaveDC(dc);
    auto color=RGB(71,242,207),gold=RGB(255,208,92);
    Chart center(b.lon,b.lat);
    auto project=[&](V p,POINT &screen){
        telemetry::Vehicle marker{};
        marker.body=int(Body::Earth);marker.lon=longitude(p);marker.lat=latitude(p);
        marker.alt=world->ground(marker.lon,marker.lat);
        return live::project(marker,w,h,screen);
    };
    SelectObject(dc,GetStockObject(HOLLOW_BRUSH));
    auto ring=[&](double km,bool inner){
        if(km<=0)return;
        auto pen=CreatePen(inner?PS_DOT:PS_SOLID,inner?1:2,inner?gold:color);
        auto old=SelectObject(dc,pen);
        double angle=km/6371.;
        bool previous=false;
        for(int i=0;i<=96;++i){
            double a=360.*rad*i/96;
            POINT q{};
            V p=center.up*cos(angle)+(center.north*cos(a)+center.east*sin(a))*sin(angle);
            if(!project(p,q)){previous=false;continue;}
            if(previous)LineTo(dc,q.x,q.y);
            else MoveToEx(dc,q.x,q.y,nullptr);
            previous=true;
        }
        SelectObject(dc,old);DeleteObject(pen);
    };
    ring(b.km,false);
    ring(b.km-b.fade,true);
    POINT pin{};
    if(b.km>0 && project(center.up,pin)){
        SelectObject(dc,GetStockObject(DC_PEN));SetDCPenColor(dc,gold);
        Ellipse(dc,pin.x-6,pin.y-6,pin.x+7,pin.y+7);
    }
    if(!placing){RestoreDC(dc,saved);return;}
    SetBkColor(dc,RGB(9,26,39));SetBkMode(dc,OPAQUE);SetTextColor(dc,color);
    string label=b.target==WeatherBrush::Fog?"Fog "+to_string(b.slot+1):
        b.target==WeatherBrush::Surface?"Ground":
        b.target==WeatherBrush::Anomaly?"Temperature origin":"Precipitation origin";
    if(b.miss)label+="   /   Aim at the ground";
    else if(b.dragging){
        ostringstream out;
        out<<fixed<<setprecision(1)<<"   /   "<<b.km*displayUnits::distanceKm()
           <<(displayUnits::imperial?" mi":" km")<<"   /   Release to set";
        label+=out.str();
    }else label+="   /   Click to move or drag from center to edge";
    label+="   /   Esc cancels";
    TextOutA(dc,12,h-36,label.c_str(),int(label.size()));
    RestoreDC(dc,saved);
}

void drawWeatherBrush(HDC dc,int w,int h){
    drawWeatherArea(dc,w,h,weatherBrush,true);
}
#include "weather_map.inl"

// Reuse the editor's validated weather format. A preset never changes the
// current entry, clock or choice of whether to override scenario weather.
void weatherPresetFile(HWND owner,bool save){
    wchar_t path[32768]={};
    OPENFILENAMEW dialog{sizeof(OPENFILENAMEW)};
    dialog.hwndOwner=owner;dialog.lpstrFile=path;dialog.nMaxFile=DWORD(size(path));
    dialog.lpstrTitle=save?L"Save weather preset":L"Load weather preset";
    dialog.lpstrFilter=L"Sim2027 weather (*.weather)\0*.weather\0\0";
    dialog.lpstrDefExt=L"weather";
    dialog.Flags=OFN_NOCHANGEDIR|OFN_PATHMUSTEXIST|(save?OFN_OVERWRITEPROMPT:OFN_FILEMUSTEXIST);
    if(!(save?GetSaveFileNameW(&dialog):GetOpenFileNameW(&dialog))){
        if(CommDlgExtendedError())throw runtime_error("Cannot open weather file dialog.");
        return;
    }
    if(save){
        ofstream file{filesystem::path(path)};
        file<<setprecision(9);
        saveWeather(file);
        file.close();
        if(!file)throw runtime_error("Cannot write weather preset.");
    }else{
        ifstream file{filesystem::path(path)};
        string tag;
        bool skip=environment.ignoreScenarioWeather;
        if(!(file>>tag) || tag!="Weather1" || !loadWeather(file))
            throw runtime_error("Cannot load this weather preset. Check its version and settings.");
        environment.ignoreScenarioWeather=skip;
        updateEnvironment(environment,true);
    }
}
