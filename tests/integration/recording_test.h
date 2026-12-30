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
    pilot::Actor actor;actor.load("actors/Actor1.XML");
    World world;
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
