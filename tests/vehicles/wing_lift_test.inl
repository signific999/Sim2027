// Compare the aggregate and panel paths at identical structural states.
for(string name:{"Lightning","Mustang"}){
    Launch cfg;cfg.selectScenario(name+"WingBreakup.xml");
    pilot::Scene scene;scene.init(cfg,w,actor);
    auto &s=*scene.driver();
    auto &d=s.damage;
    auto &vehicle=s.vehicle;
    auto &base=s.model.spec;
    auto wing=[&](bool port)->fleet::VehicleDamage::SurfaceState&{
        for(auto &f:d.surfaces)if(f.binding.cap>=0&&(f.binding.center.y>0)==port)return f;
        throw runtime_error("Missing wing geometry");
    };
    auto &left=wing(true),&right=wing(false);
    auto apply=[&]{
        left.pose(*s.rig,vehicle);
        right.pose(*s.rig,vehicle);
        d.updateWingLift(*s.rig,vehicle,base);
    };
    left.damage=right.damage=0;
    apply();
    auto &a=vehicle.spec.aero;
    if(base.panels.empty()){
        check(a.liftSlope==base.aero.liftSlope&&a.liftArmY==0,"Intact aggregate wing changed");
        left.damage=.8;
        apply();
        check(a.liftArmY<0&&a.liftSlope<base.aero.liftSlope&&a.induced>base.aero.induced,
              "Bent aggregate wing lift or drag");
        double arm=a.liftArmY;
        left.damage=0;right.damage=.8;
        apply();
        check(abs(a.liftArmY+arm)<1e-8,"Asymmetric aggregate projection");
        right.damage=1;right.detached=true;
        apply();
        double fraction=right.binding.fraction*.5;
        check(abs(a.liftSlope-base.aero.liftSlope*(1-fraction))<1e-8&&
              abs(a.liftArmY*(1-fraction)+fraction*right.binding.center.y)<1e-8,
              "Lost wing first moment");
        left.damage=1;left.detached=true;
        apply();
        check(abs(a.liftArmY)<1e-8&&a.maxLift>0&&isfinite(a.induced),"Bilateral aggregate loss");
    }else{
        auto &rest=base.panels[left.binding.panel];
        auto &p=vehicle.spec.panels[left.binding.panel];
        left.damage=.8;
        apply();
        check(p.arm.y<rest.arm.y&&p.arm.z>rest.arm.z&&p.area<rest.area,"Bent wing centroid");
        d.inject("leftWing",1);
        left.damage=1;left.detached=true;
        apply();apply();
        double remaining=1-left.binding.fraction;
        check(abs(p.area-rest.area*(1-.62*.22)*remaining)<1e-7&&
              abs(p.arm.y*remaining+left.binding.center.y*left.binding.fraction-rest.arm.y)<1e-7,
              "Structural and component damage failed to compose");
    }
    cout<<name<<" wing pressure center checks passed"<<endl;
}
