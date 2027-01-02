#pragma once
#include "thermal.h"

// Weather history at a survey point, shared by inspection, contact and render
// preparation. No heat state in a vehicle, so seeking and replay are stable.
struct ThermalTrack {
    Thermal model;
    DynamicWeather weather;
    double utc=0,elapsed=0,cover=0,speed=0,humidity=0;
    static DynamicWeather::History history(const DynamicWeather &d,const Thermal &m,double t,double width){
        if(!m.mode)return d.history(t,width);
        double step=2.;
        if(m.anomaly && m.radius>0){
            double v=std::hypot(m.east,m.north)*3.6;
            if(v>0)step=std::clamp(m.radius/v,.02,step);
        }
        return d.history(t,width,step,m.start,m.duration?m.start+m.duration:0.);
    }
    Thermal::Profile profile(double x,double y,double time,double shelter,double exposure)const{
        auto k=weather.at(time);
        if(!weather.enabled)k.temperature=weather.temperature;
        bool keyed=weather.enabled && weather.count;
        double cx,cy;
        weather.center(time,cx,cy);
        return model.profile(x,y,utc+time-elapsed,time,k.temperature,weather.lapse,
            keyed?k.humidity:humidity,keyed?k.cover:cover,keyed?k.speed:speed,
            weather.enabled?k.precipitation*weather.weight(x,y,cx,cy):0.,shelter,exposure);
    }
    static double offset(const Thermal::Profile &p,int material){
        switch(material){
        case 1:return p.asphalt;
        case 2:return p.concrete;
        case 3:return p.bridge;
        case 4:return p.runway;
        default:return p.soil;
        }
    }
    void evaluate(const DynamicWeather::History &h,double x,double y,double msl,
                  DynamicWeather::Sample &s,int material,double shelter,double exposure)const{
        if(!model.mode){h.evaluate(x,y,msl,s);return;}
        DynamicWeather::History::Temperatures temps;
        double time=0;
        for(int i=0;i<h.count;i++){
            double dt=h.bands[i].age;
            auto p=profile(x,y,time+.5*dt,shelter,exposure);
            time+=dt;
            double air=p.air(msl);
            temps.phase[i]=air-p.snowOffset;
            temps.surface[i]=air+offset(p,material);
        }
        auto p=profile(x,y,elapsed,shelter,exposure);
        temps.now=p.air(msl)+offset(p,material);
        h.evaluate(x,y,msl,s,&temps);
    }
};
