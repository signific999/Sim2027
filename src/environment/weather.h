#pragma once
#include <array>
#include <algorithm>
#include <istream>
#include <ostream>
#include <string>
#include <stdexcept>
#include <cmath>
struct SkyWeather {
    // 0 global manual, 1 local manual, 2 natural.
    int mode=1,seed=2027;
    float region=150,fade=200,rate=1;
    bool seasonal=true,motion=true,layers=true,custom=false;
    // Earth surface appearance and road grip. Independent of sky quality and cloud evolution.
    struct Ground {
        int mode=0; // 0 off, 1 calendar, 2 fixed snowline
        float line=1800,snow=1,wet=0,cleared=.65f;
        float lat=40.7f,lon=-111.7f,radius=0,fade=8;
        float rise=0,meltHours=6;
        float width=60; // Full elevation interval in metres, centered on the snowline.
        float lineAt(double utcHours,double elapsedHours,int seed) const {
            double u=elapsedHours/meltHours;
            float melt=u<=0?0.f:u>=1?rise:float(rise*u*u*(3-2*u));
            if(mode!=1)return line+melt;
            // A smooth weather anomaly, evaluated once per frame. The shader
            // applies latitude and hemisphere to this reference elevation.
            double d=utcHours/24.+seed*.61803398875;
            return 5000.f+float(155*std::sin(d*.96)+85*std::sin(d*1.83))+melt;
        }
        void check() const {
            if(!(width>=1 && width<=10000))
                throw std::runtime_error("Snow transition width must be 1 to 10000 metres.");
            if(!(rise>=0 && rise<=3000 && meltHours>=.1f && meltHours<=168 &&
                 mode>=0 && mode<=2 && line>=-1000 && line<=10000 &&
                 snow>=0 && snow<=1 && wet>=0 && wet<=1 && cleared>=0 && cleared<=1 &&
                 lat>=-90 && lat<=90 && lon>=-180 && lon<=180 &&
                 radius>=0 && radius<=10000 && fade>=.1f && fade<=10000 &&
                 (!radius || fade<=radius)))
                throw std::runtime_error("Check ground conditions, radius and fade, snowline rise (0-3000 m) and melt time (0.1-168 hours).");
        }
        // Matches seasonalSurface and the road edge in pavementFinish. Use mean
        // snow cover, excluding pixel-scale grain and cosmetic tire tracks.
        struct RoadContact {
            double wetness=0,snowCover=0;
            double grip()const{
                double exposed=1-.30*wetness;
                return exposed+(.35-exposed)*snowCover;
            }
        };
        RoadContact roadContact(double longitude,double latitude,double msl,double inset,
                        double referenceLine,double winterPhase) const {
            if(!mode || (!snow && !wet))return {};
            auto smooth=[](double t){t=std::clamp(t,0.,1.);return t*t*(3-2*t);};
            double weight=1;
            if(radius>0){
                constexpr double deg=.017453292519943295;
                double x=std::sin((longitude-lon)*deg*.5),y=std::sin((latitude-lat)*deg*.5);
                double a=y*y+std::cos(latitude*deg)*std::cos(lat*deg)*x*x;
                double km=12742*std::asin(std::sqrt(std::clamp(a,0.,1.)));
                weight=smooth((radius-km)/fade);
                if(weight==0)return {};
            }
            if(mode==1){
                double winter=winterPhase*(latitude<0?-1:1)*smooth((std::abs(latitude)-15)/20);
                referenceLine-=105*std::max(0.,std::abs(latitude)-20)
                    +(1450-570*std::clamp(winter,0.,1.))*winter;
            }
            double cover=weight*snow*smooth(.5+(msl-referenceLine)/width)
                         *(1-cleared*smooth(inset/.6));
            return {wet*weight,cover};
        }
        static float autumn(double hours){
            return float(std::sin((hours/24.-25.)*(6.283185307179586/365.2425)));
        }
        static float winter(double hours){
            // Camera epoch is 21 June 2026 UTC. Peak northern winter in mid-January.
            return float(-std::cos((hours/24.-25.)*(6.283185307179586/365.2425)));
        }
    } ground;
    // Earth-only optical layer. Zero ceiling follows the local basin floor.
    struct Region {
        int mode=0; // disabled, departure, fixed geographic, connected basin
        float lat=40.70f,lon=-111.95f,radiusKm=35,fadeKm=8;
        float visibility=4,ceiling=2050,depth=650,transition=100;
        bool valleys=true;
        void check()const{
            if(!(mode>=0 && mode<=3 && lat>=-90 && lat<=90 && lon>=-180 && lon<=180 &&
                 radiusKm>=2 && radiusKm<=500 && fadeKm>=.1f && fadeKm<=radiusKm &&
                 visibility>=.1f && visibility<=250 && ceiling>=0 && ceiling<=10000 &&
                 depth>=10 && depth<=4000 && transition>=2 && transition<=depth && transition<=2000))
                throw std::runtime_error("Check region coordinates, radius (2-500 km), edge fade (0.1 km to radius), visibility (0.1-250 km), ceiling and layer depth.");
            if(mode==3 && radiusKm>90)throw std::runtime_error("Connected basins support radii up to 90 km.");
        }
    };
    std::array<Region,4> regions{};
    int lightingQuality=2;
    bool beams=true,cityGlow=true,terrainShafts=true,cloudShafts=true;
    void writeRegions(std::ostream &out)const{
        out<<" AIR1 "<<lightingQuality<<" "<<beams<<" "<<cityGlow<<" "<<terrainShafts<<" "<<cloudShafts;
        for(auto &r:regions)out<<" "<<r.mode<<" "<<r.lat<<" "<<r.lon<<" "<<r.radiusKm<<" "<<r.fadeKm<<" "
          <<r.visibility<<" "<<r.ceiling<<" "<<r.depth<<" "<<r.transition<<" "<<r.valleys;
        out<<" CLARITY1 "<<clarity<<" WIND1 "<<windKts<<" "<<windFrom<<" PROFILE1 "<<windMode;
    }
    void readRegions(std::istream &in){
        std::string tag;
        if(!(in>>tag) || tag!="AIR1")return;
        auto next=*this;
        if(!(in>>next.lightingQuality>>next.beams>>next.cityGlow>>next.terrainShafts>>next.cloudShafts) ||
            next.lightingQuality<0 || next.lightingQuality>3)return;
        for(auto &r:next.regions){
            if(!(in>>r.mode>>r.lat>>r.lon>>r.radiusKm>>r.fadeKm>>r.visibility>>r.ceiling>>r.depth>>r.transition>>r.valleys))return;
            r.check();
        }
        int level;
        next.clarity=3;
        if(in>>tag && tag=="CLARITY1" && in>>level && level>=0 && level<5)next.clarity=level;
        float speed,from;
        if(in>>tag && tag=="WIND1" && in>>speed>>from &&
           (speed==-1 || (speed>=0 && speed<=200)) && from>=0 && from<=360){
            next.windKts=speed;next.windFrom=from;
            int profile;
            if(in>>tag && tag=="PROFILE1" && in>>profile && profile>=0 && profile<3)next.windMode=profile;
        }
        *this=next;
    }
    static int placement(const std::string &s){
        if(s=="departure")return 1;
        if(s=="fixed")return 2;
        if(s=="basin")return 3;
        throw std::runtime_error("Use departure, fixed or basin for an atmospheric region.");
    }
    int clarity=3;
    // Negative speed leaves scenario wind or manual sea state in control.
    float windKts=-1,windFrom=0;
    int windMode=0;
    static constexpr const char* windModes[]={"Dynamic","Steady","Uniform (calibration)"};
    static constexpr const char* clarityNames[]={"Off","Exceptional","Clear","Standard","Hazy"};
    float aerosolScale()const{
        constexpr float scale[]={0,.06f,.38f,1,2.4f};
        return clarity>=0 && clarity<5?scale[clarity]:1.f;
    }
    int airPreset=0;
    float visibilityKm=6,ceilingM=0,depthM=650,featherM=100;
    bool confined=true;
    void presetAir(int i){
        if(i<0 || i>5)throw std::runtime_error("Invalid atmospheric preset");
        airPreset=i;
        if(i==5)return;
        visibilityKm=i==2?2.5f:i==3?.45f:i==4?16.f:6.f;
        depthM=i==2?145.f:i==3?65.f:i==4?1300.f:650.f;
        featherM=i==2?55.f:i==3?24.f:i==4?450.f:100.f;
        ceilingM=0;
        confined=i!=3 && i!=4;
    }
    void validateAir() const{
        if(!(airPreset>=0 && airPreset<=5 && visibilityKm>=.1f && visibilityKm<=250 &&
             ceilingM>=0 && ceilingM<=10000 && depthM>=10 && depthM<=4000 &&
             featherM>=2 && featherM<=2000 && featherM<=depthM))
            throw std::runtime_error("Check visibility (0.1-250 km), ceiling (0-10000 m), depth (10-4000 m) and transition (2-2000 m, at most layer depth).");
    }
    static int parseMode(const std::string &name){
        if(name=="global")return 0;
        if(name=="local")return 1;
        if(name=="natural")return 2;
        throw std::runtime_error("Expected global, local or natural weather");
    }
    static float number(const std::string &s,float lo,float hi){
        size_t n=0;
        float x=std::stof(s,&n);
        if(n!=s.size() || !(x>=lo && x<=hi))throw std::runtime_error("Weather value outside supported range");
        return x;
    }
    static int integer(const std::string &s,int hi){
        size_t n=0;
        int x=std::stoi(s,&n);
        if(n!=s.size() || x<0 || x>hi)throw std::runtime_error("Invalid weather integer");
        return x;
    }
    void validate()const{
        ground.check();
        if(!(mode>=0 && mode<=2 && seed>=0 && seed<=99999999 && region>=1 && region<=10000 &&
              fade>=1 && fade<=10000 && rate>=0 && rate<=20))
            throw std::runtime_error("Weather area must be 1-10000 km, evolution 0-20 and seed 0-99999999.");
    }
};
