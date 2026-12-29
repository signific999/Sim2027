#pragma once
#include <algorithm>
#include <cmath>
#include "src/environment/earth_wind.h"
namespace sea {
// Layout shared by the terrain shader and the hull sampler.
struct Rule {
    float id=-1,state=1,scale=1,weight=1;
    float lon=0,lat=0,radius=0,blend=0;
};
struct Weather {
    float count=0,east=0,north=1,wind=-1;
    Rule rules[16]{};
    EarthWind velocity() const {
        // Water fetch looks toward the source. Air travels the opposite way.
        double scale=-std::max(0.f,wind)*(1852./3600.);
        return {east*scale,north*scale};
    }
};
static_assert(sizeof(Weather)==33*16);
inline Weather weather;
#include "shaders/water/coastal_exposure.hlsli"
inline float gain(float state){
    constexpr float g[]={.075f,1,2.35f,3.6f,5};
    int n=std::min(3,int(state));
    return g[n]+(state-n)*(g[n+1]-g[n]);
}
inline float resolve(float base,int id,double lon,double lat,float fetch,bool independent=false){
    float s=independent || weather.wind<0 ? base : std::min(4.f,weather.wind/10);
    if(id>0) s*=.25f+.75f*std::sqrt(std::min(1.f,fetch/12000));
    for(int i=0;i<weather.count;++i){
        auto &r=weather.rules[i];
        if(r.id>=0 && r.id!=id) continue;
        float a=r.weight;
        if(r.radius>0){
            double x=std::remainder(lon-r.lon,360.)*std::cos(r.lat*.01745329252);
            double distance=111195*std::hypot(x,lat-r.lat);
            a*=std::clamp(float((r.radius-distance)/std::max(1.f,r.blend)),0.f,1.f);
        }
        s+=a*(std::clamp((r.state<0?s:r.state)*r.scale,0.f,4.f)-s);
    }
    return s;
}
}
