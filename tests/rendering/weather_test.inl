if(mode=="--weather-test"){
    // Persist in the build directory, leaving the pilot's own settings untouched.
    Launch sample;
    sample.weather.clarity=2;sample.weather.windKts=23.5f;sample.weather.windFrom=270;sample.weather.windMode=WindField::Steady;
    sample.weather.custom=true;sample.weather.region=75;sample.weather.seed=985123;
    sample.weather.mode=0;sample.weather.rate=0;sample.weather.motion=false;
    sample.ignoreScenarioWeather=true;
    sample.setCloudLayer({"2100","3300","0.73","1.7","-6","2"});
    sample.weather.presetAir(5);sample.weather.visibilityKm=4.5f;sample.weather.ceilingM=2020;
    sample.weather.regions[2].mode=3;sample.weather.regions[2].radiusKm=27;sample.weather.lightingQuality=1;sample.weather.cityGlow=false;
    sample.weather.ground={2,1750,.8f,.3f,.6f,40.7f,-111.7f,35,8,600,4};
    sample.weather.ground.width=125;
    sample.saveDensity("build/weather-check");
#include "../simulation/dynamic_weather_test.inl"
#include "../simulation/thermal_test.inl"
    Launch loaded; loaded.loadDensity("build/weather-check");
    if(loaded.weather.windKts!=23.5f || loaded.weather.windFrom!=270 || loaded.weather.windMode!=WindField::Steady)throw runtime_error("Wind settings did not round-trip");
    if(loaded.weather.clarity!=2 || loaded.weather.airPreset!=5 || loaded.weather.visibilityKm!=4.5f || loaded.weather.ceilingM!=2020)throw runtime_error("Atmosphere settings did not round-trip");
    if(loaded.weather.regions[2].mode!=3 || loaded.weather.regions[2].radiusKm!=27 || loaded.weather.lightingQuality!=1 || loaded.weather.cityGlow)throw runtime_error("Region round trip failed");
    auto ground=loaded.weather.ground;
    if(ground.mode!=2 || ground.line!=1750 || ground.wet!=.3f || ground.radius!=35 || ground.lon!=-111.7f || ground.width!=125 ||
       ground.winter(0)>-.85f || ground.winter(24*183)<.85f)throw runtime_error("Ground settings or calendar failed");
    if(ground.lineAt(0,0,0)!=1750 || ground.lineAt(0,2,0)!=2050 || ground.lineAt(0,9,0)!=2350)
        throw runtime_error("Post-storm melt failed");
    ground.fade=40;
    bool rejected=false;
    try{ground.check();}catch(const runtime_error &){rejected=true;}
    if(!rejected)throw runtime_error("Invalid surface fade accepted");
    {
        auto fixture=filesystem::absolute("build/weather-check/ground.xml");
        auto writeGround=[&](int fade,string extra=""){
            ofstream out(fixture);
            out<<R"(<scenario entry="runway"><surfaceWeather mode="2" line="1475" lat="40" lon="-111" radius="10" fade=")"
               <<fade<<"\" "<<extra<<"/></scenario>";
        };
        Launch demo;
        writeGround(2);
        demo.selectScenario(fixture.string());
        demo.scenarioClouds();
        if(demo.weather.ground.line!=1475 || demo.weather.ground.fade!=2 || demo.weather.ground.width!=60)
            throw runtime_error("Ground scenario load failed");
        writeGround(2,R"(snowWidth="0")");
        rejected=false;
        try{demo.scenarioClouds();}catch(const runtime_error &){rejected=true;}
        if(!rejected)throw runtime_error("Zero snow transition width accepted");
        writeGround(2,R"(snowWidth="120")");
        demo.scenarioClouds();
        if(demo.weather.ground.width!=120)throw runtime_error("Scenario snow width ignored");
        char program[]="Sim2027",option[]="--snow-width",amount[]="150";
        char *args[]={program,option,amount};
        demo.arguments(3,args);
        demo.scenarioClouds();
        if(demo.weather.ground.width!=150)throw runtime_error("Command line snow width ignored");
        writeGround(20);
        rejected=false;
        try{demo.scenarioClouds();}catch(const runtime_error &){rejected=true;}
        if(!rejected)throw runtime_error("Malformed ground scenario accepted");
        writeGround(2);
    }
    loaded.selectScenario("CloudFlight.xml");
    loaded.scenarioClouds();
    if(loaded.cloudCover!=.73f || loaded.weather.region!=75 || loaded.weather.seed!=985123 ||
       loaded.weather.mode!=0 || loaded.weather.motion || loaded.weather.rate!=0 || !loaded.ignoreScenarioWeather)
        throw runtime_error("Weather preferences did not round-trip");
    loaded.ignoreScenarioWeather=false;
    loaded.scenarioClouds();
    if(loaded.weather.mode!=1 || loaded.cloudCover!=.45f)throw runtime_error("Scenario weather not applied");
    cout<<"Weather persistence and scenario precedence passed"<<endl;
    auto target=gpu.make({D3D12_RESOURCE_DIMENSION_TEXTURE2D,0,1440,900,1,1,gpu.format,{1,0},
        D3D12_TEXTURE_LAYOUT_UNKNOWN,D3D12_RESOURCE_FLAG_ALLOW_RENDER_TARGET},D3D12_RESOURCE_STATE_COMMON);
    camera.enter(placeIndex("runway"),world,19.5);
    gpu.weatherEpoch=0;gpu.weather=SkyWeather{};
    gpu.weatherLon=camera.lon;gpu.weatherLat=camera.lat;
    gpu.clouds=2;
    {
        auto checkWind=[](bool ok,const char *why){if(!ok)throw runtime_error(why);};
        auto saved=sea::weather;
        auto savedSwell=sea::swell;
        auto savedWind=windField;
        #include "tests/simulation/wind_profile_test.inl"
        double startTime=gpu.waterTime;
        SkyWeather wind;
        wind.windKts=20;wind.windFrom=270;wind.windMode=WindField::Uniform;
        sea::Controls controls;
        controls.start("",wind);
        constexpr double speed=20*1852./3600;
        Camera entry;
        entry.enter(placeIndex("slc"),world,0);
        auto report=WeatherReport::describe(sample,entry,world);
        checkWind(report.find("20.0 kt")!=string::npos && report.find("Standing water")!=string::npos,
                  "Local weather report did not show effective wind and pavement");
        auto plane=make_unique<fleet::Session>("Trainer",entry,world);
        auto heli=make_unique<fleet::Session>("R44",entry,world);
        {
            auto savedTemperature=weatherTemperature;
            weatherTemperature={};
            auto normal=heli->environment().atmosphere();
            weatherTemperature={30,6.5};
            auto hot=heli->environment().atmosphere();
            weatherTemperature=savedTemperature;
            checkWind(hot.temperature==normal.temperature+15 && hot.density<normal.density &&
                      hot.pressure==normal.pressure,"Earth flight temperature offset");
            SkyWeather layeredWind=wind;
            layeredWind.windMode=WindField::Steady;
            layeredWind.windProfile.count=1;
            layeredWind.windProfile.layers[0]={500,30,180};
            controls.start("",layeredWind);
            gpu.waterTime=1;
            auto upper=gpu.cloudTravel(sea::weather);
            checkWind(abs(upper.north-30*1852./3600.)<1e-5 && abs(upper.east)<1e-5,"Upper cloud wind");
            gpu.waterTime=startTime;
            controls.start("",wind);
        }
        dyn::V expected{speed,0,0};
        checkWind((plane->environment().wind-expected).length()<1e-5 &&
                  (heli->environment().wind-expected).length()<1e-5,"Wind bearing or units");
        auto trimmed=plane->vehicle.body.velocity-expected;
        auto west=sea::weather;
        gpu.waterTime=100;
        auto drift=gpu.cloudDrift();
        checkWind(abs(drift.east-100*speed)<.001 && abs(drift.north)<.001,"Cloud drift");
        wind.windFrom=0;
        controls.start("",wind);
        gpu.windChanged(west);
        auto after=gpu.cloudDrift();
        checkWind(abs(after.east-drift.east)<.001 && abs(after.north-drift.north)<.001,"Cloud phase jump");
        gpu.waterTime+=1;
        checkWind(abs(gpu.cloudDrift().north+speed)<.001,"Northerly cloud drift");
        gpu.weather.motion=false;
        checkWind(gpu.cloudDrift().east==0 && gpu.cloudDrift().north==0,"Cloud motion switch");
        gpu.weather.motion=true;
        gpu.waterTime=startTime;gpu.cloudOrigin=gpu.rippleOrigin={};
        pilot::Effects smoke;
        smoke.anchor=entry;
        vector<pilot::Unit> empty;
        for(auto kind:{pilot::Effects::Cloud,pilot::Effects::Fragment})
            smoke.pool.push_back({kind,{},{},{},1,0,1,2,0,1});
        for(int n=0;n<30;n++)smoke.update(empty,world,entry,1./60);
        checkWind(smoke.pool[0].p.y<-.5 && smoke.pool[1].p.y==0,"Airborne particle drift");
        controls.start("");
        auto calm=make_unique<fleet::Session>("Trainer",entry,world);
        checkWind((calm->vehicle.body.velocity-trimmed).length()<1e-5,"Initial aircraft airspeed");
        checkWind(heli->environment().wind.length()==0,"Clearing live wind");
        // Start in the same hover and introduce a crosswind after trim.
        auto hover=make_unique<fleet::Session>("R44",entry,world);
        auto gust=make_unique<fleet::Session>("R44",entry,world);
        for(int i=0;i<30;i++)hover->advance(1./60,world);
        sea::weather=west;
        for(int i=0;i<30;i++)gust->advance(1./60,world);
        double response=(gust->vehicle.body.velocity-hover->vehicle.body.velocity).length();
        checkWind(response>.01 && isfinite(response),"Helicopter ignored wind");
        cout<<"Shared wind checks passed, R44 velocity difference "<<response<<" m/s"<<endl;
        wind.windMode=WindField::Steady;
        wind.windFrom=270;
        controls.start("",wind);
        auto ramp=entry;
        ramp.enter(placeIndex("runway"),world,0);
        auto parked=make_unique<fleet::Session>("Trainer",ramp,world);
        double runway=world.ground(ramp.lon,ramp.lat);
        checkWind(runway>1000 && parked->environment().wind.length()<.65*speed,"High airport wind damping");
        parked->origin.alt=runway+10;
        checkWind(abs(parked->environment().wind.length()-speed)<.001,"Wind reference height");
        wind.windMode=WindField::Dynamic;
        controls.start("",wind);
        auto base=sea::weather.velocity();
        double low=1e9,high=0,peakVertical=0,change=0;
        EarthWind previous{};
        for(int n=0;n<240*120;n++){
            double t=n/240.;
            auto flow=windField.sample(base,ramp.lon,ramp.lat,runway+10,t);
            auto ground=flow.atHeight(0),ankle=flow.atHeight(1),air=flow.atHeight(10);
            checkWind(ground.east==0 && ground.north==0 && ground.up==0,"Wind at ground");
            checkWind(hypot(ankle.east,ankle.north)<.42*speed && abs(ankle.up)<.04,"Near-ground gust");
            checkWind(abs(flow.atHeight(2).up)<=abs(air.up),"Vertical damping");
            double magnitude=hypot(air.east,air.north);
            low=min(low,magnitude);high=max(high,magnitude);
            peakVertical=max(peakVertical,abs(air.up));
            if(n)change=max(change,hypot(air.east-previous.east,air.north-previous.north));
            previous=air;
        }
        checkWind(high-low>1 && peakVertical>.05 && change<.1,"Dynamic wind bounds");
        auto sampleWind=[&](double lon){return windField.sample(base,lon,42,1200,123.5).atHeight(20);};
        auto westEdge=sampleWind(-180),eastEdge=sampleWind(180);
        checkWind(abs(westEdge.east-eastEdge.east)+abs(westEdge.up-eastEdge.up)<1e-7,"Wind at date line");
        double sum=0;
        auto begin=chrono::steady_clock::now();
        constexpr int samples=200000;
        for(int i=0;i<samples;i++){
            auto v=windField.sample(base,ramp.lon+i*.000001,ramp.lat,runway+10,i/240.).atHeight(10);
            sum+=v.east+v.north+v.up;
        }
        double ns=chrono::duration<double,nano>(chrono::steady_clock::now()-begin).count()/samples;
        checkWind(isfinite(sum) && sum>0,"Wind benchmark");
        cout<<"Dynamic wind at 10 m "<<low<<".."<<high<<" m/s, peak vertical "<<peakVertical
            <<" m/s, largest 240 Hz horizontal change "<<change<<" m/s, "<<ns<<" ns/sample"<<endl;
        sea::weather=saved;sea::swell=savedSwell;windField=savedWind;
    }
    auto photo=[&](string name,double alt,double pitch,double yaw=0){
        camera.alt=alt;camera.pitch=pitch;camera.yaw=yaw;
        auto frame=camera.frame(world,1.6f,0);
        double ms=gpu.render(target.Get(),frame);
        string path="build/weather-"+name+".rgba";
        dump(gpu,target,path);
        cout<<name<<" "<<ms<<" ms"<<endl;
        return readFile(path);
    };
    {
        auto saved=camera;
        gpu.clouds=0;
        auto &g=gpu.weather.ground;
        auto view=[&](string name){return photo("surface-"+name,2350,-.49,1.43);};
        view("warm");
        auto dry=view("dry");
        g.mode=2;g.line=900;g.cleared=0;
        auto snow=view("snow");
        if(snow==dry)throw runtime_error("Missing surface snow");
        // Over flat runway pavement, 45 m either side must be fully
        // outside the transition. Keep the view fixed and move the line.
        float fieldM=float(world.ground(camera.lon,camera.lat));
        auto runwayAt=[&](string name,float offset){
            g.line=fieldM+offset;
            return photo("snowline-"+name,fieldM+40,-1.56,1.43);
        };
        auto bare=runwayAt("bare",500);
        auto covered=runwayAt("covered",-500);
        if(bare==covered || runwayAt("below",45)!=bare || runwayAt("above",-45)!=covered)
            throw runtime_error("Snowline transition exceeds runway elevation bounds");
        g.width=200;
        auto mixed=runwayAt("wide",45);
        if(mixed==bare || mixed==covered)throw runtime_error("Wider snow transition did not change runway coverage");
        g.width=60;
        g.line=900;
        g.cleared=1;
        if(view("plowed")==snow)throw runtime_error("Missing pavement plowing");
        g.snow=0;g.wet=1;
        if(view("wet")==dry)throw runtime_error("Missing surface wetness");
        g={};
        auto &ap=g.airport;
        ap.enabled=true;ap.id="KSLC";ap.resolve(airfield::catalog().sites);
        if(ap.site<=0)throw runtime_error("Runway weather catalog");
        auto clearRunway=runwayAt("override-dry",0);
        ap.runway.water=5;
        if(runwayAt("override-water",0)==clearRunway)throw runtime_error("Missing runway water");
        ap.runway={};ap.runway.ice=1;
        if(runwayAt("override-ice",0)==clearRunway)throw runtime_error("Missing runway ice");
        ap.runway={};ap.runway.snow=1;
        auto winterRunway=runwayAt("override-snow",0);
        ap.runway.treatment=1;
        if(winterRunway==clearRunway || runwayAt("override-plowed",0)==winterRunway)
            throw runtime_error("Missing airport treatment");
        ap.site=-1;
        if(runwayAt("override-missing",0)!=clearRunway)throw runtime_error("Unknown airport override leaked");
        ap.count=3;
        ap.id="*";ap.runway={};ap.runway.water=2;
        ap.rule(1).id="KPVU";ap.rule(1).runway.ice=1;
        ap.rule(2).id="KSLC";ap.rule(2).runway.snow=1;
        ap.resolve(airfield::catalog().sites);
        if(runwayAt("override-multi",0)!=winterRunway)throw runtime_error("Specific airport must beat wildcard");
        swap(ap.rule(0),ap.rule(2));
        if(runwayAt("override-first",0)!=winterRunway)throw runtime_error("Airport rule order changed rendering");
        g={};g.mode=1;
        gpu.weatherEpoch=24*205;
        auto winter=view("january");
        gpu.weatherEpoch=0;
        if(view("june")==winter)throw runtime_error("Missing surface seasons");
        g={2,1200,1,0,.75f,40,-111,0,8,800,6};
        auto storm=view("storm");
        gpu.surfaceClockOffset=3;
        auto middle=view("melt3h");
        gpu.surfaceClockOffset=6;
        if(storm==middle || view("melt6h")==middle)throw runtime_error("Missing post-storm melt");
        gpu.surfaceClockOffset=0;
        g={};
        g.mode=2;g.line=900;g.radius=3;g.fade=1;g.lat=float(camera.lat);g.lon=float(camera.lon);
        auto local=view("local");
        g.lon=179.9f;
        if(view("distant")==local)throw runtime_error("Missing local ground conditions");
        g.lon=-180;g.radius=6200;g.fade=2000;
        auto wrapped=view("west180");
        g.lon=180;
        if(view("east180")!=wrapped)throw runtime_error("Ground region longitude wrap failed");
        // Same UTC, geometry and camera. Rotate order to reduce GPU clock bias.
        g={2,900,1,.4f,.8f,float(camera.lat),float(camera.lon),35,8};
        auto selectGround=[&](int on){g.mode=2*on;};
        const char *groundLabel="Local snow + wet ground";
#include "ground_benchmark.inl"
        {
            DynamicWeather cell;
            cell.enabled=cell.autoSurface=true;
            cell.lon=float(camera.lon);cell.lat=float(camera.lat);cell.radius=35;cell.east=4;
            cell.temperature=15;cell.precipitation=4;
            g={};g.mode=2;g.snow=0;g.wet=1;
            auto control=view("manual-wet");
            g.history=cell.history(2,60);
            auto automatic=view("dynamic-wet");
            if(automatic==dry)throw runtime_error("Missing automated pavement");
            auto selectGround=[&](int on){g.history.active=on!=0;};
            const char *groundLabel="Moving wet ground vs manual";
#include "ground_benchmark.inl"
            cell.temperature=0;
            g.history=cell.history(2,60);
            if(view("dynamic-snow")==automatic || control==dry)throw runtime_error("Missing storm snow");
        }
        {
            Launch front;
            front.selectScenario("WasatchWeather.xml");front.scenarioClouds();
            auto &sky=front.weather;
            auto savedWeather=gpu.weather;
            auto savedFlow=sea::weather;
            auto savedCover=gpu.cloudCover;
            gpu.weather=sky;
            auto conditions=[&](double hour){
                gpu.updateWeather(sky,-111.975,40.788,1288,front.epochHours()+hour-front.editor.meltOffset,hour,front.cloudCover);
                return gpu.weather.ground.roadContact(-111.975,40.788,1288,1,0,0);
            };
            auto initial=conditions(front.editor.meltOffset);
            if(front.editor.meltOffset!=.75 || initial.wetness<.95 || initial.snowCover>0 ||
               abs(sea::weather.wind-14)>.01 || abs(gpu.cloudCover-.8625)>.001 || sky.windProfile.count!=2)
                throw runtime_error("Wasatch scenario initial state");
            conditions(2);
            if(gpu.weather.ground.roadContact(-111.975,40.788,2600,0,0,0).snowCover<.9)
                throw runtime_error("Wasatch high elevation accumulation");
            auto selectGround=[&](int on){g.history.active=on!=0;};
            const char *groundLabel="Wasatch front surface vs manual";
#include "ground_benchmark.inl"
            if(conditions(.75).water!=initial.water)throw runtime_error("Weather seek changed runway water");
            Launch winterFront;
            winterFront.selectScenario("WasatchTemperature.xml");winterFront.scenarioClouds();
            auto &model=winterFront.weather.thermal;
            if(model.mode!=2 || model.inversion!=1 || model.anomaly!=-6 || model.start!=.25f)
                throw runtime_error("Thermal weather XML");
            sky=winterFront.weather;
            // The same transfer routine is used for editor launches and saved games.
            recording::Archive climateArchive;
            editorLaunch::weather(climateArchive,sky,3);
            climateArchive.reading=true;
            SkyWeather decoded;
            editorLaunch::weather(climateArchive,decoded,3);
            if(decoded.extendedWeather()!=sky.extendedWeather() || climateArchive.pos!=climateArchive.data.size())
                throw runtime_error("Incomplete temperature handoff");
            cout<<"Thermal scenario and editor/resume weather archive passed"<<endl;
            gpu.weather=sky;
            auto updateClimate=[&](double hour){
                gpu.updateWeather(sky,camera.lon,camera.lat,fieldM,winterFront.epochHours()+hour-1.5,hour,winterFront.cloudCover);
                gpu.prepareClimate(world,camera.lon,camera.lat);
            };
            updateClimate(1.5);
            auto natural=view("temperature-natural");
            auto begin=chrono::steady_clock::now();
            for(int i=0;i<100;i++)updateClimate(1.5+i/3600.);
            cout<<"Thermal preparation "<<chrono::duration<double,milli>(chrono::steady_clock::now()-begin).count()/100
                <<" ms/frame ("<<g.history.count<<" bands)"<<endl;
            updateClimate(1.5);
            auto enabled=g.track.model.mode;
            {
                auto selectGround=[&](int on){g.track.model.mode=on?enabled:0;};
                const char *groundLabel="Temperature field vs dynamic weather";
#include "ground_benchmark.inl"
            }
            g.track.model.mode=enabled;
            sky.thermal.adjustment=35;updateClimate(1.5);
            auto warmPavement=view("temperature-warm");
            if(g.roadContact(camera.lon,camera.lat,fieldM,1,0,0,4).snowCover!=0)
                throw runtime_error("Warm runway did not clear");
            sky.thermal.adjustment=-35;updateClimate(1.5);
            if(g.roadContact(camera.lon,camera.lat,fieldM,1,0,0,4).snowCover<=0 ||
               view("temperature-cold")==warmPavement)throw runtime_error("Temperature shader or runway contact");
            sky.thermal.adjustment=3;updateClimate(1.5);
            if(view("temperature-rewind")!=natural)throw runtime_error("Thermal seek was not reproducible");
            updateClimate(36);
            if(g.history.count!=12)throw runtime_error("Expected full storm history");
            {
                auto selectGround=[&](int on){g.track.model.mode=on?enabled:0;};
                const char *groundLabel="Temperature 12 bands vs dynamic weather";
#include "ground_benchmark.inl"
            }
            gpu.weather=savedWeather;sea::weather=savedFlow;gpu.cloudCover=savedCover;
        }
        camera.enter(placeIndex("canyon"),world,19.5);
        double lookout=world.ground(camera.lon,camera.lat)+3.;
        g={};
        photo("canyon-dry",lookout,-.03,camera.yaw);
        g={2,float(lookout-220),1,.35f,.72f};
        photo("canyon-snow",lookout,-.03,camera.yaw);
        g={};gpu.clouds=2;camera=saved;
    }
    // At Maui twilight the low sun lights the forward limb. The opposite
    // tangent is in Earth's shadow, even with all weather layers disabled.
    {
        auto saved=camera;
        int quality=gpu.clouds;
        bool clear=gpu.editorClearAir;
        gpu.clouds=0;gpu.editorClearAir=true;
        camera.lon=-159.5805;camera.lat=25.4686;camera.hour=15.757757;
        for(int metres:{8085,43586}){
            camera.alt=metres;
            auto sun=camera.frame(world,1.6f,0).sun;
            double azimuth=atan2(sun.x,sun.z);
            double horizon=-acos(6378137./(6378137.+metres));
            auto warmth=[&](bool away){
                auto pixels=photo(string(away?"shadow-":"sunward-")+to_string(metres),
                                  metres,horizon,azimuth+(away?3.14159265:0.));
                int peak=-255;
                // Strongest row-averaged red excess within the central limb.
                for(int y=410;y<490;y++){
                    int sum=0;
                    for(int x=640;x<800;x++){
                        int i=4*(1440*y+x);
                        sum+=int((unsigned char)pixels[i])-int((unsigned char)pixels[i+2]);
                    }
                    peak=max(peak,sum/160);
                }
                return peak;
            };
            int forward=warmth(false),opposite=warmth(true);
            cout<<"Twilight at "<<metres<<" m, red excess "<<forward<<" / "<<opposite<<endl;
            if(forward<24 || opposite>15 || forward-opposite<30)
                throw runtime_error("Twilight horizon lost its solar direction");
        }
        gpu.editorClearAir=clear;gpu.clouds=quality;camera=saved;
    }
    // Compare identical sightlines with and without a confined layer.
    {
        Camera saved=camera;
        gpu.clouds=0;
        for(int level=0;level<5;level++){
            gpu.weather.clarity=level;
            photo("clarity-"+to_string(level),1320,.035,1.43);
        }
        gpu.weather.clarity=0;
        gpu.weather.presetAir(3);
        photo("clarity-fog",1320,.035,1.43);
        gpu.weather.clarity=3;
        for(int view=0;view<6;view++){
            camera=saved;
            if(view==3){camera.lon=-111.68;camera.lat=40.24;}
            const char *names[]={"floor","climb","above","provo","high","fog"};
            const double heights[]={1320,1890,2900,2900,4200,1300};
            const double pitches[]={.035,0,-.19,-.26,.68,.005};
            string id=names[view];
            auto snap=[&](int preset){
                gpu.weather.presetAir(preset);
                return photo("layer-"+id+to_string(preset),heights[view],pitches[view],view==3?-.32:1.43);
            };
            auto clear=snap(0);
            auto layered=snap(view==5?3:1);
            size_t changed=0;
            for(size_t i=0;i<clear.size();i+=4)
                changed+=abs(int((unsigned char)clear[i])-int((unsigned char)layered[i]))>5;
            cout<<id<<" layer changed "<<changed<<" pixels"<<endl;
            if(view!=4 && changed<500)throw runtime_error("Missing valley layer");
            if(view==4 && changed>500)throw runtime_error("Clear sky above inversion obscured");
            if(view==0){snap(2);snap(4);}
            if(view==2){
                gpu.weather.presetAir(5);
                gpu.weather.ceilingM=2050;gpu.weather.visibilityKm=4;
                auto fixed=photo("layer-custom",heights[view],pitches[view],1.43);
                gpu.weather.confined=false;
                if(fixed==photo("layer-unconfined",heights[view],pitches[view],1.43))
                    throw runtime_error("Terrain confinement not applied");
                gpu.weather.ceilingM=3000;
                if(fixed==photo("layer-raised",heights[view],pitches[view],1.43))
                    throw runtime_error("Manual ceiling not applied");
            }
        }
        camera=saved;camera.alt=2100;camera.yaw=1.43;
        auto base=camera.frame(world,1.6f,0,true);
        // Alternate both rendering orders to avoid first-run shader and clock bias.
        vector<double> times[2];
        for(int i=0;i<56;i++){
            for(int order=0;order<2;order++){
                int preset=(i&1)^order;
                gpu.weather.presetAir(preset);
                double pair=0;
                for(int eye=0;eye<2;eye++){
                    XrView v{XR_TYPE_VIEW};v.pose.orientation.w=1;
                    v.pose.position.x=eye?.032f:-.032f;
                    v.fov={-.8f,.8f,.7f,-.7f};
                    pair+=gpu.render(target.Get(),XR::eyeFrame(base,v),eye!=0);
                }
                if(i>=16)times[preset].push_back(pair);
            }
        }
        for(int preset:{0,1}){
            auto &t=times[preset];
            sort(t.begin(),t.end());
            cout<<"Layer "<<preset<<" stereo median "<<t[20]<<" ms/pair"<<endl;
        }
        gpu.weather.presetAir(0);gpu.clouds=2;camera=saved;
    }
    // Isolate one effect at a time without moving the camera or sun.
    {
        auto saved=camera;
        auto old=gpu.weather;
        float oldCover=gpu.cloudCover;
        auto &air=gpu.weather;
        gpu.clouds=0;
        air.presetAir(0);
        air.regions[0].mode=3;
        air.regions[0].radiusKm=29;
        air.regions[0].ceiling=1770;
        air.regions[0].valleys=false;
        world.uploadRegions(gpu);
        if(gpu.poolMask!=1)throw runtime_error("Salt Lake basin seed");
        camera.lat=40.49;camera.lon=-111.99;
        auto single=photo("regional-one",33300,-1.35,1.4);
        air.regions[1]=air.regions[0];
        air.regions[1].mode=2;
        air.regions[1].lat=40.24f;air.regions[1].lon=-111.72f;
        air.regions[1].radiusKm=16;air.regions[1].visibility=1.6f;
        world.uploadRegions(gpu);
        if(gpu.poolMask!=3 || photo("regional-two",33300,-1.35,1.4)==single)
            throw runtime_error("Missing independent air region");
        camera=saved;
        air.regions={};world.uploadRegions(gpu);
        Launch demo;demo.selectScenario("ValleyLights.xml");demo.scenarioClouds();
        if(demo.weather.regions[0].mode!=3 || demo.weather.regions[1].mode!=2 || !demo.weather.beams)
            throw runtime_error("Scenario regions failed to load");
        pilot::Scene trial;trial.init(demo,world,pilot::Actor{});
        air.presetAir(1);
        air.visibilityKm=13;air.depthM=920;
        air.cloudShafts=false;
        camera.hour=13.04;
        air.terrainShafts=false;
        auto noShadow=photo("mountain-off",2340,-.14,1.24);
        air.terrainShafts=true;
        auto mountain=photo("mountain-on",2340,-.14,1.24);
        if(mountain==noShadow)throw runtime_error("Missing terrain shadow in air");
        gpu.clouds=2;gpu.cloudCover=.43f;air.mode=0;
        camera.hour=14.75;
        auto noCloud=photo("shafts-off",1760,.03,1.44);
        air.cloudShafts=true;
        auto cloud=photo("shafts-on",1760,.03,1.44);
        if(cloud==noCloud)throw runtime_error("Missing cloud shadow in air");
        air.presetAir(4);air.depthM=2120;air.visibilityKm=25;air.ceilingM=3380;
        for(int j=0;j<3;j++){
            camera.hour=14.5+.65*j;
            gpu.cloudCover=.48f+.04f*j;
            air.cloudShafts=false;
            photo("deep"+to_string(j)+"-off",2040,.19,1.37);
            air.cloudShafts=true;
            photo("deep"+to_string(j)+"-on",2040,.19,1.37);
        }
        air.presetAir(1);air.visibilityKm=13;air.depthM=920;
        gpu.clouds=0;
        camera.hour=7;air.cityGlow=false;
        auto noGlow=photo("urban-off",2800,-.25,2.2);
        air.cityGlow=true;
        auto glow=photo("urban-on",2800,-.25,2.2);
        if(filesystem::exists("data/night.r8") && noGlow==glow)throw runtime_error("Missing urban glow");
        // Look up through clear air so only the cloud deck can catch city light.
        if(filesystem::exists("data/night.r8")){
            auto savedAir=air;
            float savedCover=gpu.cloudCover;
            air.presetAir(0);
            gpu.clouds=2;gpu.cloudCover=.95f;
            air.cityGlow=false;
            auto darkDeck=photo("deck-off",1550,.85,2.2);
            air.cityGlow=true;
            if(photo("deck-on",1550,.85,2.2)==darkDeck)throw runtime_error("Missing cloud city glow");
            air=savedAir;gpu.clouds=0;gpu.cloudCover=savedCover;
        }
        air.presetAir(3);
        air.visibilityKm=1.5f;
        air.beams=false;
        double floor=world.ground(camera.lon,camera.lat);
        auto runway=photo("lamps-off",floor+4,-.04,-.105);
        air.beams=true;
        auto lamps=photo("lamps-on",floor+4,-.04,-.105);
        // Fixed viewpoint and sun for each visibility sweep; no simulated vehicle.
        for(int hour:{7,19}){
            camera.hour=hour;
            for(int vis:{0,450,1500,6000}){
                air.presetAir(vis?3:0);
                if(vis)air.visibilityKm=vis*.001f;
                photo("rwy-"+to_string(hour)+"-"+to_string(vis),floor+4,-.04,-.105);
            }
        }
        air.presetAir(3);air.visibilityKm=1.5f;camera.hour=7;
        if(gpu.runwayDetail && runway==lamps)throw runtime_error("Missing runway lamp scattering");
        gpu.lights.push_back({{-4,-.8f,5,160},{.27f,.025f,.9625f,.984f},{850,735,590,.09f}});
        air.beams=false;
        auto off=photo("beam-off",floor+4,.01,0);
        air.beams=true;
        auto on=photo("beam-on",floor+4,.01,0);
        if(off==on)throw runtime_error("Missing volumetric light");
        gpu.lights.clear();
        // Matched stereo benchmark with clouds, ridge maps and a local spot.
        camera.hour=16;camera.alt=1620;camera.pitch=0;camera.yaw=1.44;
        gpu.clouds=2;air.presetAir(1);
        auto base=camera.frame(world,1.6f,0,true);
        gpu.lights.push_back({{4,-.8f,0,160},{1,0,0,.98f},{850,735,590,.09f}});
        auto vrTarget=gpu.make({D3D12_RESOURCE_DIMENSION_TEXTURE2D,0,2160,2160,1,1,gpu.format,{1,0},
            D3D12_TEXTURE_LAYOUT_UNKNOWN,D3D12_RESOURCE_FLAG_ALLOW_RENDER_TARGET},D3D12_RESOURCE_STATE_COMMON);
        air.presetAir(4);air.depthM=2120;air.visibilityKm=25;air.ceilingM=3380;
        air.regions[0].mode=3;air.regions[1].mode=1;world.uploadRegions(gpu);
        vector<double> costs[4],recording[4];
        for(int i=0;i<36;i++)for(int n=0;n<4;n++){
            int quality=(i+n)%4;air.lightingQuality=quality;double cpu=0;
            double pair=0;
            for(int eye=0;eye<2;eye++){
                XrView v{XR_TYPE_VIEW};v.pose.orientation.w=1;
                v.pose.position.x=eye?.032f:-.032f;
                v.fov={-.8f,.8f,.7f,-.7f};
                auto start=chrono::steady_clock::now();
                pair+=gpu.render(vrTarget.Get(),XR::eyeFrame(base,v),eye!=0);
                cpu+=chrono::duration<double,milli>(gpu.drawReady-start).count();
            }
            if(i>=8){costs[quality].push_back(pair);recording[quality].push_back(cpu);}
        }
        for(int i=0;i<4;i++){
            auto &v=costs[i];sort(v.begin(),v.end());
            auto &r=recording[i];sort(r.begin(),r.end());
            cout<<"Volumetrics "<<i<<" stereo CPU recording "<<r[14]<<" ms"<<endl;
            cout<<"Volumetrics "<<i<<" 2160x2160 stereo median "<<v[14]<<" ms p95 "<<v[26]<<endl;
        }
        gpu.lights.clear();gpu.cloudCover=oldCover;air=old;world.uploadRegions(gpu);camera=saved;
    }
    // Viewed from above a broken deck, valley fog lies behind the clouds.
    // Compare bright banks and open ground separately in the same downward view.
    {
        auto saved=camera;
        auto weather=gpu.weather;
        float cover=gpu.cloudCover,base=gpu.cloudBase,top=gpu.cloudTop;
        int quality=gpu.clouds;
        camera.enter(placeIndex("runway"),world,2.5);
        gpu.cloudBase=3000;gpu.cloudTop=5000;gpu.cloudCover=.52f;
        auto snap=[&](string tag,bool cloudy,bool fog){
            gpu.clouds=cloudy?2:0;
            gpu.weather.presetAir(fog?5:0);
            gpu.weather.mode=0;gpu.weather.ceilingM=2050;gpu.weather.depthM=850;
            gpu.weather.featherM=80;gpu.weather.visibilityKm=1.5f;
            gpu.weather.confined=false;gpu.weather.lightingQuality=2;
            return photo("ordering-"+tag,6200,-.42,-.575);
        };
        auto clear=snap("clear",false,false),cloud=snap("cloud",true,false);
        auto air=snap("air",false,true),both=snap("both",true,true);
        size_t banks=0,retained=0,gaps=0,filled=0;
        for(size_t i=450*1440*4;i<900*1440*4;i+=4){
            int c=(unsigned char)clear[i],b=(unsigned char)cloud[i];
            int a=(unsigned char)air[i],mix=(unsigned char)both[i];
            if(b>c+90 && b>a+35){++banks;retained+=mix>=b-12;}
            if(abs(b-c)<3 && a>c+45){++gaps;filled+=mix>=c+20;}
        }
        cout<<"Cloud banks retained "<<retained<<"/"<<banks<<", fogged gaps "<<filled<<"/"<<gaps<<endl;
        if(min(banks,gaps)<1000 || retained<.75*banks || filled<.75*gaps)
            throw runtime_error("Cloud and ground fog compositing order");
        gpu.weather=weather;gpu.cloudCover=cover;gpu.cloudBase=base;gpu.cloudTop=top;
        gpu.clouds=quality;camera=saved;
    }
    // A deterministic wing and fuselage behind the eye cast onto the
    // overcast. The terrain is kilometres outside the vehicle shadow range.
    {
        auto saved=camera;
        auto oldWeather=gpu.weather;
        auto oldFocus=gpu.focus;
        auto first=gpu.parts.size();
        auto quality=gpu.clouds;
        float base=gpu.cloudBase,top=gpu.cloudTop,cover=gpu.cloudCover;
        bool detailed=gpu.detailedVehicleShadows,shadows=gpu.shadowsEnabled;
        camera.hour=19.5;camera.alt=5160;
        auto sun=camera.frame(world,1.6f,0).sun;
        double pitch=-asin(sun.y),yaw=atan2(-sun.x,-sun.z);
        gpu.weather.mode=0;gpu.weather.layers=false;gpu.weather.presetAir(0);
        gpu.cloudBase=4600;gpu.cloudTop=5100;gpu.cloudCover=1;
        gpu.detailedVehicleShadows=true;
        float x=24*sun.x,y=24*sun.y,z=24*sun.z;
        gpu.parts.push_back({{x,y,z,0},{13,0,0,0},{0,.3f,0,0},{0,0,2,0},{1,1,1,1}});
        gpu.parts.push_back({{x,y,z,0},{1.6f,0,0,0},{0,1.6f,0,0},{0,0,10,0},{1,1,1,1}});
        gpu.focusVehicle({x,y,z,16},first,gpu.meshes.size(),false);
        for(int level=1;level<=3;++level){
            gpu.clouds=level;
            string prefix=level==1?"vehicle-deck-low":level==2?"vehicle-deck":"vehicle-deck-high";
            gpu.shadowsEnabled=false;
            auto clear=photo(prefix+"-off",5160,pitch,yaw);
            gpu.shadowsEnabled=true;
            auto shaded=photo(prefix+"-on",5160,pitch,yaw);
            int darker=0;
            for(int row=360;row<540;row++)for(int col=630;col<810;col++){
                int i=(row*1440+col)*4+1;
                if(int((unsigned char)clear[i])-int((unsigned char)shaded[i])>=3)++darker;
            }
            cout<<"Vehicle shadow on cloud quality "<<level<<", darkened centre pixels: "<<darker<<endl;
            if(level==1 && darker)throw runtime_error("Unexpected vehicle shadow on Low clouds");
            if(level>=2 && darker<20)throw runtime_error("Missing vehicle shadow on overcast");
        }
        gpu.parts.resize(first);gpu.focus=oldFocus;
        gpu.shadowsEnabled=shadows;gpu.detailedVehicleShadows=detailed;
        gpu.clouds=quality;gpu.cloudBase=base;gpu.cloudTop=top;gpu.cloudCover=cover;
        gpu.weather=oldWeather;camera=saved;
    }
    // Embedded in a solid local deck, nearby mountains must be as
    // obscured as in the identical global deck, even on grazing rays.
    {
        Camera saved=camera;
        gpu.weatherLon=camera.lon=-111.723;
        gpu.weatherLat=camera.lat=40.219;
        gpu.cloudBase=2100;gpu.cloudTop=3300;gpu.cloudCover=1;
        size_t leaks=0;
        for(int altitude:{2300,2700,3100}){
            string tag="provo"+to_string(altitude);
            gpu.weather.mode=1;
            auto local=photo(tag,altitude,0,1.57);
            gpu.weather.mode=0;
            auto global=photo(tag+"-global",altitude,0,1.57);
            for(size_t i=385*1440*4;i<515*1440*4;i+=4)
                for(int k=0;k<3;++k)
                    if(abs(int((unsigned char)local[i+k])-int((unsigned char)global[i+k]))>8){
                        ++leaks;break;
                    }
            cout<<"Provo horizon differences through "<<altitude<<" m: "<<leaks<<endl;
        }
        if(leaks>100)throw runtime_error("Local overcast horizon leak");
        camera=saved;gpu.weatherLon=camera.lon;gpu.weatherLat=camera.lat;
        gpu.cloudBase=3000;gpu.cloudTop=5000;
    }
    gpu.weather.mode=0; gpu.cloudCover=0;
    // Shallow westward view over Utah Lake, translating north at 90 m/s.
    {
        Camera saved=camera;
        camera.hour=2.5;
        camera.lon=-111.735;
        gpu.cloudCover=.48f;
        for(int step=0;step<12;++step){
            camera.lat=40.21+step*3./111000.;
            photo("reflection"+to_string(step),1680,-.035,-1.5707963);
        }
        camera=saved;
        gpu.cloudCover=0;
    }
    // Same terrain and sun for the direct-light transmission checks.
    for(float cover:{0.f,.45f,1.f}){
        gpu.cloudCover=cover;
        photo(cover==0?"sunlit":cover==1?"shade":"broken",2850,-.62,1.1);
    }
    gpu.cloudCover=0;
    auto clear=photo("clear",1500,.35);
    gpu.clouds=0;
    if(photo("off",1500,.35)!=clear)throw runtime_error("Global clear failed");
    gpu.clouds=2;gpu.cloudCover=1;
    if(photo("overcast",1500,.35)==clear)throw runtime_error("Cloud deck missing");
    gpu.weather.mode=1;gpu.cloudCover=0;
    auto localClear=photo("local",1500,.35);
    // The sky near the zenith is within the anchor. Distant formations
    // near the horizon may remain visible outside the manual region.
    for(size_t i=0;i<1440*4*100;i++)if(localClear[i]!=clear[i])throw runtime_error("Local clear leak");
    camera.translate(450000,0);
    auto beyond=photo("beyond",6000,-1.1);
    gpu.weather.mode=2;
    if(photo("beyond-natural",6000,-1.1)!=beyond)throw runtime_error("Override followed the observer");
    gpu.weather.mode=1;
    camera.enter(placeIndex("runway"),world,19.5);
    photo("opening",410000,-1.55);
    gpu.cloudCover=1;
    photo("localdeck",410000,-1.55);
    gpu.weather.mode=2;gpu.cloudCover=.45f;
    // At Salt Lake the terrain and lake are above sea level. With the
    // primary deck overhead, no marine or high sheet should tint the foreground.
    camera.hour=2.5;
    gpu.weather.layers=true;
    // A metre of climb across the shell must not erase the horizon.
    auto below=photo("ridge2999",2999,-.19,-.22);
    for(int altitude:{3000,3001}){
        auto ridge=photo("ridge"+to_string(altitude),altitude,-.19,-.22);
        size_t jumps=0;
        for(size_t i=232*1440*4;i<390*1440*4;i+=4)
            for(int k=0;k<3;k++)
                if(abs(int((unsigned char)ridge[i+k])-int((unsigned char)below[i+k]))>20){
                    ++jumps;break;
                }
        cout<<"Horizon pixels changing by >20 at "<<altitude<<" m: "<<jumps<<endl;
        if(jumps>2200)throw runtime_error("Horizon discontinuity at cloud base");
    }
    for(int altitude:{1750,2400,2999,3000}){
        string tag="under"+to_string(altitude);
        gpu.weather.layers=true;
        auto full=photo(tag,altitude,-.36,-.65);
        gpu.weather.layers=false;
        auto primary=photo(tag+"-primary",altitude,-.36,-.65);
        size_t changed=0;
        for(size_t i=450*1440*4;i<full.size();i+=4){
            for(int k=0;k<3;k++)if(abs(int((unsigned char)full[i+k])-int((unsigned char)primary[i+k]))>2){
                ++changed;break;
            }
        }
        cout<<"Foreground pixels changed at "<<altitude<<" m: "<<changed<<endl;
        if(changed>64)throw runtime_error("Cloud layers leaked through the Earth");
    }
    camera.hour=19.5;
    gpu.weather.layers=true;
    photo("natural",1500,.35);
    photo("above",6400,-.42);
    if(GetEnvironmentVariableA("SIM_LAKE_TEST",nullptr,0)){
        auto saved=camera;
        ofstream profiles("build/lake-profiles.csv");
        profiles<<"lon,lat,terrain,level,id\n"<<setprecision(10);
        for(double x:{-112.35,-112.22,-112.06,-112.0})
            for(int j=0;j<=3200;j++){
                double y=40.72+j*.0001;
                auto w=world.water(x,y);
                profiles<<x<<','<<y<<','<<world.rawHeight(x,y)<<','<<w.level<<','<<w.id<<'\n';
            }
        for(int j=0;j<=1600;j++){
            double x=-112.55+j*.0001;
            auto w=world.water(x,40.91);
            profiles<<x<<",40.91,"<<world.rawHeight(x,40.91)<<','<<w.level<<','<<w.id<<'\n';
        }
        for(double y:{40.959968,40.960061}){
            auto open=world.water(-112.35,y);
            if(open.id!=67 || open.level!=1278.625 || !open.wet() ||
               world.water(-112.06,y).wet() || world.water(-112.22,y).wet())
                throw runtime_error("Great Salt Lake shoreline mismatch");
        }
        auto northArm=world.water(-112.95,41.5);
        if(northArm.id!=67 || northArm.level!=1278.625)
            throw runtime_error("Great Salt Lake global level mismatch");
        for(int height:{410000,90000,45000,29000,18000}){
            auto pixels=photo("lake-"+to_string(height),height,height>45000?-1.45:-.72);
            if(height!=29000)continue;
            // In the audited camera, the old cutoff made a coherent
            // 32/255 RGB step across the flats at scanline 634.
            for(int y=610;y<659;y++){
                int delta=0;
                for(int x=400;x<740;x++)for(int c=0;c<3;c++){
                    int i=(1440*y+x)*4+c;
                    delta+=abs(int((unsigned char)pixels[i])-int((unsigned char)pixels[i+5760]));
                }
                if(delta>20*340*3)throw runtime_error("Great Salt Lake horizontal band");
            }
        }
        camera=saved;
        camera.translate(0,12000);
        photo("lake-gallery",29000,-.72);
        for(int j=-2;j<=2;j++){
            camera.lon=-112.06;camera.lat=40.98+j*.02;
            photo("lake-north"+to_string(j),1550,-.32,j>0?3.14159:0.);
            camera.lon=-112.475+j*.025;camera.lat=40.91;
            photo("lake-west"+to_string(j),1550,-.32,j>0?-1.5708:1.5708);
        }
        camera=saved;
        return 0;
    }
    photo("stratosphere",29000,-.72);
    photo("transition",49000,-.72);
    photo("station",410000,-1.55);
    auto globe=photo("earth",13500000,-1.57);
    gpu.weather.seasonal=false;
    if(photo("annual",13500000,-1.57)==globe)throw runtime_error("Missing seasonal variation");
    gpu.weather.seasonal=true;
    gpu.weather.seed++;
    if(photo("seed",13500000,-1.57)==globe)throw runtime_error("Missing seed variation");
    gpu.weather.seed--;gpu.waterTime=0;
    if(photo("repeat",13500000,-1.57)!=globe)throw runtime_error("Weather not deterministic");
    gpu.weather.rate=0;gpu.weather.motion=false;gpu.waterTime=3600;
    if(photo("frozen",13500000,-1.57)!=globe)throw runtime_error("Weather freeze failed");
    gpu.weather.rate=1;
    if(photo("later",13500000,-1.57)==globe)throw runtime_error("Missing evolution");
    gpu.waterTime=0;gpu.weather.layers=false;
    if(photo("single",13500000,-1.57)==globe)throw runtime_error("Secondary layers missing");
    gpu.weather.layers=true;gpu.weatherEpoch=24*183;
    photo("winter",13500000,-1.57);
    camera.lon=175;camera.lat=25;camera.hour=0;
    photo("pacific",13500000,-1.57);
    cout<<"Planetary weather checks passed"<<endl;
    return 0;
}
