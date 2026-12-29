// Flat, still-air runway. Exercise the real startup profile, PCFS controls,
// propeller, suspension and tire/contact solver. Time zero is brake release.
vector<Row> runway(Bench &b,const Request &req,atomic_bool *cancel)
{
    auto &v=b.v;
    auto &body=v.body;
    auto &wheels=v.spec.wheels;
    auto &rig=b.rig;
    if (!rig.hasProps || wheels.size()!=3)
        throw runtime_error("Runway tests require a three-wheel propeller taildragger");
    auto rear=min_element(wheels.begin(),wheels.end(),[](auto &x,auto &y){return x.mount.x<y.mount.x;});
    auto left=max_element(wheels.begin(),wheels.end(),[](auto &x,auto &y){return x.mount.y<y.mount.y;});
    auto right=min_element(wheels.begin(),wheels.end(),[](auto &x,auto &y){return x.mount.y<y.mount.y;});
    if (rear==left || rear==right || rear->mount.x>=0 || min(left->mount.x,right->mount.x)<=0)
        throw runtime_error("Expected two main wheels ahead of CG and a tailwheel");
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
            double anticipate=taxi ? 0 : a.at("input")*clamp((kias-60)/35,0.,1.);
            rollTarget=clamp(anticipate-3.5*bank-.35*omega.x+.055*body.velocity.y+.007*body.position.y,-.45,.45);
            yawTarget=clamp(-1.4*heading-.85*omega.z-.004*body.position.y-.015*body.velocity.y,-.45,.45);
            double raise=clamp((kias-32)/24,0.,1.);
            double rotate=clamp((kias-82)/16,0.,1.);
            double target=lerp(6.,12.,rotate)*rad;
            double climb=lift<0 ? 0 : clamp((t-lift)/4,0.,1.);
            double fly=clamp(1.35*(target-nose)+.32*omega.y+(.35-.24*climb)*rotate,-.32,.48);
            pitchTarget=taxi ? .25 : lerp(.08,fly,raise);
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
        cmd.flaps=b.flaps;
        double torque=q.inverse().rotate(body.torque).x;
        v.tick(cmd,b.env,[](V){return Ground{};});
        if (!isfinite(body.position.length()) || cmd.gear<.99)
            throw runtime_error("Unstable integration or gear not extended");
        if (i<0) continue;
        for (auto &c:v.spec.contacts)
            if (body.position.z+body.attitude.rotate(c.mount).z<=0) strike=true;
        unloaded=rear->load<10 ? unloaded+1:0;
        airborne=left->load+right->load+rear->load<10 ? airborne+1:0;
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
                 {"Offset_m",body.position.y},{"Height_m",body.position.z-stance},
                 {"Ground_kt",speed*3600/1852},{"KIAS",kias},{"Bank_deg",bank/rad},
                 {"Heading_deg",heading/rad},{"Pitch_deg",nose/rad},{"Roll_dps",omega.x/rad},
                 {"Aileron",u.roll},{"Elevator",u.pitch},{"Rudder",u.yaw},{"Steer_deg",cmd.steer*.5/rad},{"Lever",u.throttle},{"RunwayOffset_m",runwayOffset},{"OneWheel_s",longest},{"MainBrake",left->brake},
                 {"Brake",u.brake},{"RPM",v.rpm},{"Thrust_N",v.externalThrust},{"PropRoll_Nm",torque},
                 {"Left_N",left->load},{"Right_N",right->load},{"Tail_N",rear->load},
                 {"TailUp_s",tail},{"TailUp_KIAS",tailSpeed},{"Liftoff_s",lift},{"Liftoff_KIAS",liftSpeed},
                 {"Run_m",distance},{"PeakBank_deg",peakBank},{"PeakOffset_m",peakOffset},
                 {"PeakRoll_dps",peakRoll},{"PeakAileron",peakStick},{"PeakGround_kt",peakSpeed*3600/1852}};
            if (req.trace) rows.push_back(row);
        }
        if (strike) break;
    }
    if (!req.trace) rows.push_back(row);
    return rows;
}
