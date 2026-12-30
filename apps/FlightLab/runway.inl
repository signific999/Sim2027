// Start on settled gear, optionally already rolling, with no pilot feedback.
vector<Row> gearRoll(Bench &b,const Request &req,atomic_bool *cancel)
{
    auto &v=b.v;
    auto &body=v.body;
    auto &w=v.spec.wheels;
    auto &a=req.values;
    double start=a.at("hold"), duration=a.at("duration");
    bool braking=req.leftToe>0 || req.rightToe>0;
    if(min(req.leftToe,req.rightToe)<0 || max(req.leftToe,req.rightToe)>1 ||
       req.brakeAt<0 || (braking && req.brakeAt>=duration))
        throw runtime_error("Use toe inputs 0..1 and brake onset within the run");
    if(start+.5>duration) throw runtime_error("Pedal pulse must fit inside the run");
    if(w.size()!=3 && w.size()!=4) throw runtime_error("Gear roll requires tricycle gear");
    auto nose=max_element(w.begin(),w.end(),[](auto &l,auto &r){return l.mount.x<r.mount.x;});
    auto left=max_element(w.begin(),w.end(),[](auto &l,auto &r){return l.mount.y<r.mount.y;});
    auto right=min_element(w.begin(),w.end(),[](auto &l,auto &r){return l.mount.y<r.mount.y;});
    if(nose==left || nose==right || nose->mount.x<=0 || max(left->mount.x,right->mount.x)>=0)
        throw runtime_error("Expected a nosewheel and two mains aft of CG");
    auto second=find_if(w.begin(),w.end(),[&](auto &wheel){
        return &wheel!=&*left && &wheel!=&*right && &wheel!=&*nose;
    });
    bool twin=second!=w.end();
    if(twin && second->mount.x<=0) throw runtime_error("Expected twin nose tires");
    body.velocity=body.L={};
    body.attitude={};
    body.position={0,0,b.rig.groundPose(v)};
    b.rig.parking=false;
    b.camera.alt=b.alt;
    vector<Row> rows;
    double peakYaw=0, peakBank=0;
    int end=int(round(duration/step));
    for(int i=-480;i<end;i++){
        if(cancel && *cancel) throw runtime_error("Cancelled");
        double t=i*step;
        Controls u=b.input;
        if(i==0 && b.tas>0){
            body.velocity=X*b.tas;
            for(auto &wheel:w) wheel.rate=b.tas/wheel.radius;
        }
        u.throttle*=clamp(t,0.,1.);
        u.brake=i<0?1:0;
        if(braking && t>=req.brakeAt){
            u.throttle=0;
            double pressure=clamp((t-req.brakeAt)/.5,0.,1.);
            u.leftToe=req.leftToe*pressure;
            u.rightToe=req.rightToe*pressure;
        }
        if(t>=start && t<start+.5) u.yaw=clamp(u.yaw+a.at("input"),-1.,1.);
        auto cmd=b.rig.evaluate(u,v,b.camera,b.env,step);
        cmd.flaps=b.flaps;
        v.tick(cmd,b.env,[](V){return Ground{};});
        if(!isfinite(body.position.length()) || cmd.gear<.99) throw runtime_error("Invalid gear roll");
        if(i<0) continue;
        auto q=body.attitude;
        double yaw=body.omega(q,body.L).z/rad;
        peakYaw=max(peakYaw,abs(yaw));
        peakBank=max(peakBank,abs(atan2(q.rotate(Y).z,q.rotate(Z).z))/rad);
        bool strike=any_of(v.spec.contacts.begin(),v.spec.contacts.end(),[&](auto &c){
            return body.position.z+q.rotate(c.mount).z<=0;
        });
        if(strike || i==end-1 || (req.trace && i%12==0)){
            auto slip=[](auto &wheel){
                return asin(clamp(wheel.sideSlip/max(.01,wheel.groundSpeed),-1.,1.))/rad;
            };
            rows.push_back({{"Time_s",t},{"Valid",1},{"Strike",strike?1.:0.},{"Success",strike?0.:1.},
                {"Ground_kt",hypot(body.velocity.x,body.velocity.y)*3600/1852},{"Offset_m",body.position.y},
                {"Heading_deg",atan2(q.rotate(X).y,q.rotate(X).x)/rad},{"Pedal",u.yaw},{"Steer_deg",cmd.steer*.5/rad},
                {"Yaw_dps",yaw},{"PeakYaw_dps",peakYaw},{"PeakBank_deg",peakBank},
                {"Distance_m",body.position.x},{"LeftBrake",left->brake},{"RightBrake",right->brake},
                {"LeftTrack_m",left->mount.y},{"RightTrack_m",right->mount.y},
                {"MainHeightDiff_m",left->mount.z-right->mount.z},{"MainStagger_m",left->mount.x-right->mount.x},
                {"NoseCenter_m",twin?.5*(nose->mount.y+second->mount.y):nose->mount.y},
                {"LeftForce_N",left->longitudinalN},{"RightForce_N",right->longitudinalN},
                {"Left_N",left->load},{"Right_N",right->load},{"Nose_N",nose->load+(twin?second->load:0.)},
                {"NoseSlip_deg",slip(*nose)},{"LeftSlip_deg",slip(*left)},{"RightSlip_deg",slip(*right)},
                {"NoseLongSlip_mps",nose->longSlip},{"LeftLongSlip_mps",left->longSlip},{"RightLongSlip_mps",right->longSlip}});
            if(twin){
                rows.back()["Nose2Slip_deg"]=slip(*second);
                rows.back()["Nose2LongSlip_mps"]=second->longSlip;
            }
        }
        if(strike) break;
    }
    return rows;
}

// Flat, still-air runway. Exercise the real startup profile, PCFS controls,
// propeller, suspension and tire/contact solver. Time zero is brake release.
vector<Row> runway(Bench &b,const Request &req,atomic_bool *cancel)
{
    auto &v=b.v;
    auto &body=v.body;
    auto &wheels=v.spec.wheels;
    auto &rig=b.rig;
    if(req.test=="gear-roll") return gearRoll(b,req,cancel);
    if (!rig.hasProps || wheels.size()!=3)
        throw runtime_error("Runway tests require three-wheel propeller aircraft");
    auto left=max_element(wheels.begin(),wheels.end(),[](auto &x,auto &y){return x.mount.y<y.mount.y;});
    auto right=min_element(wheels.begin(),wheels.end(),[](auto &x,auto &y){return x.mount.y<y.mount.y;});
    auto center=find_if(wheels.begin(),wheels.end(),[&](auto &w){return &w!=&*left && &w!=&*right;});
    bool tricycle=center->mount.x>0;
    // Exercise the same normalized flap actuator as the cockpit when available.
    auto flap=tricycle ? rig.findAct("Flaps") : nullptr;
    if (flap && flap->shut==0 && flap->open==1)
        flap->value=flap->target=b.flaps;
    if (left==right || center->mount.x*left->mount.x>=0 || center->mount.x*right->mount.x>=0)
        throw runtime_error("Expected main wheels opposite the nose or tail wheel across the CG");
    body.velocity=body.L={};
    body.attitude={};
    body.position={0,0,rig.groundPose(v)};
    rig.parking=false;
    auto &a=req.values;
    bool taxi=req.test=="taxi";
    double duration=a.at("duration"), ramp=a.at("hold");
    double stance=body.position.z;
    double runwayOffset=0, oneWheel=0, longest=0;
    double tail=-1,lift=-1,tailSpeed=0,liftSpeed=0,distance=0;
    double peakBank=0,peakSpeed=0,peakOffset=0,peakRoll=0,peakStick=0;
    double stick=0,pedal=0,pitch=0,rollTarget=0,yawTarget=0,pitchTarget=0;
    bool strike=false;
    int unloaded=0,airborne=0;
    vector<Row> rows;
    Row row;
    int end=int(round(duration/step));
    if (end<1 || ramp>=duration || (taxi && a.at("input")<0))
        throw runtime_error("Use a shorter throttle ramp and nonnegative taxi braking");
    for (int i=-480;i<end;i++)
    {
        if (cancel && *cancel) throw runtime_error("Cancelled");
        double t=i*step;
        auto q=body.attitude;
        V omega=q.inverse().rotate(body.omega(q,body.L));
        double bank=atan2(q.rotate(Y).z,q.rotate(Z).z);
        double nose=asin(clamp(q.rotate(X).z,-1.,1.));
        double heading=atan2(q.rotate(X).y,q.rotate(X).x);
        double speed=hypot(body.velocity.x,body.velocity.y);
        double kias=indicated(body.velocity.length(),b.env.atmosphere());
        Controls u{};
        u.brake=i<0 ? 1 : 0;
        u.throttle=a.at("throttle")*clamp(t/ramp,0.,1.);
        if (taxi && t>=duration*.65)
        {
            u.throttle=0;
            u.brake=a.at("input")*clamp(t-duration*.65,0.,1.);
        }
        // Sample at 5 Hz with finite stick slew, never cancel engine torque
        // directly. Skip trim selects prescribed stick/pedal positions.
        if (i>=0 && i%48==0 && !req.untrimmed)
        {
            // A prescribed anticipatory input builds before wheel unloading.
            // Leave it at zero to measure feedback-only performance.
            double anticipate=taxi || tricycle ? 0 : a.at("input")*clamp((kias-60)/35,0.,1.);
            rollTarget=clamp(anticipate-3.5*bank-.35*omega.x+.055*body.velocity.y+.007*body.position.y,-.45,.45);
            yawTarget=clamp(-1.4*heading-.85*omega.z-.004*body.position.y-.015*body.velocity.y,-.45,.45);
            double raise=clamp((kias-32)/24,0.,1.);
            double rotate=clamp((kias-82)/16,0.,1.);
            double target=lerp(6.,12.,rotate)*rad;
            double climb=lift<0 ? 0 : clamp((t-lift)/4,0.,1.);
            double fly=clamp(1.35*(target-nose)+.32*omega.y+(.35-.24*climb)*rotate,-.32,.48);
            pitchTarget=taxi ? .25 : lerp(.08,fly,raise);
            if (tricycle)
            {
                // Ease back from 70 mph IAS and unload the stick after liftoff.
                double pull=clamp((kias-61)/18,0.,1.);
                pitchTarget=taxi ? 0 : pull*clamp(2*(12*rad-nose)+.45*omega.y+.4-.22*climb,0.,.85);
            }
        }
        auto slew=[](double &x,double goal){x+=clamp(goal-x,-step,step);};
        slew(stick,rollTarget);
        slew(pedal,yawTarget);
        slew(pitch,pitchTarget);
        u.roll=clamp(stick+b.input.roll,-1.,1.);
        u.pitch=clamp(pitch+b.input.pitch,-1.,1.);
        u.yaw=clamp(pedal+b.input.yaw,-1.,1.);
        b.env.altitude=b.alt+body.position.z-stance;
        b.camera.alt=b.env.altitude;
        auto cmd=rig.evaluate(u,v,b.camera,b.env,step);
        double boundFlaps=cmd.flaps;
        cmd.flaps=b.flaps;
        double torque=q.inverse().rotate(body.torque).x;
        v.tick(cmd,b.env,[](V){return Ground{};});
        if (!isfinite(body.position.length()) || cmd.gear<.99)
            throw runtime_error("Unstable integration or gear not extended");
        if (i<0) continue;
        for (auto &c:v.spec.contacts)
            if (body.position.z+body.attitude.rotate(c.mount).z<=0) strike=true;
        unloaded=center->load<10 ? unloaded+1:0;
        airborne=left->load+right->load+center->load<10 ? airborne+1:0;
        if (lift<0)
        {
            runwayOffset=max(runwayOffset,abs(body.position.y));
            oneWheel=(left->load>10)!=(right->load>10) ? oneWheel+step : 0;
            longest=max(longest,oneWheel);
        }
        if (tail<0 && unloaded>=48) {tail=t;tailSpeed=kias;}
        if (lift<0 && airborne>=48) {lift=t;liftSpeed=kias;distance=body.position.x;}
        peakSpeed=max(peakSpeed,speed);
        peakBank=max(peakBank,abs(bank)/rad);
        peakRoll=max(peakRoll,abs(omega.x)/rad);
        peakStick=max(peakStick,abs(u.roll));
        peakOffset=max(peakOffset,abs(body.position.y));
        if (strike || i==end-1 || (req.trace && i%12==0))
        {
            row={{"Time_s",t},{"Valid",1},{"Success",!strike && (taxi ?
                     peakSpeed>1 && speed<.25 && t>=duration*.65 :
                     tail>=0 && lift>tail && body.position.z>stance+5) ? 1.:0.},{"Strike",strike?1.:0.},{"Distance_m",body.position.x},
                 {"Offset_m",body.position.y},{"Height_m",body.position.z-stance},{"BoundFlaps",boundFlaps},
                 {"Mass_kg",body.mass},
                 {"Ground_kt",speed*3600/1852},{"KIAS",kias},{"Bank_deg",bank/rad},
                 {"Heading_deg",heading/rad},{"Pitch_deg",nose/rad},{"Roll_dps",omega.x/rad},
                 {"Aileron",u.roll},{"Elevator",u.pitch},{"Rudder",u.yaw},{"Steer_deg",cmd.steer*.5/rad},{"Lever",u.throttle},{"RunwayOffset_m",runwayOffset},{"OneWheel_s",longest},{"MainBrake",left->brake},
                 {"Brake",u.brake},{"RPM",v.rpm},{"Thrust_N",v.externalThrust},{"PropRoll_Nm",torque},
                 {"Left_N",left->load},{"Right_N",right->load},{tricycle?"Nose_N":"Tail_N",center->load},
                 {tricycle?"NoseUp_s":"TailUp_s",tail},{tricycle?"NoseUp_KIAS":"TailUp_KIAS",tailSpeed},{"Liftoff_s",lift},{"Liftoff_KIAS",liftSpeed},
                 {"Run_m",distance},{"PeakBank_deg",peakBank},{"PeakOffset_m",peakOffset},
                 {"PeakRoll_dps",peakRoll},{"PeakAileron",peakStick},{"PeakGround_kt",peakSpeed*3600/1852}};
            if (req.trace) rows.push_back(row);
        }
        if (strike) break;
    }
    if (!req.trace) rows.push_back(row);
    return rows;
}
