// Session-owned controller. Use normal control inputs before damage and actuator limits.
FlightHold hold;
bool canHold() const {
    return vehicle.spec.kind==Kind::Wing || vehicle.spec.kind==Kind::Rotor;
}
void captureHold(bool current=false){
    auto &b=vehicle.body;
    auto nose=b.attitude.rotate(X);
    hold.targetHeading=current || hold.heading<0 ? atan2(nose.x,nose.y) : hold.heading*rad;
    hold.targetAltitude=current ? origin.alt : hold.altitude.value_or(origin.alt);
    hold.pitchBias=0;
    hold.trimPitch=clamp(nose.z,-.24,.24);
    hold.trimRoll=vehicle.spec.kind==Kind::Rotor ? clamp(b.attitude.rotate(Y).z,-.1,.1) : 0;
    hold.collective=lever;
    hold.forwardSpeed=b.velocity.dot(V{sin(hold.targetHeading),cos(hold.targetHeading),0});
}
void initializeHold(bool retrim){
    if(!canHold())throw runtime_error("Autopilot requires an aircraft");
    auto &b=vehicle.body;
    auto env=environment();
    bool wing=vehicle.spec.kind==Kind::Wing;
    if(wing && (b.velocity-env.wind).length()<1)
        throw runtime_error("Fixed-wing autopilot requires positive airspeed");
    if(retrim && hold.autoTrim && rig && wing && env.atmosphere().density>=.1){
        // Solve at the authored velocity before adding the scenario attitude offsets.
        b.attitude=Q::rotation(Z*(.5*pi-heading));
        if(!vehicle.spec.panels.empty())lever=rig->trimPanels(vehicle,origin,env);
        else if(rig->hasProps)lever=rig->trimProps(vehicle,origin,env);
        if(rig->trimResidual>.02 || lever>=.999)
            hold.warning="Trim limited - check speed and altitude";
    }
    if(hold.throttle>=0)lever=hold.throttle;
    u.throttle=lever;
    if(rig && wing){
        rig->evaluate(u,vehicle,origin,env,0);
        for(auto &e:rig->engines)if(e.jet && e.enabled)e.spool=e.throttle;
    }
    captureHold();
    if(hold.heading<0)hold.targetHeading=heading; // Trim may introduce a small sideslip.
}
bool directJetSurfaces() const {
    return rig && rig->hasJets && !rig->flcs.active && !vehicle.spec.panels.empty();
}
double wingPitchGain() const {return directJetSurfaces() ? .18 : 1.;}
void holdControls(Controls &out,double dt){
    const auto &b=vehicle.body;
    auto q=b.attitude;
    auto nose=q.rotate(X);
    V rate=q.inverse().rotate(b.omega(q,b.L));
    double turn=remainder(hold.targetHeading-atan2(nose.x,nose.y),2*pi);
    double climb=clamp(.25*(hold.targetAltitude-origin.alt),-4.,4.)-b.velocity.z;
    if(vehicle.spec.kind==Kind::Rotor){
        if(hold.altitudeHold){
            hold.collective=clamp(hold.collective+.012*climb*dt,0.,1.);
            out.throttle=clamp(hold.collective+.045*climb,0.,1.);
        }
        if(hold.headingHold){
            out.yaw=clamp(-.65*turn-.45*rate.z,-1.,1.);
            V velocity=q.inverse().rotate(b.velocity);
            out.roll=clamp(2*(hold.trimRoll+.025*velocity.y-q.rotate(Y).z)-.6*rate.x,-1.,1.);
            double tilt=clamp(.025*(velocity.x-hold.forwardSpeed),-.18,.18);
            out.pitch=clamp(2*(hold.trimPitch+tilt-nose.z)+.6*rate.y,-1.,1.);
        }
    }else{
        if(hold.headingHold){
            double bank=clamp(1.6*turn,-.35,.35);
            out.roll=clamp(3*(bank-q.rotate(Y).z)-rate.x,-1.,1.);
        }
        if(hold.altitudeHold){
            double error=hold.trimPitch+clamp(.02*climb,-.12,.12)-nose.z;
            hold.pitchBias=clamp(hold.pitchBias+dt*error,-.45,.45);
            // Direct jet surfaces lack the inner pitch-rate loop supplied by FLCS.
            // Limit the outer loop gain to avoid oscillation at cruise speed.
            double gain=wingPitchGain();
            out.pitch=gain*clamp(3*error+.45*rate.y+hold.pitchBias,-1.,1.);
        }
    }
}
