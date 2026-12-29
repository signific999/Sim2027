// Shared production rig and vehicle, flat ground, prescribed atmospheric conditions.
Result helicopterRun(Model &m,Request req,atomic_bool *cancel)
{
    auto start=chrono::steady_clock::now();
    if(m.native->heli.hubs.size()!=2)throw runtime_error("Select a main and tail rotor helicopter");
    auto t=req.test;
    bool piloted=pilotTest(t),derivatives=t=="hover-derivatives";
    if(piloted)for(auto &[k,x]:req.hoverRig)req.values[k]=x;
    if(derivatives&&!req.range.empty())throw runtime_error("Derivatives require one hover condition");
    if(piloted&&pilotSlots.count(req.sweep))req.sweep=pilotSlots.at(req.sweep);
    bool ramp=t=="lift-ramp",forward=t.starts_with("forward-");
    bool transition=t=="transition-trim"||forward;
    bool level=t=="level-power"||transition,fixedHead=t.starts_with("head-");
    bool disc=t=="rotor-disc";
    if(disc&&!req.range.empty())throw runtime_error("Disc map needs a single condition");
    bool stand=disc||t.ends_with("-stand"), history=req.trace&&!heliStatic(t);
    if(t=="engine-out"&&m.native->heli.shafts.size()!=2)throw runtime_error("Requires two turboshafts");
    auto &a=req.values;
    if(req.range.empty())req.sweep=(level||ramp)?"speed":stand?"input":"altitude";
    if(!(piloted&&(req.hoverRig.count(req.sweep)||req.sweep=="gear"||req.sweep=="flaps"||req.sweep=="throttle"||req.sweep=="beta"||req.sweep=="hold"))&&req.sweep!="altitude"&&req.sweep!="fuel"&&req.sweep!="isa"&&req.sweep!="alpha"&&
       req.sweep!="speed"&&req.sweep!="input"&&req.sweep!="prop"&&req.sweep!="p"&&req.sweep!="q"&&req.sweep!="r")
        throw runtime_error("Unsupported helicopter sweep");
    bool speedTest=stand||level||ramp||t=="gust";
    bool maneuver=t.ends_with("-pulse")||t.ends_with("-doublet");
    if(!piloted&&((req.sweep=="speed"&&!speedTest)||(req.sweep=="prop"&&!stand)||
        (req.sweep=="input"&&!stand&&!maneuver&&t!="bank-release"&&t!="pitch-release")||
        ((req.sweep=="p"||req.sweep=="q"||req.sweep=="r")&&t!="rate-release")))
        throw runtime_error("Sweep axis does not apply to this helicopter test");
    if(!a.count(req.sweep))throw runtime_error("Unknown helicopter sweep axis");
    auto points=req.range.empty()?vector<double>{a.at(req.sweep)}:rangeValues(req.range);
    if(history&&points.size()>1)throw runtime_error("Select one trace condition");
    Result out;
    out.source=definition(req.vehicle).string();
    out.modified=fs::last_write_time(out.source);
    out.x=history?"Time_s":req.sweep;
    if(piloted&&!history)for(auto &[name,slot]:pilotSlots)if(out.x==slot)out.x=name;
    if(derivatives)out.x="AxisID";
    out.y=ramp?"LiftGain_pct":forward?(t=="forward-yaw-pulse"?"Yaw_dps":t=="forward-roll-pulse"?"Roll_dps":"Pitch_dps"):t=="transition-trim"?"Collective":derivatives?"RollAccel":piloted?(history?"PilotRoll_pct":"PositionRMS_m"):fixedHead?(history?"HeadResponse_Nm":"HeldMoment_Nm"):stand?(t=="tail-stand"?"TailThrust_N":"MainThrust_N"):(level||t=="hover")?"Power_kW":
        t.starts_with("pitch")?"Pitch_dps":t.starts_with("yaw")?"Yaw_dps":
        (t=="engine-out"||t=="collective-pulse")?"MainRPM":t=="hover-drift"?"Drift_m":"Roll_dps";
    // Load polars once per run without changing the cached aircraft.
    auto configured=m.native->heli;
    // Test rig adjustments only. Keep these out of saved vehicle variants.
    auto rigSetting=[&](string key,double low,double high,double fallback){
        auto it=req.overrides.find(key);
        if(it==req.overrides.end())return fallback;
        if(!transition)throw runtime_error(key+" requires a transition or forward pulse test");
        size_t n=0;
        double x=stod(it->second,&n);
        if(n!=it->second.size()||!isfinite(x)||x<low||x>high)throw runtime_error("Invalid "+key);
        req.overrides.erase(it);
        return x;
    };
    double mast=rigSetting("RigMastDelta",-8,8,0);
    double cyclic=rigSetting("RigPitchScale",.5,2,1);
    double tailArea=rigSetting("RigStabScale",0,3,1);
    bool fixedIncidence=req.overrides.count("RigStabDeg");
    double incidence=rigSetting("RigStabDeg",-10,35,0);
    legacy::applyHelicopter(configured,req.overrides);
    if(fixedIncidence&&configured.stabilator.mode)throw runtime_error("RigStabDeg requires StabMode=0");
    for(auto &[key,p]:legacy::helicopterParameters(configured))out.parameters[key]=*p;
    for(double point:points){
        a[req.sweep]=point;
        auto agl=a.at("alpha"),duration=a.at("duration"),hold=a.at("hold"),input=a.at("input");
        if((ramp||maneuver||t=="engine-out"||t=="gust")&&hold*(t.ends_with("-doublet")?2:1)>=duration)
            throw runtime_error("Leave time after the maneuver for recovery");
        if(stand&&(a.at("prop")<.2||a.at("settle")<step))throw runtime_error("Stand requires at least 20% RPM and settling time");
        if(!stand&&a.at("fuel")==0)throw runtime_error("Powered trim requires fuel");
        if(agl<=0||agl>50000||duration<step||duration>120||hold<=0||abs(input)>1||
           ((disc||t=="rotor-stand")&&input<0))throw runtime_error("Check height, duration, hold and input");
        Request init=req;
        init.values["alpha"]=init.values["beta"]=0;
        if(piloted)for(auto &[name,slot]:pilotSlots)init.values[slot]=0;
        Bench bench(m,init);
        auto &rig=bench.rig;
        auto &h=rig.heli;
        auto &v=bench.v;
        auto &b=v.body;
        auto &env=bench.env;
        auto &u=bench.input;
        // Preserve startup state established by Bench.
        h.hubs=configured.hubs;
        for(auto &[key,p]:legacy::helicopterParameters(h))*p=out.parameters.at(key);
        if(req.untrimmed||derivatives)h.rateGain={};
        if(transition){
            auto &front=h.hubs.at(0);
            if(mast)front.frame=Q::rotation(Y*(mast*rad))*front.frame;
            for(auto &s:rig.sections)if(s.target=="Rotor"&&s.index==0&&s.item=="Pitch"){
                s.gain*=cyclic;s.low*=cyclic;s.high*=cyclic;
            }
            for(auto &fin:h.stabilizers)if(abs(fin.normal.z)>.7){
                fin.area*=tailArea;
                fin.incidence=incidence*rad;
            }
        }
        if(piloted){
            V shift{a.at("cg-forward"),a.at("cg-left"),a.at("cg-up")};
            V scale{a.at("ixx-scale"),a.at("iyy-scale"),a.at("izz-scale")};
            if(shift.length()>.5||min({scale.x,scale.y,scale.z})<.5||max({scale.x,scale.y,scale.z})>2||
               a.at("fin-scale")<0||a.at("fin-scale")>2)throw runtime_error("Check hover rig offsets, inertia and fin area");
            // Move the reference CG with mass fixed. The drag force remains at the CG
            // as in production. This is a derivative experiment, not a payload model.
            for(auto &hub:h.hubs)hub.mount=hub.mount-shift;
            for(auto &fin:h.stabilizers){fin.position=fin.position-shift;fin.area*=a.at("fin-scale");}
            b.inertia={b.inertia.x*scale.x,b.inertia.y*scale.y,b.inertia.z*scale.z};
        }
        v.hubForces=true;
        rig.radarFeet=agl;
        bench.camera.alt=env.altitude;
        b.velocity=b.L={};
        u={};
        double trim=0,hoverCollective=0,hoverLift=0;
        if(transition||ramp){
            hoverCollective=rig.trimHelicopter(v,bench.camera,env,false);
            u.throttle=hoverCollective;
            hoverLift=-h.hubs[0].load.force.z;
            if(hoverLift<=0||h.load+h.loss()>h.available())throw runtime_error("No powered hover for this transition");
        }
        if(level){
            // Solve body attitude and all four controls together at fixed governed RPM.
            // Freeze fuel, reset inflow for every trial, and measure residuals after settling.
            using Vec=vector<double>;
            auto saved=h;
            auto residual=[&](const Vec &x){
                if(cancel&&*cancel)throw runtime_error("Cancelled");
                h=saved;
                b.attitude=Q::rotation(Y*(-x[0]))*Q::rotation(X*x[1]);
                b.velocity=X*bench.tas;
                u.throttle=x[2];u.roll=x[3];u.pitch=x[4];u.yaw=x[5];
                bench.evaluate(0);
                // Equilibrium trim must not depend on actuator travel time.
                if(h.stabilator.mode)h.stabilator.angle=h.stabilator.target(bench.tas*3600/1852,h.hubs[0].collective,0);
                for(int j=0;j<240;j++){
                    b.force=b.torque={};
                    h.rpm=h.target;
                    h.tick(v,env,agl*.3048,step);
                }
                h.rpm=h.target;
                double weight=b.mass*env.gravity;
                V f=b.force*(1/weight)-Z,moment=b.torque*(1/(weight*h.hubs[0].R));
                return Vec{f.x,f.y,f.z,moment.x,moment.y,moment.z};
            };
            Vec x={0,0,.55,0,0,.2};
            Vec lower={-.55,-.55,0,-1,-1,-1},upper={.55,.55,1,1,1,1};
            // A high-collective seed can start on the stalled branch of a tabulated section.
            bool liftTable=saved.hubs[0].blade.mode==2||saved.hubs[0].blade.mode==4;
            if(liftTable&&bench.tas>15)x[2]=.35;
            double error=solveBalance(x,lower,upper,residual);
            // Near the cyclic limit the neutral seed may converge against a stop.
            // Retry from a forward-flight condition before reporting infeasibility.
            if(transition&&error>1e-5){
                Vec other={-.02,-.05,.7,-.3,-.8,.2};
                double retry=solveBalance(other,lower,upper,residual);
                if(retry<error){x=other;error=retry;}
                else residual(x);
            }
            if(liftTable&&error>1e-5){
                Vec other={0,0,.5,-.15,-.4,.1};
                if(solveBalance(other,lower,upper,residual)>=error)residual(x);
            }
            if(forward&&(b.torque.length()>=10||(b.force-Z*(b.mass*env.gravity)).length()>.001*b.mass*env.gravity||
                         h.load+h.loss()>h.available()||h.hubs[0].rejected||h.hubs[1].rejected)){
                if(history)throw runtime_error("No feasible starting trim. Inspect transition-trim at this speed.");
                out.rows.push_back({{out.x,point},{"Valid",0},{"StopCode",7}});
                continue;
            }
            trim=u.throttle;
            h.throttle=clamp((h.load+h.loss())/max(1.,h.available()),0.,1.);
        }else if(ramp){
            trim=hoverCollective;
            b.attitude={};
        }else if(stand){
            u.throttle=t=="tail-stand"?.6:input;
            if(disc&&!h.hubs[0].blade.mode)h.hubs[0].blade.mode=1;
            u.pitch=a.at("pitch");u.roll=a.at("roll");
            if(t=="tail-stand")u.yaw=input;
            b.velocity=X*bench.tas;
        }else{
            try{
                trim=rig.trimHelicopter(v,bench.camera,env,false);
            }catch(const runtime_error &error){
                if(history||derivatives||piloted||string(error.what())!="Helicopter controls cannot trim at this entry")throw;
                out.rows.push_back({{out.x,point},{"Valid",0},{"Feasible",0},{"StopCode",6}});
                continue;
            }
            u.throttle=trim;
            if(t=="bank-release")b.attitude=b.attitude*Q::rotation(X*(10*input*rad));
            if(t=="pitch-release")b.attitude=b.attitude*Q::rotation(Y*(-10*input*rad));
            if(derivatives){hoverDerivatives(bench,out,cancel);return out;}
            if(t=="rate-release"||piloted)b.L=b.attitude.rotate({a.at("p")*rad*b.inertia.x,-a.at("q")*rad*b.inertia.y,a.at("r")*rad*b.inertia.z});
        }
        Controls initialControls=u;
        double initialBank=atan2(b.attitude.rotate(Y).z,b.attitude.rotate(Z).z)/rad;
        double peakBankChange=0;
        HoverPilot pilot;
        if(piloted){
            if(trim<=0||trim>=1||h.load+h.loss()>h.available())throw runtime_error("Pilot test requires powered hover trim");
            pilot.steady=t=="pilot-steady";
            pilot.headingGain=req.headingGain;
            pilot.start(a,b,trim,bench.tas);
        }
        double peakRoll=0,peakPitch=0,peakYaw=0,minRPM=h.target;
        int count=stand?max(1,int(a.at("settle")/step)):heliStatic(t)?1:int(round(duration/step));
        double release=maneuver?hold*(t.ends_with("-doublet")?2:1):t=="gust"||t=="engine-out"?hold:0;
        double lastOutside=release,peakAfter=0,peakTime=0,saturated=0;
        Row row;
        vector<double> held;
        double maxCross=0,peakHead=0;
        V bias{};
        if(fixedHead){
            // The first sample includes the pulse. Capture the undisturbed hub load before applying it.
            auto &hub=h.hubs[0];
            auto body=[&](V value){return hub.frame.rotate(Helicopter::flip(value));};
            bias=body(hub.load.moment)+hub.mount.cross(body(hub.load.force));
        }
        for(int i=0;i<count;i++){
            if(cancel&&*cancel)throw runtime_error("Cancelled");
            double time=i*step;
            if(piloted)pilot.fly(i,b,u,env);
            double pulse=time<hold?input:t.ends_with("-doublet")&&time<2*hold?-input:0;
            if(ramp){
                b.velocity=X*(bench.tas*min(1.,time/hold));
                h.rpm=h.target;
            }
            if(t=="forward-roll-pulse")u.roll=clamp(initialControls.roll+pulse,-1.,1.);
            if(t=="forward-yaw-pulse")u.yaw=clamp(initialControls.yaw+pulse,-1.,1.);
            if(t=="forward-pitch-pulse")u.pitch=clamp(initialControls.pitch+pulse,-1.,1.);
            if(t.starts_with("roll-")||t=="head-roll-pulse")u.roll=pulse;
            if(t.starts_with("pitch-")||t=="head-pitch-pulse")u.pitch=pulse;
            if(t.starts_with("yaw-"))u.yaw=pulse;
            if(t=="collective-pulse")u.throttle=clamp(trim+pulse,0.,1.);
            if(t=="engine-out"&&time>=hold)rig.engines.at(1).enabled=false;
            if(t=="gust")env.wind=Y*(time<hold?bench.tas:0.);
            if(fixedHead)h.rpm=h.target;
            if(stand)h.rpm=h.target*a.at("prop");
            double rpm=h.rpm,omega=rpm*pi/30;
            rig.radarFeet=agl+b.position.z/.3048;
            h.hubs[0].blade.capture=disc&&i==count-1;
            bench.evaluate(step);
            auto &main=h.hubs[0],&tail=h.hubs[1];
            auto q=b.attitude;
            auto rates=q.inverse().rotate(b.omega(q,b.L))*(1/rad);
            if(time>=release){
                if(rates.length()>1)lastOutside=time+step;
                if(rates.length()>peakAfter){peakAfter=rates.length();peakTime=time;}
            }
            if(h.authority>0&&max({abs(h.correction.x),abs(h.correction.y),abs(h.correction.z)})>=.99*h.authority)saturated+=step;
            peakBankChange=max(peakBankChange,abs(atan2(q.rotate(Y).z,q.rotate(Z).z)/rad-initialBank));
            peakRoll=max(peakRoll,abs(rates.x));
            peakPitch=max(peakPitch,abs(rates.y));
            peakYaw=max(peakYaw,abs(rates.z));
            minRPM=min(minRPM,rpm);
            double required=(h.load+min(h.cap,h.friction*omega))*omega*.001;
            double available=h.available()*omega*.001;
            double residual=(b.force-Z*(b.mass*env.gravity)).length();
            bool rejected=main.rejected||tail.rejected;
            bool stop=rejected||!isfinite(rates.length()+b.velocity.length()+required)||
                (!stand&&(rig.radarFeet<=0||q.rotate(Z).z<.25||rates.length()>300));
            if(history||fixedHead||i==count-1||stop){
                bool feasible=trim>=0&&trim<=1&&abs(h.rollTrim)<=1&&abs(h.pitchTrim)<=1&&abs(h.pedalTrim)<=1&&required<=available;
                row={{"Time_s",time},{"Valid",!stop?1.:0.},{"Height_ft",rig.radarFeet},{"Altitude_ft",env.altitude/.3048},
                    {"Collective",u.throttle},{"TrimCollective",trim},{"PedalTrim",h.pedalTrim},{"RollTrim",h.rollTrim},{"PitchTrim",h.pitchTrim},
                    {"MainRPM",rpm*main.ratio},{"TailRPM",rpm*tail.ratio},{"MinMainRPM",minRPM*main.ratio},
                    {"Power_kW",required},{"Available_kW",available},{"Margin_kW",available-required},{"Governor",h.throttle},
                    {"MainThrust_N",-main.load.force.z},{"TailThrust_N",-tail.load.force.z},{"MainTorque_Nm",main.load.shaft},
                    {"TailTorque_Nm",tail.load.shaft},{"MainPitch_deg",main.collective},{"TailPitch_deg",tail.collective},
                    {"FlapCos_deg",main.bc/rad},{"FlapSin_deg",main.bs/rad},{"Coning_deg",main.coning/rad},{"CT",main.CT},
                    {"MainRejects",double(main.rejected)},{"TailRejects",double(tail.rejected)},
                    {"Roll_dps",rates.x},{"Pitch_dps",-rates.y},{"Yaw_dps",rates.z},{"PeakRoll_dps",peakRoll},
                    {"PeakPitch_dps",peakPitch},{"PeakYaw_dps",peakYaw},{"RollSAS",h.correction.x},{"PitchSAS",h.correction.y},{"YawSAS",h.correction.z},
                    {"RollInput",u.roll},{"PitchInput",u.pitch},{"YawInput",u.yaw},{"Bank_deg",atan2(q.rotate(Y).z,q.rotate(Z).z)/rad},
                    {"Pitch_deg",asin(clamp(q.rotate(X).z,-1.,1.))/rad},{"Drift_m",hypot(b.position.x,b.position.y)},
                    {"Vertical_mps",b.velocity.z},{"Speed_mps",b.velocity.length()},{"Mass_kg",b.mass},
                    {"Residual_N",residual},{"Moment_Nm",b.torque.length()}};
                if((level&&!forward)||t=="hover")row["Feasible"]=feasible&&residual<.001*b.mass*env.gravity&&b.torque.length()<10&&!stop;
                for(size_t k=0;k<h.shafts.size();k++)row["Engine"+to_string(k+1)+"_kW"]=h.shafts[k].output*omega*.001;
                if(((level&&!forward)||t=="hover")&&!row["Feasible"])row["Valid"]=0;
                if(!fixedHead&&!heliStatic(t)){
                    row["PeakAfter_dps"]=peakAfter;
                    row["PeakAt_s"]=peakTime;
                    row["Settling_s"]=time-lastOutside>=1?lastOutside-release:-1;
                    row["Saturated_s"]=saturated;
                }
                // Resolve the production rotor moment into aircraft axes, positive
                // right roll, nose up, and the same yaw sign as the angular-rate plot.
                auto bodyVector=[&](V v){return main.frame.rotate(Helicopter::flip(v));};
                V arm=main.mount.cross(bodyVector(main.load.force));
                V direct=bodyVector(main.load.moment);
                double rotorSpeed=omega*main.ratio;
                double spring=main.hubSpring(rotorSpeed);
                V head=bodyVector(V{-spring*main.bs,-spring*main.bc,0});
                V shaft=direct-head;
                V net=q.inverse().rotate(b.torque);
                row["MainRoll_Nm"]=arm.x+direct.x;
                row["MainPitch_Nm"]=-arm.y-direct.y;
                row["ArmRoll_Nm"]=arm.x; row["ArmPitch_Nm"]=-arm.y;
                row["SpringRoll_Nm"]=head.x; row["SpringPitch_Nm"]=-head.y;
                row["ShaftRoll_Nm"]=shaft.x; row["ShaftPitch_Nm"]=-shaft.y;
                row["NetRoll_Nm"]=net.x;row["NetPitch_Nm"]=-net.y;
                row["OtherRoll_Nm"]=net.x-arm.x-direct.x;
                row["OtherPitch_Nm"]=-net.y+arm.y+direct.y;
                if(fixedHead){
                    bool roll=t=="head-roll-pulse";
                    V diff=direct+arm-bias;
                    double primary=roll?diff.x:-diff.y,cross=roll?-diff.y:diff.x;
                    row["HeadResponse_Nm"]=primary;row["HeadCross_Nm"]=cross;
                    if(time<hold){
                        held.push_back(primary);
                        maxCross=max(maxCross,abs(cross));
                        peakHead=max(peakHead,abs(primary));
                    }
                    if(!history&&(stop||i==count-1)){
                        row["PeakHead_Nm"]=peakHead;
                        row["PeakCross_Nm"]=maxCross;
                        row["HeldMoment_Nm"]=held.back();
                        row["HeadT90_s"]=-1;
                        if(abs(input)>1e-9&&abs(held.back())>.1)
                            for(size_t j=0;j<held.size();j++)if(held[j]/held.back()>=.9){
                                row["HeadT90_s"]=(j+1)*step;
                                break;
                            }
                    }
                }
                row["BodyIxx_kgm2"]=b.inertia.x;row["BodyIyy_kgm2"]=b.inertia.y;
                row["FlapInertia_kgm2"]=main.I_beta;
                row["HingeOffset_m"]=main.R*main.e;
                row["HubSpring_NmRad"]=spring;
                row["FlapFrequency_Hz"]=sqrt(rotorSpeed*rotorSpeed*(1+1.5*main.e/(1-main.e))+main.k_beta/main.I_beta)/(2*pi);
                row["MainHubModel"]=main.hubModel;
                row["MainFlapDynamics"]=main.flapDynamics;
                if(main.flapDynamics){
                    row["FlapSinRate_dps"]=main.flapRate.y/rad;
                    row["FlapCosRate_dps"]=main.flapRate.z/rad;
                }
                row["TailInduced_mps"]=(tail.base+tail.state)*omega*tail.ratio*tail.R;
                row["StabMode"]=h.stabilator.mode;
                row["Stab_deg"]=h.stabilator.mode?h.stabilator.angle:incidence;
                row["StabCommand_deg"]=h.stabilator.mode?h.stabilator.command:incidence;
                row["MainTrackFlow"]=main.trackFlow;
                row["TailTrackFlow"]=tail.trackFlow;
                row["Induced_mps"]=(main.base+main.state)*rotorSpeed*main.R;
                if(transition||ramp){
                    row["HoverCollective"]=hoverCollective;
                    auto tailForce=tail.frame.rotate(Helicopter::flip(tail.load.force));
                    auto tailMoment=tail.mount.cross(tailForce)+tail.frame.rotate(Helicopter::flip(tail.load.moment));
                    row["TailRotorPitch_Nm"]=-tailMoment.y;
                    row["TailRotorUp_N"]=tailForce.z;
                    row["StabPitch_Nm"]=row["FinPitch_Nm"]=0;
                    for(auto &fin:h.stabilizers)
                        row[abs(fin.normal.z)>.7?"StabPitch_Nm":"FinPitch_Nm"]-=fin.position.cross(fin.force).y;
                    row["MastDelta_deg"]=mast;row["CyclicScale"]=cyclic;
                    row["StabScale"]=tailArea;
                    row["MainForward_N"]=bodyVector(main.load.force).x;
                    row["CollectiveSaving_pp"]=100*(hoverCollective-u.throttle);
                    row["StartPitchInput"]=initialControls.pitch;
                    row["StartRollInput"]=initialControls.roll;
                    row["StartPedalInput"]=initialControls.yaw;
                    row["StartBank_deg"]=initialBank;
                    row["PeakBankChange_deg"]=peakBankChange;
                    row["TAS_kt"]=b.velocity.length()*3600/1852;
                    if(ramp)row["LiftGain_pct"]=100*(-main.load.force.z/hoverLift-1);
                }
                row["MainSolver"]=main.blade.mode;
                row["TailSolver"]=tail.blade.mode;
                row["HubRoll_Nm"]=main.load.moment.x;
                row["HubPitch_Nm"]=main.load.moment.y;
                row["HubYaw_Nm"]=main.load.moment.z;
                row["HubForward_N"]=main.load.force.x;
                row["HubRight_N"]=main.load.force.y;
                row["MainBlades"]=main.blades;
                row["ReferenceSolidity"]=main.blades*main.c/(pi*main.R);
                if(tail.blade.mode){
                    row["TailPolarClip_pct"]=100*tail.blade.stats.clipped;
                    row["TailReverse_pct"]=100*tail.blade.stats.reverse;
                }
                if(main.blade.mode){
                    auto &d=main.blade.stats;
                    row["MinAlpha_deg"]=d.minAlpha;row["MaxAlpha_deg"]=d.maxAlpha;
                    row["Reverse_pct"]=100*d.reverse;row["PolarClip_pct"]=100*d.clipped;
                    row["FlapResidual"]=d.flapError;row["FlapIterations"]=d.iterations;
                    row["RadialStations"]=main.blade.radial;row["AzimuthStations"]=main.blade.azimuth;
                }
                row["MainLong_deg"]=main.lon;
                row["MainLat_deg"]=main.lat;
                row["Density_kgm3"]=env.atmosphere().density;
                row["Weight_N"]=b.mass*env.gravity;
                row["DiscLoading_Nm2"]=(-main.load.force.z)/(pi*main.R*main.R);
                row["Main_kW"]=main.load.shaft*omega*main.ratio*.001;
                row["Tail_kW"]=tail.load.shaft*omega*tail.ratio*.001;
                row["StopCode"]=rejected?1:!stop?0:rig.radarFeet<=0?2:q.rotate(Z).z<.25?3:rates.length()>300?4:5;
                if(!stop&&row.count("Feasible")&&!row["Feasible"])row["StopCode"]=7;
                row["RollGain"]=h.rateGain.x;row["PitchGain"]=h.rateGain.y;row["YawGain"]=h.rateGain.z;
                if(piloted){
                    pilot.record(row);
                    row["Forward_m"]=b.position.x;row["Left_m"]=b.position.y;
                    row["HeightError_m"]=b.position.z;
                    row["Completed"]=!stop&&i==count-1;
                    row["BodyIzz_kgm2"]=b.inertia.z;
                    for(auto &[key,unused]:req.hoverRig)row[key]=a.at(key);
                    row["HoverWithinLimits"]=!stop&&i==count-1&&pilot.inBox==count;
                }
                if(history)out.rows.push_back(row);
            }
            if(stop)break;
            if(!fixedHead&&!ramp&&!heliStatic(t))v.tick(bench.cmd,env,[&](V){return Ground{-agl*.3048};});
        }
        if(disc){
            auto &blade=h.hubs[0].blade;
            int nr=int(blade.radial),na=int(blade.azimuth);
            if(!row["Valid"]||int(blade.samples.size())!=nr*na)
                throw runtime_error("Disc solution failed. Check rotor-stand rejection and residuals.");
            out.x="Azimuth_deg";out.y="Alpha_deg";out.columns=na;
            for(int i=0;i<nr;i++)for(int j=0;j<na;j++){
                auto &p=blade.samples[j*nr+i];
                out.rows.push_back({{"Valid",1},{"MainSolver",blade.mode},{"Radius_R",p.radius},{"Azimuth_deg",p.azimuth},
                  {"Alpha_deg",p.alpha},{"CL",p.lift},{"CD",p.drag},{"Section_mps",p.speed},
                  {"dCT",p.normal},{"dCQ",p.torque},{"Reverse",p.reverse},{"PolarClipped",p.clipped}});
            }
        }else if(!history){
            row[out.x]=point;
            out.rows.push_back(move(row));
        }
    }
    out.ms=chrono::duration<double,milli>(chrono::steady_clock::now()-start).count();
    return out;
}

void checkInflow(){
    auto hub=model("AH64",true).native->heli.hubs.at(0);
    auto check=[](bool ok,string reason){if(!ok)throw runtime_error("Inflow: "+reason);};
    Helicopter::Stabilator st;
    st.mode=1;st.highDeg=3;st.referenceDeg=16;st.collectiveGain=.5;st.pitchRateGain=.25;
    check(abs(st.target(60,18,2)-3)<1e-9,"speed, collective and pitch rate");
    check(st.target(120,16,200)==35&&st.target(120,16,-200)==-10,"schedule limits");
    st.mode=2;
    check(st.target(80,16,0)==25&&st.target(81,16,0)<3,"approach crossover");
    st.update(80,16,0,.5);
    check(st.angle==5,"actuator slew");
    st.update(120,16,0,.5);
    check(st.angle==3,"actuator capture");
    hub.trackFlow=1;
    double omega=hub.designRPM*pi/30;
    auto advance=[&](Rotor &r,double height,V speed,double pitch,int ticks,int sub=1){
        r.collective=pitch;
        for(int i=0;i<ticks*sub;i++){
            r.update(step/sub,1.225,height,omega,speed,{});
            check(!r.rejected&&isfinite(r.CT+r.base+r.state+r.load.shaft),"nonfinite or rejected");
        }
        return -r.load.force.z;
    };
    double hover=advance(hub,32,{},16,960);
    auto ground=hub;
    double low=advance(ground,4,{},16,960);
    cout<<"hover N "<<hover<<" near ground "<<low<<endl;
    check(hover>0&&low>hover&&low<2*hover,"ground effect");
    check(abs(advance(ground,32,{},16,960)/hover-1)<.001,"ground exit");
    auto start=hub;
    start.update(step,1.225,4,0,{},{});
    check(start.trim&&start.CT==0,"shutdown");
    double idle=advance(start,4,{},5,960);
    cout<<"idle N "<<idle<<" induced "<<(start.base+start.state)*omega*start.R<<endl;
    check(abs(idle)<.2*hover && (start.base+start.state)*start.CT>=0 &&
          start.load.shaft>0,"idle thrust and shaft load");
    check(abs(advance(start,32,{},16,960)/hover-1)<.001,"idle to hover");
    auto pulse=[&](int sub){
        auto r=hub;
        double initial=advance(r,32,{},18,1,sub);
        double end=advance(r,32,{},18,239,sub);
        check(initial>end&&end>hover,"collective step");
        double early=advance(r,32,{},16,12,sub);
        check(abs(advance(r,32,{},16,960,sub)/hover-1)<.001,"collective recovery");
        return early;
    };
    double a=pulse(1),b=pulse(2),c=pulse(4);
    cout<<"collective release N at 50 ms "<<a<<" "<<b<<" "<<c<<endl;
    check(abs(b-c)<abs(a-c)&&abs(a-c)<.005*hover,"step convergence");
    for(double x:{0.,15.,50.}){
        auto r=hub;
        for(double z:{-8.,0.,3.,6.,10.,15.,20.,25.,30.,0.}){
            double lift=advance(r,32,{x,0,z},16,960);
            cout<<"forward "<<x<<" down "<<z<<" lift "<<lift<<" induced "<<(r.base+r.state)*omega*r.R<<endl;
            check(lift>0&&abs(r.state)<.0001,"vertical sweep equilibrium");
        }
        if(!x)check(abs(-r.load.force.z/hover-1)<.001,"descent recovery");
    }
    // A frozen thrust coefficient isolates the inflow integrator from the blade solver.
    for(double ratio:{0.,.5,1.,1.5,1.8,2.,2.2,2.4}){
        auto r=hub;
        double z=ratio*sqrt(r.CT/2);
        for(int j=0;j<2400;j++)r.flow(step,0,z,omega);
        cout<<"normalized descent "<<ratio<<" residual "<<r.state<<endl;
        check(abs(r.state)<1e-5,"descent equilibrium");
    }
}

void checkHead(){
    auto check=[](bool ok,string reason){if(!ok)throw runtime_error("Rotor head: "+reason);};
    auto hub=model("AH64",true).native->heli.hubs.at(0);
    for(double angle:{.3,1.57,-2.6}){
        V v{.12,-.04,.08};
        double c=cos(angle),s=sin(angle);
        check((Rotor::flapAxes(Rotor::flapAxes(v,c,s),c,-s)-v).length()<1e-12,"axes");
    }
    double omega=hub.designRPM*pi/30;
    double original=hub.hubSpring(omega);
    hub.hubModel=1;
    check(abs(hub.hubSpring(omega)-original)<1e-7,"four blade spring");
    auto copy=hub;
    copy.blades=2;copy.k_beta=1000;
    check(abs(copy.hubSpring(omega)-original*.5-1000)<1e-7,"spring and blade count");
    hub.blade.mode=1;hub.flapDynamics=1;hub.collective=16;hub.lat=.4;
    for(int j=0;j<240;j++)hub.update(step,1.225,32,omega,{},{});
    auto pulse=[&](int substeps,bool smooth=true){
        auto rotor=hub;
        // Sample the same smooth input at all three rates. A discontinuous
        // step would shift the effective start time by half a sample.
        for(int j=1;j<=12*substeps;j++){
            rotor.lat=hub.lat+(smooth?.3*(1-cos(pi*j/(12*substeps))):.6);
            rotor.update(step/substeps,1.225,32,omega,{},{});
        }
        check(!rotor.rejected,"time integration");
        return V{rotor.coning,rotor.bs,rotor.bc};
    };
    V coarse=pulse(1),fine=pulse(2),reference=pulse(4);
    cout<<"flap error vs 960 Hz (rad): 240 Hz "<<(coarse-reference).length()<<" 480 Hz "<<(fine-reference).length()<<endl;
    check((fine-reference).length()<(coarse-reference).length()&&
          (coarse-reference).length()<.0002,"timestep convergence");
    auto abrupt=pulse(4,false);
    double step240=(pulse(1,false)-abrupt).length(),step480=(pulse(2,false)-abrupt).length();
    cout<<"abrupt input error vs 960 Hz (rad): 240 Hz "<<step240<<" 480 Hz "<<step480<<endl;
    check(step480<step240,"step refinement");
    auto rotated=hub;
    for(int i=0;i<120;i++)rotated.update(step,1.225,32,omega,{1e-9*cos(i),1e-9*sin(i),0},{});
    check(abs(rotated.bs-hub.bs)+abs(rotated.bc-hub.bc)<1e-5,"wind-axis continuity");
    rotated.update(step,1.225,32,0,{},{});
    check(!rotated.flapReady&&!rotated.flapRate.length(),"shutdown reset");
    for(string axis:{"roll","pitch"}){
        Request req;
        req.vehicle="AH64";req.test="head-"+axis+"-pulse";
        for(auto &[k,v]:heliDefaults(req.test))req.values[k]=v;
        req.overrides={{"MainSolver","1"},{"MainFlapDynamics","1"},{"MainHubModel","1"}};
        auto summary=run(req).rows.front();
        check(summary.at("Valid")&&summary.at("HeadT90_s")>.01&&summary.at("HeadT90_s")<.3,"rise time");
        req.trace=true;
        auto result=run(req);
        check(result.rows.size()==480&&abs(result.rows.back().at("HeadResponse_Nm"))<2,"release");
        for(auto &r:result.rows){
            for(string channel:{"Roll","Pitch"}){
                auto torque=[&](string prefix){return r.at(prefix+channel+"_Nm");};
                check(abs(torque("Main")-torque("Arm")-torque("Spring")-torque("Shaft"))<1e-6,"moment balance");
            }
            check(r.at("Speed_mps")==0&&r.at("Valid"),"body constraint");
        }
        req.trace=false;req.overrides["MainFlapDynamics"]="0";
        auto instant=run(req).rows.front();
        check(abs(instant.at("HeldMoment_Nm")/summary.at("HeldMoment_Nm")-1)<.005,"step equilibrium");
    }
}
