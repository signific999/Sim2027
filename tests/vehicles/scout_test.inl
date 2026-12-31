if(mode=="--scout-test"){
    auto base=fleet::startInfo("Raceta");
    auto variant=fleet::startInfo("Raceta/ScoutCarrier.veh");
    if(base.displayName==variant.displayName || base.names!=variant.names ||
       base.environments!=variant.environments || base.ground!=variant.ground ||
       variant.onGround("Fast and Clean") || !variant.onGround("Cold and Dark") ||
       variant.liveries!=base.liveries)
        throw runtime_error("Scout carrier inherited startup metadata");
    for(string name:{"ScoutEarth.xml","ScoutTitan.xml"}){
        Launch cfg;cfg.selectScenario(name);
        pilot::Actor actor;actor.load("actors/Actor1.XML");
        World w(places[cfg.location].body);
        if(w.body==Body::Titan){
            w.native=make_unique<OrbitAtlas>();w.native->id=int(w.body)-3;
            w.native->loadTracks();w.native->site=1;w.native->surface=true;
            w.native->mappedHeight=make_unique<planet::MappedAsset>("data/orbit/Titan1.height");
        }
        pilot::Scene sc;sc.init(cfg,w,actor);Camera camera=sc.units.at(0).sim->origin;
        auto check=[](bool pass,string what){if(!pass)throw runtime_error("Scout "+what);};
        check(sc.roverIndex==1&&sc.transferReady(),"initial attachment");
        auto &h=*sc.units[0].sim,&s=*sc.units[1].sim;auto &c=h.cargo;
        auto mass=h.vehicle.body.mass;
        auto original=h.origin;
        auto power=s.rig->car.powerKW;
        h.origin.planet=w.body==Body::Titan?Body::Earth:Body::Titan;
        h.origin.alt=200000;sc.followCargo();
        check(s.origin.planet==h.origin.planet&&abs(fleet::delta(h.origin,s.origin).length()-2.48)<.01,"transit");
        h.origin=original;sc.followCargo();
        check(abs(s.rig->car.powerKW-power)<.001,"restored drive settings");
        h.layout[0]=fleet::Session::Layout::Wide;h.panelAction({0,1133,318});
        check(h.pages[0]==h.cargoPage,"cargo tab");
        check(sc.scoutPanelHit({2.305,5.2,-2.335},{0,-1,0},1)==1&&sc.scoutPanelHit({2.305,-5.2,-2.665},{0,1,0},-1)==6,"walk up");
        auto tick=[&](int cmd,int frames){
            h.panelAction({0,cmd*200.-100,264});
            check(c.request==cmd,"MFD request");
            for(int i=0;i<frames;++i){
                auto prior=s.origin;
                sc.update(pilot::Actions{},1./60,w,camera,false,0,0);
                check(fleet::delta(prior,s.origin).length()<.055,"discontinuous movement");
                if(i%120==0||i==frames-1)cout<<name<<" "<<c.status<<" "<<c.travel<<" xy "<<c.forward<<" "<<c.port<<" z "<<s.origin.alt-h.origin.alt<<" yaw "<<c.yaw<<" speed "<<c.speed<<" gear "<<s.vehicle.gear<<" charge "<<c.charge<<endl;
            }
        };
        for(int i=0;i<60;i++)sc.update(pilot::Actions{},1./60,w,camera,false,0,0);
        tick(1,320);double z=c.lift;check(z>0&&z<1&&!sc.transferReady(),"deployment");
        tick(5,40);check(z==c.lift,"stop");tick(6,480);
        check(!c.coupled&&c.aboard&&c.travel==11,"release");
        tick(3,175);tick(5,150);check(c.speed<.1&&c.stopped,"remote brake");tick(6,900);check(c.port>7.6&&c.port<8.4&&!c.remote,"roll out");
#include "scout_guidance.inl"
        sc.occupied=sc.viewed=-1;sc.walker=sc.door(s,1);sc.ground(w);
        sc.interact(w,camera);check(sc.occupied==1,"boarding");
        sc.interact(w,camera);check(sc.occupied==-1,"disembark");
        sc.occupied=sc.viewed=0;
        tick(2,2);check(c.target==11,"empty interlock");
        tick(4,1200);check(c.aboard&&!c.remote,"recovery");
        auto energy=s.rig->car.energy;tick(2,720);check(s.rig->car.energy==energy,"charge retained");check(c.secured&&sc.transferReady()&&mass==h.vehicle.body.mass&&sc.units[1].sim.get()==&s,"restow");
#include "cargo_modules.inl"
#include "scout_parking.inl"
    }
#include "cargo_exchange.inl"
    cout<<"Scout test passed"<<endl;return 0;
}
