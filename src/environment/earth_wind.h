#pragma once
#include <algorithm>
#include <cmath>

// ENU velocity in m/s. Configured wind is the mean at 10 m above terrain or water.
struct EarthWind {
    double east=0,north=0,up=0;
};
struct WindField {
    enum { Dynamic, Steady, Uniform };
    int mode=Dynamic,seed=2027;

    struct Flow {
        EarthWind mean,variation;
        bool uniform=false;
        EarthWind atHeight(double metres) const {
            if(uniform)return mean;
            // A bounded engineering profile normalized at 10 m. Avoid the
            // singular gradient of a fractional power law at touchdown.
            double h=std::max(0.,metres);
            double speed=1.3*h/(h+3.);
            double gust=speed*h/(h+8.);
            return {mean.east*speed+variation.east*gust,
                    mean.north*speed+variation.north*gust,variation.up*gust};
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
            along+=.06*wave(.043,seed*.137);
            across=.085*wave(.031,seed*.179)+.035*wave(.073,seed*.317);
        }
        return {along*base.east-across*base.north,along*base.north+across*base.east};
    }
    Flow sample(EarthWind base,double lon,double lat,double altitude,double t) const {
        if(mode!=Dynamic || (base.east==0 && base.north==0))return {base,{},mode==Uniform};
        // Continuous Earth-fixed phases avoid random steps, patch boundaries
        // and longitude seams. Nearby aircraft encounter the same disturbance.
        constexpr double degree=.017453292519943295;
        double a=lon*degree,b=lat*degree,r=6371000+altitude;
        double x=r*std::cos(b)*std::cos(a),y=r*std::cos(b)*std::sin(a),z=r*std::sin(b);
        double phase=seed*.731;
        double group=.5+.5*std::sin(.0013*x-.0007*z+.49*t+phase);
        double pulse=group*group*group*(.65+.35*std::sin(.002*y+1.21*t-phase));
        double u=std::sin(.009*x+.013*y-.004*z+2.13*t+phase);
        double v=std::sin(.021*z-.012*y-.019*x+3.77*t-phase);
        double w=std::sin(.031*y+.017*z+.014*x-5.19*t+phase);
        double magnitude=std::hypot(base.east,base.north);
        double strength=std::min(magnitude,15.);
        double along=strength*(.18*(pulse-.20)+.022*(u+v));
        double across=strength*(.032*v+.021*w);
        EarthWind variation{(base.east*along-base.north*across)/magnitude,
                            (base.north*along+base.east*across)/magnitude,
                            strength*(.024*w-.017*u+.012*v)};
        return {prevailing(base,t),variation};
    }
};
inline WindField windField;
