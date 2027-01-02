#pragma once
namespace recording {
inline int test(){
    auto path=filesystem::temp_directory_path()/("SimRecording-"+to_string(GetCurrentProcessId())+".simrec");
    struct Cleanup {
        filesystem::path path;
        ~Cleanup(){error_code ec;filesystem::remove(path,ec);}
    } cleanup{path};
    Tape t;
    t.start(path.c_str());
    for(int k=0;k<5;k++){
        t.frame.time=k*.25;
        t.frame.units.resize(300);
        for(int i=0;i<300;++i){
            auto &u=t.frame.units[i];u.id=to_string(i);u.alt=i+k;
        }
        t.append();
    }
    t.open(path.c_str());
    check(t.index.size()==5 && t.frame.units.size()==300);
    t.rate=4;t.tick(.125);check(t.current==2 && t.frame.units.back().alt==301);
    t.rate=-1;t.tick(.25);check(t.current==1);
    t.rate=0;t.tick(9);check(t.current==1);
    t.seek(10);check(t.current==4);t.seek(-1);check(t.current==0);
    t.loop=true;t.markIn=.25;t.markOut=.75;t.seek(.5);
    t.rate=1;t.tick(.375);check(t.cursor==.375);
    t.rate=-1;t.tick(.25);check(t.cursor==.625);
    t.close();
    {
        fstream f(path,ios::in|ios::out|ios::binary);
        f.seekp(-1,ios::end);f.put('!');
    }
    t.open(path.c_str());
    bool rejected=false;
    try{t.seek(1);}catch(const runtime_error &){rejected=true;}
    check(rejected);
    cout<<"Recording transport, 300 units and corruption checks passed"<<endl;
    t.close();
    {
        Launch setup;
        setup.selectScenario("PilotChallenge.xml");
        World w;
        pilot::Scene race;
        race.init(setup,w,pilot::Actor{});
        auto &west=*race.units.at(0).sim->expert;
        auto &east=*race.units.at(1).sim->expert;
        t.start(path.c_str());
        auto take=[&](double time){
            race.courseTime=time;
            t.frame.capture(race,time,race.hours,time);
            t.append();
        };
        take(0);
        west.mind->skill=fleet::PilotMind::Separate;
        take(.2);
        west.score.cross(1.5,-.25);
        east.score.cross(-5,1);
        take(10);
        take(120);
        t.open(path.c_str());
        check(t.events.size()==3 && t.index[1].events==16 && t.index[2].events==8 && t.index[3].events==32);
        auto view=t.frame.display();
        t.seek(120);t.frame.apply(*view);
        check(view->recordedStandings.find("Winner West")!=string::npos);
        check(t.frame.competition->card.score[0].points==98);
        t.seek(.2);t.frame.apply(*view);
        check(t.frame.competition->pilots[0].skill==fleet::PilotMind::Separate &&
              view->recordedStandings.find("Winner")==string::npos);
        t.seek(0);
        check(t.frame.competition->pilots[0].skill==fleet::PilotMind::Route);
        t.close();
        Panel review;
        review.open(path.c_str());
        review.create(nullptr,false,true);
        auto click=[&](int button){
            SendMessage(GetDlgItem(review.window,button),BM_CLICK,0,0);
            review.update(0);
        };
        auto shows=[](HWND control,const char *expected){
            char line[512]{};
            GetWindowTextA(control,line,sizeof line);
            return strstr(line,expected)!=nullptr;
        };
        click(23);
        check(shows(review.landing,"Separate") && shows(review.profileLine,"Decision") && shows(review.detail,"closure"));
        click(19);
        check(shows(review.landing,"East"));
        click(14);
        check(shows(review.standings,"Winner West") && shows(review.profileLine,"Finish"));
        click(22);
        check(shows(review.profileLine,"Gate") && !shows(review.standings,"Winner"));
        review.finish();
        cout<<"Competition decision, simultaneous gates, timeout, scoring and rewind passed"<<endl;
    }
    pilot::Actor actor;actor.load("actors/Actor1.XML");
    World world;
    {
        Launch test;test.selectScenario("F14BRange.xml");
        pilot::Scene flight;flight.init(test,world,actor);
        auto &lead=*flight.driver();
        Frame loaded,released;
        loaded.capture(flight,0,flight.hours,0);
        lead.gunsArmed=true;
        check(lead.releaseStore(0));
        lead.advanceStores(world,.5);
        auto &source=lead.flights.front();
        source.target=flight.drone.id;
        source.guided=true;
        source.course=dyn::Z;
        released.capture(flight,.5,flight.hours,0);
        auto view=released.display();
        auto &jet=*view->units.at(flight.occupied).sim;
        check(jet.flights.size()==1&&!jet.rig->stores.front().attached);
        check(jet.flights[0].guided && jet.flights[0].target==flight.drone.id &&
              jet.flights[0].course.z==1);
        // Rewind directly onto an old frame with the same number of stores.
        // The reused element must lose all guidance from the newer frame.
        auto previous=released;
        auto &bytes=previous.units.at(flight.occupied).payload.data;
        bytes.resize(bytes.size()-sizeof(int)-sizeof(bool)-3*sizeof(double));
        previous.apply(*view);
        check(!jet.flights[0].guided && jet.flights[0].target==-1 &&
              (jet.flights[0].course-source.attitude.rotate(dyn::X)).length()<1e-9);
        loaded.apply(*view);
        check(jet.flights.empty()&&jet.rig->stores.front().attached);
        released.apply(*view);
        check(jet.flights.size()==1&&fleet::delta(jet.flights[0].at,lead.flights[0].at).length()<.001);
        check(jet.flights[0].guided && jet.flights[0].target==flight.drone.id &&
              jet.flights[0].course.z==1);
    }
    for(string scenario:{"MustangBreakup.xml","MustangWingBreakup.xml"}){
        Launch test;test.selectScenario(scenario);
        pilot::Scene flight;flight.init(test,world,actor);
        auto eye=flight.driver()->origin;
        Frame before,after;
        before.capture(flight,0,flight.hours,0);
        for(int i=0;i<180;i++)flight.update({},1./60,world,eye,false,0,0);
        auto &source=*flight.units.front().sim;
        for(int i=0;i<4;++i)source.rig->damageSystems.hit(i,.5);
        source.rig->stepDamageSystems(5,80,.9,source.vehicle.fuel);
        after.capture(flight,3,flight.hours,0);
        auto view=after.display();
        auto &s=*view->units.front().sim;
        auto &sys=s.rig->damageSystems;
        check(sys.active && sys.temperature>0 && sys.pressure<1 && sys.voltage<1);
        auto &f=s.damage.surfaces.at(0);
        check(f.detached&&s.rig->nodes[f.binding.node].separated);
        auto position=f.location;
        before.apply(*view);
        check(!sys.active && sys.pressure==1 && sys.voltage==1 && sys.temperature==0 && sys.leakRate==0);
        check(!f.detached&&!s.rig->nodes[f.binding.node].separated);
        after.apply(*view);
        check(sys.active && sys.damage==source.rig->damageSystems.damage &&
              sys.leakRate==source.rig->damageSystems.leakRate);
        check(f.detached&&fleet::delta(position,f.location).length()<.001);
        if(scenario=="MustangWingBreakup.xml"){
            auto &parts=s.damage.surfaces;
            auto wing=find_if(parts.begin(),parts.end(),[](auto &part){return part.binding.cap>=0&&part.detached;});
            check(wing!=parts.end()&&!s.rig->nodes[wing->binding.cap].separated);
            before.apply(*view);
            check(!wing->detached&&s.rig->nodes[wing->binding.cap].separated);
        }
        cout<<scenario<<" release and rewind passed"<<endl;
    }
    Launch cfg;cfg.selectScenario("TrumanRecovery.xml");
    pilot::Scene scene;scene.init(cfg,world,actor);
    check(scene.units.size()==2);
    Camera eye=scene.driver()->origin;
    t.start(path.c_str());
    vector<unsigned> hashes;
    auto hash=[&](Frame &f){Archive a;f.encode(a);return checksum(a.data);};
    for(int i=0;i<=400;i++){
        if(i){world.waterTime+=.02;scene.update({},.02,world,eye,false,0,0);}
        t.frame.capture(scene,i*.02,scene.hours,world.waterTime);
        hashes.push_back(hash(t.frame));t.append();
    }
    t.open(path.c_str());
    auto preview=t.frame.display();
    Panel panel;panel.open(path.c_str());panel.create(nullptr,false,true);
    check(panel.window && panel.slider && panel.detail && panel.seconds);
    auto click=[&](int id){
        SendMessage(GetDlgItem(panel.window,id),BM_CLICK,0,0);
        panel.update(0,&scene);
    };
    click(10);panel.update(.25);check(panel.cursor==.25);
    click(7);panel.update(1);check(panel.cursor==.25);
    SendMessage(panel.slider,TBM_SETPOS,TRUE,50000);
    SendMessage(panel.window,WM_HSCROLL,TB_ENDTRACK,LPARAM(panel.slider));panel.update(0);
    check(panel.cursor==4);
    double light=0;
    scene.azimuth=.31;click(26);scene.azimuth=.9;click(27);panel.direct(scene,light);check(scene.azimuth==.31);
    click(25);panel.direct(scene,light);check(scene.azimuth==panel.frame.original.azimuth);
    click(23);check(panel.cursor>4);
    panel.finish();
    cout<<"Transport window, slider, event and camera checks passed"<<endl;
    check(t.frame.units.at(1).approach && !t.events.empty());
    for(size_t event:t.events)cout<<"Event "<<t.index[event].events<<" at "<<t.index[event].time<<" s"<<endl;
    for(int i:{400,0,153,210,280,15,399}){
        t.seek(i*.02);t.frame.apply(scene);t.frame.apply(*preview);t.frame.original.show(scene);
        Frame restored;restored.capture(scene,t.frame.time,t.frame.hour,t.frame.water);
        check(hash(restored)==hashes[i]);
        scene.update({},.025,world,eye,false,0,0,true);
        restored.capture(scene,t.frame.time,t.frame.hour,t.frame.water);
        check(hash(restored)==hashes[i]);
    }
    cout<<"Recording carrier and aircraft round trip passed, "<<t.index.size()<<" frames, "
        <<filesystem::file_size(path)<<" bytes"<<endl;
    for(auto id:{"F16","P51","R44","ArmoredCar/ArmoredCarEV.veh"}){
        cfg.scenario.clear();cfg.vehicle=id;cfg.location=placeIndex("runway");
        scene.init(cfg,world,actor);
        auto &unit=scene.units.front();
        unit.parked=true;
        Frame sample;sample.capture(scene,0,scene.hours,0);
        auto copy=sample.display();
        Frame restored;restored.capture(*copy,0,scene.hours,0);
        check(copy->units.front().parked && restored.units.front().payload.data==sample.units.front().payload.data);
        cout<<id<<" parked state and preview passed"<<endl;
    }
    return 0;
}
}
