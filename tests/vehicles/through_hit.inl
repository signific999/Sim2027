// Fire the installed guns against the moving range target, without scripted
// faults. Repeat with presentation disabled to catch physics tied to effects.
{
    unsigned liveInternal=0;
    for(string name:{"Mustang","Lightning","F14B","F15D","F16"}){
        Launch cfg;
        cfg.selectScenario(name+"Range.xml");
        auto burst=[&](int detail){
            cfg.effectDetail=detail;
            pilot::Scene scene;
            scene.init(cfg,rangeWorld,pilotActor);
            auto &shooter=*scene.driver();
            auto &damage=scene.targetDamage();
            auto view=shooter.origin;
            input::value[input::GunSafety]=input::value[input::AllGunsTrigger]=1;
            for(int j=0;j<90;j++)scene.update({},1./60,rangeWorld,view,false,0,0);
            input::value[input::GunSafety]=input::value[input::AllGunsTrigger]=0;
            if(detail){
                cout<<name<<" live: "<<shooter.roundsFired<<" fired, "<<damage.total()<<" aircraft hits, "
                    <<scene.penetrations<<" penetrations, "<<scene.exits<<" exits, "
                    <<scene.ricochets<<" ricochets, "<<scene.internalHits<<" internal hits"<<endl;
                liveInternal+=scene.internalHits;
            }
            check(damage.total()>0&&damage.total()<=shooter.rangeHits&&shooter.rangeHits<=shooter.roundsFired&&
                  !damage.marks.empty(),"Live gun burst did not reach target");
            check(scene.exits<=scene.penetrations&&scene.penetrations+scene.ricochets>0,
                  "Live gun burst lost projectile events");
            check(any_of(damage.components.begin(),damage.components.end(),[](auto &c){return c.integrity<1;})||
                  any_of(damage.surfaces.begin(),damage.surfaces.end(),[](auto &f){return f.damage>0;}),
                  "Live gun hits caused no damage");
            return make_tuple(shooter.roundsFired,shooter.rangeHits,damage.total(),scene.penetrations,
                              scene.exits,scene.ricochets,scene.internalHits);
        };
        auto visible=burst(2);
        check(visible==burst(0),"Impact physics changed with effect detail");

        // A second range fixture exercises the installed gun feed against a
        // stationary broadside silhouette. Keep flight controls out of this
        // test, so a course correction cannot mask the interior path.
        {
            pilot::Scene stand;stand.init(cfg,rangeWorld,pilotActor);
            auto &shooter=*stand.driver();
            auto &target=*stand.units.at(stand.drone.id).sim;
            auto attitude=shooter.vehicle.body.attitude;
            target.vehicle.body.attitude=attitude*dyn::Q::rotation(dyn::Y*1.5707963267948966);
            shooter.vehicle.body.velocity=target.vehicle.body.velocity={};
            auto &gun=shooter.rig->guns.front();
            auto displacement=attitude.rotate(gun.muzzle+gun.direction*60);
            target.origin=shooter.origin;
            target.origin.translate(displacement.x,displacement.y);
            target.origin.alt+=displacement.z;
            for(int j=0;j<50;j++)stand.updateGuns(rangeWorld,1./120,j==0,j<32,j<32);
            cout<<name<<" fixture: "<<shooter.roundsFired<<" fired, "<<target.damage.total()
                <<" aircraft hits, "<<stand.penetrations<<" entries, "<<stand.exits<<" exits, "
                <<stand.internalHits<<" internal hits"<<endl;
            check(stand.penetrations>0&&stand.internalHits>0&&stand.internalHits<=stand.penetrations&&
                  stand.exits<=stand.penetrations&&shooter.rangeHits==target.damage.total(),
                  "Installed gun did not reach an internal component");
        }
        // Compare two approaches to the same patch of animated skin. Find
        // a broad triangle in the current frame, including Tomcat sweep.
        for(bool shallow:{false,true}){
            pilot::Scene scene;
            scene.init(cfg,rangeWorld,pilotActor);
            auto &target=*scene.units.at(scene.drone.id).sim;
            auto &damage=target.damage;
            auto &body=target.vehicle.body;
            auto view=scene.driver()->origin;
            scene.update({},1./60,rangeWorld,view,false,0,0);
            auto wing=find_if(damage.surfaces.begin(),damage.surfaces.end(),[](auto &f){
                return f.binding.cap>=0&&f.binding.center.y>0;
            });
            check(wing!=damage.surfaces.end(),"Missing range wing");
            int node=wing->binding.node;
            auto skin=damage.pose(node);
            dyn::V sample;
            double best=0;
            for(auto &block:damage.blocks)if(block.node==node)
                for(unsigned i=block.first;i<block.end;i+=3){
                    auto x=skin.apply(damage.point(i)),y=skin.apply(damage.point(i+1)),z=skin.apply(damage.point(i+2));
                    auto n=(y-x).cross(z-x);
                    if(abs(n.z)<=best)continue;
                    best=abs(n.z);
                    sample=(x+y+z)*(1./3);
                }
            check(best>1e-5,"No wing skin at current sweep");
            // Approach from above so outward direction is independent of
            // winding and of which side supplied the broadest triangle.
            double first=2;
            fleet::VehicleDamage::Mark top{};
            check(damage.intersect(sample+dyn::Z,dyn::Z*(-2.),first,top)&&wing->binding.owns(top.node),
                  "Missing upper skin over wing sample");
            auto upper=damage.pose(top.node);
            auto center=upper.apply(top.point);
            auto normal=upper.normal(top.normal);
            auto out=body.attitude.rotate(normal);
            auto tangent=body.attitude.rotate((dyn::Y-normal*normal.y).unit());
            auto direction=shallow?(tangent-out*.09).unit():out*(-1.);
            constexpr double dt=1./120;
            auto from=body.attitude.rotate(center)-direction*.05-body.velocity*(scene.gunClock+dt);
            Camera start=target.origin;
            start.translate(from.x,from.y);start.alt+=from.z;
            pilot::Scene::PracticeRound shot{start,body.velocity+direction*850,{},scene.occupied,false,!shallow};
            bool spent=scene.moveRound(shot,rangeWorld,dt);
            auto residual=shot.velocity-body.velocity;
            cout<<name<<(shallow?" glancing":" normal")<<" test: "<<scene.penetrations<<" penetrations, "
                <<scene.exits<<" exits, "<<scene.ricochets<<" ricochets, "<<scene.internalHits<<" internal hits"<<endl;
            check(!spent&&residual.length()>0&&residual.length()<850,"Missing residual flight");
            if(shallow){
                check(scene.ricochets==1&&!scene.penetrations&&!scene.exits&&!scene.internalHits&&
                      residual.dot(out)>0,"Glancing hit failed to reflect");
            }else{
                check(scene.penetrations==1&&scene.exits==1&&!scene.ricochets&&
                      residual.dot(out)<0,"Normal hit failed to pass through skin");
            }
            check(wing->damage>0&&damage.total()==1&&scene.driver()->rangeHits==1,
                  "Continuation changed first-hit accounting");
            scene.moveRound(shot,rangeWorld,dt);
            check(scene.driver()->rangeHits==1,"Continuing round scored twice");
        }
    }
    check(liveInternal>0,"No live range burst intercepted an internal component");
}
