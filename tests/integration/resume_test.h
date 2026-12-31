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
inline int test(){
    launcherTest();
    auto file=filesystem::temp_directory_path()/("SimResume-"+to_string(GetCurrentProcessId())+".simstate");
    struct Cleanup {filesystem::path p;~Cleanup(){error_code ec;filesystem::remove(p,ec);}} cleanup{file};
    auto gpu=make_unique<GPU>();
    pilot::Actor actor;actor.load("actors/Actor1.XML");
    for(string name:{"","TrumanRecovery.xml","TrumanLaunch.xml","CarLights.xml","R44","Raceta"}){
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
        if(name=="TrumanLaunch.xml")require(scene.driver()->rail>=0);
        if(name=="TrumanRecovery.xml")require(scene.driver()->wire>=0);
        scene.hub.openTime=1.75;
        auto encode=[&](Archive &a,Launch &cfg,World &world,Camera &cam,pilot::Scene &s,SpaceFlight &flight,
                        OrbitAtlas &map,sea::Controls &o,double &t){
            launch(a,cfg);snapshot(a,world,*gpu,cam,s,flight,map,o,t,actor);
        };
        Archive save;
        encode(save,c,w,eye,scene,f,atlas,water,time);commit(file,save);
        Archive restore=read(file);
        Launch next;
        launch(restore,next);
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
        Archive check;
        encode(check,next,fresh,view,copy,route,map,ocean,elapsed);
        require(check.data==save.data);
        if(name.empty()){
            f.step(eye,w,*gpu,time+.02,.02,false);
            route.step(view,fresh,*gpu,elapsed+.02,.02,false);
        }
        advance(scene,w,eye,50);advance(copy,fresh,view,50);
        Archive before,after;
        encode(before,c,w,eye,scene,f,atlas,water,time);
        encode(after,next,fresh,view,copy,route,map,ocean,elapsed);
        require(before.data==after.data);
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
