#pragma once
#include <algorithm>
#include <cmath>

// Approximate mean Venus column. SI units. No Earth weather dependencies.
namespace venus {
struct Level { double height,kelvin,west; };
inline constexpr Level levels[]={
    {0,735,.45},{5000,697,2},{10000,658,5},{20000,579,13},{30000,495,25},
    {40000,416,40},{47000,365,53},{50000,348,60},{55000,300,69},
    {60000,263,80},{70000,230,100},{80000,197,60},{95000,175,0},{120000,190,0}
};
struct Column { double kelvin,pressure,density,west; };
inline Column column(double metres){
    // Integrate hydrostatic pressure through each linear lapse layer.
    constexpr double gas=191.4, g=8.87;
    double h=std::clamp(metres,-6000.,200000.),p=9.2e6;
    Level a=levels[0];
    for(unsigned i=1;i<sizeof(levels)/sizeof(Level);++i){
        Level b=levels[i];
        double f=(std::min(h,b.height)-a.height)/(b.height-a.height);
        double t=a.kelvin+(b.kelvin-a.kelvin)*f;
        p*=std::pow(t/a.kelvin,-g*(b.height-a.height)/(gas*(b.kelvin-a.kelvin)));
        if(h<=b.height)return {t,p,p/(gas*t),a.west+(b.west-a.west)*std::max(0.,f)};
        a=b;
    }
    p*=std::exp(-g*(h-a.height)/(gas*a.kelvin));
    return {a.kelvin,p,p/(gas*a.kelvin),0};
}
}
