// Deterministic temperature columns, independent of graphics and vehicle state.
{
    auto requireThermal=[](bool ok,const char *what){
        if(!ok)throw std::runtime_error(what);
    };
    Thermal t;
    auto local=[&](double utc,double msl,double wind=0,double shelter=1,double exposure=1){
        return t.sample(0,40,msl,utc,0,15,6.5,.8,0,wind,0,shelter,exposure);
    };
    auto baseline=local(12,1000);
    requireThermal(baseline.air==8.5 && baseline.air==baseline.asphalt && baseline.air==local(0,1000).air &&
                   baseline.freezing==baseline.snowLevel && baseline.inversion==0,"Legacy air profile changed");
    t.mode=1;
    auto sun=Thermal::sun(0,40,12);
    requireThermal(sun.up>.9 && Thermal::sun(0,40,0).up<0 && Thermal::sun(0,40,6).east>0 &&
                   std::abs(sun.east*sun.east+sun.north*sun.north+sun.up*sun.up-1)<1e-10,
                   "Local solar direction");
    auto day=local(15,1000),night=local(3,1000);
    requireThermal(day.air>night.air+10 && day.air>day.dewPoint && day.snowLevel<day.freezing &&
                   std::abs(day.air-local(15,2000).air-6.5)<1e-8,"Daylight or elevation profile");
    requireThermal(day.asphalt>day.concrete && day.runway>day.soil && day.snow<day.soil &&
                   day.asphalt>local(15,1000,0,1,0).asphalt && night.bridge<night.asphalt &&
                   night.water>night.soil && local(19,1000).asphalt>local(19,1000).air,
                   "Thermal material response, shade or afternoon lag");
    t.surfaces=false;
    requireThermal(local(15,1000).asphalt==day.air,"Disabled material temperatures");
    t.surfaces=true;t.solar=false;t.daily=false;
    requireThermal(local(15,1000).asphalt==8.5 && local(3,1000).bridge==8.5,"Solar heating off");
    t.solar=true;t.inversion=1;
    requireThermal(local(3,1200).inversion>7.9 && local(3,1200,20).inversion==0 &&
                   local(3,1200,0,0).inversion==0 && local(15,1200).inversion==0 &&
                   local(3,1200).air<local(3,1800).air,"Cold-air pooling and mixing");
    t.inversion=2;
    auto cold=t.profile(0,40,12,0,15,6.5,1,0,0,0);
    requireThermal(cold.air(1200)<0 && cold.air(1800)>0 && cold.freezing>1800 &&
                   std::abs(cold.air(cold.freezing))<1e-8 && cold.at(1300).dewPoint==cold.air(1300),
                   "Highest freezing crossing or dew point");
    t.strength=2;
    auto ramp=t.profile(0,40,12,0,10.5,6.5,0,0,0,0);
    requireThermal(ramp.freezing>1200 && ramp.freezing<1800 && std::abs(ramp.air(ramp.freezing))<1e-7 &&
                   std::isfinite(ramp.at(1000).dewPoint),"Inversion transition or dry air");
    t.inversion=0;t.anomaly=-10;t.lon=179.9f;t.lat=0;t.radius=30;t.fade=5;t.east=20;t.start=2;t.duration=2;
    auto shift=[&](double x,double h){return t.profile(x,0,0,h,15,6.5,.9,0,0,0).anomaly;};
    requireThermal(shift(179.9,1.9)==0 && shift(179.9,2)==-10 && shift(-179.45,3)==-10 &&
                   shift(179.9,3)==0 && shift(-178.8,4)==0,"Anomaly timing and date-line passage");
    t.check();
    std::stringstream buffer;
    t.write(buffer);
    Thermal copy;
    copy.read(buffer);
    requireThermal(copy.start==2 && copy.duration==2 && copy.anomaly==-10 && copy.lon==t.lon &&
                   copy.east==20 && copy.mode==1 && !copy.daily,"Temperature serialization");
    for(auto bad:{"1 0 1 1 1 0 12","1 0 1 1 1 0 12 8 1800 9 0 91 45 4 0 0 0 22",
                  "2 0 1 1 1 0 12 8 1800 9 0 0 45 4 0 0 0 -1"}){
        std::istringstream input(bad);
        bool rejected=false;
        try{copy.read(input);}catch(const std::runtime_error &){rejected=true;}
        requireThermal(rejected && copy.lon==t.lon && copy.mode==1,"Invalid or partially applied temperature settings");
    }
    t={};t.mode=2;t.daily=false;
    auto summer=temperatureAtlas.sample(-112,41,0);
    double height=summer.valid?summer.elevation:1000.;
    auto natural=t.sample(-112,41,height,0,0,15,6.5,.5,0,0,0);
    auto cooler=t.sample(-112,41,height,0,0,9,6.5,.5,0,0,0);
    requireThermal(std::isfinite(natural.air) && natural.atlas==summer.valid &&
                   std::abs(natural.air-cooler.air-6)<1.e-7,"Natural profile and keyframe anomaly");
    if(summer.valid){
        requireThermal(std::abs(natural.air-(double(summer.low)+summer.high)*.5)<1e-5,"Atlas elevation correction counted twice");
    }else{
        requireThermal(natural.air>t.sample(-112,41,height,4383,0,15,6.5,.5,0,0,0).air,"No-atlas seasonal fallback");
    }
}
{
    // A wet, calm night. The deck freezes before adjacent warm asphalt.
    SkyWeather authored;
    authored.thermal.mode=1;
    authored.thermal.daily=false;
    authored.dynamic.enabled=authored.dynamic.autoSurface=true;
    authored.dynamic.precipitation=4;
    authored.dynamic.temperature=15.9f;
    authored.humidity=1;
    authored.windKts=0;
    authored.ground.cleared=.7f;
    auto resolve=[&](double hour,double height,int material,double shelter,double exposure){
        auto expected=authored.sample(0,40,height,hour,hour,0,3000,5000,shelter,exposure,material);
        auto frame=authored;
        float coverage=0;
        frame.resolveFrame(expected,hour,coverage);
        auto hit=frame.ground.roadContact(0,40,height,.7,0,0,material,shelter,exposure);
        if(std::abs(expected.wet-hit.wetness)>1.e-6 || std::abs(expected.water-hit.water)>1.e-6 ||
           std::abs(expected.ice-hit.ice)>1.e-6 ||
           std::abs(expected.snow*(1.-authored.ground.cleared)-hit.snowCover)>1.e-6)
            throw std::runtime_error("Inspector and wheel thermal history disagree");
        return expected;
    };
    auto asphalt=resolve(3,2000,1,1,1);
    auto bridge=resolve(3,2000,3,1,1);
    auto peak=resolve(3,3000,4,1,1);
    if(asphalt.wet<.99 || bridge.ice<.99 || bridge.water>0 || asphalt.snow>0 ||
       peak.snow<.99 || peak.wet>0 || asphalt.temperature!=bridge.temperature ||
       asphalt.climate.asphalt<=0 || bridge.climate.bridge>=0)
        throw std::runtime_error("Bridge freezing, wet valley or mountain snow");
    auto afternoon=resolve(15,2000,3,1,1);
    auto rewind=resolve(3,2000,3,1,1);
    if(afternoon.ice>0 || afternoon.wet<.99 || rewind.ice!=bridge.ice || rewind.water!=bridge.water)
        throw std::runtime_error("Thermal solar thaw or time seek");
    authored.thermal.inversion=1;
    authored.thermal.ceiling=2600;
    auto basin=resolve(3,2000,2,1,1);
    auto ridge=resolve(3,2000,2,0,1);
    if(basin.snow<.99 || ridge.wet<.99)throw std::runtime_error("Shelter-dependent inversion");
    authored.thermal.inversion=0;
    authored.dynamic.precipitation=.8f;
    auto lit=resolve(15,2700,1,1,1);
    auto shaded=resolve(15,2700,1,1,0);
    if(lit.climate.asphalt<=0 || shaded.climate.asphalt>=0 || lit.snow>=shaded.snow)
        throw std::runtime_error("Sun exposure did not change snow retention");
}
