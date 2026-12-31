#pragma once
#include <algorithm>
#include <atomic>
#include <memory>
#include <cmath>
#include <string>
#include <stdexcept>
#include <cstdint>

namespace planet::earth {
// Selected once before constructing a World. The launcher can choose a path
// for this process without modifying an installation or a saved scenario.
struct Cancelled {};
using CancelFlag=std::shared_ptr<std::atomic_bool>;
inline bool shared=true;
inline int forced=-1;
inline int limitMiB=0;
inline bool balancedStereoClouds=false, prewarm=false;
inline void select(const std::string& value){
    if(value!="classic" && value!="shared")throw std::invalid_argument("Expected --earth-renderer classic or shared");
    forced=value=="shared";
    shared=forced!=0;
}
inline void arguments(int& argc,char** argv){
    int out=1;
    for(int i=1;i<argc;++i){
        std::string key=argv[i];
        if(key=="--earth-prewarm")prewarm=true;
        else if(key=="--earth-vr-clouds"){
            if(++i==argc)throw std::invalid_argument("Missing VR cloud setting");
            std::string value=argv[i];
            if(value!="balanced" && value!="full")throw std::invalid_argument("Expected balanced or full VR clouds");
            balancedStereoClouds=value=="balanced";
        }else if(key=="--earth-renderer" || key=="--earth-budget"){
            if(++i==argc)throw std::invalid_argument("Missing Earth option value");
            if(key=="--earth-renderer")select(argv[i]);
            else{
                size_t n=0;
                limitMiB=std::stoi(argv[i],&n);
                if(argv[i][n]||limitMiB<1024||limitMiB>262144)throw std::invalid_argument("Invalid Earth GPU budget in MiB");
            }
        }else argv[out++]=argv[i];
    }
    argc=out;
    argv[out]=nullptr;
}
struct Motion {
    double lon=0,lat=0,alt=0,vx=0,vy=0,vz=0;
    bool valid=false;
    int descending=0;
    double projected=0,priorRate=0,olderRate=0;
    // Require sustained descent before requesting a whole region. Use
    // wall time because disk and GPU transfers do not follow sim time.
    double planningHeight(double zoom)const{
        double level=std::max(0.,alt);
        double ordinary=level+std::clamp(vz*5.,-level*.5,0.);
        return std::min(ordinary,descending>=3 ? projected : level)/std::max(1.,zoom);
    }
    double leadSeconds(double budget)const{
        return budget>=12000 ? 2.25 : budget>=5500 ? 1.75 : 1.25;
    }
    void observe(double x,double y,double h,double dt,double budget=0){
        const double dx=std::remainder(x-lon,360.),dy=y-lat;
        if(valid && dt>0 && dt<1 && std::max(std::abs(dx),std::abs(dy))<1 && std::abs(h-alt)<50000){
            double a=1-std::exp(-dt*4);
            vx+=a*(dx/dt-vx);vy+=a*(dy/dt-vy);vz+=a*((h-alt)/dt-vz);
            if(h<alt && (alt-h)/dt>2){
                descending=std::min(3,descending+1);
                // A single vertical jump must not trigger a preload. Bound
                // the forecast by the current descent rate.
                double current=(alt-h)/dt;
                // During time acceleration the filter can lag an entire
                // descent. Three consistent samples give a faster estimate.
                double rate=std::max(std::clamp(-vz,0.,current),std::min({current,priorRate,olderRate}));
                olderRate=priorRate;
                priorRate=current;
                double predicted=std::max(0.,h-rate*leadSeconds(budget));
                // Hold the best forecast during continuous descent. A slow
                // frame must not demote a load that just reached the GPU.
                projected=descending<3 ? std::max(0.,h) : std::min(projected,predicted);
            }else descending=0;
        }else{
            vx=vy=vz=0;
            descending=0;
        }
        lon=x;lat=y;alt=h;valid=true;
    }
    double aheadX(double s)const{return std::remainder(lon+std::clamp(vx*s,-6.,6.),360.);}
    double aheadY(double s)const{return std::clamp(lat+std::clamp(vy*s,-6.,6.),-90.,90.);}
};
// Prediction may begin a survey read early, but it cannot decide which
// elevation grid is visible to either contact queries or the shader.
inline bool surveyVisible(double altitude,double zoom){
    return altitude/std::max(1.,zoom)<250000.;
}
// Free local GPU budget and available physical memory, both in MiB.
inline bool canStageDestination(bool earth,bool outer,int imagery,double local,double host){
    const int reserve=earth?4096:outer?1024:2048;
    return local>=(earth && (imagery==0 || imagery==1)?3072:reserve) && host>=reserve;
}
// Global colour stays resident alongside regional DEMs and flight resources.
// Omit its largest 222 MiB level on small adapters, never the contact DEM.
inline int overviewMip(double budgetMiB){
    return budgetMiB<=3072?2:budgetMiB<=4096?1:0;
}
// Imagery mips are independent of contact and of the installation quality.
inline int mip(int quality,double altitude,double budgetMiB){
    int floor=budgetMiB<3072?2:budgetMiB<5500?1:0;
    int projected=altitude>180000?5:altitude>65000?4:altitude>24000?3:altitude>9000?2:altitude>4200?1:0;
    return std::max({3-quality,projected,floor});
}
}
