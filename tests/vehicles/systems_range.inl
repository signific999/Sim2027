// Exercise the installed ammunition and collision path. No injected failures.
{
    unsigned affected=0;
    for(string name:{"Mustang","Lightning","F14B","F15D","F16"}){
        Launch cfg;
        cfg.selectScenario(name+"Range.xml");
        cfg.effectDetail=0;
        {
            pilot::Scene scene;
            scene.init(cfg,rangeWorld,pilotActor);
            auto &target=*scene.units.at(scene.drone.id).sim;
            auto view=scene.driver()->origin;
            input::value[input::GunSafety]=input::value[input::AllGunsTrigger]=1;
            for(int j=0;j<90;j++)scene.update({},1./60,rangeWorld,view,false,0,0);
            input::value[input::GunSafety]=input::value[input::AllGunsTrigger]=0;
            auto &sys=target.rig->damageSystems;
            cout<<name<<" moving target, "<<target.damage.total()<<" hits, fuel/hyd/elec/cooling";
            for(double v:sys.damage)cout<<" "<<v;
            cout<<endl;
            check(target.damage.total()>0&&!scene.driver()->rig->damageSystems.active,
                  "Range burst missed or damaged the firing aircraft systems");
            affected+=sys.active;
        }
        // The moving drone can expose only controls. Repeat on isolated,
        // stationary fixtures using the simulator's abstract volume bindings.
        array<bool,4> reached{};
        // Isolate flight response from existing engine and structural damage.
        auto flight=[&](int fault){
            pilot::Scene trial;
            trial.init(cfg,rangeWorld,pilotActor);
            auto &sim=*trial.driver();
            auto &sys=sim.rig->damageSystems;
            if(fault>=0){
                sys.hit(fault,1);
                double fuel=1000;
                sys.step(90,100,1,fuel);
            }
            sim.u.roll=.55;
            sim.u.throttle=.95;
            for(int i=0;i<45;i++)sim.advance(1./60,rangeWorld);
            return sim.vehicle.body;
        };
        auto healthy=flight(-1);
        auto lowPressure=flight(1);
        check((healthy.L-lowPressure.L).length()>1e-5,"Hydraulic damage had no effect on rotation");
        for(int fault:{2,3}){
            auto impaired=flight(fault);
            check(impaired.velocity.length()<healthy.velocity.length(),
                  "Bus or cooling failure did not reduce speed under power");
        }
        for(bool engine:{false,true}){
            pilot::Scene stand;
            stand.init(cfg,rangeWorld,pilotActor);
            auto &shooter=*stand.driver();
            auto &target=*stand.units.at(stand.drone.id).sim;
            auto &d=target.damage;
            int slot=d.slotFor(engine?d.Motor:d.Center);
            auto proxy=find_if(d.internals.begin(),d.internals.end(),[&](auto &v){return v.slot==slot;});
            check(proxy!=d.internals.end(),"Range system fixture missing internal volume");
            if(proxy==d.internals.end())continue;
            auto attitude=shooter.vehicle.body.attitude;
            auto &body=target.vehicle.body;
            auto original=body.attitude;
            auto velocity=body.velocity;
            body.attitude=attitude*dyn::Q::rotation(dyn::Y*1.5707963267948966);
            shooter.vehicle.body.velocity=body.velocity={};
            auto &gun=shooter.rig->guns.front();
            auto displacement=attitude.rotate(gun.muzzle+gun.direction*60)-body.attitude.rotate(proxy->center);
            target.origin=shooter.origin;
            target.origin.translate(displacement.x,displacement.y);
            target.origin.alt+=displacement.z;
            for(int j=0;j<50;j++)stand.updateGuns(rangeWorld,1./120,j==0,j<32,j<32);
            auto &sys=target.rig->damageSystems;
            cout<<name<<(engine?" motor":" center")<<" fixture, "<<d.total()<<" hits, fuel/hyd/elec/cooling";
            for(int k=0;k<4;k++){
                double v=sys.damage[k];
                cout<<" "<<v;
                check(v>=0&&v<=1,"Unbounded system damage");
                if(v>0)reached[k]=true;
            }
            cout<<endl;
            check(sys.active&&d.total()>0&&shooter.rangeHits==d.total(),
                  "Fixture burst lost damage or counted secondary damage as extra hits");
            body.attitude=original;
            body.velocity=velocity;
            for(int j=0;j<60;j++)target.advance(1./60,rangeWorld);
            cout<<"  leak/pressure/voltage/temperature "<<sys.leakRate<<" "<<sys.pressure
                <<" "<<sys.voltage<<" "<<sys.temperature<<endl;
            check(sys.temperature>=0&&sys.temperature<=1&&sys.leakRate>=0&&std::isfinite(sys.leakRate)
                  &&sys.pressure>=0&&sys.pressure<=1&&sys.voltage>=0&&sys.voltage<=1,
                  "Invalid system state after live gunfire");
            check((sys.damage[1]==0||sys.pressure<1)&&(sys.damage[2]==0||sys.voltage<1),
                  "Damaged reserves did not decay under flight dynamics");
            bool fuelLeft=any_of(target.rig->engines.begin(),target.rig->engines.end(),
                                 [](auto &e){return e.pounds>0;});
            check(!fuelLeft||sys.damage[0]==0||sys.leakRate>0,"Damaged fuel supply did not leak");
            // A stopped engine need not heat up. Replay only the thermal
            // response with a known load, retaining the actual burst damage.
            auto loaded=sys;
            double supply=100;
            loaded.step(1.,0.,1.,supply);
            check(sys.damage[3]==0||loaded.temperature>sys.temperature,
                  "Cooling damage did not raise temperature under load");
        }
        check(all_of(reached.begin(),reached.end(),[](bool v){return v;}),
              "Installed gun bursts did not reach all four target systems");
    }
    check(affected>0,"Moving range gunfire never damaged a target system");
}
