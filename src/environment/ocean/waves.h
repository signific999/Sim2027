#pragma once
#include <algorithm>
#include <array>
#include <cmath>
namespace sea
{
struct Component {float east,north,phase,amplitude;};
constexpr double tau=6.283185307179586;
constexpr int swellCount=5, count=12;
using Spectrum=std::array<Component,count>;
// Direction waves arrive FROM, clockwise from true north at the reference point.
// Zero period keeps the legacy spectrum for scenarios without a swell setting.
struct Swell {
    double from=0,period=0,spread=0,lon=0,lat=0,moderateHeight=1.25;
};
inline Swell swell;
// Fixed Earth-centred wave vectors. Project into the observer tangent plane
// and reduce phase in double precision before uploading camera-relative terms.
inline Spectrum spectrum(double lon,double lat,double time,int state,int terms=swellCount)
{
    constexpr double lengths[swellCount]={97,61,44,34,26};
    constexpr double slopes[swellCount]={.021,.024,.021,.017,.014};
    double a=lon*tau/360,b=lat*tau/360;
    double sa=sin(a),ca=cos(a),sb=sin(b),cb=cos(b);
    Spectrum result{};
    for(int j=0;j<swellCount;++j)
    {
        double angle=.67+sin(j*7.79)*(.54+.03*j), vertical=.51*cos(j*2.71);
        double k=tau/lengths[j],x=k*cos(angle),y=k*sin(angle),z=k*vertical;
        double amplitude=slopes[j]/k;
        if(swell.period>0){
            // Five non-harmonic deep-water components. Scale their energy to
            // Hs = 4 sqrt(sum(a^2)/2), default 1.25 m on Moderate.
            constexpr double periods[]={1,1.163,.861,.693,.511};
            constexpr double offsets[]={0,-.46,.57,-1.,.89};
            constexpr double energy[]={.42,.16,.22,.13,.07};
            double omega=tau/(swell.period*periods[j]);
            k=omega*omega/9.81;
            double theta=(swell.from+swell.spread*offsets[j])*tau/360;
            double east=-sin(theta),north=-cos(theta);
            double ref=swell.lon*tau/360,phi=swell.lat*tau/360;
            // A fixed tangent basis avoids resetting wave phase as the ship
            // moves. Rendering and buoyancy project this same ECEF vector.
            x=k*(-east*sin(ref)-north*sin(phi)*cos(ref));
            y=k*(east*cos(ref)-north*sin(phi)*sin(ref));
            z=k*north*cos(phi);
            amplitude=swell.moderateHeight*sqrt(energy[j]/8);
        }
        double meridian=x*ca+y*sa;
        double r=6378137/sqrt(1-.00669438*sb*sb);
        double phase=r*(cb*meridian+sb*z*(1-.00669438))-sqrt(9.81*k)*time+13.7*j;
        double gain=state==0 ? .075 : state==1 ? 1. : state==2 ? 2.35 : state==3 ? 3.6 : 5.;
        result[j]={float(-sa*x+ca*y),float(-sb*meridian+cb*z),float(remainder(phase,tau)),float(gain*amplitude)};
    }
    if (terms>swellCount)
    {
        constexpr double sizes[]={48,13.7,3.19,237,1073,5363,31219};
        for(int j=0;j<count-swellCount;++j)
        {
            // Use integer wraps at the date line and reduce the phase before float conversion.
            double tiles=round(tau*6378137/sizes[j]);
            // The kilometre-scale layers represent overlapping wave groups.
            // Limit their apparent travel to the speed of the 237 m field.
            double rate=8*sqrt(48/sizes[j])*sqrt(std::min(1.,237./sizes[j]));
            result[5+j]={float(remainder(lon*tiles/360,1.)),float(remainder(lat*tiles/360,1.)),
                         float(tiles/(tau*6378137)),float(fmod(time*rate,64.))};
        }
    }
    return result;
}
inline double displacement(const Spectrum &waves,double east,double north,bool inland)
{
    double h=0;
    for (int j=0;j<swellCount;++j)
    {
        auto w=waves[j];
        h+=w.amplitude*sin(w.phase+east*w.east+north*w.north);
    }
    return h*(inland?.33:1.);
}
}
