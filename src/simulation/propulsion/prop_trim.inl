// Align the extreme axles with level ground before suspension settles.
double groundPose(Vehicle &v){
    auto &w=v.spec.wheels;
    if(w.empty())return 0;
    auto [aft,front]=minmax_element(w.begin(),w.end(),[](auto &a,auto &b){return a.mount.x<b.mount.x;});
    V delta=front->mount-aft->mount;
    if(delta.x>.1){
        double angle=asin(clamp((front->radius-aft->radius)/hypot(delta.x,delta.z),-1.,1.))-atan2(delta.z,delta.x);
        v.body.attitude=v.body.attitude*Q::rotation(Y*(-angle));
    }
    double height=0;
    for(auto &wheel:w)height=max(height,wheel.radius-v.body.attitude.rotate(wheel.mount).z);
    return height;
}
// Balance thrust at the entry airspeed, then find the throttle that sustains
// that blade angle. Probe a copy so trim never burns fuel or imparts an impulse.
V propTrim;
double trimResidual=0;
double trimPanels(Vehicle &,const Camera &,const Environment &);
double trimProps(Vehicle &v,const Camera &origin,const Environment &env){
    if(!v.spec.panels.empty())return trimPanels(v,origin,env);
    auto &s=v.spec;
    auto &a=s.aero;
    V airflow=v.body.velocity-env.wind;
    double qS=.5*env.atmosphere().density*airflow.dot(airflow)*s.area;
    double drag=qS*(a.drag+a.induced*a.zeroLift*a.zeroLift);
    Controls u{};
    evaluate(u,v,origin,env,0);
    for(auto &e:engines)for(auto &d:e.prop.disks)
        if(e.enabled&&d.governor>=0)e.rpm=lerp(d.minRPM,e.maxRPM,d.lever);
    double lo=0,hi=1;
    for(int k=0;k<24;k++){
        double setting=.5*(lo+hi);
        for(auto &e:engines)for(auto &d:e.prop.disks)if(d.governor>=0)
            d.pitch=lerp(d.low,d.high,setting);
        for(int j=0;j<12;j++){
            Vehicle trial=v;
            for(auto &e:engines)if(!e.prop.disks.empty()){
                auto copy=e;
                propPower(copy,trial,env,.05);
                for(size_t n=0;n<e.prop.disks.size();n++)
                    e.prop.disks[n].inflow=copy.prop.disks[n].inflow;
            }
        }
        power(v,env,0);
        if(v.externalThrust<drag)lo=setting;else hi=setting;
    }
    lo=0;hi=1;
    for(int k=0;k<20;k++){
        u.throttle=.5*(lo+hi);
        evaluate(u,v,origin,env,0);
        Vehicle trial=v;
        double change=0;
        for(auto &e:engines)if(!e.prop.disks.empty()){
            auto copy=e;
            propPower(copy,trial,env,step);
            change+=copy.rpm-e.rpm;
        }
        if(change<0)lo=u.throttle;else hi=u.throttle;
        V m=v.body.attitude.inverse().rotate(trial.body.torque)*(1/max(1.,qS*s.span));
        propTrim={-m.x/a.authority.x,m.y/a.authority.y,-m.z/a.authority.z};
    }
    return u.throttle;
}
