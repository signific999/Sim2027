// Use identical short trajectories for both projectile classes. Select a
// broad skin triangle once, then track that same patch through deformation,
// sweep, release and free flight. All scoring must come from moveRound.
for(string type:{"Mustang","Lightning","F14B","F15D","F16"}){
    int count[2]{};
    double firstHit[2]{};
    for(int cannon=0;cannon<2;cannon++){
        Launch cfg;
        cfg.selectScenario(type+"Range.xml");
        cfg.effectDetail=0;
        pilot::Scene test;
        test.init(cfg,rangeWorld,pilotActor);
        auto &owner=*test.driver();
        auto &target=*test.units.at(test.drone.id).sim;
        auto &damage=target.damage;
        auto camera=owner.origin;
        auto advance=[&]{test.update({},1./60,rangeWorld,camera,false,0,0);};
        advance();
        auto wing=[&](bool port)->fleet::VehicleDamage::SurfaceState&{
            for(auto &part:damage.surfaces)
                if(part.binding.cap>=0&&(part.binding.center.y>0)==port)return part;
            throw runtime_error(type+" range has no wing structure");
        };
        auto &part=wing(true),&other=wing(false);
        int node=part.binding.node;
        double best=0;
        unsigned triangle=0;
        for(auto &block:damage.blocks)if(block.node==node)
            for(unsigned i=block.first;i<block.end;i+=3){
                auto a=damage.point(i),b=damage.point(i+1),c=damage.point(i+2);
                double footprint=abs((b-a).cross(c-a).z);
                if(footprint>best){best=footprint;triangle=i;}
            }
        check(best>1e-5,"Missing outer wing target skin");
        auto fire=[&]{
            auto pose=part.detached?damage.fragmentPose(part,node):damage.pose(node);
            auto &body=part.detached?part.body:target.vehicle.body;
            auto at=part.detached?part.location:target.origin;
            auto a=pose.apply(damage.point(triangle)),b=pose.apply(damage.point(triangle+1)),
                 c=pose.apply(damage.point(triangle+2));
            auto center=(a+b+c)*(1./3);
            auto normal=(b-a).cross(c-a).unit();
            // The scene stores end-of-step transforms. Launch in the moving
            // frame just above the skin at the start of this substep.
            constexpr double dt=1./2400;
            auto from=body.attitude.rotate(center+normal*.04)-body.velocity*(test.gunClock+dt);
            at.translate(from.x,from.y);
            at.alt+=from.z;
            pilot::Scene::PracticeRound shot{at,body.velocity-body.attitude.rotate(normal)*850,
                                             {},test.occupied,false,cannon!=0};
            auto particles=test.effects.pool.size();
            bool spent=test.moveRound(shot,rangeWorld,dt);
            check(part.detached?spent:shot.scored,"Round crossed wing without impact");
            check(!test.effects.detail&&test.effects.pool.size()==particles,"Disabled impact effects emitted");
        };
        while(!part.detached&&count[cannon]<40){
            fire();
            int hits=++count[cannon];
            check(owner.rangeHits==hits&&damage.total()==hits&&damage.hits[damage.Port]==hits&&
                  damage.cannonHits[damage.Port]==hits*cannon&&damage.marks.size()==size_t(hits)+test.exits&&
                  part.binding.owns(find_if(damage.marks.rbegin(),damage.marks.rend(),[](auto &m){return !m.exit;})->node),"Range impact scoring or wing ownership");
            if(hits==1)firstHit[cannon]=part.damage;
            advance();
            if(hits==1)check(!part.detached&&damage.pose(node).flex.slope>0,"First hit did not flex wing");
            check(other.damage==0&&!other.detached&&damage.pose(other.binding.node).flex.slope==0,
                  "Wing impact crossed sides");
        }
        check(part.detached&&damage.pose(node).separated,"Repeated range impacts did not sever wing");
        for(int i=0;i<45;i++)advance();
        check(!part.retired&&fleet::delta(part.location,target.origin).length()>2,"Wing debris failed to diverge");
        fire();
        check(owner.rangeHits==count[cannon]&&damage.total()==count[cannon]&&
              damage.marks.size()==size_t(count[cannon])+test.exits,"Detached skin counted as another aircraft hit");
    }
    check(firstHit[1]>firstHit[0]&&count[1]<count[0],"Projectile classes caused identical structural loss");
    cout<<type<<" range impacts to separation: .50 "<<count[0]<<", 20 mm "<<count[1]<<endl;
}
