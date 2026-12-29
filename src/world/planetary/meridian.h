#pragma once
#include "lunar_site.h"
namespace meridian {
using dyn::V;
#include "meridian_layout.inl"
inline bool nearby(const Camera &c){
    return c.planet==Body::Mars && abs(c.lon-79.56052222222222)<.004 && abs(c.lat-19.061961111111113)<.003;
}
inline V point(const Camera &c){
    double m=rad*(3396190.-3844);
    return {(c.lon-79.56052222222222)*m*cos(rad*19.061961111111113),(c.lat-19.061961111111113)*m,c.alt+3844};
}
// Rotate into the existing two-door pressure controller's threshold frame.
inline V lockPoint(const Camera &c){
    V p=point(c);return {7-p.y,p.x+3,p.z};
}
inline bool solid(const Camera &c){
    if(!nearby(c))return false;
    V p=point(c);
    for(auto &m:structures)if(lunar::within(p,m,.22))return true;
    return false;
}
inline bool gallery(V p,double &floor){
    double x=abs(p.x),y=p.y;
    if(x<73.64 && abs(y-45)<1.62){floor=-6.86;return true;}
    if(x<1.62 && y>=14.36 && y<44.1){
        floor=.14-clamp(y-15,0.,28.)*.25;return true;
    }
    if(abs(x-72)<1.62 && y>=-10.68 && y<44.1){
        floor=.14-clamp(y+10,0.,28.)*.25;return true;
    }
    return false;
}
inline bool vestibule(V p){return p.x>=-21.43 && p.x< -14.15 && abs(p.y-7)<1.61;}
inline bool house(V p){
    return (abs(p.x)<14.23 && p.y>=0 && p.y<14.38) ||
           (p.y<0 && hypot(p.x,p.y)<14.29) ||
           (abs(abs(p.x)-72)<13.22 && p.y<-10.53 && p.y>-41.41);
}
inline bool inside(const Camera &c,double eye){
    if(!nearby(c))return false;
    V p=point(c); double f;
    return house(p)||vestibule(p)||(gallery(p,f)&&abs(p.z-eye-f)<.46);
}
inline bool walk(const Camera &a, Camera &b,double eye,double outer,double inner){
    if(!nearby(b))return true;
    V p=point(b),prev=point(a);
    double floor=.14,last=prev.z-eye;
    bool was=inside(a,eye);
    if(vestibule(p)){
        if(abs(p.x+21)<.35 && abs(p.y-7)>1.32*outer-.24)return false;
        if(abs(p.x+15)<.35 && abs(p.y-7)>1.32*inner-.24)return false;
        if(!was && (prev.x>-21.4 || abs(prev.y-7)>1.65))return false;
    }else if(!was){
        if(p.x>=-21.43 && p.x<=-20.75 && abs(p.y-7)<1.67)return false;
        return !solid(b);
    }else if(p.x< -21.4 && abs(p.y-7)<1.59 && vestibule(prev)){
        b.alt=-3844+eye;return true;
    }else if(gallery(p,floor)){
        // The grade is continuous across the landing and both branch junctions.
    }else if(house(p)){
        if(abs(p.x)<15){
            bool stair=p.x>10.77 && p.x<13.23 && p.y>3 && p.y<13;
            if(stair)floor+=.5*(13-p.y);
            else if(last>2.6){
                if(p.y>2.66 && !(p.y<=3 && p.x>10.77 && p.x<13.23))return false;
                floor+=5;
            }else if(p.x>10.21 && p.x<13.8 && p.y>2.82 && p.y<13)return false;
            if(p.y>3 && p.y<13 && (abs(p.x-10.49)<.28 || abs(p.x-13.51)<.28))return false;
        }
        for(auto &m:furniture)if(abs(m.height-floor)<.2 && lunar::within(p,m,.22))return false;
    }else return false;
    if(abs(floor-last)>.39)return false;
    b.alt=-3844+eye+floor;return true;
}
}

