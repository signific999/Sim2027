// Compiled by both C++ and HLSL. Eight fetch values are encoded as
// sqrt(distance / 10 km). Blend directional exposure with enclosure so
// narrow openings admit less energy than a fully exposed coast.
#ifdef __cplusplus
inline float exposure(unsigned mask,float east,float north){
    using std::min;
    using std::max;
#else
float exposure(uint mask,float east,float north){
#endif
    if(mask==0xffffffffu)return 1.f;
    float mean=0,openFraction=0,nearest=1,directional=0,total=0;
    float x=0,y=1;
#ifndef __cplusplus
    [unroll]
#endif
    for(int k=0;k<8;k++){
        float distance=float((mask>>(4*k))&15u)/15.f;
        float weight=max(0.f,x*east+y*north);
        weight*=weight;
        weight*=weight;
        directional+=weight*distance;
        total+=weight;
        mean+=.125f*distance;
        openFraction+=.125f*distance*distance;
        nearest=min(nearest,distance);
        float next=.70710678f*(x+y);
        y=.70710678f*(y-x);
        x=next;
    }
    float incoming=total>.001f?directional/max(.001f,total):mean;
    // A single long ray through a channel should not carry ocean-scale
    // swell inland. A full seaward half-plane retains the exposed coast.
    float aperture=min(1.f,2.f*openFraction);
    float shore=.68f+.32f*min(1.f,nearest*3.f);
    return .06f+.94f*(.25f*mean+.75f*incoming)*shore*aperture*aperture;
}
