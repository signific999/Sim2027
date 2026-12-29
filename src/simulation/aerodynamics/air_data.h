#pragma once
#include "src/simulation/dynamics/dynamics.h"
namespace dyn::airdata {
// Ideal indicated speed with no instrument/position error. Invert pitot
// impact pressure using the normal-shock relation above Mach one.
inline double pitot(double mach)
{
    double m2 = mach * mach;
    if (mach <= 1)
        return pow(1 + .2 * m2, 3.5) - 1;
    return pow(1.2 * m2, 3.5) * pow(6 / (7 * m2 - 1), 2.5) - 1;
}
inline double machForPressure(double ratio)
{
    double lo = 0, hi = 100;
    for (int i = 0; i < 50; i++)
    {
        double m = (lo + hi) * .5;
        if (pitot(m) < ratio)
            lo = m;
        else
            hi = m;
    }
    return (lo + hi) * .5;
}
inline double indicated(double tas, Air a)
{
    return 340.294 * machForPressure(a.pressure / 101325 * pitot(tas / sqrt(401.87 * a.temperature))) * 3600 / 1852;
}
}
