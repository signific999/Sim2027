// Session adapter. Only issue pilot controls and normal cockpit actions.
void expertControls(Controls &out,const Environment &env,double dt){
    auto &p=*expert;
    auto &h=hold;
    auto &b=vehicle.body;
    auto q=b.attitude;
    auto nose=q.rotate(X);
    double yaw=atan2(nose.x,nose.y);
    double agl=rig->radarFeet*.3048;
    bool wing=vehicle.spec.kind==Kind::Wing, car=vehicle.spec.kind==Kind::Car;
    double speed=p.speed;
    bool final=false;
    double range=0, track=h.targetHeading;
    bool navigating=!p.mind || p.land || p.mind->skill==PilotMind::Route || p.mind->skill==PilotMind::Patrol;
    if(navigating && !p.departing && p.next<p.route.size()){
        auto &point=p.route[p.next];
        auto offset=delta(origin,point.position);
        range=hypot(offset.x,offset.y);
        final=p.land && p.next+1==p.route.size();
        if(!final && !car)h.targetAltitude=point.position.alt;
        track=atan2(offset.x,offset.y);
        if(range>point.radius && !p.rollout && (wing || car)){
            h.targetHeading=track;
            if(wing){
                double cross=env.wind.x*cos(h.targetHeading)-env.wind.y*sin(h.targetHeading);
                h.targetHeading-=asin(clamp(cross/max(1.,speed),-.7,.7));
            }
        }
        if(!wing){
            double deadband=final?0.:.5*point.radius;
            speed=min(speed,max(0.,(range-deadband)*.35));
        }
        if(!final && range<=point.radius){
            if(p.judged){
                p.score.cross(origin.alt-point.position.alt,(b.velocity-env.wind).length()-speed);
            }
            ++p.next;
            if(p.next==p.route.size() && p.mind && p.mind->mission==PilotMind::Patrol)p.next=0;
        }
    }
    if(!p.route.empty() && p.next==p.route.size() && !wing)speed=0;
    double turn=remainder(h.targetHeading-yaw,2*pi);
    if(car){
        auto &motor=rig->car;
        motor.cranking=!motor.running;
        if(motor.running){
            if(vehicle.gear<=0)motor.shift(vehicle.gear,1);
            rig->parking=false;
        }
        double forward=b.velocity.dot(nose);
        double error=speed*max(0.25,cos(turn))-forward;
        out.steer=clamp(-1.4*turn,-1.,1.);
        out.rightToe=out.throttle=lever=motor.running?clamp(.4*error,0.,1.):0.;
        out.leftToe=out.brake=speed==0?1.:clamp(-.3*error,0.,1.);
        return;
    }
    if(!wing){
        auto &rotor=rig->heli;
        if(p.departing){
            rotor.startKeyDown(!rotor.running);
            rotor.updateStarter(0);
            if(rotor.running && rotor.beltClutch && !rotor.engaged && rotor.engineSpeed()>=.95*rotor.idle)
                rotor.toggleClutch();
            if(!rotor.running || rotor.rpm<.95*rotor.target){
                out.throttle=lever=0;
                return;
            }
            speed=0;
            if(agl>p.clearance+2)p.departing=false;
        }
        if(final && (range<=p.route.back().radius || p.rollout)){
            p.rollout=true;
            h.targetAltitude=origin.alt-min(6.,agl);
            if(agl<max(2.,p.clearance+.25))speed=0;
        }
        // A rotorcraft can translate sideways without yawing to face the leg.
        // Integrate residual drift (including tail rotor side force) into trim.
        auto velocity=q.inverse().rotate(b.velocity);
        h.forwardSpeed=speed*cos(track-yaw);
        double left=-speed*sin(track-yaw);
        if(agl>max(2.,p.clearance+.25)){
            h.trimRoll=clamp(h.trimRoll+.006*(velocity.y-left)*dt,-.18,.18);
            h.trimPitch=clamp(h.trimPitch+.006*(velocity.x-h.forwardSpeed)*dt,-.18,.18);
        }
        holdControls(out,dt);
        out.roll=clamp(out.roll-.05*left,-1.,1.);
        if(p.rollout && any_of(vehicle.spec.wheels.begin(),vehicle.spec.wheels.end(),[](auto &wheel){return wheel.load>0;}))
            p.touched=true;
        if(p.touched){
            out.roll=out.pitch=out.yaw=0;
            out.throttle=h.collective=max(0.,h.collective-.12*dt);
        }
        lever=out.throttle;
        return;
    }
    double tas=(b.velocity-env.wind).length();
    auto rates=q.inverse().rotate(b.omega(q,b.L));
    if(p.departing){
        rig->parking=false;
        if(agl<p.clearance+8){
            out.throttle=lever=1;
            out.yaw=clamp(-turn-.3*rates.z,-1.,1.);
            out.roll=clamp(-3*q.rotate(Y).z-rates.x,-1.,1.);
            out.pitch=tas<p.rotateSpeed?0:clamp(2.5*(.14-nose.z)+.45*rates.y,-.2,.4);
            return;
        }
        p.departing=false;
        h.collective=lever;
        h.trimPitch=0;
    }
    if(final){
        if(!p.gearRequested && rig->amount(rig->gearName)>.5 &&
           none_of(vehicle.spec.wheels.begin(),vehicle.spec.wheels.end(),[](auto &wheel){return wheel.load>0;})){
            rig->gear();
            p.gearRequested=true;
        }
        if(range<=p.route.back().radius)p.rollout=true;
        // Follow a 4% slope with descent feed-forward. Reduce sink rate
        // continuously over the last 15 metres, allowing for pitch lag.
        double glide=p.rollout?0:range*.04;
        double sink=clamp(.04*tas+.25*(agl-glide),.65,4.);
        sink=min(sink,clamp(.23*(agl-3.),.55,4.));
        h.targetAltitude=origin.alt-4*sink;
    }
    ExpertPilot::Observation observation{tas,origin.alt,b.velocity.z,yaw,nose.z,q.rotate(Y).z,rates};
    if(final && !p.touched && any_of(vehicle.spec.wheels.begin(),vehicle.spec.wheels.end(),[](auto &wheel){return wheel.load>0;})){
        p.touched=p.rollout=true;
        h.collective=lever;
    }
    if(p.touched){
        p.last=observation;
        h.collective=max(0.,h.collective-.22*dt);
        // Ease the nose down under rate feedback. Use light main-wheel
        // braking until all the wheels carry load.
        double pitch=clamp(1.7*rates.y+.30,-.08,.70)*clamp((nose.z+.025)/.055,0.,1.);
        p.command={clamp(-3*q.rotate(Y).z-rates.x,-1.,1.),pitch,0.,h.collective};
        bool settled=all_of(vehicle.spec.wheels.begin(),vehicle.spec.wheels.end(),[](auto &wheel){return wheel.load>0;});
        out.brake=out.leftToe=out.rightToe=settled?clamp(1.-tas*.009,.2,.75):.08;
    }else p.fly(observation,h,wingPitchGain(),dt,directJetSurfaces());
    out.roll=p.command.roll;
    out.pitch=p.command.pitch;
    out.yaw=p.command.yaw;
    out.throttle=lever=p.command.throttle;
}
