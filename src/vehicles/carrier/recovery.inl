struct Recovery {
    static constexpr double finalMeters=380,glideDegrees=3.5;
    bool active=false,caught=false;
    double speed=0,height=0;
    V aim,axis;
    double pitchBias=0,trimPitch=0,trimPower=0;
} recovery;

void startRecovery(Session *ship,double speed,double height){
    if(!(speed>=45 && speed<=100 && height>=1 && height<=15))
        throw runtime_error("Recovery needs closingSpeed 45..100 m/s and crossingHeight 1..15 m");
    if(!ship || !ship->isDeck() || ship->rig->cables.empty() || !rig || !rig->hasJets || vehicle.spec.panels.empty() ||
       !rig->tailHook.length() || !rig->findAct("Hook") || !rig->findAct(rig->gearName))
        throw runtime_error("Recovery requires a preceding wired deck and a jet with hook and gear");
    attach(ship);
    auto &r=recovery;
    r.speed=speed;r.height=height;
    // Aim at the center of the wire group, normal to a middle pendant.
    auto &wires=ship->rig->cables;
    for(auto [a,c]:wires)r.aim=r.aim+(a+c)*(.5/wires.size());
    auto [a,c]=wires[wires.size()/2];
    r.axis=Z.cross(c-a).unit();
    if(r.axis.x<0)r.axis=r.axis*(-1);
    auto &s=ship->vehicle.body;
    auto &b=vehicle.body;
    V lane=s.attitude.rotate(r.axis);
    V entry=s.attitude.rotate(r.aim-r.axis*r.finalMeters)+Z*(height+r.finalMeters*tan(r.glideDegrees*rad));
    origin=ship->origin;
    origin.translate(entry.x,entry.y);
    origin.alt+=entry.z;
    b.velocity=s.velocity+lane*speed-Z*(speed*tan(r.glideDegrees*rad));
    b.attitude=Q::rotation(Z*atan2(b.velocity.y,b.velocity.x));
    rig->parking=false;
    auto gear=rig->findAct(rig->gearName);
    gear->target=gear->value=gear->shut;
    for(auto name:{"Hook","Flaps"})if(auto act=rig->findAct(name))act->target=act->value=act->open;
    lever=u.throttle=r.trimPower=rig->trimPanels(vehicle,origin,environment());
    r.trimPitch=b.attitude.rotate(X).z;
    for(auto &e:rig->engines)e.spool=e.throttle=lever;
    rig->evaluate(u,vehicle,origin,environment(),0);
    r.active=true;
}

Controls flyRecovery(V arm){
    auto &r=recovery;
    auto &s=host->vehicle.body;
    auto &b=vehicle.body;
    V lane=s.attitude.rotate(r.axis);
    lane.z=0;lane=lane.unit();
    V left=Z.cross(lane),error=s.attitude.rotate(r.aim)-arm;
    V v=b.velocity-s.velocity;
    V nose=b.attitude.rotate(X),wing=b.attitude.rotate(Y);
    V rate=b.attitude.inverse().rotate(b.omega(b.attitude,b.L));
    double range=error.dot(lane);
    double heightError=error.z+r.height+range*tan(r.glideDegrees*rad);
    double climbError=clamp(.7*heightError,-3.,3.)-v.dot(lane)*tan(r.glideDegrees*rad)-v.z;
    // Positive bank turns right, toward decreasing port displacement.
    double bank=clamp(.16*v.dot(left)-.08*error.dot(left),-.28,.28);
    Controls cmd{};
    cmd.roll=clamp(3*(bank-wing.z)-rate.x,-1.,1.);
    double pitch=r.trimPitch+clamp(.025*climbError,-.09,.09);
    r.pitchBias=clamp(r.pitchBias+step*(pitch-nose.z),-.5,.5);
    cmd.pitch=clamp(3*(pitch-nose.z)+.45*rate.y+r.pitchBias,-1.,1.);
    cmd.throttle=lever=clamp(r.trimPower+.065*(r.speed-v.dot(lane)),0.,1.);
    // Center the controls through payout. Release hands back to the pilot.
    if(wire>=0)r.caught=true;
    if(r.caught){
        cmd=u={};
        lever=0;
        if(wire<0)r.active=false;
    }else if(range < -45){
        r.active=false;
        cmd.throttle=lever=1;
        u=cmd;
    }
    return cmd;
}
