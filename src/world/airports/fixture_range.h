#pragma once
#include <cmath>

namespace airfield {
// Metres. Match the end of the GPU fade in airfield_lights.hlsli.
inline constexpr float runwayLightRange=32000.f;
// A lower bound on distance to the batch, in metres squared. The east
// scale uses the most poleward fixture. The small underestimate and 80 m
// cushion allow for curvature and float rounding in vsField's local frame.
inline float eastScale(float south,float north){
    return 109000.f*std::cos(std::fmax(std::abs(south),std::abs(north))*.01745329252f);
}
template<class Bounds>
inline float rangeSquared(const Bounds &b,float east,float bottom,float top,
                          float lon,float lat,float altitude){
    auto gap=[](float low,float high,float value){
        return value<low?low-value:value>high?value-high:0.f;
    };
    if(lon-b.z>180.f)lon-=360.f;
    if(b.x-lon>180.f)lon+=360.f;
    float x=gap(b.x,b.z,lon)*east;
    float y=gap(b.y,b.w,lat)*109000.f;
    float z=gap(bottom,top,altitude);
    return x*x+y*y+z*z;
}
// Keep in sync with shaders/terrain/airfield_lights.hlsli. Records are
// ordered as boards, approach aids, runway lights, then taxiway lights.
inline bool within(float squared,float limit){
    return squared<=(limit+80.f)*(limit+80.f);
}
struct FixtureSpan {unsigned offset,count;};
inline FixtureSpan fixtures(float squared,unsigned boards,unsigned signs,unsigned taxi,
                            unsigned count,bool daylight,bool split,bool lampsOnly){
    if(!within(squared,runwayLightRange))return {};
    if(split && !lampsOnly)return {0,within(squared,420)?boards:0u};
    unsigned start=(split || !within(squared,420))?boards:0u;
    // The main optical pass retains edge lights even in daylight fog.
    unsigned end=daylight && !split?signs:within(squared,2800)?count:taxi;
    return {start,end-start};
}
}
