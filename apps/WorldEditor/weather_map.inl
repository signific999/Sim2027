// Point readings in the existing click-through annotation layer. Keep picks
// out of the frame loop and reproject cached Earth positions while navigating.
int temperatureMap=0;
const char *temperatureMapNames[]={"Off","Air","Asphalt","Bridge","Soil"};
SkyWeather inspectionWeather(){
    auto local=environment.weather;
    if(local.windKts<0 && scenarioWater.wind>=0){
        local.windKts=scenarioWater.wind;
        local.windFrom=float(fmod(360.+atan2(scenarioWater.east,scenarioWater.north)/rad,360.));
    }
    return local;
}
auto groundConditions(const SkyWeather &local,double lon,double lat,double msl,int material=0){
    auto &c=environment;
    auto [shelter,exposure]=world->thermalTerrain(lon,lat,v.c.hour);
    return local.sample(lon,lat,msl,v.c.hour,max(0.,v.c.hour-v.c.startHour),c.cloudCover,
                        c.cloudBase,c.cloudTop,shelter,exposure,material);
}
struct TemperatureReadings {
    struct Point {double lon,lat,alt,temperature;};
    array<Point,40> points{};
    int count=0,mode=0;
    ULONGLONG refreshAt=0;

    void refresh(int w,int h){
        mode=temperatureMap;
        count=0;
        auto local=inspectionWeather();
        // The map compares temperatures, so it can skip storm accumulation.
        local.dynamic.autoSurface=false;
        int rows=clamp(h/130,1,5),cols=clamp(w/155,1,8);
        for(int j=0;j<rows;j++)for(int i=0;i<cols;i++){
            auto p=v.pick(*world,((2.*i+1)/cols-1)*w/h,1-(2.*j+1)/rows);
            if(!p)continue;
            double lon=longitude(*p),lat=latitude(*p),alt=p->length()-v.radius();
            auto s=groundConditions(local,lon,lat,alt);
            double temperature=mode==2?s.climate.asphalt:mode==3?s.climate.bridge:
                               mode==4?s.climate.soil:s.temperature;
            points[count++]={lon,lat,alt,temperature};
        }
        refreshAt=GetTickCount64()+350;
    }
} temperatureReadings;

void drawTemperatureMap(HDC dc,int w,int h){
    if(h<100 || w<140)return;
    auto &cache=temperatureReadings;
    if(cache.mode!=temperatureMap || GetTickCount64()>=cache.refreshAt)cache.refresh(w,h);
    auto &t=environment.weather.thermal;
    if(t.mode && t.anomaly && t.radius && !placingWeather()){
        double elapsed=max(0.,v.c.hour-v.c.startHour);
        if(elapsed>=t.start && (!t.duration || elapsed<t.start+t.duration)){
            WeatherBrush area;
            area.target=WeatherBrush::Anomaly;
            t.center(elapsed,area.lon,area.lat);
            area.km=t.radius;area.fade=t.fade;
            drawWeatherArea(dc,w,h,area,false);
        }
    }
    int saved=SaveDC(dc);
    SetBkMode(dc,OPAQUE);
    SelectObject(dc,GetStockObject(DEFAULT_GUI_FONT));
    for(int i=0;i<cache.count;i++){
        auto &p=cache.points[i];
        telemetry::Vehicle u{};
        u.body=int(Body::Earth);u.lon=p.lon;u.lat=p.lat;u.alt=p.alt;
        POINT pt;
        if(!live::project(u,w,h,pt) || pt.x<30 || pt.x>w-30 || pt.y<37 || pt.y>h-20)continue;
        auto value=p.temperature;
        SetBkColor(dc,value<=-5?RGB(28,64,136):value<=0?RGB(13,93,143):
                      value<10?RGB(15,99,106):value<24?RGB(134,82,13):RGB(158,50,22));
        SetTextColor(dc,RGB(255,255,255));
        char text[32];sprintf_s(text," %.1f C ",value);
        SIZE size;
        GetTextExtentPoint32A(dc,text,int(strlen(text)),&size);
        TextOutA(dc,pt.x-size.cx/2,pt.y-size.cy/2,text,int(strlen(text)));
    }
    SetBkColor(dc,RGB(9,26,39));SetTextColor(dc,RGB(95,241,222));
    auto legend=string(" ")+temperatureMapNames[temperatureMap]+" at ground   /   C   /   Blue at or below freezing ";
    TextOutA(dc,12,12,legend.c_str(),int(legend.size()));
    RestoreDC(dc,saved);
}
