for(string jet:{"F14B","F15D"}){
    Launch cfg;
    cfg.selectScenario(jet+"Range.xml");
    cfg.effectDetail=0;
    pilot::Scene scene;
    scene.init(cfg,rangeWorld,pilotActor);
    auto &pilotJet=*scene.driver();
    auto &rig=*pilotJet.rig;
    auto view=pilotJet.origin;
    auto tick=[&](int n=1){
        while(n-->0)scene.update({},1./60,rangeWorld,view,false,0,0);
    };
    auto press=[&](int action,int n=1){
        input::value[action]=1;tick(n);
        input::value[action]=0;tick();
    };
    int ir=scene.storeCount(pilotJet,1),rad=scene.storeCount(pilotJet,2);
    check(ir>0&&rad>0&&rig.radar.has_value(),"Missing stores or radar on lead");
    {
        auto custom=pilotJet.model.options;
        auto &actuator=rig.actuators.at(0);
        custom.inputActions["Auxiliary1"]={"ToggleActuator",actuator.name};
        rig.resolveAuxiliary(custom);
        double saved=actuator.target;
        actuator.target=actuator.shut;
        array<bool,256> keys{};
        pilotJet.accessoryControls(&keys,{true,false});
        check(actuator.target==actuator.open,"Named actuator command failed");
        actuator.target=saved;
        rig.resolveAuxiliary(pilotJet.model.options);
    }
    auto &radar=*rig.radar;
    if(radar.mode!=fleet::Awg9::Standby)radar.command(2);
    // A user can map the legacy radar power key as a named action too.
    auto power=find_if(radar.keys.begin(),radar.keys.end(),[](auto &key){return key.command==2;});
    check(power!=radar.keys.end(),"Missing legacy radar power key");
    auto beforeRevision=radar.revision;
    pilotJet.radarControls([](int action){return action==input::RadarPower;},
        [&](int key){return key==power->vk || (key==VK_SHIFT && power->mod==1);});
    check(radar.mode!=fleet::Awg9::Standby && radar.revision==beforeRevision+1,
          "Legacy and named radar actions toggled twice");
    pilotJet.radarControls([](int action){return action==input::RadarPower;},[](int){return false;});
    double startMass=pilotJet.vehicle.spec.dry;
    auto startInertia=pilotJet.vehicle.body.inertia;
    auto startMoment=pilotJet.vehicle.massMoment;
    press(input::StoreSelect,3);
    check(scene.storeMode==1&&scene.storeTarget==scene.drone.id,"IR sight needs no radar");
    press(input::StoreRelease);
    check(pilotJet.flights.empty(),"Safe release interlock failed");
    press(input::GunSafety);
    check(pilotJet.seekerCue==2,"Infrared lock cue with host radar in standby");
    press(input::PrimaryTrigger,6);
    check(pilotJet.flights.size()==1&&scene.storeCount(pilotJet,1)==ir-1&&
          pilotJet.vehicle.spec.dry<startMass,"IR release or button repeat");
    auto first=pilotJet.flights.front();
    check(!rig.stores[first.station].attached&&!rig.stores[first.station].radar,"Wrong IR store released");
    press(input::SelectRadar);
    press(input::PrimaryTrigger);
    check(scene.storeMode==2&&scene.storeTarget<0&&pilotJet.flights.size()==1,
          "Radar store released without radar lock");
    check(pilotJet.seekerCue==3,"Radar search cue missing");
    input::value[input::RadarPower]=input::value[input::RadarBoresight]=1;
    tick(3);
    input::value[input::RadarPower]=input::value[input::RadarBoresight]=0;
    tick();
    check(radar.locked==scene.drone.id&&scene.storeTarget==radar.locked,"Range radar acquisition failed");
    check(pilotJet.seekerCue==4,"Radar lock cue missing");
    press(input::StoreRelease,6);
    check(pilotJet.flights.size()==2&&scene.storeCount(pilotJet,2)==rad-1&&
          rig.stores[pilotJet.flights.back().station].radar,"Radar release failed");
    auto &a=rig.stores[first.station];
    auto &b=rig.stores[pilotJet.flights.back().station];
    check(abs(pilotJet.vehicle.spec.dry-startMass+a.mass+b.mass)<1e-6 &&
          pilotJet.vehicle.body.inertia.x<startInertia.x &&
          (pilotJet.vehicle.massMoment-startMoment+a.position*a.mass+b.position*b.mass).length()<1e-6,
          "Release did not update aircraft mass properties");
    press(input::StoreSelect);
    tick(24);
    check(scene.storeMode==0&&pilotJet.flights.size()==2&&pilotJet.roundsFired==0&&
          pilotJet.flights[0].age>first.age&&fleet::delta(first.at,pilotJet.flights[0].at).length()>10&&
          pilotJet.flights[1].age>0,"Missile flight or gun isolation failed");
    check(pilotJet.seekerCue==0,"Gun selection left a seeker tone active");
    // Move the live drone across the original sight line after launch.
    // Both stores must respond to its new position even with guns selected.
    auto &target=*scene.units.at(scene.drone.id).sim;
    target.origin.translate(12,0);
    auto start=target.origin;
    auto before=pilotJet.flights;
    tick(42);
    check(fleet::delta(start,target.origin).length()>50&&pilotJet.flights.size()==2,
          "Expected a moving range target and two stores in flight");
    for(size_t i=0;i<before.size();++i){
        auto &f=pilotJet.flights[i];
        auto initial=fleet::delta(before[i].at,start).length();
        auto current=fleet::delta(f.at,target.origin).length();
        check(f.guided&&f.target==scene.drone.id&&current<initial,
              "Guided flight did not close on the moving drone");
        check(f.velocity.x>before[i].velocity.x+.01&&
              f.attitude.rotate(dyn::X).x>before[i].attitude.rotate(dyn::X).x,
              "Store failed to turn toward the displaced drone");
        cout<<rig.stores[f.station].label<<" moving target range "<<initial<<" -> "<<current<<" m"<<endl;
    }
    // Break lock while a track remains visible. Restoring lock must not
    // retroactively take control of the already unguided radar store.
    auto released=pilotJet.flights[1];
    target.origin.translate(-12,0);
    press(input::RadarBreak);
    check(radar.locked<0&&radar.find(scene.drone.id),"Expected unlocked track after break");
    tick(6);
    check(pilotJet.flights.size()==2&&pilotJet.flights[0].guided&&!pilotJet.flights[1].guided,
          "Lost host lock must affect only the radar store");
    press(input::RadarAcquire);
    press(input::RadarAcquire); // A second acquire is not a break request.
    tick(4);
    check(radar.locked==scene.drone.id&&pilotJet.flights.size()==2,"Host failed to reacquire range drone");
    auto &coasting=pilotJet.flights[1];
    check(!coasting.guided&&pilotJet.flights[0].guided&&
          (coasting.attitude.rotate(dyn::X)-released.attitude.rotate(dyn::X)).length()<1e-8&&
          fleet::delta(released.at,coasting.at).length()>10,
          "Unguided store stopped flying or resumed steering after radar lock loss");
    // Verify reacquisition before any of these three stores reaches the
    // drone. A hit would change tracking conditions for all the others.
    press(input::StoreSelect);
    press(input::StoreSelect);
    press(input::StoreRelease);
    check(pilotJet.flights.size()==3&&pilotJet.flights.back().guided&&!pilotJet.flights[1].guided,
          "New radar release did not use restored contact");
    press(input::StoreSelect);
    rig.damageSystems.active=true;
    rig.damageSystems.voltage=0;
    press(input::StoreSelect);
    press(input::StoreRelease);
    check(scene.storeTarget<0&&pilotJet.flights.size()==3&&pilotJet.seekerCue==0,
          "Release or seeker tone without electrical power");
    pilotJet.advanceStores(rangeWorld,31);
    check(pilotJet.flights.empty(),"Expired stores still active");
    cout<<jet<<" moving range, separate IR and radar releases from "<<ir<<" IR and "<<rad<<" radar stations passed"<<endl;
}
// A fresh, undamaged moving target per pass. Compare the exact damage
// state with and without particles, using the real cockpit release path.
for(string jet:{"F14B","F15D","F16"})for(int family:{0,1}){
    if(jet=="F16"&&family)continue;
    vector<double> baseline;
    for(int detail:{0,3}){
        Launch cfg;
        cfg.selectScenario(jet+"Range.xml");
        cfg.effectDetail=detail;
        pilot::Scene test;
        test.init(cfg,rangeWorld,pilotActor);
        auto &lead=*test.driver();
        auto &drone=*test.units.at(test.drone.id).sim;
        auto start=drone.origin,eye=lead.origin;
        auto tick=[&](){test.update({},1./60,rangeWorld,eye,false,0,0);};
        auto press=[&](int action){
            input::value[action]=1;tick();
            input::value[action]=0;tick();
        };
        check(lead.rig->radar.has_value(),"Missing installed range radar");
        int inventory=test.storeCount(lead,family+1);
        check(inventory>0,"Missing installed missile family");
        auto &radar=*lead.rig->radar;
        if(radar.mode!=fleet::Awg9::Standby)radar.command(2);
        press(input::StoreSelect);
        check(test.storeMode==1&&lead.seekerCue==2&&test.storeTarget==test.drone.id,
              "IR sight requires radar or missed moving target");
        if(jet=="F16"){
            check(test.storeCount(lead,2)==0,"Unexpected radar store on IR-only loadout");
            press(input::SelectRadar);
            check(test.storeMode==1,"Direct selection accepted an absent family");
            press(input::StoreSelect);
            check(test.storeMode==0,"Sight selected an absent store family");
            radar.command(2);
            radar.command(14);
            for(int i=0;i<4;++i)tick();
            check(radar.locked==test.drone.id&&radar.find(radar.locked),"F16 radar acquisition failed");
            radar.command(2);
            press(input::StoreSelect);
            check(radar.locked<0&&lead.seekerCue==2,"Standby should clear radar and preserve IR");
        }
        if(family){
            press(input::StoreSelect);
            radar.command(2);
            radar.command(14);
            for(int i=0;i<4;++i)tick();
        }
        check(test.storeMode==family+1&&test.storeTarget==test.drone.id&&lead.seekerCue==(family?4:2),
              "Missing selected seeker indication");
        press(input::GunSafety);
        press(detail ? input::PrimaryTrigger : input::StoreRelease);
        check(!lead.roundsFired,"Missile trigger fired rotary cannon");
        check(test.storeCount(lead,family+1)==inventory-1,"Incorrect inventory after release");
        check(lead.flights.size()==1&&lead.flights.front().target==test.drone.id,
              "Expected one launch at the moving drone");
        check(test.storeSounds.size()==1&&test.storeSounds[0].kind==0&&
              test.storeSounds[0].radar==bool(family),"Missing launch audio event");
        double nearest=1e6;
        for(int i=0;i<360&&!lead.flights.empty();++i){
            auto &f=lead.flights.front();
            if(f.guided)nearest=min(nearest,fleet::delta(f.at,drone.origin).length());
            tick();
        }
        check(!test.storeSounds.empty()&&test.storeSounds.back().kind==1&&
              test.storeSounds.back().radar==bool(family),"Missing explosion audio event");
        auto &d=drone.damage;
        cout<<jet<<" "<<(family?"AIM-7":"AIM-9")<<" moving pass, detail "<<detail
            <<", closest guided sample "<<nearest<<" m, hits "<<test.storeHits[family]
            <<", bursts "<<test.storeBursts[family]<<", damage events "<<d.total()<<endl;
        check(nearest<50&&fleet::delta(start,drone.origin).length()>50,
              "Missing guided approach against moving drone");
        check(lead.flights.empty()&&test.storeHits[family]==1&&test.storeBursts[family]==1&&
              test.storeHits[1-family]==0&&test.storeBursts[1-family]==0,
              "Missile impact failed to retire, count or burst exactly once");
        check(d.total()>0&&!lead.damage.total()&&!lead.roundsFired,"Unexpected missile damage recipient");
        vector<double> result{double(d.total())};
        for(auto &part:d.components)result.push_back(1.-part.integrity);
        for(auto &surface:d.surfaces)result.push_back(surface.damage);
        check(any_of(result.begin()+1,result.end(),[](double v){return v>0;}),
              "Missile scored without damaging any component or surface");
        if(!detail)baseline=result;
        else check(baseline==result,"Effects detail changed missile damage");
        check(test.effects.pool.empty()==(detail==0),"Missile effects detail switch ignored");
        for(int i=0;i<12;++i)tick();
        check(test.storeHits[family]==1&&test.storeBursts[family]==1,"Missile impact repeated");
        if(!detail&&jet=="F14B"){
            // Place an unguided store just above a known dry or wet surface.
            auto spare=find_if(lead.rig->stores.begin(),lead.rig->stores.end(),
                [&](auto &item){return item.attached&&item.radar==bool(family);});
            check(spare!=lead.rig->stores.end()&&lead.releaseStore(int(spare-lead.rig->stores.begin())),
                  "No store for surface test");
            auto &f=lead.flights.front();
            f.at.enter(placeIndex("runway"),rangeWorld,19);
            if(family){f.at.lon=-112.45;f.at.lat=41.1;}
            auto column=rangeWorld.water(f.at.lon,f.at.lat);
            check(column.wet()==bool(family),"Unexpected surface type");
            f.at.alt=column.level+.1;
            f.velocity={0,0,-60};
            tick();
            check(lead.flights.empty()&&test.storeHits[family]==1&&test.storeBursts[family]==2&&
                  test.storeSounds.back().kind==(family?2:1),"Incorrect terrain or water burst");
        }
    }
}
