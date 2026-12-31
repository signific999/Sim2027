{
    Launch cfg;cfg.selectScenario("CargoExchange.xml");
    pilot::Actor actor;actor.load("actors/Actor1.XML");
    World w;pilot::Scene sc;sc.init(cfg,w,actor);
    auto check=[](bool value,string label){if(!value)throw runtime_error("Exchange "+label);};
    auto host=sc.units.at(0).sim;auto rover=sc.units.at(sc.roverIndex).sim;
    auto &h=*host;auto &c=h.cargo;Camera eye=h.origin;
    auto mass=h.vehicle.body.mass;auto power=rover->rig->car.energy;
    auto initial=h.origin;auto other=sc.standby->cargo.site;
    check(!c.installed&&sc.standby->cargo.installed&&sc.units.size()==2,"initial freight");
    auto frames=[&](int n){
        for(int i=0;i<n;i++)sc.update(pilot::Actions{},1./60,w,eye,false,0,0);
    };
    h.layout[0]=fleet::Session::Layout::Wide;
    h.panelAction({0,1133,318});
    auto touch=[&](){h.panelAction({0,1010,54});frames(1);};
    for(int turn=0;turn<2;turn++){
        touch();touch();frames(180);
        check(c.detached&&h.vehicle.body.mass<mass&&!sc.transferReady(),"unloaded");
        auto at=turn?initial:other;
        auto parked=rover->origin;
        h.panelAction({0,600,264});frames(1);
        check(c.installed==(turn==0)&&c.detached&&!c.confirm,"target");
        check(sc.standby->rig->mountPod.only&&!h.rig->mountPod.only,"mesh selection");
        // Set up the return hover, then exercise the continuous guided pickup.
        h.origin=at;h.origin.alt+=6;h.origin.translate(3,1);
        h.clearanceM=6;h.vehicle.body.velocity={};
        check(fleet::delta(parked,rover->origin).length()<.01,"parked Scout");
        touch();touch();frames(660);
        check(!c.detached&&!c.changing&&fleet::delta(at,h.origin).length()<.1,"attached");
        check(sc.units[0].sim==host&&sc.units[1].sim==rover&&rover->rig->car.energy==power,"identity and charge");
        check(abs(h.vehicle.body.mass-mass-(turn?0:2550))<.01,"mass");
    }
    cout<<"Freight to Scout and back passed"<<endl;
}