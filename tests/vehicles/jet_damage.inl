// Fixed wing jets. Both fixtures start with a progressive port wing fault.
for(string name:{"Eagle","Falcon"}){
    Launch cfg;cfg.selectScenario(name+"WingBreakup.xml");
    pilot::Scene scene;scene.init(cfg,w,actor);
    auto &s=*scene.driver();
    auto &d=s.damage;
    auto &nodes=s.rig->nodes;
    auto &panels=s.vehicle.spec.panels;
    auto &base=s.model.spec.panels;
    auto eye=s.origin;
    auto frame=[&]{scene.update({},1./60,w,eye,false,0,0);};
    auto part=[&](string id)->fleet::VehicleDamage::SurfaceState&{
        for(auto &f:d.surfaces)if(f.binding.id==id)return f;
        throw runtime_error(name+" missing structural binding "+id);
    };
    auto &wing=part("leftOuterWing"),&other=part("rightOuterWing");
    auto &a=wing.binding;
    auto &aileron=part("leftAileron");
    int right=other.binding.panel;
    frame();
    check(a.folds>=0&&nodes[a.cap].separated&&nodes[a.node].flex.slope>0&&
          nodes[other.binding.node].flex.slope==0,"Jet wing flex or fracture visibility");
    check(aileron.binding.node==a.aileron&&nodes[a.aileron].flex.slope==nodes[a.node].flex.slope,
          "Aileron did not follow wing");
    auto &loaded=panels[a.panel];
    auto &rest=base[a.panel];
    check(loaded.area<rest.area&&loaded.area>rest.area*(1-a.fraction)&&
          loaded.arm.z>rest.arm.z&&loaded.normal.y<rest.normal.y&&
          abs(loaded.span.dot(loaded.normal))<1e-9,"Bent jet lift plane");
    if(name=="Falcon"){
        check(!a.members.empty()&&aileron.binding.sharedPanel,"Missing Falcon slat or flaperon binding");
        for(auto [piece,source]:a.members)
            check(!nodes[source].separated&&!nodes[piece].separated&&nodes[piece].flex.slope==nodes[a.node].flex.slope,
                  "Outboard slat did not follow wing");
    }
    // An isolated door must not trigger engine or fuselage damage,
    // even when its visible skin overlaps the engine zone.
    auto door=find_if(d.surfaces.begin(),d.surfaces.end(),[](auto &f){
        return f.binding.role==fleet::Rig::DamageProfile::Surface::Door;
    });
    check(door!=d.surfaces.end(),"Missing door");
    auto doorHit=door->binding.center;
    d.strike({door->binding.node,doorHit,dyn::Z});
    double single=door->damage;
    d.strike({door->binding.node,doorHit,dyn::Z});
    check(door->damage>2*single&&d.total()==2&&d.marks.size()==2,"Nearby punctures did not interact");
    for(auto &component:d.components)check(component.integrity==1,"Door disabled unrelated component");
    double dry=s.vehicle.spec.dry;
    for(int i=0;i<180&&!wing.detached;i++)frame();
    check(wing.detached&&aileron.detached&&!other.detached&&!part("rightAileron").detached&&
          !nodes[a.cap].separated&&nodes[a.node].separated,"Wrong jet wing released");
    check(abs(dry-s.vehicle.spec.dry-a.mass-aileron.binding.mass)<1e-6,"Jet wing mass transfer");
    check(aileron.bend()==0&&aileron.releasedFlex.slope>0,"Released aileron changed shape");
    check(!wing.rupture&&any_of(scene.effects.pool.begin(),scene.effects.pool.end(),[](auto &fx){
        return fx.kind==pilot::Effects::SkinChip;
    }),"Missing fracture debris");
    for(auto [piece,source]:a.members)
        check(nodes[piece].separated&&!nodes[source].separated,"Slat split lost inboard section");
    for(int i=0;i<10;i++)frame();
    check(abs(panels[a.panel].area-base[a.panel].area*(1-a.fraction))<1e-6&&
          panels[right].area==base[right].area,"Jet wing lift reduction");
    check(loaded.arm.y>0&&loaded.arm.y<rest.arm.y&&loaded.arm.y<=nodes[a.node].pivot.y+1e-8&&
          (loaded.normal-rest.normal).length()<1e-8,"Residual jet wing lift arm");
    if(name=="Eagle")check(panels[aileron.binding.panel].area==0,"Eagle aileron still lifting");
    d.inject("rightFlap",5);
    d.inject("leftStabilator",5);
    frame();
    check(part("rightFlap").detached&&part("leftStabilator").detached&&!part("rightStabilator").detached&&
          !other.detached&&panels[right].area==base[right].area,"Jet flap or stabilator independence");
    cout<<name<<" wing release and independent control damage passed"<<endl;
}
