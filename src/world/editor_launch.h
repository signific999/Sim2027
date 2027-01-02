#pragma once
// Shared by the editor, the startup dialog and resume checkpoints.
// A saved entry ID or an unsaved surface point travels with the environment.
namespace editorLaunch {
using recording::Archive;
inline void weather(Archive &a,SkyWeather &w,unsigned format){
    // Older archives store a literal mode (0..2) here.
    constexpr int dynamicTag=0x31594e44;
    int mode=dynamicTag;
    a(mode);
    if(mode==dynamicTag){
        string payload=a.reading?string{}:w.extendedWeather();
        a(payload,w.mode);
        if(a.reading)w.readExtended(payload);
    }else{
        w.mode=mode;w.dynamic={};w.thermal={};w.windProfile={};w.humidity=-1;
    }
    a(w.seed,w.region,w.fade,w.rate,w.seasonal,w.motion,w.layers,w.custom,w.clarity,w.windKts,w.windFrom,
      w.windMode,w.airPreset,w.visibilityKm,w.ceilingM,w.depthM,w.featherM,w.confined,
      w.lightingQuality,w.beams,w.cityGlow,w.terrainShafts,w.cloudShafts);
    auto &g=w.ground;
    if(format>=2){
        // Tagged extension in the ground mode slot, shared with resume. Legacy
        // records start directly with a mode in [0,2]. No pilot state changes.
        auto &airport=g.airport;
        if(a.reading)airport={};
        constexpr int airportTag=0x31575041,multiAirportTag=0x32575041;
        int tag=airport.count>1?multiAirportTag:airport.enabled?airportTag:g.mode;
        a(tag);
        if(tag==airportTag || tag==multiAirportTag){
            if(tag==airportTag)airport.enabled=true;
            a(g.mode);
            if(tag==multiAirportTag)a(airport.enabled,airport.count);
            airport.checkCount();
            for(int i=0;i<airport.count;++i){
                auto &r=airport.rule(i);
                a(r.id,r.taxiMode);
                for(auto p:{&r.runway,&r.taxi})a(p->wet,p->water,p->snow,p->ice,p->treatment);
            }
        }else g.mode=tag;
        a(g.line,g.snow,g.wet,g.cleared,g.lat,g.lon,g.radius,g.fade,g.rise,g.meltHours);
        if(format>=3)a(g.width);
        else if(a.reading)g.width=SkyWeather::Ground{}.width;
        g.check();
    }else if(a.reading)g={};
    for(auto &r:w.regions){
        a(r.mode,r.lat,r.lon,r.radiusKm,r.fadeKm,r.visibility,r.ceiling,r.depth,r.transition,r.valleys);
        r.check();
    }
}
inline void require(bool ok){
    if(!ok)throw runtime_error("Invalid World Editor launch settings. Reopen the entry in World Editor.");
}
inline void preview(Archive &a,Launch &c){
    auto &p=c.editor;
    a(p.active);
    if(!p.active)return;
    a(p.fog,p.clouds,p.ozone,p.orbit,p.tone,p.buildings,p.ev,p.meltOffset,c.clouds,c.density[1]);
    require(unsigned(p.orbit)<=2 && unsigned(p.tone)<=4 && unsigned(p.buildings)<=2 &&
        abs(p.ev)<=8 && abs(p.meltOffset)<1e8 && unsigned(c.clouds)<=3 && unsigned(c.density[1])<=3);
}
struct Ocean {
    sea::Weather water;
    sea::Swell swell;
    void transfer(Archive &a){
        auto &w=water;auto &s=swell;
        a(w.count,w.east,w.north,w.wind,s.from,s.period,s.spread,s.lon,s.lat,s.moderateHeight);
        require(w.count>=0 && w.count<=15 && floor(w.count)==w.count && abs(w.east)<=1 && abs(w.north)<=1 &&
            (w.wind==-1 || (w.wind>=0 && w.wind<=200)) && s.from>=0 && s.from<=360 &&
            (s.period==0 || (s.period>=7 && s.period<=22)) && s.spread>=0 && s.spread<=60 &&
            abs(s.lon)<=180 && abs(s.lat)<=90 && s.moderateHeight>=0 && s.moderateHeight<=3);
        for(int i=0;i<int(w.count);++i){
            auto &r=w.rules[i];
            a(r.id,r.state,r.scale,r.lon,r.lat,r.radius,r.blend);
            require(r.id>=-1 && r.id<=1427688 && floor(r.id)==r.id && r.state>=-1 && r.state<=4 &&
                r.scale>=0 && r.scale<=10 && abs(r.lon)<=180 && abs(r.lat)<=90 &&
                r.radius>=0 && r.radius<=2000000 && r.blend>=0 && r.blend<=r.radius);
        }
    }
    void apply(sea::Controls &controls,const SkyWeather &sky)const{
        auto w=water;
        if(sky.windKts>=0){
            w.wind=sky.windKts;
            w.east=float(sin(rad*sky.windFrom));w.north=float(cos(rad*sky.windFrom));
        }
        controls.base=controls.scenario=sea::weather=w;
        controls.initial=sea::swell=swell;
    }
};
inline void transfer(Archive &a,Launch &c,string &entry,double &hour,Ocean &ocean){
    a.match(0x31455753); // SWE1
    a(entry,hour,c.seaState,c.whitecaps,c.cloudPreset,c.cloudBase,c.cloudTop,c.cloudCover,
      c.cloudDensity,c.cloudEast,c.cloudNorth);
    weather(a,c.weather,3);
    preview(a,c);
    ocean.transfer(a);
    const auto &w=c.weather;
    w.validate();w.validateAir();
    require(c.editor.active && abs(hour)<1e8 && unsigned(c.seaState)<=4 && unsigned(c.cloudPreset)<=6 &&
        c.cloudBase>=0 && c.cloudBase<=16000 && c.cloudTop>=c.cloudBase+100 && c.cloudTop<=20000 &&
        c.cloudCover>=0 && c.cloudCover<=1 && c.cloudDensity>=.05f && c.cloudDensity<=5 &&
        abs(c.cloudEast)<=150 && abs(c.cloudNorth)<=150 && unsigned(w.clarity)<=4 &&
        unsigned(w.windMode)<=2 && unsigned(w.lightingQuality)<=3 && w.windFrom>=0 && w.windFrom<=360 &&
        (w.windKts==-1 || (w.windKts>=0 && w.windKts<=200)));
}
// '@' is outside the saved entry ID alphabet. Never publish this point
// into WorldEntries.txt. The simulator owns the borrowed zone string.
inline constexpr char temporaryId[]="@picked";
inline entries::Record temporary;
inline void pointData(Archive &a,entries::Record &p){
    a(p.body,p.lat,p.lon,p.clearance,p.heading,p.pitch,p.zone);
    p.id="picked_point";
    p.name="Picked point";
    entries::validate(p,{});
}
inline int installPoint(entries::Record p){
    temporary=move(p);
    Destination dest{temporaryId,"Picked point",Body(temporary.body),temporary.lat,temporary.lon,
        temporary.clearance,temporary.heading,temporary.pitch,temporary.zone.c_str(),temporary.roadDeck};
    if(!places.empty() && places.back().id==temporaryId)places.back()=dest;
    else places.push_back(dest);
    return int(places.size()-1);
}
// Bounded, shell-safe argument. No temporary file, global settings or shared
// clipboard. Concurrent launches cannot overwrite each other's settings.
inline string encode(Launch c,int index,double hour,Ocean ocean,const entries::Record *point=nullptr){
    string entry=point?temporaryId:places.at(index).id;
    Archive a;
    transfer(a,c,entry,hour,ocean);
    if(point){
        auto copy=*point;
        pointData(a,copy);
        if(copy.roadDeck)a(copy.roadDeck); // Optional suffix for legacy terrain picks.
    }
    require(a.data.size()<=4096);
    constexpr char digits[]="0123456789abcdef";
    string text;
    for(unsigned char b:a.data){text+=digits[b>>4];text+=digits[b&15];}
    return text;
}
inline Ocean decode(string_view text,Launch &c){
    require(!text.empty() && text.size()<=8192 && text.size()%2==0);
    Archive a;a.reading=true;
    auto digit=[](char x){
        if(x>='0' && x<='9')return x-'0';
        require(x>='a' && x<='f');return x-'a'+10;
    };
    for(size_t i=0;i<text.size();i+=2)a.data.push_back(char(digit(text[i])*16+digit(text[i+1])));
    Launch next=c;
    string entry;double hour=0;Ocean ocean;
    try{transfer(a,next,entry,hour,ocean);}
    catch(const exception &){throw runtime_error("Invalid World Editor launch data. Check that the simulator and editor versions match.");}
    entries::Record point;
    if(entry==temporaryId){
        pointData(a,point);
        if(a.pos<a.data.size())a(point.roadDeck);
    }
    require(a.pos==a.data.size());
    next.selectLocation(entry==temporaryId?installPoint(move(point)):placeIndex(entry));
    auto time=Astronomy_UtcFromTime(Astronomy_AddDays(Astronomy_MakeTime(2026,6,21,0,0,0),hour/24+1e-9));
    require(time.year>=1601 && time.year<=9999);
    SYSTEMTIME utc{WORD(time.year),WORD(time.month),0,WORD(time.day),WORD(time.hour),WORD(time.minute),WORD(time.second),0};
    require(SystemTimeToTzSpecificLocalTimeEx(&next.zones.at(next.zone).info,&utc,&next.start)!=0);
    // A repeated local hour at the fall DST change may designate two instants.
    if(abs(next.epochHours()-hour)>1./3600){
        next.zone=next.zoneIndex("UTC");next.start=utc;
    }
    next.scenario.clear();next.vehicle.clear();next.livery.clear();next.startupProfile.clear();
    next.ignoreScenarioWeather=false;
    next.weather.custom=true; // preserve the exact layer, including unsaved edits
    c=move(next);
    return ocean;
}
}
