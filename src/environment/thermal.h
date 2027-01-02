#pragma once
#include "dynamic_weather.h"
#include "temperature_atlas.h"
#include <algorithm>
#include <cmath>
#include <istream>
#include <ostream>
#include <stdexcept>

// Earth weather only. Heights are metres MSL, elapsed times hours from start,
// air temperatures Celsius. This profile has no mutable integration state.
struct Thermal {
    int mode=0,inversion=0; // legacy/manual/natural, off/automatic/fixed
    bool daily=true,surfaces=true,solar=true;
    float adjustment=0,range=12,strength=8,ceiling=1800;
    float anomaly=0,lon=-111.95f,lat=40.7f,radius=100,fade=20,east=0,north=0,start=0,duration=0;

    void check()const{
        if(!(mode>=0 && mode<=2 && inversion>=0 && inversion<=2 &&
             std::abs(adjustment)<=40 && range>=0 && range<=60 &&
             strength>=0 && strength<=35 && ceiling>=-500 && ceiling<=10000 &&
             std::abs(anomaly)<=50 && std::abs(lon)<=180 && std::abs(lat)<=90 &&
             radius>=0 && radius<=5000 && fade>=.1f && fade<=5000 &&
             std::abs(east)<=100 && std::abs(north)<=100 && start>=0 && start<=720 &&
             duration>=0 && duration<=720))
            throw std::runtime_error("Invalid temperature, inversion or moving temperature area.");
    }
    void write(std::ostream &out)const{
        check();
        out<<' '<<mode<<' '<<inversion<<' '<<daily<<' '<<surfaces<<' '<<solar
           <<' '<<adjustment<<' '<<range<<' '<<strength<<' '<<ceiling
           <<' '<<anomaly<<' '<<lon<<' '<<lat<<' '<<radius<<' '<<fade
           <<' '<<east<<' '<<north<<' '<<start<<' '<<duration;
    }
    void read(std::istream &in){
        Thermal t;
        if(!(in>>t.mode>>t.inversion>>t.daily>>t.surfaces>>t.solar
            >>t.adjustment>>t.range>>t.strength>>t.ceiling
            >>t.anomaly>>t.lon>>t.lat>>t.radius>>t.fade
            >>t.east>>t.north>>t.start>>t.duration))
            throw std::runtime_error("Incomplete temperature settings.");
        t.check();
        *this=t;
    }

    static constexpr double deg=DynamicWeather::deg;
    static constexpr double ramp=600.;
    struct Sun {double east,north,up;};
    struct Sample {
        double air=0,seaLevel=0,dewPoint=0,freezing=0,snowLevel=0,solar=0,anomaly=0,inversion=0;
        double asphalt=0,concrete=0,bridge=0,runway=0,soil=0,snow=0,water=0;
        double lon=0,lat=0;
        bool atlas=false;
    };
    // Offsets are relative to air at any height. The aircraft and renderer can
    // evaluate a vertical column without another atlas or solar query.
    struct Profile {
        double seaLevel=0,lapse=6.5,humidity=0,inversion=0,ceiling=0,solar=0,anomaly=0;
        double freezing=0,snowLevel=0,snowOffset=0;
        double asphalt=0,concrete=0,bridge=0,runway=0,soil=0,snow=0,water=0;
        double lon=0,lat=0;
        bool atlas=false;
        double air(double msl)const{
            return seaLevel-msl*lapse*.001-inversion*DynamicWeather::unit((ceiling-msl)/ramp);
        }
        // Highest crossing. A cold pool below it may create another
        // subfreezing pocket, so local phase decisions should use air(msl).
        double crossing(double threshold)const{
            double rate=lapse*.001;
            double upper=(seaLevel-threshold)/rate;
            if(upper>=ceiling || inversion<=0)return upper;
            double lower=(seaLevel-inversion-threshold)/rate;
            if(lower<=ceiling-ramp)return lower;
            return ceiling+(air(ceiling)-threshold)/(rate-inversion/ramp);
        }
        Sample at(double msl)const{
            Sample s;
            s.air=air(msl);s.seaLevel=seaLevel;s.freezing=freezing;s.snowLevel=snowLevel;
            s.solar=solar;s.inversion=inversion*DynamicWeather::unit((ceiling-msl)/ramp);
            s.anomaly=anomaly;s.lon=lon;s.lat=lat;s.atlas=atlas;
            // Magnus approximation. Keep the dry-limit and extreme scenario
            // overrides finite and the indicated dew point below ambient.
            double t=std::clamp(s.air,-100.,100.);
            double a=std::log(std::max(.00001,humidity))+17.625*t/(243.04+t);
            s.dewPoint=humidity>=1?s.air:std::min(s.air,243.04*a/(17.625-a));
            s.asphalt=s.air+asphalt;s.concrete=s.air+concrete;s.bridge=s.air+bridge;
            s.runway=s.air+runway;s.soil=s.air+soil;s.snow=s.air+snow;s.water=s.air+water;
            return s;
        }
    };
    void center(double elapsedHours,double &x,double &y)const{
        if(east==0 && north==0){x=lon;y=lat;return;}
        DynamicWeather cell;
        cell.lon=lon;cell.lat=lat;cell.east=east;cell.north=north;
        cell.center(std::max(0.,elapsedHours-start),x,y);
    }

    // UTC hour zero is the northern summer solstice. Approximate solar geometry
    // for local heating, not an additional ephemeris or a graphics dependency.
    struct SolarCycle {
        double sp,cp,sd,cd,sh,ch;
        SolarCycle(double x,double y,double utc){
            double decl=23.44*deg*std::cos(utc*15*deg/365.2425);
            double angle=(std::remainder(utc,24.)*15+x)*deg;
            sp=std::sin(y*deg);cp=std::cos(y*deg);sd=std::sin(decl);cd=std::cos(decl);
            sh=std::sin(angle);ch=std::cos(angle);
        }
        double elevation(double hoursAgo=0)const{
            return sp*sd-cp*cd*(ch*std::cos(hoursAgo*15*deg)+sh*std::sin(hoursAgo*15*deg));
        }
        Sun direction()const{return {cd*sh,cp*sd+sp*cd*ch,sp*sd-cp*cd*ch};}
    };
    static Sun sun(double x,double y,double utcHours){return SolarCycle(x,y,utcHours).direction();}

    Profile profile(double x,double y,double utcHours,double elapsedHours,
                    double seaLevel,double lapse,double humidity,double cover,
                    double windKts,double precipitation,double shelter=.5,double exposure=1)const{
        Profile p;
        p.seaLevel=seaLevel;p.lapse=lapse;p.ceiling=ceiling;
        p.humidity=DynamicWeather::unit(humidity);
        p.lon=lon;p.lat=lat;
        if(!mode){
            p.snowLevel=p.freezing=seaLevel*1000./lapse;
            return p;
        }
        SolarCycle cycle(x,y,utcHours);
        double span=range;
        if(mode==2){
            auto climate=temperatureAtlas.sample(x,y,utcHours);
            p.atlas=climate.valid;
            if(p.atlas){
                // Undo the atlas grid elevation once, then apply the target
                // terrain/aircraft altitude in air(). Keep authored key deltas.
                p.seaLevel=(climate.low+climate.high)*.5+climate.elevation*lapse*.001;
                span=climate.high-climate.low;
            }else{
                // Analytic latitude fallback for missing cells or missing pack.
                double a=std::abs(cycle.sp);
                p.seaLevel=27.-48.*a*a*a+11.*cycle.sp*cycle.sd/.398;
                span=8.+4.*a;
            }
            p.seaLevel+=seaLevel-15.;
        }
        cover=DynamicWeather::unit(cover);
        double calm=DynamicWeather::smooth((18.-windKts)/16.);
        double rain=DynamicWeather::unit(precipitation/5.);
        double night=DynamicWeather::smooth((.32-cycle.elevation(1.5))/.47);
        if(inversion==1)p.inversion=strength*DynamicWeather::unit(shelter)*night*calm*(1.-.6*cover);
        if(inversion==2)p.inversion=strength;
        // A smooth minimum near dawn and maximum in mid-afternoon. The local
        // solar cycle vanishes at the poles. Cloud, rain and wind mute it.
        double phase=-(cycle.ch*.7071067811865475+cycle.sh*.7071067811865475);
        double amplitude=daily?.5*span*std::min(1.,cycle.cp*2.)*(1.-.55*cover)*
                               (1.-.3*rain)*(.75+.25*calm):0.;
        double dailyDelta=phase*amplitude;
        p.seaLevel+=adjustment+dailyDelta;
        if(anomaly!=0){
            center(elapsedHours,p.lon,p.lat);
            double age=elapsedHours-start;
            if(age>=0 && (!duration || age<duration)){
                double weight=1;
                if(radius>0){
                    double km=DynamicWeather::distance(DynamicWeather::point(x,y),DynamicWeather::point(p.lon,p.lat));
                    weight=DynamicWeather::smooth((radius-km)/std::min(radius,fade));
                }
                p.anomaly=anomaly*weight;
                p.seaLevel+=p.anomaly;
            }
        }
        p.snowOffset=.5+2.*(1.-p.humidity);
        p.freezing=p.crossing(0);
        p.snowLevel=p.crossing(p.snowOffset);
        double flux=solar?DynamicWeather::unit(exposure)*(1.-.82*cover)*(1.-.65*rain):0.;
        p.solar=flux*std::max(0.,cycle.elevation());
        if(surfaces){
            // Bounded lag of diurnal forcing; no mutable heat cache, so
            // seeking the editor timeline reproduces the same temperatures.
            double retained=flux*std::max(0.,cycle.elevation(2.));
            double storage=flux*std::max(0.,cycle.elevation(4.));
            double chill=solar?night*(1.-.8*cover)*(.35+.65*calm):0.;
            double exchange=.55+.45*calm;
            double heat=.45*p.solar+.4*retained+.15*storage;
            p.asphalt=exchange*(19.*heat-1.35*chill)-rain;
            p.concrete=exchange*(11.*heat-.85*chill)-rain;
            p.bridge=exchange*(12.*p.solar+2.*retained-3.*chill)-rain;
            p.runway=exchange*(14.*heat-1.1*chill)-rain;
            p.soil=exchange*(8.*heat-1.7*chill)-rain;
            p.snow=1.5*p.solar-2.5*chill;
            p.water=2.5*storage-.75*dailyDelta;
        }
        return p;
    }
    Sample sample(double x,double y,double msl,double utcHours,double elapsedHours,
                  double seaLevel,double lapse,double humidity,double cover,
                  double windKts,double precipitation,double shelter=.5,double exposure=1)const{
        return profile(x,y,utcHours,elapsedHours,seaLevel,lapse,humidity,cover,windKts,
                       precipitation,shelter,exposure).at(msl);
    }
};
