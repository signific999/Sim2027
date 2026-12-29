#pragma once
#include "src/world/world.h"
#include <bit>
#include "src/simulation/dynamics/dynamics.h"

namespace fleet {
// Render-only, in the same forward/port/up coordinates as deck collision.
// No per-eye or per-shadow camera state: both eyes consume the same mesh list.
struct ShipVisibility {
    using V=dyn::V;
    using Mask=uint64_t;
    static constexpr Mask outside=1;
    struct Box {
        V center,half;
        double distance(V p) const {
            V d=p-center;
            return V{max(0.,abs(d.x)-half.x),max(0.,abs(d.y)-half.y),max(0.,abs(d.z)-half.z)}.length();
        }
    };
    struct Volume {Box box;Mask cell;};
    struct Portal {Box box;Mask sides;double reach=0;};
    struct Group {
        Mask cells=0;
        double range=0;
        bool shadow=true,inRange=true;
    };
    struct Counts {
        Mask source=0,visible=0;
        unsigned culled=0,reduced=0,triangles=0,batches=0,casters=0,shadowTriangles=0;
    } stats;
    vector<Volume> volumes;
    vector<Portal> portals;
    vector<Group> groups;
    vector<unsigned> batchGroups;
    vector<string> names{"Outside"};
    Mask hangar=0,stairs=0,lower=0;
    bool enabled=true;
    double distances[64]{};

    // A ray through near then far must intersect near at a fraction t in
    // [0,1] of its distance to far. Each axis bounds that same t. Reject
    // only if no t can satisfy the three overlapping interval constraints.
    static bool aligned(Box nearBox,Box farBox,V eye,double margin){
        double lo=0,hi=1;
        auto bound=[&](double a,double b){ // a*t <= b
            if(a>0)hi=min(hi,b/a);
            else if(a<0)lo=max(lo,b/a);
            else if(b<0)return false;
            return lo<=hi+1e-8;
        };
        auto axis=[&](double a,double r,double b,double s){
            return bound(b-s-margin,a+r+margin) && bound(-b-s-margin,-a+r+margin);
        };
        V a=nearBox.center-eye,b=farBox.center-eye;
        return axis(a.x,nearBox.half.x,b.x,farBox.half.x) &&
               axis(a.y,nearBox.half.y,b.y,farBox.half.y) &&
               axis(a.z,nearBox.half.z,b.z,farBox.half.z);
    }
    void update(V eye,bool vr,double zoom);
    bool include(size_t batch,bool &shadow);
};
}
