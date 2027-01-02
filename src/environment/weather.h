#pragma once
#include <array>
#include <algorithm>
#include <istream>
#include <ostream>
#include <string>
#include <stdexcept>
#include <cmath>
#include "wind_profile.h"
#include "thermal.h"
#include "thermal_track.h"
#include <sstream>
struct SkyWeather {
    DynamicWeather dynamic;
    Thermal thermal;
    struct Sample : DynamicWeather::Sample {
        Thermal::Sample climate;
        double utc=0,groundHumidity=0;
    };
    WindProfile windProfile;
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
        struct Paving {
            float wet=0,water=0,snow=0,ice=0; // fractions except standing water in mm
            int treatment=0; // untreated, plowed, treated
            void check()const{
                if(!(wet>=0 && wet<=1 && water>=0 && water<=25 && snow>=0 && snow<=1 &&
                    ice>=0 && ice<=1 && treatment>=0 && treatment<=2))
                    throw std::runtime_error("Check airport fractions, treatment and water depth (0-25 mm).");
            }
        };
        struct AirportRule {
            int taxiMode=0; // match runway, inherit ground, custom
            std::string id="*";
            Paving runway,taxi;
            int site=0; // resolved catalog row, zero covers all and -1 is unavailable
            void check()const{
                if(taxiMode<0 || taxiMode>2 || id.empty() || id.size()>32 ||
                    (id!="*" && id.find_first_not_of("ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789_-")!=std::string::npos))
                    throw std::runtime_error("Invalid airport weather target or taxiway mode");
                runway.check();taxi.check();
            }
            template<class Sites> void resolve(const Sites &sites){
                check();
                site=0;
                if(id=="*")return;
                site=-1;
                for(size_t i=0;i<sites.size();++i)if(sites[i].id==id){site=int(i)+1;return;}
            }
            void writeFields(std::ostream &out)const{
                out<<" "<<id<<" "<<taxiMode;
                for(auto p:{runway,taxi})out<<" "<<p.wet<<" "<<p.water<<" "<<p.snow<<" "<<p.ice<<" "<<p.treatment;
            }
            void readFields(std::istream &in){
                in>>id>>taxiMode;
                for(auto p:{&runway,&taxi})in>>p->wet>>p->water>>p->snow>>p->ice>>p->treatment;
                if(!in)throw std::runtime_error("Incomplete airport weather");
                check();
            }
        };
        // Preserve the original single rule as slot zero. Store IDs across sessions,
        // resolve catalog indices once on load/edit. Specific airports beat '*'.
        struct Airport : AirportRule {
            static constexpr int capacity=8;
            bool enabled=false;
            int count=1;
            std::array<AirportRule,capacity-1> additional{};
            AirportRule &rule(int i){return i?additional.at(i-1):static_cast<AirportRule&>(*this);}
            const AirportRule &rule(int i)const{return i?additional.at(i-1):static_cast<const AirportRule&>(*this);}
            void checkCount()const{
                if(count<1 || count>capacity)throw std::runtime_error("Expected 1-8 airport surface rules");
            }
            void check()const{
                checkCount();
                for(int i=0;i<count;++i){
                    rule(i).check();
                    for(int j=0;j<i;++j)if(rule(j).id==rule(i).id)
                        throw std::runtime_error("Duplicate airport surface target "+rule(i).id);
                }
            }
            template<class Sites> void resolve(const Sites &sites){
                check();
                for(int i=0;i<count;++i)rule(i).resolve(sites);
            }
            const AirportRule *match(int index)const{
                if(!enabled || index<=0)return nullptr;
                const AirportRule *fallback=nullptr;
                for(int i=0;i<count;++i){
                    const auto &r=rule(i);
                    if(r.site==index)return &r;
                    if(r.site==0)fallback=&r;
                }
                return fallback;
            }
            void write(std::ostream &out)const{
                check();
                if(count==1)out<<" AIRPORT1 "<<enabled;
                else out<<" AIRPORT2 "<<enabled<<" "<<count;
                for(int i=0;i<count;++i)rule(i).writeFields(out);
            }
            void read(std::istream &in,bool multiple=false){
                in>>enabled;
                count=1;
                if(multiple)in>>count;
                checkCount();
                for(int i=0;i<count;++i)rule(i).readFields(in);
                check();
            }
        } airport;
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
            airport.check();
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
        DynamicWeather::History history;
        ThermalTrack track;
        struct RoadContact {
            double wetness=0,snowCover=0,ice=0,water=0;
            double grip()const{
                double exposed=1-.30*wetness;
                double bare=exposed+(.35-exposed)*snowCover;
                return bare+(.09-bare)*ice;
            }
        };
        static RoadContact airportContact(const Paving &p){
            // Explicit airport coverage is independent of the calendar snowline.
            double cleared=p.treatment==2?.98:p.treatment==1?.9:0;
            double ice=p.ice*(p.treatment==2?.2:1.);
            return {p.water>0?1.:p.wet,p.snow*(1-cleared),ice,p.water};
        }
        RoadContact pavementContact(int site,bool runway,RoadContact inherited)const{
            const auto *r=airport.match(site);
            if(!r || (!runway && r->taxiMode==1))return inherited;
            return airportContact(!runway && r->taxiMode==2?r->taxi:r->runway);
        }
        RoadContact roadContact(double longitude,double latitude,double msl,double inset,
                        double referenceLine,double winterPhase,int material=1,double shelter=.5,double exposure=1) const {
            if(history.active){
                DynamicWeather::Sample s;
                track.evaluate(history,longitude,latitude,msl,s,material,shelter,exposure);
                return {s.wet,s.snow*(1-cleared*DynamicWeather::smooth(inset/.6)),s.ice,s.water};
            }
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
    // Per-launch visual controls, deliberately absent from saved preferences.
    int condensation=1; // 0 off, 1 automatic, 2 diagnostic
    float humidity=-1; // Negative selects the ambient estimate.
    double relativeHumidity(double msl,double base,double top,double cover,double agl=-1) const {
        if(humidity>=0)return humidity;
        // Approximate a vertical moisture profile without reading back the GPU
        // cloud field. Natural weather uses a representative main deck.
        if(mode==2){base=3000;top=5000;cover=.58;}
        auto smooth=[](double x){x=std::clamp(x,0.,1.);return x*x*(3-2*x);};
        double nearDeck=smooth(1+(msl-base)/800)*smooth(1+(top-msl)/800);
        double rh=.42+cover*(.43+.13*nearDeck)-.11*smooth((msl-top)/3000);
        if(airPreset==2 || airPreset==3){
            double height=agl>=0?agl:msl;
            double layer=1-smooth((height-depthM)/featherM);
            rh=std::max(rh,layer*(airPreset==3?.99:.93));
        }
        return rh;
    }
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
    std::string extendedWeather()const{
        std::ostringstream out;
        out.precision(9);
        out<<humidity;
        dynamic.write(out);
        windProfile.write(out);
        out<<" THERMAL1";thermal.write(out);
        return out.str();
    }
    void readExtended(std::istream &in){
        if(!(in>>humidity) || !(humidity==-1 || (humidity>=0 && humidity<=1)))
            throw std::runtime_error("Invalid weather humidity");
        dynamic.read(in);
        windProfile.read(in);
        thermal={};
        in>>std::ws;
        if(in.peek()=='T'){
            std::string token;
            if(!(in>>token) || token!="THERMAL1")throw std::runtime_error("Unknown temperature block");
            thermal.read(in);
        }
    }
    void readExtended(const std::string &s){
        std::istringstream in(s);
        readExtended(in);
        std::string extra;
        if(in>>extra)throw std::runtime_error("Unexpected weather data");
    }
    Sample sample(double lon,double lat,double msl,double utcHours,double elapsedHours,
                                  double cover=.5,double base=3000,double top=5000,double shelter=.5,double exposure=1,int material=0)const{
        Sample s;s.utc=utcHours;
        auto &d=dynamic;
        double t=std::max(0.,elapsedHours);
        auto k=d.at(t);
        if(!d.enabled)k.temperature=d.temperature;
        bool scheduled=d.enabled && d.count;
        s.cover=scheduled?k.cover:cover;
        s.speed=scheduled?k.speed:std::max(0.f,windKts);
        s.from=scheduled?k.from:windFrom;
        s.humidity=scheduled?k.humidity:relativeHumidity(msl,base,top,s.cover);
        // Ground phase uses a common reference humidity, independent of camera altitude.
        s.groundHumidity=scheduled?s.humidity:relativeHumidity(0,base,top,s.cover,0);
        s.visibility=scheduled?k.visibility:(airPreset?visibilityKm:250.);
        s.temperature=(d.enabled?WeatherTemperature{k.temperature,d.lapse}:WeatherTemperature{}).celsius(msl);
        d.center(t,s.lon,s.lat);
        if(d.enabled){
            s.precipitation=k.precipitation*d.weight(lon,lat,s.lon,s.lat);
            if(d.autoFog){
                double day=utcHours/24.,p=lat*DynamicWeather::deg;
                double decl=.409*std::cos(6.28318530718*day/365.2425);
                double sun=std::sin(p)*std::sin(decl)-std::cos(p)*std::cos(decl)*
                    std::cos((utcHours-1.5+lon/15)*6.28318530718/24.);
                double fog=DynamicWeather::smooth((s.humidity-.70)/.27)*
                    DynamicWeather::smooth((15-s.speed)/12)*DynamicWeather::smooth((.32-sun)/.42);
                s.visibility=1./(1./s.visibility+fog*2.);
            }
        }
        s.climate=thermal.sample(lon,lat,std::clamp(msl,-1000.,11000.),utcHours,t,
            d.enabled||thermal.mode?k.temperature:15,d.enabled||thermal.mode?d.lapse:6.5,
            s.humidity,s.cover,s.speed,s.precipitation,shelter,exposure);
        if(thermal.mode){
            s.temperature=s.climate.air;
            s.climate.snowLevel=thermal.profile(lon,lat,utcHours,t,k.temperature,d.lapse,
                s.groundHumidity,s.cover,s.speed,s.precipitation,shelter,exposure).snowLevel;
        }
        s.snowline=ground.lineAt(utcHours,t,seed);
        if(ground.mode==1){
            double winter=ground.winter(utcHours)*(lat<0?-1:1)*DynamicWeather::smooth((std::abs(lat)-15)/20);
            s.snowline-=105*std::max(0.,std::abs(lat)-20)+(1450-570*DynamicWeather::unit(winter))*winter;
        }
        if(d.enabled && d.autoSurface){
            s.snowline=s.climate.snowLevel;
            auto history=ThermalTrack::history(d,thermal,t,ground.width);
            ThermalTrack{thermal,d,utcHours,t,s.cover,s.speed,s.groundHumidity}.evaluate(history,lon,lat,msl,s,material,shelter,exposure);
        }else{
            auto c=ground.roadContact(lon,lat,msl,0,ground.lineAt(utcHours,t,seed),ground.winter(utcHours));
            s.wet=c.wetness;s.snow=c.snowCover;s.ice=c.ice;s.water=c.water;
        }
        return s;
    }
    // Apply to a transient copy, always sampling the authored state above.
    void resolveFrame(const Sample &s,double elapsed,float &cover){
        if(thermal.mode)ground.track={thermal,dynamic,s.utc,std::max(0.,elapsed),s.cover,s.speed,s.groundHumidity};
        if(!dynamic.enabled)return;
        if(dynamic.count){
            windKts=float(s.speed);windFrom=float(s.from);
            humidity=float(s.humidity);cover=float(s.cover);
            if(mode==2)mode=1;
        }
        if(dynamic.autoFog || dynamic.count){
            airPreset=s.visibility>=249.99?0:5;
            visibilityKm=float(s.visibility);
        }
        if(dynamic.autoSurface){
            ground.history=ThermalTrack::history(dynamic,thermal,elapsed,ground.width);
            if(!thermal.mode)ground.track={};
            ground.mode=2;ground.wet=ground.snow=1;ground.radius=0;
            ground.line=float(s.snowline);ground.rise=0;
        }
    }
    void validate()const{
        dynamic.check();windProfile.check();thermal.check();
        ground.check();
        if(!(mode>=0 && mode<=2 && seed>=0 && seed<=99999999 && region>=1 && region<=10000 &&
              fade>=1 && fade<=10000 && rate>=0 && rate<=20))
            throw std::runtime_error("Weather area must be 1-10000 km, evolution 0-20 and seed 0-99999999.");
    }
};
