#include "src/simulation/dynamics/dynamics.h"
#include <cstdio>
using namespace dyn;

int main(){
    int failures=0;
    for(bool road:{false,true}) for(int mode=0;mode<6;++mode){
        Spec s;
        s.road.enabled=road;
        for(double x:{-1.3,1.3}) for(double y:{-.8,.8})
            s.wheels.push_back(Wheel{{x,y,-.3}});
        Vehicle v(s);
        v.manualCar=true;
        Controls u;
        u.brake=mode==1?0:1;
        Ground g;
        if(mode==2)g.tireGrip=.02;
        if(mode==3)g.velocity={2,-1,0};
        v.body.velocity=g.velocity;
        v.body.position.z=.62-9.80665/135;
        if(mode==5){
            g.normal=V{-.06,.05,1}.unit();
            V axis=Z.cross(g.normal);
            v.body.attitude=Q::rotation(axis.unit()*asin(axis.length()));
            v.body.velocity=v.body.attitude.rotate(X);
            for(auto &w:v.spec.wheels)w.rate=1/w.radius;
        }
        V start;
        for(int i=0;i<2400;++i){
            if(i==480)start=v.body.position;
            if(mode==4)for(auto &w:v.spec.wheels)w.motorTorque=2000;
            else if(mode!=5)v.body.apply({800,-600,0});
            v.tick(u,{},[&](V p){
                g.height=-(p.x*g.normal.x+p.y*g.normal.y)/g.normal.z;
                return g;
            });
        }
        V delta=v.body.position-start-g.velocity*8;
        double drift=hypot(delta.x,delta.y);
        printf("road=%d mode=%d displacement=%.9g m\n",road,mode,drift);
        if(!(mode==0||mode==3||mode==5 ? drift<1e-4 : drift>1))++failures;
    }
    return failures;
}
