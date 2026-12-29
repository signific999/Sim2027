#pragma once
namespace lunar {
struct Module {double x,y,a,b,height;};
struct Route {double x,y,dx,dy,length;int mode;};
#include "station_layout.inl"
inline dyn::V sitePoint(const Camera &c){
    double m=rad*(1737400.-3495);
    return {(c.lon+20.11145)*m*cos(9.739097222222224*rad),(c.lat-9.739097222222224)*m,c.alt+3495};
}
inline bool onSite(const Camera &c){
    return c.planet==Body::Moon && abs(c.lon+20.11145)<.012 && abs(c.lat-9.73909722)<.010;
}
inline bool within(dyn::V p,const Module &m,double margin){
    return abs(p.x-m.x)<m.a+margin && abs(p.y-m.y)<m.b+margin;
}
inline Module door(int side,double opening){
    return {-140.61,95+side*(5+10.3*opening),.71,5,10};
}
inline bool blocked(const Camera &c,double opening=0){
    if(!onSite(c))return false;
    auto p=sitePoint(c);
    for(size_t i=2;i<size(modules);i++){
        auto &m=modules[i];
        if(within(p,m,.24) && p.z>0 && p.z<m.height+1.7)return true;
    }
    return within(p,door(-1,opening),.25)||within(p,door(1,opening),.25);
}
inline bool nearDoor(dyn::V p,double distance){
    return abs(p.x+140.61)<distance && abs(p.y-95)<12 && p.z>0 && p.z<7;
}
// Surface walkers can cross buried corridors without snapping onto them.
inline bool routeFloor(dyn::V p,double feet,double &floor){
    for(auto &r:routes){
        double x=p.x-r.x,y=p.y-r.y,t=x*r.dx+y*r.dy;
        if(t<-.65 || t>r.length+.65 || abs(y*r.dx-x*r.dy)>1.59)continue;
        double z=r.mode==2?.16:-3.84;
        if(r.mode==1)z+=clamp((t-r.length+16)*.25,0.,4.);
        if(abs(z-feet)<.37){floor=z;return true;}
    }
    return false;
}
inline bool roomFloor(dyn::V p,double &floor){
    for(auto &m:rooms)if(within(p,m,-.52)){
        floor=m.height>10?.015:.16;
        return true;
    }
    return false;
}
}

