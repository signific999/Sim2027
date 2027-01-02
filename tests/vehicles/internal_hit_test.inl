// Isolate the internal segment from the exterior score and mark path.
for(string type:{"Mustang","Lightning","F14B","F15D","F16"}){
    Launch cfg;cfg.selectScenario(type+"Range.xml");
    pilot::Scene scene;scene.init(cfg,rangeWorld,pilotActor);
    auto &d=scene.targetDamage();
    auto internal=[&](int slot,int node=-1){
        for(auto &v:d.internals)if(v.slot==slot&&v.node==node)return v.center;
        throw runtime_error(type+" missing internal volume");
    };
    auto health=[&](int slot){return d.components.at(slot).integrity;};
    check(!d.interceptInternal({},{},true,1)&&
          !d.interceptInternal({0,0,50},{0,0,51},true,1),"Internal hit outside travelled segment");
    int center=d.slotFor(d.Center);
    check(d.interceptInternal({},dyn::Z*.01,false,1)&&health(center)<1,"Center intercept missing");
    for(int i=0;i<(d.twin?2:1);i++){
        int slot=d.slotFor(d.Motor,i);
        auto point=internal(slot);
        double previous=health(center);
        check(health(slot)==1&&d.interceptInternal(point,{},true,1)&&health(slot)<1&&
              health(center)==previous,"Internal interception order or engine side");
    }
    auto part=find_if(d.surfaces.begin(),d.surfaces.end(),[](auto &f){
        return f.binding.cap>=0&&f.binding.center.y>0;
    });
    check(part!=d.surfaces.end(),"Missing wing for internal test");
    int node=part->binding.node;
    auto &target=*scene.units.at(scene.drone.id).sim;
    part->damage=.9;
    part->pose(*target.rig,target.vehicle);
    d.animate(*target.rig);
    auto point=d.pose(node).apply(internal(d.Port,node));
    check(d.interceptInternal(point,point+dyn::Z*.01,true,1)&&health(d.Port)<1&&
          health(d.Starboard)==1&&part->damage==.9,"Internal wing hit ownership");
    part->detached=true;
    part->pose(*target.rig,target.vehicle);
    d.animate(*target.rig);
    check(!d.interceptInternal(point,point+dyn::Z*.01,true,1),"Released internal region remained active");
    check(!d.total()&&d.marks.empty(),"Internal interception duplicated exterior scoring");
}
