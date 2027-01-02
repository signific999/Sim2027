#pragma once
#include <iomanip>
#include <sstream>
#include "src/world/weather_probe.h"

// Desktop companion. Never takes focus or introduces a modal pause. Reuse
// the same weather, AGL wind and airport pavement queries used by the sim.
struct WeatherReport {
    HWND panel=nullptr;
    ULONGLONG next=0;
    static std::string describe(const Launch &launch,const Camera &view,const World &world){
        if(view.planet!=Body::Earth || world.body!=Body::Earth || view.alt>20000)
            return " Local weather    Ctrl+Shift+F6\r\n Earth below 20 km only";
        auto sky=launch.weather;
        if(sky.windKts<0 && sea::weather.wind>=0)sky.windKts=sea::weather.wind;
        double lon=view.lon,lat=view.lat,level=world.surfaceAt(lon,lat,view.alt);
        double utc=view.hour+world.waterTime/3600.,elapsed=utc-world.roadWeatherStart;
        auto [shelter,exposure]=world.thermalTerrain(lon,lat,utc);
        auto air=sky.sample(lon,lat,view.alt,utc,elapsed,launch.cloudCover,launch.cloudBase,launch.cloudTop,
                            shelter,exposure);
        auto wind=windField.sample(sea::weather.velocity(),lon,lat,view.alt,world.waterTime).atHeight(view.alt-level);
        double knots=std::hypot(wind.east,wind.north)*3600./1852.;
        auto &g=world.roadWeather;
        WeatherProbe probe(world,lon,lat,view.alt);
        auto here=sky.sample(lon,lat,level,utc,elapsed,launch.cloudCover,launch.cloudBase,launch.cloudTop,
                             shelter,exposure,probe.material);
        auto p=g.roadContact(lon,lat,level,probe.inset,g.lineAt(utc,elapsed,world.roadWeatherSeed),g.winter(utc),
                             probe.material,shelter,exposure);
        p=g.pavementContact(probe.airport,probe.runway,p);
        std::ostringstream out;
        out<<std::fixed<<std::setprecision(3)
           <<" Local weather     Ctrl+Shift+F6\r\n"
           <<" "<<lat<<" lat   "<<lon<<" lon\r\n"
           <<std::setprecision(0)<<" "<<view.alt<<" m MSL   "<<std::max(0.,view.alt-level)<<" m AGL\r\n"
           <<" View wind  ";
        if(knots<.05)out<<"calm";
        else out<<int(std::round(std::atan2(-wind.east,-wind.north)/DynamicWeather::deg)+360)%360
                <<" deg from  "<<std::setprecision(1)<<knots<<" kt";
        out<<std::setprecision(1)<<"\r\n Vertical air    "<<wind.up<<" m/s\r\n";
        auto &surface=sea::weather;
        if(surface.wind>0)
            out<<" 10 m mean  "<<int(std::round(std::atan2(surface.east,surface.north)/DynamicWeather::deg)+360)%360
               <<" deg from  "<<surface.wind<<" kt\r\n";
        else out<<" 10 m mean  calm\r\n";
        out<<" Air "<<air.temperature<<" C   RH "<<std::setprecision(0)<<air.humidity*100<<"%\r\n"
           <<std::setprecision(1)<<" Dew point       "<<air.climate.dewPoint<<" C\r\n"
           <<" Layer sight     "<<air.visibility<<" km\r\n"
           <<" Precipitation   "<<air.precipitation<<" mm/h\r\n"
           <<std::setprecision(0)<<" Cloud target    ";
        if(sky.mode==2 && !(sky.dynamic.enabled && sky.dynamic.count))out<<"Natural\r\n";
        else out<<air.cover*100<<"%\r\n";
        out<<" Freezing        "<<here.climate.freezing<<" m MSL\r\n";
        if(sky.thermal.mode)out<<" Falling snow    "<<here.climate.snowLevel<<" m MSL\r\n";
        if(g.mode || g.history.active)out<<" Snowline        "<<here.snowline<<" m MSL\r\n";
        else out<<" Snowline        off\r\n";
        out<<" "<<probe.label;
        out<<"\r\n Wet "<<p.wetness*100<<"%   Snow "<<p.snowCover*100<<"%   Ice "<<p.ice*100<<"%\r\n"
           <<std::setprecision(1)<<" Standing water  "<<p.water<<" mm";
        auto &t=here.climate;
        if(sky.thermal.mode==2)out<<(t.atlas?"\r\n Climate atlas":"\r\n Latitude estimate");
        if(sky.thermal.mode && sky.thermal.surfaces){
            out<<"\r\n Surface estimates at ground (C)"
               <<"\r\n Asphalt "<<t.asphalt<<"   Bridge "<<t.bridge
               <<"\r\n Concrete "<<t.concrete<<"   Runway "<<t.runway
               <<"\r\n Soil "<<t.soil<<"  Snow "<<t.snow<<"  Water "<<t.water;
        }
        return out.str();
    }
    void update(HWND owner,bool toggle,const Launch &launch,const Camera &view,const World &world){
        if(toggle){
            if(panel){DestroyWindow(panel);panel=nullptr;return;}
            panel=CreateWindowExA(WS_EX_NOACTIVATE|WS_EX_TOOLWINDOW,"STATIC","",
                WS_POPUP|WS_BORDER|SS_LEFT|SS_NOPREFIX,0,0,0,0,owner,nullptr,GetModuleHandle(nullptr),nullptr);
            if(!panel)return;
            SendMessage(panel,WM_SETFONT,WPARAM(GetStockObject(ANSI_FIXED_FONT)),FALSE);
            next=0;
        }
        if(!panel || GetTickCount64()<next)return;
        next=GetTickCount64()+500;
        auto report=describe(launch,view,world);
        SetWindowTextA(panel,report.c_str());
        RECT client{};
        GetClientRect(owner,&client);
        RECT bounds{0,0,312,0};
        auto dc=GetDC(panel);
        auto previous=SelectObject(dc,GetStockObject(ANSI_FIXED_FONT));
        DrawTextA(dc,report.c_str(),-1,&bounds,DT_CALCRECT|DT_NOPREFIX);
        SelectObject(dc,previous);
        ReleaseDC(panel,dc);
        POINT pos{std::max(0L,client.right-bounds.right-30),16};
        ClientToScreen(owner,&pos);
        SetWindowPos(panel,HWND_TOP,pos.x,pos.y,bounds.right+14,bounds.bottom+8,SWP_SHOWWINDOW|SWP_NOACTIVATE);
    }
};
