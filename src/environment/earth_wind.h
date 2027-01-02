#pragma once
#include <algorithm>
#include <cmath>
#include "wind_profile.h"

// ENU velocity in m/s. Configured wind is the mean at 10 m above terrain or water.
struct EarthWind {
    double east=0,north=0,up=0;
};
struct WindField {
    enum { Dynamic, Steady, Uniform };
    int mode=Dynamic,seed=2027;
    struct Band {
        double height=0;
        EarthWind wind;
    };
    int count=0;
    std::array<Band,3> layers{};
    double gustSpeed=-1,gustRate=1,variability=1,turbulence=1,vertical=1;
    WindField()=default;
    WindField(int behavior,int key,const WindProfile &p={}):mode(behavior),seed(key){
        p.check();
        if(mode==Uniform)return;
        constexpr double degree=.017453292519943295,knot=1852./3600.;
        count=p.count;
        for(int i=0;i<count;i++){
            auto &l=p.layers[i];
            layers[i]={l.height,{-l.speed*knot*std::sin(l.from*degree),-l.speed*knot*std::cos(l.from*degree)}};
        }
        gustSpeed=p.gustKts*knot;
        gustRate=p.gustRate;variability=p.variability;turbulence=p.turbulence;vertical=p.vertical;
    }

    struct Flow {
        EarthWind mean,variation;
        bool uniform=false;
        int count=0;
        std::array<Band,3> layers{};
        EarthWind burst;
        EarthWind atHeight(double metres) const {
            if(uniform)return mean;
            // A bounded engineering profile normalized at 10 m. Avoid the
            // singular gradient of a fractional power law at touchdown.
            double h=count ? std::clamp(metres,0.,10.) : std::max(0.,metres);
            double speed=1.3*h/(h+3.);
            double gust=speed*h/(h+8.);
            EarthWind lower{mean.east*speed+variation.east*gust,
                            mean.north*speed+variation.north*gust,variation.up*gust};
            // Surface gusts reach their authored increment at 10 m. Avoid
            // amplifying that increment a second time in the free stream.
            double gain=std::min(1.,1.8*gust);
            lower.east+=burst.east*gain;
            lower.north+=burst.north*gain;
            if(!count || metres<=10)return lower;
            // Interpolate air velocities, never bearings (e.g. 350 to 010).
            // The last authored layer continues above its reference height.
            double bottom=10;
            for(int i=0;i<count;i++){
                auto &upper=layers[i];
                if(metres<upper.height){
                    double t=(metres-bottom)/(upper.height-bottom);
                    return {lower.east+t*(upper.wind.east-lower.east),
                            lower.north+t*(upper.wind.north-lower.north),
                            lower.up+t*(upper.wind.up-lower.up)};
                }
                bottom=upper.height;lower=upper.wind;
            }
            return lower;
        }
    };
    // Slow speed and direction changes. Integrating these terms analytically
    // keeps cloud displacement independent of time step and render count.
    EarthWind prevailing(EarthWind base,double t,bool integral=false) const {
        double along=integral?t:1.,across=0;
        if(mode==Dynamic){
            auto wave=[&](double omega,double phase){
                return integral?(std::cos(phase)-std::cos(phase+omega*t))/omega:
                                std::sin(phase+omega*t);
            };
            along+=variability*.06*wave(.043,seed*.137);
            across=variability*(.085*wave(.031,seed*.179)+.035*wave(.073,seed*.317));
        }
        return {along*base.east-across*base.north,along*base.north+across*base.east};
    }
    Flow sample(EarthWind base,double lon,double lat,double altitude,double t) const {
        if(mode!=Dynamic || (!count && base.east==0 && base.north==0))return {base,{},mode==Uniform,count,layers};
        // Continuous Earth-fixed phases avoid random steps, patch boundaries
        // and longitude seams. Nearby aircraft encounter the same disturbance.
        constexpr double degree=.017453292519943295;
        double a=lon*degree,b=lat*degree,r=6371000+altitude;
        double x=r*std::cos(b)*std::cos(a),y=r*std::cos(b)*std::sin(a),z=r*std::sin(b);
        double phase=seed*.731;
        double group=.5+.5*std::sin(.0013*x-.0007*z+.49*t*gustRate+phase);
        double pulse=group*group*group*(.65+.35*std::sin(.002*y+1.21*t*gustRate-phase));
        double u=std::sin(.009*x+.013*y-.004*z+2.13*t+phase);
        double v=std::sin(.021*z-.012*y-.019*x+3.77*t-phase);
        double w=std::sin(.031*y+.017*z+.014*x-5.19*t+phase);
        EarthWind burst;
        auto disturbance=[&](EarthWind reference,bool surface){
            double magnitude=std::hypot(reference.east,reference.north);
            if(magnitude==0)return EarthWind{};
            double strength=std::min(magnitude,15.);
            if(surface && gustSpeed>magnitude){
                double increment=(gustSpeed-magnitude)*pulse/magnitude;
                burst={reference.east*increment,reference.north*increment};
            }
            double along=strength*((gustSpeed<0 ? .18*(pulse-.20) : 0.)+turbulence*.022*(u+v));
            double across=strength*turbulence*(.032*v+.021*w);
            return EarthWind{(reference.east*along-reference.north*across)/magnitude,
                             (reference.north*along+reference.east*across)/magnitude,
                             strength*vertical*(.024*w-.017*u+.012*v)};
        };
        auto shift=prevailing({1,0},t);
        auto rotate=[&](EarthWind a){
            return EarthWind{a.east*shift.east-a.north*shift.north,a.north*shift.east+a.east*shift.north};
        };
        Flow result{rotate(base),disturbance(base,true),false,count};
        result.burst=burst;
        for(int i=0;i<count;i++){
            auto &band=layers[i];
            auto mean=rotate(band.wind),d=disturbance(band.wind,false);
            double gain=band.height/(band.height+8.);
            result.layers[i]={band.height,{mean.east+gain*d.east,mean.north+gain*d.north,gain*d.up}};
        }
        return result;
    }
};
inline WindField windField;
