if(mode=="--damage-test"){
    auto check=[](bool ok,const char *msg){if(!ok)throw runtime_error(msg);};
    World w;
    pilot::Actor actor;
    actor.load("actors/Actor1.XML");
    {
        Camera ramp;
        ramp.enter(placeIndex("runway"),w,0);
        fleet::Session car("Corvette",ramp,w);
        pilot::Element body;
        body.attrs["type"]="Body";
        auto &part=body.children.emplace_back();
        part.tag="Component";part.attrs={{"Id","shell"},{"Role","Body"}};
        car.damage.bind(fleet::legacy::damageProfile(body,*car.rig,false));
        car.damage.enableMesh(*car.rig);
        fleet::VehicleDamage::Mark m{};
        double first=2;
        check(car.damage.intersect({0,0,3},{0,0,-6},first,m),"Body mesh missed");
        car.damage.strike(m);
        cout<<"Generic vehicle body contact passed"<<endl;
        car.advance(1./60,w);
        check(car.damage.marks.size()==1&&car.damage.components.front().integrity<1,"Generic body damage");
    }
    {
        // No target tags, no occupant and no active weapons. Both parked bodies
        // must still receive swept contacts, with ownership and damage isolated.
        Launch cfg;
        cfg.selectScenario("CarLights.xml");
        pilot::Scene scene;
        scene.init(cfg,w,actor);
        check(scene.units.size()==2&&scene.units[0].parked&&scene.units[1].parked,"Parked vehicle fixture");
        for(auto &unit:scene.units)
            check(!unit.sim->damage.blocks.empty(),"Missing automatic vehicle mesh");
        auto &car=*scene.units[0].sim;
        auto start=car.origin;
        start.alt+=3;
        pilot::Scene::PracticeRound shot{start,{0,0,-720},{},1,false};
        scene.moveRound(shot,w,1./120);
        check(shot.scored&&car.damage.bodyOnly&&car.damage.total()==1&&car.damage.marks.size()==1&&
              car.damage.components.front().integrity<1&&!scene.units[1].sim->damage.total(),
              "Parked exterior contact without a damageReceiver");
        cout<<"Automatic parked vehicle contact passed"<<endl;
    }
    {
        Launch cfg;
        cfg.vehicle="P51";
        cfg.selectLocation(placeIndex("runway"));
        pilot::Scene scene;
        scene.init(cfg,w,actor);
        auto &player=*scene.driver();
        check(!player.damage.bodyOnly&&!player.damage.blocks.empty(),"Standalone player damage model");
        scene.units.push_back({"Parked",make_shared<fleet::Session>(player.type,player.origin,w),true});
        scene.bindVehicleDamage();
        auto &other=scene.units.back().sim->damage;
        check(other.vertices==player.damage.vertices&&other.poses.data()!=player.damage.poses.data(),
              "Damage geometry sharing or pose isolation");
        other.inject(other.components.front().id,1);
        check(other.total()==1&&!player.damage.total(),"Shared component damage");
    }
    for(string scenario:{"MustangFailure.xml","LightningFailure.xml"}){
        Launch cfg;
        cfg.selectScenario(scenario);
        pilot::Scene scene;
        scene.init(cfg,w,actor);
        auto &s=*scene.driver();
        auto &d=s.damage;
        check(scene.drone.id<0&&!d.blocks.empty()&&d.total()==1&&d.marks.empty(),"Player failure binding");
        auto &engine=s.rig->engines.at(d.sides[0].engine);
        double mixture=engine.prop.mixture;
        auto eye=s.origin;
        cout<<scenario<<endl;
        for(int i=0;i<900;i++){
            scene.update({},1./60,w,eye,false,0,0);
            if(i%180==179)cout<<scene.status(w)<<" rpm "<<engine.rpm<<endl;
            if(i==179){
                auto &c=d.components.at(4);
                check(c.heat>0&&c.fluid<1&&c.function>0&&c.function<1&&engine.enabled,"No progressive engine impairment");
                check(engine.prop.mixture==mixture,"Failure changed cockpit mixture");
                check(scene.status(w).find("OIL")!=string::npos,"Missing damage readout");
            }
        }
        check(!engine.enabled&&engine.propHealth==0,"Expected shutdown");
        if(d.twin){
            auto &other=s.rig->engines.at(d.sides[1].engine);
            check(other.enabled&&other.propHealth==1&&d.components.at(5).fluid==1,"Cross-engine damage");
        }
        // A real swept contact on the occupied aircraft. Self-collision stays excluded.
        scene.init(cfg,w,actor);
        auto &player=*scene.driver();
        auto &body=player.vehicle.body;
        auto start=player.origin;
        auto shift=body.attitude.rotate({0,2,3})-body.velocity*(1./120);
        start.translate(shift.x,shift.y);start.alt+=shift.z;
        pilot::Scene::PracticeRound shot{start,body.velocity+body.attitude.rotate({0,0,-720}),{},scene.occupied,false};
        auto enemy=shot;
        check(!scene.moveRound(shot,w,1./120)&&player.damage.marks.empty(),"Self hit");
        // A second vehicle supplies a valid owner and score destination.
        scene.units.push_back({"Source",make_shared<fleet::Session>(player.type,player.origin,w),false});
        enemy.owner=int(scene.units.size())-1;
        int previousHits=player.damage.total();
        scene.moveRound(enemy,w,1./120);
        check(enemy.scored&&player.damage.total()==previousHits+1&&!player.damage.marks.empty(),"Player mesh contact");
        check(player.damage.components[0].integrity<1,"Wrong wing binding");
    }
    for(string name:{"Mustang","Lightning"}){
        Launch cfg;cfg.selectScenario(name+"Breakup.xml");
        pilot::Scene scene;scene.init(cfg,w,actor);
        auto &s=*scene.driver();auto &d=s.damage;
        auto &f=d.surfaces.at(name=="Mustang"?0:1);
        auto &other=d.surfaces.at(name=="Mustang"?1:0);
        auto &a=f.binding;
        double dry=s.vehicle.spec.dry;
        auto inertia=s.vehicle.body.inertia;
        Camera eye=s.origin;
        auto frame=[&]{scene.update({},1./60,w,eye,false,0,0);};
        for(int i=0;i<30;i++)frame();
        check(!f.detached&&s.rig->sections[a.section].travel<.4&&d.pose(a.node).bend>0,"No progressive deformation");
        auto found=find_if(d.blocks.begin(),d.blocks.end(),[&](auto &b){return b.node==a.node;});
        check(found!=d.blocks.end(),"No aileron geometry");
        auto &block=*found;
        auto p=d.pose(a.node);
        bool contact=false;
        dyn::V hit;
        for(unsigned i=block.first;i<block.end&&!contact;i+=3){
            auto v=p.apply(d.point(i)),u=p.apply(d.point(i+1)),t=p.apply(d.point(i+2));
            auto n=(u-v).cross(t-v).unit();
            double first=2;
            fleet::VehicleDamage::Mark m{};
            contact=d.intersect((v+u+t)*(1./3)+n*.01,n*(-.02),first,m)&&m.node==a.node;
            if(contact)hit=m.point;
        }
        check(contact,"Deformed skin missed");
        double initial=f.damage;
        d.strike({a.node,hit,dyn::Z});
        check(f.damage>initial&&other.damage==0&&d.marks.back().node==a.node,"Localized surface damage");
        for(int i=0;i<200&&!f.detached;i++)frame();
        check(f.detached&&!other.detached&&s.rig->nodes[a.node].separated&&d.pose(a.node).separated,"Wrong separation");
        check(s.vehicle.body.velocity.length()>20&&s.vehicle.body.velocity.length()<250,"Parent lost flight continuity");
        auto local=hit-a.center;
        local.z+=s.rig->nodes[a.node].bend*local.x;
        double t=2;
        fleet::VehicleDamage::Mark mark{};
        dyn::V ray{.11,.19,.31};
        check(d.intersect(local-ray,ray*2,t,mark,&f)&&mark.node==a.node,"Free mesh missed");
        check(abs(dry-s.vehicle.spec.dry-a.mass)<1e-6&&s.vehicle.body.inertia.x<inertia.x&&
              s.vehicle.massMoment.y*a.center.y<0,"Mass transfer");
        check(s.rig->sections[a.section].travel==0&&s.rig->sections[other.binding.section].travel==1,"Lost independent travel");
        if(a.panel>=0)check(s.vehicle.spec.panels[a.panel].area==0,"Detached panel produces lift");
        for(int i=0;i<60;i++)frame();
        check(f.body.L.length()>0&&fleet::delta(s.origin,f.location).length()>10&&!f.retired,"No free flight");
        cout<<name<<" separation after "<<f.age<<" s of debris travel, "<<fleet::delta(s.origin,f.location).length()<<" m apart"<<endl;
        f.location.lon=-112.45;f.location.lat=41.1;
        if(name=="Lightning")f.location.enter(placeIndex("runway"),w,19);
        f.location.alt=w.water(f.location.lon,f.location.lat).level+.1;f.body.velocity={0,0,-20};
        frame();
        check(f.retired&&f.water==(name=="Mustang")&&!f.impact,"Debris surface contact");
        using F=fleet::Rig::DamageProfile::Surface;
        for(auto &part:d.surfaces)if(part.binding.role==F::Flap)d.inject(part.binding.id,5);
        frame();
        if(name=="Mustang")check(s.vehicle.spec.panels[0].area>0,"Flap removed main wing");
        auto wing=find_if(d.surfaces.begin(),d.surfaces.end(),[&](auto &x){
            return x.binding.role==F::Wing&&x.binding.center.y*other.binding.center.y>0;
        });
        check(wing!=d.surfaces.end()&&s.rig->nodes[wing->binding.cap].separated,"Missing or exposed rib");
        auto &wpart=wing->binding;
        check(wpart.folds>=0,"Missing cooked wing strips");
        d.inject(wpart.id,2);
        frame();
        auto &tip=s.rig->nodes[wpart.node];
        double early=tip.flex.height(wpart.center.y);
        d.inject(wpart.id,2);
        frame();
        check(early>0&&tip.flex.height(wpart.center.y)>early&&!wing->detached,"Progressive wing flex");
        double edge=tip.pivot.y;
        for(int k=0;k<fleet::Rig::foldCount;k++){
            auto strip=d.pose(wpart.folds+k);
            double next=edge+copysign(fleet::Rig::foldWidth,edge);
            auto adjacent=d.pose(k+1==fleet::Rig::foldCount?wpart.node:wpart.folds+k+1);
            check(abs(strip.flex.height(next)-adjacent.flex.height(next))<1e-7,"Open seam before fracture");
            edge=next;
        }
        int fold=wpart.folds+2;
        auto cluster=find_if(d.blocks.begin(),d.blocks.end(),[&](auto &b){return b.node==fold;});
        check(cluster!=d.blocks.end(),"No buckled skin");
        dyn::V puncture;
        double beforeHit=wing->damage;
        bool pierced=false;
        for(unsigned j=cluster->first;j<cluster->end&&!pierced;j+=3){
            auto skin=d.pose(fold);
            auto x=skin.apply(d.point(j)),y=skin.apply(d.point(j+1)),z=skin.apply(d.point(j+2));
            auto n=(y-x).cross(z-x);
            if(n.length()<1e-8)continue;
            double first=2;
            fleet::VehicleDamage::Mark m{};
            pierced=d.intersect((x+y+z)*(1./3)+n.unit()*.002,n.unit()*(-.004),first,m)&&m.node==fold;
            if(pierced){puncture=m.point;d.strike(m);}
        }
        check(pierced&&wing->damage>beforeHit,"Fold hit missed wing");
        for(int i=0;i<180&&!wing->detached;i++)frame();
        check(wing->detached&&other.detached&&!s.rig->nodes[wing->binding.cap].separated,"Wing assembly release");
        auto impact=d.pose(fold).apply(puncture)-wing->localCenter(*s.rig);
        double travel=2;
        check(d.intersect(impact-ray*.01,ray*.02,travel,mark,&*wing)&&mark.node==fold,"Detached fold missed");
        double cut=s.rig->nodes[wing->binding.node].pivot.y;
        for(auto &c:s.vehicle.spec.contacts)check((c.mount.y-cut)*cut<=0,"Detached tip still contacts ground");
        int i=wing->binding.panel;
        if(i>=0)check(s.vehicle.spec.panels[i].area>0&&s.vehicle.spec.panels[i].area<=s.model.spec.panels[i].area*(1-wing->binding.fraction),"Wing lift");
        else check(s.vehicle.spec.aero.liftArmY*wing->binding.center.y<0,"Lift shift");
        for(auto &part:d.surfaces)if(part.binding.role!=F::Wing)d.inject(part.binding.id,5);
        frame();
        for(auto &part:d.surfaces)if(part.binding.section>=0)
            check(part.detached&&s.rig->sections[part.binding.section].travel==0,"Attached control or door");
    }
#include "tests/vehicles/sweep_damage.inl"
#include "tests/vehicles/jet_damage.inl"
#include "tests/vehicles/wing_lift_test.inl"
    #include "tests/vehicles/system_state.inl"
    #include "tests/vehicles/damage_instruments.inl"
    cout<<"Vehicle damage checks passed"<<endl;
    return 0;
}
