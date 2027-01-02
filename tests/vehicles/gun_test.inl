if(mode=="--gun-test"){
    // Tests feed actions directly and must not depend on operator hardware.
    auto savedArmSwitch=input::bindings[input::ArmSwitch];
    input::bindings[input::ArmSwitch]={};
    World rangeWorld;
    pilot::Actor pilotActor;
    pilotActor.load("actors/Actor1.XML");
    Launch rangeConfig;
    rangeConfig.selectScenario("MustangRange.xml");
    pilot::Scene range;
    range.init(rangeConfig,rangeWorld,pilotActor);
    Camera initialEye=range.driver()->origin;
    auto check=[](bool ok,const char *why){if(!ok)throw runtime_error(why);};
    check(range.driver()->rig&&range.driver()->rig->guns.size()==6&&range.panels.size()==3,"Missing range equipment");
    check(range.drone.id==1,"Target missing");
    Camera cleanEye=initialEye;
    auto &clean=*range.units[1].sim;
    for(int j=0;j<1200;j++)range.update({},1./60,rangeWorld,cleanEye,false,0,0);
    cout<<"Unhit altitude "<<clean.origin.alt<<" speed "<<clean.vehicle.body.velocity.length()<<endl;
    check(abs(clean.origin.alt-range.drone.height)<100&&clean.vehicle.body.velocity.length()>65,"Unhit flight unstable");
    range.init(rangeConfig,rangeWorld,pilotActor);
    auto &plane=*range.driver();
    range.units.pop_back(); // Panel-only baseline needs a clear path.
    range.drone={};
    {
        using FX=pilot::Effects;
        auto &fx=range.effects;
        auto has=[&](FX::Kind kind){return any_of(fx.pool.begin(),fx.pool.end(),[&](auto &p){return p.kind==kind;});};
        auto drop=[&](Camera p,bool water){
            fx.pool.clear();fx.anchor=p;
            auto col=rangeWorld.water(p.lon,p.lat);
            check(col.wet()==water,"Unexpected impact fixture surface");
            p.alt=col.level+2;
            pilot::Scene::PracticeRound round{p,{240,0,-480},{},0,false,true};
            check(range.moveRound(round,rangeWorld,1./120),"Missed surface");
            double x=fleet::delta(p,round.at).x;
            check(x>.85&&x<1.15,"Unrefined ground intersection");
            check(has(FX::Ripple)==water&&has(FX::Drop)==water&&has(FX::Scar)!=water,"Surface response");
        };
        Camera lake=plane.origin;lake.lon=-112.45;lake.lat=41.1;
        drop(lake,true);
        check(has(FX::Column)&&has(FX::Foam)&&has(FX::Spray),"Missing water layers");
        auto splash=[&](bool cannon,dyn::V velocity){
            fx.pool.clear();fx.seed=4567;
            fx.surfaceHit(lake,dyn::Z,dyn::Surface::Dirt,true,cannon,0,0,0,velocity);
            check(!fx.pool.empty()&&fx.pool.front().kind==FX::Column,"Missing column");
            return fx.pool.front();
        };
        auto steep=splash(false,{0,0,-500}),large=splash(true,{0,0,-500});
        auto shallow=splash(false,{-500,0,-90});
        check(large.v.z>steep.v.z*1.4&&large.radius>steep.radius&&large.life>steep.life,"Caliber scaling");
        check(shallow.v.x<-.8&&shallow.v.z<steep.v.z*.6&&steep.v.x==0,"Splash direction");
        Camera runway;runway.enter(placeIndex("runway"),rangeWorld,19);
        drop(runway,false);
        fx.pool.clear();
        fx.skinHit(runway,dyn::Z,{0,130,0},true);
        check(has(FX::Glow)&&has(FX::Fragment)&&has(FX::Cloud),"Aircraft impact effects");
        fx.pool.clear();
        fx.surfaceHit(runway,dyn::Z,dyn::Surface::Pavement,false,true,1);
        check(!has(FX::Glow)&&has(FX::Cloud),"Snow-covered pavement");
        fx.pool.clear();
        fx.detail=0;
        fx.surfaceHit(runway,dyn::Z,dyn::Surface::Pavement,false,true);
        check(fx.pool.empty(),"Disabled impact effects");
    }
    simsound::System sound(false);
    simsound::Target voice;
    voice.bank=sound.bankFor(plane);
    voice.x=simsound::capture(plane);
    voice.gain=1;
    simsound::Mixer dry,wet;
    float a[simsound::block*2],b[simsound::block*2];
    dry.mix({voice},a,1);
    voice.roundsFired=6;
    wet.mix({voice},b,1);
    double difference=0;
    for(int j=0;j<simsound::block*2;j++)difference+=abs(a[j]-b[j]);
    check(difference>1,"Missing gunfire in mixer");
    double mass=plane.vehicle.spec.dry;
    range.updateGuns(rangeWorld,.1,false,true);
    check(!plane.roundsFired,"Safety failed");
    range.effects.detail=0;
    auto freeFire=[&](pilot::Scene &flight,int count){
        auto &s=*flight.driver();
        // Run the same named inputs on the Mustang and Lightning, including
        // a switch held safe while the momentary toggle is pressed.
        input::bindings[input::ArmSwitch][0]="k45";
        input::value[input::GunSafety]=input::value[input::PrimaryTrigger]=1;
        flight.updateWeapons(rangeWorld,1./120);
        check(!s.gunsArmed&&!s.roundsFired,"Maintained SAFE did not override toggle");
        input::value[input::GunSafety]=0;
        input::value[input::ArmSwitch]=1;
        flight.updateWeapons(rangeWorld,1./120);
        check(s.gunsArmed&&!s.roundsFired,"Arming fired a held primary trigger");
        input::value[input::PrimaryTrigger]=0;
        flight.updateWeapons(rangeWorld,1./120);
        input::value[input::PrimaryTrigger]=1;
        bool separated=false;
        for(int i=0;i<120;i++){
            flight.updateWeapons(rangeWorld,1./120);
            if(!i)check(s.roundsFired==count,"Guns must start together");
            for(int k=1;k<count;k++)separated|=s.guns[k].fired!=s.guns[0].fired;
        }
        input::value[input::PrimaryTrigger]=input::value[input::ArmSwitch]=0;
        input::bindings[input::ArmSwitch]={};
        check(separated,"Independent guns remained phase locked");
        cout<<count<<" machine guns passed contextual primary and maintained arm checks"<<endl;
    };
    freeFire(range,6);
    cout<<"One second: "<<plane.roundsFired<<" shots, "<<plane.rangeHits<<" hits"<<endl;
    check(plane.roundsFired==72&&plane.rangeHits>0,"Range cadence or panel collision failed");
    for(int i=0;i<6;i++)check(plane.guns[i].fired==12,"Missing gun");
    for(int i=0;i<350;i++)range.updateGuns(rangeWorld,.1,false,true);
    check(plane.roundsFired==1880&&range.rounds.empty(),"Belt depletion or round retirement");
    check(abs(mass-plane.vehicle.spec.dry-1880*.112)<1e-6,"Ammunition mass");
    for(int fps:{120,30,90}){
        pilot::Scene other;
        other.init(rangeConfig,rangeWorld,pilotActor);
        other.units.pop_back();
        other.drone={};
        auto &s=*other.driver();
        // The gun clock interpolates backwards from the end-of-frame pose.
        auto start=s.origin;
        for(int i=0;i<fps;i++){
            auto offset=s.vehicle.body.velocity*((i+1.)/fps);
            s.origin=start;
            s.origin.translate(offset.x,offset.y);
            s.origin.alt+=offset.z;
            other.updateGuns(rangeWorld,1./fps,true,true);
        }
        cout<<fps<<" fps: "<<s.rangeHits<<" hits"<<endl;
        check(s.roundsFired==72&&s.rangeHits==24,"Frame rate changed scoring");
        other.updateGuns(rangeWorld,.1,false,false);
        other.updateGuns(rangeWorld,.1,true,true);
        check(!s.gunsArmed&&s.roundsFired==72,"Safety reset failed");
    }
    pilot::Scene live;
    live.init(rangeConfig,rangeWorld,pilotActor);
    Camera eye=live.driver()->origin;
    input::value[input::GunSafety]=1;
    live.updateWeapons(rangeWorld,1./120);
    input::value[input::GunSafety]=0;
    input::value[input::PrimaryTrigger]=1;
    live.effects.detail=0;
    for(int j=0;j<60;j++)live.update({},1./60,rangeWorld,eye,false,0,0);
    input::value[input::PrimaryTrigger]=0;
    check(live.driver()->roundsFired==72,"Primary trigger must sustain all six guns");
    auto &target=*live.units.at(1).sim;
    cout<<live.status(rangeWorld)<<" altitude "<<target.origin.alt<<endl;
    auto &d=live.targetDamage();
    check(d.total()>0&&count_if(d.marks.begin(),d.marks.end(),[](auto &m){return !m.exit;})==d.total(),"Live burst missed moving aircraft");
    double initialAltitude=target.origin.alt;
    pilot::Scene::AirTarget::Mark mark;
    double t=2;
    check(d.intersect({0,2,3},{0,0,-6},t,mark),"Wing surface missed");
    d.strike(mark);
    target.advance(.02,rangeWorld);
    bool reduced=false;
    for(size_t i=0;i<target.vehicle.spec.panels.size();i++){
        auto &p=target.vehicle.spec.panels[i];
        if(p.arm.y>d.root&&p.area<target.model.spec.panels[i].area)reduced=true;
    }
    check(reduced,"Missing localized panel damage");
    t=2;
    check(d.intersect({2,0,3},{0,0,-6},t,mark),"Engine surface missed");
    for(int j=0;j<5;j++)d.strike(mark);
    live.effects.detail=2;
    for(int j=0;j<240;j++)live.update({},1./60,rangeWorld,eye,false,0,0);
    check(!target.rig->engines.front().enabled&&d.trouble==1,"Engine cutoff failed");
    check(abs(target.origin.alt-initialAltitude)>2,"Damage did not affect flight");
    check(any_of(live.effects.pool.begin(),live.effects.pool.end(),[](auto &p){
        return p.kind==pilot::Effects::Cloud&&p.color.x<.06;
    }),"Missing damage smoke");
    cout<<live.status(rangeWorld)<<" altitude "<<target.origin.alt<<endl;
    rangeConfig.selectScenario("LightningRange.xml");
    double yaw[2]{};
    for(int side=0;side<2;side++){
        pilot::Scene twin;
        twin.init(rangeConfig,rangeWorld,pilotActor);
        auto &air=*twin.driver();
        auto &drone=twin.targetDamage();
        auto &tgt=*twin.units.at(twin.drone.id).sim;
        check(air.rig->guns.size()==5&&drone.twin,"Lightning installation");
        auto tick=[&](int frames){for(int j=0;j<frames;j++)twin.update({},1./60,rangeWorld,eye,false,0,0);};
        tick(300);
        cout<<"Twin clean alt "<<tgt.origin.alt<<" speed "<<tgt.vehicle.body.velocity.length()<<endl;
        check(abs(tgt.origin.alt-twin.drone.height)<20,"Unhit twin failed level flight");
        auto &n=drone.sides[side];
        double first=2;
        check(drone.intersect({1,n.hub.y,3},{0,0,-6},first,mark),"No nacelle skin");
        for(int j=0;j<3;j++)drone.strike(mark,true);
        check(n.hits==3&&drone.total()==3,"Wrong engine hit");
        tick(240);
        auto &dead=tgt.rig->engines[n.engine];
        auto &good=tgt.rig->engines[drone.sides[1-side].engine];
        yaw[side]=tgt.vehicle.body.attitude.rotate(dyn::X).x;
        cout<<twin.status(rangeWorld)<<" thrust "<<dead.force<<" / "<<good.force<<" east "<<yaw[side]<<endl;
        check(!dead.enabled&&good.enabled&&good.force>dead.force,"Independent engine cutoff");
        if(side){
            first=2;
            check(drone.intersect({1,drone.sides[0].hub.y,3},{0,0,-6},first,mark),"Second nacelle");
            for(int j=0;j<3;j++)drone.strike(mark,true);
            tick(240);
            check(!dead.enabled&&!good.enabled,"Second failure did not persist");
            continue;
        }
        simsound::Target report;
        report.bank=sound.bankFor(air);
        report.x=simsound::capture(air);
        report.gain=1;
        simsound::Mixer machine,cannon;
        report.roundsFired=1;
        machine.mix({report},a,1);
        report.roundsFired=0;report.cannonFired=1;
        cannon.mix({report},b,1);
        difference=0;
        for(int j=0;j<simsound::block*2;j++)difference+=abs(a[j]-b[j]);
        check(difference>1,"Cannon audio indistinguishable from machine gun");
        freeFire(twin,4);
        check(air.roundsFired==48&&air.guns[4].fired==0,"MG only");
        input::value[input::GunSafety]=input::value[input::GunTrigger]=0;
        input::value[input::SecondaryTrigger]=1;
        tick(60);
        check(air.roundsFired==58&&air.guns[4].fired==10,"Secondary trigger must fire only the cannon");
        input::value[input::SecondaryTrigger]=0;
        input::value[input::AllGunsTrigger]=1;
        tick(60);
        input::value[input::AllGunsTrigger]=0;
        check(air.roundsFired==116&&air.guns[4].fired==20,"Combined guns");
        for(int j=0;j<4;j++)check(air.guns[j].fired==24,"Wrong MG count");
        for(int j=0;j<140;j++)twin.updateGuns(rangeWorld,.1,false,true,true);
        check(air.guns[4].fired==150&&air.guns[0].fired==192,"Cannon belt failed to stop");
        for(int j=0;j<270;j++)twin.updateGuns(rangeWorld,.1,false,true,true);
        check(air.roundsFired==2150,"Mixed belts did not empty");
    }
    check(yaw[0]*yaw[1]<0,"Expected mirrored yaw after opposing engine failures");
    for(auto [type,load]:vector<pair<string,int>>{{"F14B",675},{"F15D",940},{"F16",500}}){
        cout<<"Rotary test "<<type<<endl;
        rangeConfig.selectScenario(type+"Range.xml");
        pilot::Scene jets;
        jets.init(rangeConfig,rangeWorld,pilotActor);
        auto &lead=*jets.driver();
        auto &d=jets.targetDamage();
        auto &target=*jets.units.at(jets.drone.id).sim;
        check(d.jet&&lead.rig->guns.size()==1&&lead.rig->guns[0].rotary&&
              lead.rig->guns[0].rounds==load&&lead.rig->optic.style,"Missing M61 or HUD");
        eye=lead.origin;
        auto tick=[&](int frames){for(int j=0;j<frames;j++)jets.update({},1./60,rangeWorld,eye,false,0,0);};
        tick(120);
        cout<<"Clean "<<target.origin.alt<<" m "<<target.vehicle.body.velocity.length()<<" m/s"<<endl;
        check(abs(target.origin.alt-jets.drone.height)<100,"Jet did not hold altitude");
        auto &n=d.sides[0];
        double first=2;
        check(d.intersect({n.hub.x+.5,n.hub.y,-4},{0,0,8},first,mark),"Jet surface missed");
        for(int j=0;j<3;j++)d.strike(mark,true);
        check(d.hits[d.Motor]==3&&jets.status(rangeWorld).find("fuselage")==string::npos,
              "Jet engine zone missed or mislabeled");
        tick(210);
        auto &failed=target.rig->engines[n.engine];
        cout<<jets.status(rangeWorld)<<" thrust "<<failed.force<<endl;
        check(!failed.enabled&&abs(failed.force)<1,"Jet engine did not cut out");
        if(d.twin)check(target.rig->engines[d.sides[1].engine].enabled&&
            target.rig->engines[d.sides[1].engine].force>0,"Healthy jet failed");
        auto fire=[&](int frames,bool trigger){for(int j=0;j<frames;j++)
            jets.updateGuns(rangeWorld,1./60,false,trigger);};
        fire(6,true);
        check(!lead.roundsFired,"Rotary safety");
        jets.updateGuns(rangeWorld,1./60,true,true);
        fire(5,true);
        check(lead.roundsFired==2&&lead.guns[0].spin<1,"Rotary acceleration");
        fire(54,true);
        check(lead.roundsFired==90,"Rotary cadence");
        simsound::Target t;
        t.bank=sound.bankFor(lead);t.x=simsound::capture(lead);t.gain=1;
        simsound::Mixer idle,burst;
        idle.mix({t},a,1);
        t.cannonFired=1;t.rotarySpeed=1;
        burst.mix({t},b,1);
        difference=0;
        for(int j=0;j<simsound::block*2;j++)difference+=abs(a[j]-b[j]);
        check(difference>1,"Missing rotary report");
        fire(6,false);
        check(lead.roundsFired==90&&lead.guns[0].spin>0,"Rotary release");
        fire(30,false);
        check(lead.guns[0].spin==0,"Drive still running");
        auto hold=[&](int action,int frames){
            input::value[action]=1;
            while(frames-->0)jets.updateWeapons(rangeWorld,1./60);
            input::value[action]=0;
            jets.updateWeapons(rangeWorld,1./60);
        };
        input::value[input::PrimaryTrigger]=1;
        hold(input::SelectInfrared,10);
        check(jets.storeMode==1&&lead.flights.empty()&&lead.roundsFired==90,
              "Mode change fired a held trigger");
        hold(input::SelectGuns,10);
        check(jets.storeMode==0&&lead.roundsFired==90,"Trigger carried into gun mode");
        input::value[input::PrimaryTrigger]=0;
        jets.updateWeapons(rangeWorld,1./60);
        hold(input::PrimaryTrigger,12);
        check(lead.roundsFired>90,"Fresh primary press did not start the cannon");
        auto priorShots=lead.roundsFired;
        hold(input::SelectInfrared,1);
        hold(input::SecondaryTrigger,12);
        check(lead.roundsFired>priorShots&&lead.flights.empty(),"Cannon override lost in IR mode");
        fire(630,true);
        check(lead.roundsFired==load,"Rotary capacity");
        cout<<type<<" depleted "<<load<<" rounds"<<endl;
    }
    {
        using Damage=fleet::VehicleDamage;
        auto direct=Damage::impactScale({0,0,-850},dyn::Z);
        auto slow=Damage::impactScale({0,0,-425},dyn::Z);
        auto shallow=Damage::impactScale({850,0,0},dyn::Z);
        check(abs(direct-1)<1e-9&&abs(slow-.25)<1e-9&&shallow>0&&shallow<direct&&
              Damage::impactScale({},dyn::Z)==0&&Damage::impactScale({0,0,3000},dyn::Z)==1.4,
              "Gun impact speed or incidence scaling");
    }
    {
        Launch cfg;cfg.selectScenario("LightningRange.xml");
        pilot::Scene scene;scene.init(cfg,rangeWorld,pilotActor);
        auto &d=scene.targetDamage();
        auto &aircraft=*scene.units.at(scene.drone.id).sim;
        d.strike({-1,{},dyn::Z});
        scene.effects.detail=2;
        scene.effects.anchor=aircraft.origin;
        scene.damageSmoke(aircraft,scene.effects,.04);
        check(scene.status(rangeWorld).find("fuselage")!=string::npos&&!scene.effects.pool.empty()&&
              !d.hits[d.Motor],"Fuselage hit feedback missing");
    }
#include "tests/vehicles/internal_hit_test.inl"
#include "tests/vehicles/through_hit.inl"
#include "tests/vehicles/gun_impact.inl"
    #include "tests/vehicles/systems_range.inl"
    #include "tests/vehicles/store_range.inl"
    input::bindings[input::ArmSwitch]=savedArmSwitch;
    cout<<"Practice range passed"<<endl;
    return 0;
}
