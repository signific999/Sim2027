#pragma once
#include <cmath>

namespace scenery
{
struct Residency
{
    bool utah, hawaii;
};

// Keep an extra two degrees on exit to avoid repeated loads near the boundary.
// This policy is independent of the renderer and of installed pack availability.
inline Residency residency(double lon, double lat, bool keepUtah, bool keepHawaii)
{
    const auto distance = [](double x) { return std::abs(x - 360 * std::floor((x + 180) / 360)); };
    const double ut = keepUtah ? 6 : 4;
    const double hi = keepHawaii ? 5 : 3;
    return {distance(lon + 112) < ut && std::abs(lat - 40.5) < ut,
            distance(lon + 167) < 13 + hi && std::abs(lat - 24) < 6 + hi};
}
}
