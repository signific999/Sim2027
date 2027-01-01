// From the repository root in a Visual Studio developer shell
// cl /nologo /std:c++20 /EHsc /I. /Fo:build/ /Fe:build/BoulderFieldTests.exe tests/world/BoulderFieldTests.cpp
#include "src/world/planetary/boulder_field.h"
#include <array>
#include <iostream>
#include <map>
#include <stdexcept>

using Key=std::pair<double,double>;
using Field=std::map<Key,std::array<double,5>>;
static void check(bool ok,const char* what){
    if(!ok)throw std::runtime_error(what);
}
static Field query(double radius,unsigned seed,double lon,double lat,double range){
    Field field;
    planet::boulderField(radius,seed,lon,lat,range,[&](double a,double b,double e,double n,
                                                        double r,double angle,double aspect){
        check(std::abs(a)<=180 && std::abs(b)<=90,"invalid geographic coordinates");
        check(std::hypot(e,n)<=range+1e-8,"out of range boulder");
        check(std::isfinite(angle) && r>=.38 && r<1.72 && aspect>=.58 && aspect<1.18,"invalid dimensions");
        check(field.emplace(Key{a,b},Field::mapped_type{e,n,r,angle,aspect}).second,"duplicate boulder");
    });
    return field;
}
int main(){
    auto walk=[](double dx,double dy,double center,double height,double ground=0.,bool corner=false){
        planet::slideBoulders(1737400.,0.,dx,dy,[&](double range,auto visit){
            check(range>=2.,"walker query too small");
            visit(center,0.,ground,1.,0.,height);
            if(corner)visit(0.,center,ground,1.,0.,height);
        });
        return std::pair{dx,dy};
    };
    auto [x,y]=walk(4,0,2,1);
    check(x>.998 && x<=1 && y==0,"tunnelling through a boulder");
    auto [sx,sy]=walk(1,.2,1.1,1);
    check(sx<.2 && sy>=.2 && std::hypot(1.1-sx,sy)>=1.,"failed shoulder slide");
    auto [cx,cy]=walk(1,1,1.25,1,0,true);
    check(cx>0 && cy>0 && std::hypot(1.25-cx,cy)>=1 && std::hypot(cx,1.25-cy)>=1,
          "failed simultaneous contact");
    check(walk(-.5,0,.2,1).first==-.5 && walk(.5,0,0,1).first==.5,"failed to leave overlap");
    check(walk(.5,0,.2,1).first==0,"moved deeper into a boulder");
    check(walk(.5,0,1.1,.2).first==.5,"fragment obstructed walking");
    check(walk(.5,0,1.1,1,-3).first==.5,"boulder blocked an elevated crossing");
    check(walk(30,0,1.1,1).first==30,"recovery interrupted");
    for(bool moon:{true,false}){
        unsigned seed=moon?959u:2731u;
        double radius=moon?1737400.:3396190.;
        for(double lat:{-90.,-89.9999,-30.,0.,60.,89.9999,90.}){
            auto visible=query(radius,seed,180,lat,225);
            auto wrapped=query(radius,seed,-180,lat,225);
            check(!visible.empty() && visible.size()<60 && visible.size()==wrapped.size(),"density or seam");
            for(auto &[key,rock]:visible){
                auto &other=wrapped.at(key);
                check(std::hypot(rock[0]-other[0],rock[1]-other[1])<1e-6,"date line discontinuity");
                check(std::abs(std::sin(rock[3])-std::sin(other[3]))<1e-9,"orientation discontinuity");
                // A contact query at each visible point must recover the
                // same object with the same collision dimensions.
                auto contact=query(radius,seed,key.first,key.second,9);
                auto &hit=contact.at(key);
                check(std::hypot(hit[0],hit[1])<1e-6 && rock[2]==hit[2] && rock[4]==hit[4],"contact mismatch");
            }
        }
        if(moon)check(query(radius,seed,23.473,.674,15).empty(),"Tranquility entry obstructed");
    }
    std::cout<<"Boulder placement, seams, polar queries, contact, entry and walking checks passed\n";
}
