#pragma once
#include <algorithm>
#include <cmath>
namespace fleet::gauges {
// Legacy dual-output instrument. Both channels consume bind-relative degrees.
inline double needle(double knots)
{
    constexpr double k[]={80,100,120,150,200,300,400,500,600,700,800,1000};
    constexpr double a[]={0,42,66,99,138,182,216,245,271,291,311,340};
    if(knots<=80)return 0;
    for(int j=1;j<12;++j)
        if(knots<=k[j])return std::lerp(a[j-1],a[j],(knots-k[j-1])/(k[j]-k[j-1]));
    return 340;
}
inline double machDisk(double degrees,double mach)
{
    constexpr double sound=661.7,peg=1000/sound;
    double m=std::clamp(mach,.4,3.);
    double scale=m<=peg?needle(m*sound):340+(m-peg)*(340-needle(.4*sound))/(peg-.4);
    double t=std::clamp((mach-.35)/.05,0.,1.);
    double blank=38*(1-t*t*(3-2*t));
    return std::fmod(degrees-scale+175+blank+720,360.);
}
}
