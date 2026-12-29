#pragma once
#include <algorithm>
// Repeatable fictional weather cells. Phase is sim hours plus elapsed seconds.
struct MarsWind {
    double east,north,dust;
    static MarsWind at(double lon,double lat,double hours){
        double t=hours*3600;
        double front=sin(.38*hours+.15*lon-.06*lat)+.36*cos(.19*hours+lat*.3);
        double storm=std::clamp(.46*front+.37,0.,1.);
        double gust=sin(.21*t+lon)*.5+.27*cos(.071*t)+.23*sin(.034*t+lat);
        double speed=(3+15*storm*storm)*(1+.28*gust);
        double bearing=lon*.055+.75*sin(hours*.28+lat*.2)+.23*gust;
        return {speed*cos(bearing),speed*sin(bearing),std::clamp(.04+.9*storm*storm+.05*gust,0.,1.)};
    }
};

