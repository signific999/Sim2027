#pragma once
#include "src/simulation/dynamics/dynamics.h"

namespace dyn {
struct BladePolar {
    struct Point {double angle,lift,drag;};
    std::vector<Point> points;
    // Return lift, drag and the local lift slope per radian.
    V sample(double alpha,bool &outside) const {
        double x=alpha*180/pi;
        bool clipped=x<points.front().angle||x>points.back().angle;
        outside|=clipped;
        x=clamp(x,points.front().angle,points.back().angle);
        auto it=std::lower_bound(points.begin()+1,points.end()-1,x,
            [](const Point &p,double angle){return p.angle<angle;});
        const auto &hi=*it,&lo=*(it-1);
        double span=hi.angle-lo.angle,t=(x-lo.angle)/span;
        return {std::lerp(lo.lift,hi.lift,t),std::lerp(lo.drag,hi.drag,t),
                clipped?0:(hi.lift-lo.lift)*180/(pi*span)};
    }
};
struct BladeStation {
    double radius,chord,twist;
    std::filesystem::path file;
    std::shared_ptr<const BladePolar> polar;
};
struct BladeModel {
    // 0 analytical, 1 matched linear quadrature, 2 tabulated, 3 full-angle linear, 4 lift table only, 5 drag table only.
    double mode=0,radial=16,azimuth=36,lastCone=0;
    std::vector<BladeStation> stations;
    struct Stats {
        double minAlpha=0,maxAlpha=0,reverse=0,clipped=0,flapError=0,iterations=0;
    } stats;
    struct Sample {double radius,azimuth,alpha,lift,drag,speed,normal,torque,reverse,clipped;};
    bool capture=false;
    std::vector<Sample> samples;
};
}
