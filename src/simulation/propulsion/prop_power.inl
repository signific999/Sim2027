void propPower(EngineData &e,Vehicle &v,const Environment &env,double dt){
    auto &p=e.prop;
    auto a=env.atmosphere();
    auto &b=v.body;
    auto q=b.attitude;
    V rate=b.omega(q,b.L);
    double omega=e.rpm*pi/30;
    bool running=e.enabled&&p.mixture>.05&&(!e.metered||e.pounds>0)&&a.pressure>0;
    double available=p.rated*min(1.,a.pressure/p.critical);
    p.mp=running?lerp(min(p.idleMP,available),available,clamp(e.throttle,0.,1.)):0;
    double fraction=clamp((p.mp-p.idleMP)/(p.rated-p.idleMP),0.,1.);
    if(running&&!p.ratings.empty()){
        double ft=env.altitude/.3048;
        auto &rows=p.ratings;
        auto hi=lower_bound(rows.begin()+1,rows.end(),ft,[](auto &row,double h){return row.ft<h;});
        if(hi==rows.end())--hi;
        auto &lo=*(hi-1);
        double t=clamp((ft-lo.ft)/(hi->ft-lo.ft),0.,1.);
        double axial=max(0.,q.rotate(p.disks.front().axis).dot(b.velocity-env.wind));
        double ram=clamp((.5*a.density*axial*axial-p.lowQ)/(p.highQ-p.lowQ),0.,1.);
        double lapse=ft>hi->ft?min(1.,a.pressure/air(env.planet,hi->ft*.3048).pressure):1.;
        double hp=lerp(lerp(lo.lowHP,hi->lowHP,t),lerp(lo.highHP,hi->highHP,t),ram)*lapse;
        available=lerp(lerp(lo.lowMP,hi->lowMP,t),lerp(lo.highMP,hi->highMP,t),ram)*lapse;
        // Regulate requested manifold pressure up to the available boost.
        p.mp=min(available,lerp(p.idleMP,p.rated,clamp(e.throttle,0.,1.)));
        double demand=clamp((p.mp-p.idleMP)/max(1.,available-p.idleMP),0.,1.);
        double ratedOmega=e.maxRPM*pi/30;
        fraction=demand*(hp*745.699872/ratedOmega+min(p.cap,p.friction*ratedOmega))/p.referenceTorque;
    }
    // Simplified automatic mixture positions. Below auto-lean, fade to cutoff.
    double mixturePower=clamp((p.mixture-.05)/.45,0.,1.)*lerp(.90,1.,p.mixture);
    double x=clamp(e.rpm*.0001,0.,1.)*(p.curve.size()-1);
    size_t i=min(size_t(x),p.curve.size()-2);
    double loss=min(p.cap,p.friction*omega);
    double drive=running?max(fraction*lerp(p.curve[i],p.curve[i+1],x-i),
        p.idleTorque*clamp((e.idle-e.rpm)/(.15*e.idle),0.,1.)):0;
    bool cranking=!e.enabled && p.starter && p.cutout>0;
    double net=drive*mixturePower*e.propHealth*damageSystems.powerLimit()-loss+(cranking && e.rpm<p.cutout?p.starterTorque:0);
    e.force=0;
    V reaction, angularInertia;
    for(auto &d:p.disks){
        if(d.governor>=0){
            double error=engines.at(d.governor).rpm-lerp(d.minRPM,e.maxRPM,d.lever);
            double servo=copysign(max(0.,abs(error)-25)*.05,error);
            d.pitch=clamp(d.pitch+dt*clamp(servo,-10.,10.),d.low,d.high);
        }
        V axis=q.rotate(d.axis), arm=q.rotate(d.hub);
        V flow=b.velocity-env.wind+rate.cross(arm);
        double speed=flow.dot(axis), spin=omega*d.ratio;
        auto [force,load]=d.loads(abs(spin),speed,a.density,sqrt(max(1.,401.87*a.temperature)),dt);
        net-=load*abs(d.ratio);
        e.force+=force*d.axis.x;
        V offset=flow.cross(axis)*(d.pFactor*d.radius*copysign(1.,d.ratio)/max(1.,abs(spin)*d.radius+flow.length()));
        reaction=reaction-axis*copysign(1.,d.ratio)*load;
        angularInertia=angularInertia+axis*(d.inertia*d.ratio);
        if(dt>0){
            b.apply(axis*force,arm+offset);
            if (!v.spec.panels.empty() && force>0)
                v.wakes.push_back({d.hub,d.axis,d.radius,force/(pi*d.radius*d.radius)});
            // Dynamic pressure rise across a tractor disk is T/A. Estimate
            // the tail fraction immersed in the contracted slipstream.
            if(d.hub.x>0&&force>0&&v.spec.span>0){
                double coverage=min(1.,2*d.radius/v.spec.span);
                v.tailPressure+=coverage*force/(pi*d.radius*d.radius);
            }
        }
        d.turn=remainder(d.turn+spin*dt/(2*pi),1.);
    }
    double accel=net/p.inertia;
    if(dt>0)b.torque=b.torque+reaction-angularInertia*accel-rate.cross(angularInertia*omega);
    e.rpm=max(0.,e.rpm+dt*accel*30/pi);
    if(dt>0 && cranking && e.rpm>=p.cutout && (!e.metered||e.pounds>0) && a.pressure>0)
        e.enabled=true;
    e.spool=e.rpm/e.maxRPM;
    e.flow=running?e.rate*max(.04,fraction*e.spool)*mixturePower*lerp(.75,1.,p.mixture)/3600:0;
    if(e.metered)e.pounds=max(0.,e.pounds-dt*e.flow);
    v.externalThrust+=e.force;
    v.fuel+=e.pounds*.45359237;
    v.rpm+=e.rpm/engines.size();
}
