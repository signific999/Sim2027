#pragma once
#include <array>
#include <algorithm>
#include <cmath>
#include <istream>
#include <ostream>
#include <stdexcept>

// Synthetic Earth weather. Time is hours from scenario start, coordinates in
// degrees, heights MSL metres, distances km. No mutable history during replay.
struct DynamicWeather {
    bool enabled=false,autoSurface=false,autoFog=false;
    float temperature=15,lapse=6.5f,precipitation=0,lon=-111.95f,lat=40.7f,radius=0,fade=8,east=0,north=0,drying=3;
    struct Key {
        float hour=0,temperature=15,humidity=.7f,precipitation=0,cover=.5f,speed=10,from=270,visibility=100;
    };
    int count=0;
    std::array<Key,8> keys{};
    static constexpr double deg=.017453292519943295;
    static double unit(double t){return std::clamp(t,0.,1.);}
    static double smooth(double t){t=unit(t);return t*t*(3-2*t);}
    void check()const{
        if(!(count>=0 && count<=int(keys.size()) && temperature>=-60 && temperature<=60 &&
            lapse>=1 && lapse<=12 && precipitation>=0 && precipitation<=100 &&
            std::abs(lon)<=180 && std::abs(lat)<=90 && radius>=0 && radius<=2000 &&
            fade>=.1f && fade<=2000 && std::abs(east)<=100 && std::abs(north)<=100 && drying>=.1f && drying<=48))
            throw std::runtime_error("Check weather cell position, speed, temperature, precipitation, drying time and key count.");
        for(int i=0;i<count;i++){
            auto &k=keys[i];
            if(!(k.hour>=0 && k.hour<=720 && (!i || k.hour>keys[i-1].hour) && k.temperature>=-60 && k.temperature<=60 &&
                k.humidity>=0 && k.humidity<=1 && k.precipitation>=0 && k.precipitation<=100 &&
                k.cover>=0 && k.cover<=1 && k.speed>=0 && k.speed<=200 && k.from>=0 && k.from<=360 &&
                k.visibility>=.1f && k.visibility<=250))
                throw std::runtime_error("Weather keys must have increasing times (0-720 h) and valid conditions.");
        }
    }
    void write(std::ostream &o)const{
        o<<' '<<enabled<<' '<<autoSurface<<' '<<autoFog<<' '<<temperature<<' '<<lapse<<' '<<precipitation<<' '<<lon<<' '<<lat
         <<' '<<radius<<' '<<fade<<' '<<east<<' '<<north<<' '<<drying<<' '<<count;
        for(int i=0;i<count;i++){
            auto &k=keys[i];
            o<<' '<<k.hour<<' '<<k.temperature<<' '<<k.humidity<<' '<<k.precipitation<<' '<<k.cover<<' '<<k.speed<<' '<<k.from<<' '<<k.visibility;
        }
    }
    void read(std::istream &in){
        if(!(in>>enabled>>autoSurface>>autoFog>>temperature>>lapse>>precipitation>>lon>>lat>>radius>>fade>>east>>north>>drying>>count)
            ||count<0||count>int(keys.size()))throw std::runtime_error("Invalid dynamic weather data");
        for(int i=0;i<count;i++){
            auto &k=keys[i];
            if(!(in>>k.hour>>k.temperature>>k.humidity>>k.precipitation>>k.cover>>k.speed>>k.from>>k.visibility))
                throw std::runtime_error("Incomplete weather key");
        }
        check();
    }
    Key at(double hour)const{
        if(!count)return {0,temperature,.7f,precipitation};
        if(hour<=keys[0].hour)return keys[0];
        for(int i=1;i<count;i++)if(hour<keys[i].hour){
            auto &a=keys[i-1];auto &b=keys[i];
            double u=(hour-a.hour)/(b.hour-a.hour);
            auto mix=[&](float x,float y){return float(x+(y-x)*u);};
            return {float(hour),mix(a.temperature,b.temperature),mix(a.humidity,b.humidity),mix(a.precipitation,b.precipitation),
                mix(a.cover,b.cover),mix(a.speed,b.speed),float(std::fmod(360+a.from+u*std::remainder(b.from-a.from,360.),360.)),
                mix(a.visibility,b.visibility)};
        }
        return keys[count-1];
    }
    struct Point {double x,y,z;};
    static Point point(double x,double y){
        double c=std::cos(y*deg);return {c*std::cos(x*deg),c*std::sin(x*deg),std::sin(y*deg)};
    }
    void center(double t,double &x,double &y)const{
        double angle=std::hypot(east,north)*3.6*t/6371.;
        if(angle==0){x=lon;y=lat;return;}
        double b=std::atan2(east,north),p=lat*deg;
        double q=std::asin(std::clamp(std::sin(p)*std::cos(angle)+std::cos(p)*std::sin(angle)*std::cos(b),-1.,1.));
        x=std::remainder(lon+std::atan2(std::sin(b)*std::sin(angle)*std::cos(p),std::cos(angle)-std::sin(p)*std::sin(q))/deg,360.);
        y=q/deg;
    }
    static double distance(Point a,Point b){
        return 6371.*std::sqrt((a.x-b.x)*(a.x-b.x)+(a.y-b.y)*(a.y-b.y)+(a.z-b.z)*(a.z-b.z));
    }
    double weight(double x,double y,double cx,double cy)const{
        return !radius?1.:smooth((radius-distance(point(x,y),point(cx,cy)))/std::min(radius,fade));
    }
    struct Sample {
        double temperature=0,humidity=0,precipitation=0,snowline=0,wet=0,snow=0,ice=0,visibility=0,speed=0,from=0,cover=0,lon=0,lat=0,water=0;
    };
    // A bounded set of storm tracks. Deposit water equivalent over each
    // interval. CPU contact and shader share the same swept footprint.
    struct History {
        struct Band {Point start,delta;double amount,line,age,span;};
        std::array<Band,12> bands{};
        int count=0;
        double radius=0,fade=0,temperature=0,lapse=0,width=60,drying=0;
        bool active=false;
        struct Temperatures {
            double phase[12]{},surface[12]{},now=0; // Celsius relative to snow threshold, and material Celsius
        };
        void evaluate(double lon,double lat,double msl,Sample &s,const Temperatures *temps=nullptr)const{
            Point p=point(lon,lat);
            double snow=0,water=0;
            for(int i=0;i<count;i++){
                auto &b=bands[i];
                double amount=b.amount,begin=0,end=1;
                if(radius>0){
                    Point d{p.x-b.start.x,p.y-b.start.y,p.z-b.start.z};
                    auto v=b.delta;
                    double t=(d.x*v.x+d.y*v.y+d.z*v.z)/std::max(1.e-18,v.x*v.x+v.y*v.y+v.z*v.z);
                    double km=distance(d,{v.x*t,v.y*t,v.z*t});
                    double reach=std::sqrt(std::max(0.,radius*radius-km*km))/std::max(.000001,b.span);
                    begin=unit(t-reach);end=unit(t+reach);
                    amount*=smooth((radius-km)/fade)*(end-begin);
                }
                double phase=temps?temps->phase[i]:(b.line-msl)*lapse*.001;
                double material=temps?temps->surface[i]:phase;
                double frozen=smooth(.5-phase*1000./(lapse*width));
                snow+=amount*frozen;
                double thaw=std::min(snow,std::max(0.,material)*.35*b.age);
                snow-=thaw;
                double loss=b.age/drying*(temps?std::clamp((material+2.)/12.,0.,3.):1.),liquid=amount*(1-frozen);
                water=std::max(0.,water-begin*loss);
                water=std::clamp(water+liquid+thaw-(liquid>0?0:(end-begin)*loss),0.,26.);
                water=std::max(0.,water-(1-end)*loss);
            }
            s.snow=unit(snow/3.);
            s.ice=unit(water)*smooth(.5-(temps?temps->now:temperature-msl*lapse*.001));
            s.wet=unit(water)*(1-s.ice);
            s.water=std::max(0.,water-1.)*(1-s.ice);
        }
    };
    History history(double hour,double width,double step=0,double start=0,double stop=0)const{
        History h;
        if(!enabled || !autoSurface)return h;
        hour=std::max(0.,hour);
        h.active=true;h.width=width;h.temperature=at(hour).temperature;h.lapse=lapse;
        h.radius=radius;h.fade=std::min(radius,fade);h.drying=drying;
        // Include every key boundary so even a short authored shower survives
        // a seek. Subdivide the longest segments for motion and thaw.
        std::array<double,13> cuts{};
        int n=1;
        for(int i=0;i<count;i++)if(keys[i].hour>0 && keys[i].hour<hour)cuts[n++]=keys[i].hour;
        if(step>0){
            for(double t:{start,stop})if(t>0 && t<hour && std::find(cuts.begin(),cuts.begin()+n,t)==cuts.begin()+n)cuts[n++]=t;
            std::sort(cuts.begin(),cuts.begin()+n);
        }
        cuts[n++]=hour;
        double travel=radius?std::hypot(east,north)*3.6:0;
        while(n<13){
            int j=0;
            double worst=1.;
            for(int i=1;i<n;i++){
                double duration=cuts[i]-cuts[i-1];
                auto left=at(cuts[i-1]),right=at(cuts[i]);
                // Constant conditions need only one swept interval.
                double error=std::max({travel*duration/std::min(200.,std::max(5.,radius*2.)),
                    double(std::abs(left.temperature-right.temperature))/2.,
                    double(std::abs(left.precipitation-right.precipitation))/4.});
                if(step>0)error=std::max(error,duration/step);
                if(error>worst){worst=error;j=i;}
            }
            if(!j)break;
            std::move_backward(cuts.begin()+j,cuts.begin()+n,cuts.begin()+n+1);
            cuts[j]=(cuts[j-1]+cuts[j+1])*.5;n++;
        }
        for(int i=1;i<n;i++){
            double a=cuts[i-1],b=cuts[i],dt=b-a;
            auto k=at((a+b)*.5);
            double x,y;center(a,x,y);Point p=point(x,y);center(b,x,y);Point q=point(x,y);
            h.bands[h.count++]={p,{q.x-p.x,q.y-p.y,q.z-p.z},k.precipitation*dt,k.temperature*1000./lapse,
                dt,travel*dt};
        }
        return h;
    }
};
