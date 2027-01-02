#pragma once
namespace resume {
// Dispatch real resource commands during initialization, before the modal
// window becomes visible. No calls to launch() or writes to launcher.txt.
inline void launcherTest(){
    INITCOMMONCONTROLSEX controls{sizeof(controls),ICC_TAB_CLASSES|ICC_DATE_CLASSES|ICC_STANDARD_CLASSES|ICC_BAR_CLASSES};
    InitCommonControlsEx(&controls);
    for(int button:{0,1032,1033}){
        Launch c;
        c.vehicles={"R44"};
        launcher::Panel panel{c};
        panel.canResume=button!=0;
        struct Request {launcher::Panel *panel;int button;} request{&panel,button};
        auto dialog=[](HWND w,UINT msg,WPARAM wp,LPARAM lp)->INT_PTR{
            if(msg!=WM_INITDIALOG)return launcher::Panel::proc(w,msg,wp,lp);
            auto &r=*reinterpret_cast<Request*>(lp);
            launcher::Panel::proc(w,msg,wp,reinterpret_cast<LPARAM>(r.panel));
            for(int id:{1032,1033}){
                auto child=GetDlgItem(w,id);
                if(!child || bool(GetWindowLongPtr(child,GWL_STYLE)&WS_VISIBLE)!=r.panel->canResume){
                    EndDialog(w,-2);return TRUE;
                }
            }
            SendMessage(w,WM_COMMAND,r.button?r.button:IDCANCEL,0);
            return TRUE;
        };
        auto result=DialogBoxParamA(GetModuleHandle(nullptr),MAKEINTRESOURCEA(101),nullptr,dialog,LPARAM(&request));
        require(result==(button?2:0) && c.vr==(button==1033));
    }
    cout<<"Startup Screen resume visibility, desktop and VR selection passed"<<endl;
}
// Exercise the real controls through Run without starting the rendering loop.
inline void editorStartTest(){
    Launch source;
    source.editor.active=true;
    source.editor.meltOffset=3.5;
    source.weather.ground.mode=2;source.weather.ground.width=85;
    auto &ap=source.weather.ground.airport;
    ap.enabled=true;ap.id="KSLC";ap.taxiMode=2;
    ap.runway.water=6;ap.taxi.snow=.75f;ap.taxi.treatment=1;
    ap.count=2;ap.rule(1).id="KPVU";ap.rule(1).runway.ice=.8f;
    source.weather.regions[0].mode=2;source.weather.regions[0].radiusKm=52;
    source.weather.windKts=14;
    source.weather.humidity=.85f;
    source.weather.thermal.mode=2;source.weather.thermal.adjustment=-3;
    source.weather.thermal.anomaly=6;source.weather.thermal.east=9;
    source.weather.dynamic.enabled=true;
    source.weather.dynamic.count=1;
    source.weather.dynamic.keys[0].precipitation=4;
    source.weather.windProfile.count=1;
    source.weather.windProfile.layers[0].height=1500;
    source.cloudCover=.73f;source.seaState=3;
    editorLaunch::Ocean ocean;
    ocean.water.count=1;ocean.water.rules[0].state=2.5f;
    ocean.swell.period=9;
    double hour=24*205+2+17./60+15./3600;
    auto data=editorLaunch::encode(source,placeIndex("canyon"),hour,ocean);
    const auto catalog=entries::snapshot;
    const size_t count=places.size();
    entries::Record point{"picked_point","Picked point",int(Body::Earth),40.66123456,-111.73876543,2,143,-4,"Mountain Standard Time"};
    const auto selection=filesystem::temp_directory_path()/("EditorVehicle-"+to_string(GetCurrentProcessId())+".txt");
    struct SelectionCleanup {filesystem::path path;~SelectionCleanup(){error_code ec;filesystem::remove(path,ec);}} cleanup{selection};
    for(bool picked:{false,true})for(bool vehicle:{false,true}){
        Launch c;
        c.vehicles={"R44"};
        auto restored=editorLaunch::decode(picked?editorLaunch::encode(source,-1,hour,ocean,&point):data,c);
        int expected=picked?int(count):placeIndex("canyon");
        if(picked){
            auto &p=places.at(expected);
            require(p.lon==point.lon && p.lat==point.lat && p.heading==143 && p.pitch==-4 && p.clearance==2);
        }
        require(restored.water.rules[0].state==2.5f && restored.swell.period==9);
        launcher::Panel panel{c};
        panel.editorSelection=selection;
        struct Request {launcher::Panel *panel;bool vehicle,restore;} request{&panel,vehicle,picked && !vehicle};
        auto dialog=[](HWND w,UINT msg,WPARAM wp,LPARAM lp)->INT_PTR{
            if(msg!=WM_INITDIALOG)return launcher::Panel::proc(w,msg,wp,lp);
            auto &r=*reinterpret_cast<Request*>(lp);
            launcher::Panel::proc(w,msg,wp,reinterpret_cast<LPARAM>(r.panel));
            auto &cfg=r.panel->config;
            if(!cfg.scenario.empty() || cfg.vehicle!=(r.restore?"R44":"") || !r.panel->explicitEntry ||
               launcher::sel(w,1021)!=(r.restore?1:0)){
                EndDialog(w,-2);return TRUE;
            }
            if(r.vehicle || r.restore){
                launcher::choose(w,1021,r.vehicle?1:0);
                SendMessage(w,WM_COMMAND,MAKEWPARAM(1021,CBN_SELCHANGE),0);
                if(r.vehicle && !cfg.vehicle.empty()){EndDialog(w,-3);return TRUE;}
                // First tile is R44 in its category, free camera in All vehicles.
                SendMessage(w,WM_COMMAND,1300,0);
            }
            SendMessage(w,WM_COMMAND,r.vehicle?1013:IDOK,0);
            return TRUE;
        };
        auto status=DialogBoxParamA(GetModuleHandle(nullptr),MAKEINTRESOURCEA(101),nullptr,dialog,LPARAM(&request));
        require(status==1 && c.location==expected && c.vr==vehicle &&
                c.vehicle==(vehicle?"R44":"") && abs(c.epochHours()-hour)<.00001);
        Archive checkpoint;
        launch(checkpoint,c);
        if(picked)places.pop_back(); // simulate a new process on resume
        checkpoint.reading=true;
        Launch resumed;
        launch(checkpoint,resumed);
        if(picked){
            require(places.size()==count+1 && places.at(resumed.location).lon==point.lon && entries::snapshot==catalog);
            places.pop_back();
        }
        require(resumed.editor.active && resumed.editor.meltOffset==3.5 && resumed.location==c.location &&
                resumed.weather.extendedWeather()==source.weather.extendedWeather() &&
                resumed.weather.ground.width==85 && resumed.weather.ground.airport.enabled &&
                resumed.weather.ground.airport.id=="KSLC" && resumed.weather.ground.airport.runway.water==6 &&
                resumed.weather.ground.airport.taxiMode==2 && resumed.weather.ground.airport.taxi.snow==.75f &&
                resumed.weather.ground.airport.count==2 && resumed.weather.ground.airport.rule(1).id=="KPVU" &&
                resumed.weather.ground.airport.rule(1).runway.ice==.8f);
        c.scenarioClouds();
        require(c.cloudCover==.73f && c.weather.ground.width==85 && c.weather.regions[0].radiusKm==52 &&
                c.weather.windKts==14 && c.seaState==3 && c.editor.meltOffset==3.5);
    }
    bool rejected=false;
    point.lat=91;
    try{editorLaunch::encode(source,-1,hour,ocean,&point);}catch(const exception &){rejected=true;}
    require(rejected && places.size()==count);
    rejected=false;
    try{editorLaunch::decode(data.substr(0,data.size()-2),source);}catch(const exception &){rejected=true;}
    require(rejected);
    cout<<"Editor entry, UTC, weather, free camera and vehicle launch passed"<<endl;
}
inline void bridgeStartTest(const pilot::Actor &actor){
    // Brienzstrasse above the canal. The regional survey is optional.
    constexpr double lon=7.86514482586,lat=46.6901843174;
    World world;
    if(!scenery::RiverPatch::at(lon,lat) || !roads::region(lon,lat)){
        cout<<"Skipping bridge start (Swiss scenery unavailable)"<<endl;
        return;
    }
    auto water=world.water(lon,lat);
    auto deck=roads::atlas(lon,lat).flyover(lon,lat,1e6);
    require(water.wet() && deck.height>water.level+1.2);
    require(!world.picksRoadDeck(lon,lat,water.level));
    require(world.startSurface(lon,lat,false)==water.level);
    entries::Record point{"picked_point","Picked point",int(Body::Earth),lat,lon,2,0,0,"UTC"};
    point.roadDeck=world.picksRoadDeck(lon,lat,deck.height+50);
    require(point.roadDeck);
    Launch c;
    c.editor.active=true;
    editorLaunch::decode(editorLaunch::encode(c,-1,12,{},&point),c);
    c.vehicle="Corvette";
    Camera eye;
    eye.enter(c.location,world,12);
    require(abs(eye.alt-deck.height-2)<.001);
    pilot::Scene scene;
    scene.init(c,world,actor);
    auto car=scene.driver();
    require(car && car->origin.alt>deck.height && car->origin.alt<deck.height+2);
    for(int i=0;i<120;++i)car->advance(1./120,world);
    cout<<"Bridge start: water "<<water.level<<", deck "<<deck.height<<", settled vehicle "<<car->origin.alt<<endl;
    require(car->origin.alt>deck.height && car->origin.alt<deck.height+2 && !car->flooding);
    Archive checkpoint;
    launch(checkpoint,c);
    places.pop_back();
    checkpoint.reading=true;
    Launch restored;
    launch(checkpoint,restored);
    require(places.at(restored.location).roadDeck);
    places.pop_back();
}
inline void holdTest(){
    using Clock=chrono::steady_clock;
    auto start=Clock::now(),now=start+chrono::minutes(4);
    Hold hold{true};
    MSG key{};key.wParam=VK_RETURN;
    auto press=[&]{
        key.message=WM_KEYDOWN;hold.message(key);
        key.message=WM_KEYUP;hold.message(key);
    };
    press(); // The launcher key must not dismiss an unseen prompt.
    hold.presented=true;
    key.lParam=1LL<<30;press();
    double dt=.02;
    hold.tick(now,start,12.5,dt);
    require(hold.paused && dt==.02 && chrono::duration<double>(now-start).count()==12.5);
    key.lParam=0;press();
    now+=chrono::minutes(1);
    hold.tick(now,start,12.5,dt);
    require(!hold.paused && !dt && chrono::duration<double>(now-start).count()==12.5);
    auto gpu=make_unique<GPU>();
    Frame eye{};
    eye.frustum={-1.1f,.9f,-1,1};
    eyeHint(*gpu,eye);
    require(gpu->hud.size()>100 && abs(gpu->hud.front().origin.x-.1f)<.001f);
    cout<<"Resume hold, clock and stereo prompt passed"<<endl;
}
inline void roundCodecTest(){
    pilot::Scene::PracticeRound r{};
    r.owner=0;r.age=.5;r.velocity={25,12,16};r.wind={1,2,3};r.tracer=r.cannon=true;
    // Reproduce the old on-disk byte order independently of the new codec.
    Archive old;
    unsigned char flags=3;
    old(r.at.lon,r.at.lat,r.at.alt,r.velocity,r.wind,r.owner,flags,r.age);
    Archive clean;
    roundState(clean,r,2,version);
    require(clean.data==old.data&&clean.data.size()==85);
    r.remaining=.48;r.ignore=1;r.transit=.75;r.scored=r.intercepted=true;
    Archive inside;
    roundState(inside,r,2,version);
    require(inside.data.size()==105);
    old.reading=true;
    roundState(old,r,2,14);
    require(r.tracer&&r.cannon&&r.remaining==1&&r.ignore==-1&&r.transit==0&&!r.scored&&!r.bounced&&!r.intercepted);
    inside.reading=true;
    roundState(inside,r,2,version);
    require(r.remaining==.48&&r.ignore==1&&r.transit==.75&&r.scored&&r.intercepted&&!r.bounced);
    inside.data.resize(104);
    inside.pos=0;
    bool rejected=false;
    try{roundState(inside,r,2,version);}catch(const runtime_error &){rejected=true;}
    require(rejected);
}
#include "expert_pilot.inl"
#include "pilot_reasoning.inl"
#include "pilot_missions.inl"
inline void flightHoldTest(){
    Launch cfg;
    cfg.selectScenario("FlightHold.xml");
    cfg.today();
    World w;
    pilot::Scene scene;
    scene.init(cfg,w,pilot::Actor{});
    auto &left=*scene.units.at(1).sim;
    auto &right=*scene.units.at(2).sim;
    require(scene.startPaused && !scene.driver()->hold.enabled && left.hold.enabled && right.hold.enabled);
    require(left.lever==.7 && right.hold.throttle==-1 && left.hold.targetAltitude==3500);
    scene.toggleHold();
    require(scene.driver()->hold.enabled && right.hold.enabled);
    scene.toggleHold();
    require(!scene.driver()->hold.enabled && left.hold.enabled);
    Camera eye=scene.driver()->origin;
    for(int frame=0;frame<600;frame++)scene.update({},1./60,w,eye,false,0,0);
    for(auto sim:{&left,&right}){
        auto forward=sim->vehicle.body.attitude.rotate(dyn::X);
        cout<<"Drone hold "<<sim->type<<" altitude "<<sim->origin.alt<<" heading "<<atan2(forward.x,forward.y)/rad
            <<" throttle "<<sim->lever<<endl;
        require(abs(sim->origin.alt-3500)<35 && forward.y>.98);
    }
    require(left.lever==.7);
    bool settled=true;
    for(string type:{"R44","AH64","F16","F14B","F15D","P38"}){
        auto entry=eye;
        entry.alt=3500;
        entry.yaw=0;
        fleet::Session sim(type,entry,w,"",true);
        sim.hold.read({{"enabled","1"}});
        sim.initializeHold(true);
        cout<<"Initial "<<type<<" speed "<<sim.vehicle.body.velocity.length()<<" lever "<<sim.lever<<" trim "<<sim.hold.trimPitch<<" residual "<<sim.rig->trimResidual<<endl;
        sim.hold.targetHeading=5*rad;
        sim.hold.targetAltitude+=10;
        for(int frame=0;frame<1200;frame++)sim.advance(1./60,w);
        auto forward=sim.vehicle.body.attitude.rotate(dyn::X);
        cout<<"Drone hold "<<type<<" altitude "<<sim.origin.alt<<" heading "<<atan2(forward.x,forward.y)/rad<<endl;
        cout<<"Final speed "<<sim.vehicle.body.velocity.length()<<" pitch "<<forward.z<<" bias "<<sim.hold.pitchBias<<endl;
        settled &= abs(sim.origin.alt-3510)<3 && abs(atan2(forward.x,forward.y)/rad-5)<2 && forward.y>.97;
    }
    require(settled);
    fleet::FlightHold overrideHold=left.hold;
    overrideHold.read({{"throttle","automatic"},{"enabled","0"}},true);
    require(!overrideHold.enabled && overrideHold.throttle==-1);
    bool rejected=false;
    try{overrideHold.read({{"throttle","1.1"}});}catch(const runtime_error &){rejected=true;}
    require(rejected);
}
inline void testScenarioRestart(){
    auto path=filesystem::temp_directory_path()/("SimRestart-"+to_string(GetCurrentProcessId())+".xml");
    struct Cleanup {filesystem::path p;~Cleanup(){error_code ec;filesystem::remove(p,ec);}} cleanup{path};
    auto write=[&](const char *flag){
        ofstream(path)<<"<scenario entry='slc' "<<flag<<"><pilot/></scenario>";
    };
    write("startPaused='1'");
    Launch cfg;
    cfg.selectScenario(path.string());
    cfg.today();
    pilot::Actor actor;
    auto gpu=make_unique<GPU>();
    World world;
    Camera eye;
    pilot::Scene scene;
    sea::Controls water;
    world.waterTime=55;
    gpu->waterTime=55;
    gpu->rippleOrigin.east=4;
    auto restart=[&](bool paused){return restartScenario(cfg,actor,scene,world,*gpu,eye,water,paused);};
    auto hold=restart(false);
    require(hold.paused && !hold.presented && scene.startPaused && scene.hours==cfg.epochHours());
    require(!world.waterTime && !gpu->waterTime && !gpu->rippleOrigin.east);
    write("startPaused='2'");
    bool rejected=false;
    try{restart(false);}catch(const runtime_error &){rejected=true;}
    require(rejected && scene.startPaused);
    write("");
    require(!restart(false).paused && restart(true).paused);
}
inline int test(){
    roundCodecTest();
    holdTest();
    testScenarioRestart();
    pilotReasoningTest();
    pilotMissionsTest();
    expertPilotTest();
    flightHoldTest();
    launcherTest();
    editorStartTest();
    auto file=filesystem::temp_directory_path()/("SimResume-"+to_string(GetCurrentProcessId())+".simstate");
    struct Cleanup {filesystem::path p;~Cleanup(){error_code ec;filesystem::remove(p,ec);}} cleanup{file};
    auto gpu=make_unique<GPU>();
    pilot::Actor actor;actor.load("actors/Actor1.XML");
    bridgeStartTest(actor);
    for(string name:{"","ExpertCourse.xml","PilotPatrol.xml","PilotPursuit.xml","PilotChallenge.xml","FlightHold.xml","MustangRange.xml","LightningRange.xml","MustangFailure.xml","LightningFailure.xml","MustangBreakup.xml","LightningBreakup.xml","MustangWingBreakup.xml","LightningWingBreakup.xml","TomcatWingBreakup.xml","EagleWingBreakup.xml","FalconWingBreakup.xml","F14BRange.xml","F15DRange.xml","F16Range.xml","TrumanRecovery.xml","TrumanLaunch.xml","CarLights.xml","R44","Raceta"}){
        cout<<"Checking "<<name<<endl;
        Launch c;
        World w;
        pilot::Scene scene;
        Camera eye;
        SpaceFlight f;
        OrbitAtlas atlas;
        sea::Controls water;
        if(!name.empty()){
            if(name.ends_with(".xml"))c.selectScenario(name);
            else {c.selectLocation(placeIndex("runway"));c.vehicle=name;}
            scene.init(c,w,actor);
            eye=scene.driver()?scene.driver()->origin:scene.walker;
        }else{
            eye.alt=125670;eye.yaw=.37;
            f.start(eye,w,Body::Moon,0,false);
            require(f.active);
            f.step(eye,w,*gpu,2.25,2.25,false);
        }
        c.weather.seed=745;
        water.start(c.scenario,c.weather);
        double time=2.25;
        auto advance=[&](pilot::Scene &s,World &world,Camera &cam,int ticks){
            for(int j=0;j<ticks;j++){
                world.waterTime+=.02;
                if(!name.empty())s.update({},.02,world,cam,false,0,0);
            }
        };
        if(name=="TrumanLaunch.xml"){
            // The launch fixture positions the aircraft. Lowering the bar actually connects it.
            auto bar=scene.driver()->rig->findAct("LaunchHook");
            require(bar!=nullptr);
            bar->value=bar->target=bar->open;
        }
        advance(scene,w,eye,name=="TrumanRecovery.xml"?292:100);
        if(name.ends_with("Breakup.xml")){
            advance(scene,w,eye,50);
            auto &parts=scene.driver()->damage.surfaces;
            if(!any_of(parts.begin(),parts.end(),[](auto &f){return f.detached&&!f.retired;}))
                throw runtime_error(name+" missing airborne fragment");
        }
        if(name=="TrumanLaunch.xml")require(scene.driver()->rail>=0);
        if(name=="TrumanRecovery.xml")require(scene.driver()->wire>=0);
        if(name.ends_with("Failure.xml")){
            advance(scene,w,eye,60);
            require(scene.driver()->damage.components.at(4).fluid<1);
        }
        if(name=="F14BRange.xml"||name=="F15DRange.xml"||name=="F16Range.xml"){
            auto &d=scene.targetDamage();
            if(name=="F16Range.xml")scene.driver()->rig->flcs.page[1]=4;
            d.strike({-1,d.sides[0].hub,dyn::Z},true);
            advance(scene,w,eye,20);
            scene.updateGuns(w,.1,true,true);
            require(!scene.rounds.empty());
            auto &r=scene.rounds.front();
            r.scored=true;r.ignore=scene.drone.id;r.remaining=.5;
            scene.driver()->rangeHits=1;
            if(name=="F14BRange.xml"){
                // A projectile still inside its target must not apply a
                // second internal hit after the checkpoint is restored.
                r.at=scene.units.at(scene.drone.id).sim->origin;
                r.transit=.65;r.intercepted=true;
                require(scene.driver()->releaseStore(0));
                scene.driver()->advanceStores(w,.35);
                auto &guided=scene.driver()->flights.at(0);
                scene.storeHits[0]=1;
                scene.storeBursts[0]=2;
                guided.target=scene.drone.id;
                guided.guided=true;
                guided.course=guided.velocity.unit();
                scene.penetrations=scene.internalHits=1;
            }else if(name=="F15DRange.xml"){
                r.bounced=true;
                scene.ricochets=1;
            }else{
                auto exit=d.marks.front();
                exit.point.x+=.15;exit.exit=true;
                d.marks.push_back(exit);
                scene.penetrations=scene.exits=1;
            }
        }
        if(name=="LightningRange.xml"){
            auto &d=scene.targetDamage();
            d.strike({-1,{1,d.sides[1].hub.y,0},dyn::Z},true);
            advance(scene,w,eye,20);
            scene.updateGuns(w,.1,true,true,true);
        }
        if(name=="MustangRange.xml"){
            auto &target=*scene.units.at(scene.drone.id).sim;
            for(int i=0;i<4;++i)target.rig->damageSystems.hit(i,.25+.1*i);
            target.rig->stepDamageSystems(3,80,.9,target.vehicle.fuel);
            scene.updateGuns(w,.1,true,true);
            scene.targetDamage().strike({-1,{0,2,-.3},dyn::Z});
            scene.effects.surfaceHit(eye,dyn::Z,dyn::Surface::Dirt,true,true);
            scene.effects.surfaceHit(eye,dyn::Z,dyn::Surface::Dirt,false,false);
            scene.effects.buildingHit(eye,dyn::X,false,true);
            require(!scene.rounds.empty());
            auto &r=scene.rounds.front();
            Archive oldSize;
            cameraState(oldSize,r.at);
            oldSize(r.velocity,r.wind,r.owner,r.tracer,r.age);
            cout<<"Full camera record "<<oldSize.data.size()<<" bytes"<<endl;
        }
        scene.hub.openTime=1.75;
        auto encode=[&](Archive &a,Launch &cfg,World &world,Camera &cam,pilot::Scene &s,SpaceFlight &flight,
                        OrbitAtlas &map,sea::Controls &o,double &t){
            launch(a,cfg);snapshot(a,world,*gpu,cam,s,flight,map,o,t,actor);
        };
        c.weather.ground={2,1670,.7f,.4f,.5f,40,-111,80,10};
        c.weather.ground.width=130;
        if(name.empty()){
            Archive legacy;
            launch(legacy,c,1);
            legacy.pos=0;legacy.reading=true;
            Launch prior;
            launch(legacy,prior,1);
            require(!prior.weather.ground.mode && legacy.pos==legacy.data.size());
            Archive previous;
            launch(previous,c,2);
            previous.pos=0;previous.reading=true;
            prior.weather.ground.width=220;
            launch(previous,prior,2);
            require(prior.weather.ground.mode==2 && prior.weather.ground.width==60 && previous.pos==previous.data.size());
        }
        Archive save;
        encode(save,c,w,eye,scene,f,atlas,water,time);commit(file,save);
        if(name=="MustangRange.xml"){
            auto active=move(scene.rounds);
            scene.rounds.clear();
            Archive noRounds;
            encode(noRounds,c,w,eye,scene,f,atlas,water,time);
            scene.rounds=move(active);
            auto bytes=save.data.size()-noRounds.data.size();
            require(bytes==85*scene.rounds.size());
            cout<<scene.rounds.size()<<" rounds saved in "<<bytes<<" bytes"<<endl;
        }
        Archive restore=read(file);
        Launch next;
        launch(restore,next);
        require(next.weather.ground.mode==2 && next.weather.ground.line==1670 && next.weather.ground.radius==80 &&
                next.weather.ground.width==130);
        World fresh;
        Camera view;
        pilot::Scene copy;
        SpaceFlight route;
        OrbitAtlas map;
        sea::Controls ocean;
        ocean.start(next.scenario,next.weather);
        if(!name.empty())copy.init(next,fresh,actor);
        double elapsed=0;
        snapshot(restore,fresh,*gpu,view,copy,route,map,ocean,elapsed,actor);
        if(name=="F14BRange.xml"){
            require(copy.storeHits[0]==1&&copy.storeBursts[0]==2);
            auto &guided=copy.driver()->flights.at(0);
            require(guided.guided && guided.target==copy.drone.id &&
                    (guided.course-scene.driver()->flights.at(0).course).length()<1e-9);
        }
        if(name=="MustangRange.xml"){
            auto &sys=copy.units.at(copy.drone.id).sim->rig->damageSystems;
            require(sys.active && sys.leakRate>0 && sys.temperature>0 && sys.pressure<1 && sys.voltage<1);
        }
        Archive check;
        encode(check,next,fresh,view,copy,route,map,ocean,elapsed);
        auto compare=[&](auto &a,auto &b,string stage){
            if(a.data==b.data)return;
            auto result=mismatch(a.data.begin(),a.data.end(),b.data.begin(),b.data.end());
            throw runtime_error(name+" "+stage+" diverged at byte "+to_string(result.first-a.data.begin()));
        };
        compare(check,save,"restored state");
        if(name.empty()){
            f.step(eye,w,*gpu,time+.02,.02,false);
            route.step(view,fresh,*gpu,elapsed+.02,.02,false);
        }
        advance(scene,w,eye,50);advance(copy,fresh,view,50);
        Archive before,after;
        encode(before,c,w,eye,scene,f,atlas,water,time);
        encode(after,next,fresh,view,copy,route,map,ocean,elapsed);
        compare(before,after,"continuation");
        if(name=="R44"){
            auto pilot=copy.driver();
            auto origin=pilot->origin;
            double hours=copy.hours,ticks=pilot->elapsed;
            pilot::Actions keys;
            keys.fired={"ViewExternal","EnterExitVehicle","AdvanceTime"};
            keys.hours=12;
            copy.update(keys,.04,fresh,view,false,.2,.1,false,true);
            require(copy.driver()==pilot && copy.mode=="External" && copy.hours==hours &&
                    pilot->elapsed==ticks && fleet::delta(origin,pilot->origin).length()==0);
            double yaw=copy.azimuth;
            copy.update({},.04,fresh,view,true,.1,0,false,true);
            require(copy.azimuth!=yaw && pilot->elapsed==ticks);
        }
        cout<<"Resume round trip and continuation passed: "<<(name.empty()?"free camera":name)<<endl;
    }
    // A failed replacement must leave the player's last good checkpoint intact.
    auto good=read(file).data;
    bool rejected=false;
    try{commit(file,Archive{});}catch(const runtime_error &){rejected=true;}
    require(rejected && read(file).data==good);
    {
        fstream damaged(file,ios::in|ios::out|ios::binary);
        damaged.seekp(-1,ios::end);damaged.put(char(good.back()^1));
    }
    rejected=false;
    try{read(file);}catch(const runtime_error &){rejected=true;}
    require(rejected);
    filesystem::resize_file(file,15);
    try{read(file);}catch(const runtime_error &){cout<<"Truncated save rejected"<<endl;return 0;}
    throw runtime_error("Truncated save accepted");
}
}
