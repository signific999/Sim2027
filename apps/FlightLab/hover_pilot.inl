// Lab only. The pilot observes delayed motion, never wind, future disturbances,
// solver states or aircraft forces. Its commands enter the ordinary pilot inputs.
struct HoverPilot {
    struct Axis {
        double value=0,target=0,sum=0,sum2=0,travel=0,peak=0,extreme=0;
        int reversals=0,direction=0;
        void move(double rate){
            double before=value;
            value+=clamp((target-value)*(1-exp(-step/.07)),-rate*step,rate*step);
            sum+=value;sum2+=value*value;peak=max(peak,abs(value));travel+=abs(value-before);
            // Hysteresis excludes reversals smaller than 0.5 percentage points.
            if(direction>=0&&value>extreme)extreme=value;
            if(direction<0&&value<extreme)extreme=value;
            if(direction==0&&abs(value)>=.005){direction=value>0?1:-1;extreme=value;}
            if(direction&&direction*(extreme-value)>=.005){
                ++reversals;direction=-direction;extreme=value;
            }
        }
    } axes[4];
    struct Cue { V pos,velocity,angles,rate; };
    vector<Cue> queue;
    Q reference;
    double headingGain=1,trim=0,gain=0,limit=0,slew=0,threshold=0,wind=0,halfPeriod=0,direction=0;
    double pos2=0,alt2=0,yaw2=0,maxPos=0,maxAlt=0,maxYaw=0,heading=0,windNow=0;
    bool steady=false,limited=false;
    int samples=0,inBox=0,saturated=0,changes=0;
    void start(const Row &a,const Rigid &b,double collective,double speed){
        reference=b.attitude;trim=collective;
        double delay=a.at("prop");
        gain=a.at("throttle");limit=a.at("input");slew=a.at("beta");threshold=a.at("gear");
        wind=speed;halfPeriod=a.at("hold");direction=a.at("flaps")*rad;
        if(headingGain<0||headingGain>3||delay<0||delay>2||gain<0||gain>5||limit<0||limit>1||slew<=0||slew>10||
           threshold<0||threshold>.2||halfPeriod<.25||wind>50||abs(a.at("flaps"))>360)
            throw runtime_error("Check pilot delay, gain, authority, slew, threshold or wind settings");
        queue.resize(1+size_t(round(delay/step)));
    }
    void fly(int i,const Rigid &b,Controls &u,Environment &env){
        double phase=pi*i*step/halfPeriod;
        windNow=wind*(steady?.5*(1-cos(min(phase,pi))):sin(phase));
        env.wind=V{cos(direction),sin(direction),0}*windNow;
        Q q=b.attitude;
        V nose=q.rotate(X),ref=reference.rotate(X);
        heading=remainder(atan2(nose.y,nose.x)-atan2(ref.y,ref.x),2*pi);
        V angles{atan2(q.rotate(Y).z,q.rotate(Z).z)-atan2(reference.rotate(Y).z,reference.rotate(Z).z),
                 asin(clamp(nose.z,-1.,1.))-asin(clamp(ref.z,-1.,1.)),heading};
        V rates=q.inverse().rotate(b.omega(q,b.L));
        auto rot=Q::rotation(Z*(-atan2(nose.y,nose.x)));
        queue[i%queue.size()]={rot.rotate(b.position),rot.rotate(b.velocity),angles,{rates.x,-rates.y,rates.z}};
        // Ten visual control decisions per second, with continuous rate-limited motion.
        if(i%24==0){
            auto &cue=queue[(i+1)%queue.size()];
            auto p=cue.pos,v=cue.velocity,a=cue.angles,r=cue.rate;
            double bank=clamp(.029*p.y+.116*v.y,-.32,.32);
            double pitch=clamp(.026*p.x+.105*v.x,-.32,.32);
            double demand[]={1.24*(bank-a.x)-.54*r.x, 3.25*(pitch-a.y)-1.42*r.y,
                             -1.52*headingGain*a.z-.78*sqrt(headingGain)*r.z,-.024*p.z-.05*v.z};
            limited=false;
            bool changed=false;
            for(int j=0;j<4;j++){
                auto &axis=axes[j];
                double cmd=clamp(gain*demand[j],-limit,limit);
                if(j==3)cmd=clamp(cmd,-trim,1-trim);
                limited|=abs(cmd-gain*demand[j])>1e-10;
                if(abs(cmd-axis.target)>=threshold&&cmd!=axis.target){axis.target=cmd;changed=true;}
            }
            changes+=changed;
        }
        for(auto &axis:axes)axis.move(slew);
        saturated+=limited;
        u.roll=axes[0].value;u.pitch=axes[1].value;u.yaw=axes[2].value;u.throttle=trim+axes[3].value;
        double pos=hypot(b.position.x,b.position.y),alt=abs(b.position.z),yaw=abs(heading/rad);
        maxPos=max(maxPos,pos);maxAlt=max(maxAlt,alt);maxYaw=max(maxYaw,yaw);
        pos2+=pos*pos;alt2+=alt*alt;yaw2+=yaw*yaw;
        inBox+=pos<=2&&alt<=1&&yaw<=5;
        ++samples;
    }
    void record(Row &r)const{
        const char *names[]={"Roll","Pitch","Pedal","Collective"};
        for(int j=0;j<4;j++){
            string k=names[j];auto &x=axes[j];
            r["Pilot"+k+"_pct"]=100*x.value;r[k+"RMS_pct"]=100*sqrt(x.sum2/samples);
            r[k+"Mean_pct"]=100*x.sum/samples;
            r[k+"Variation_pct"]=100*sqrt(max(0.,x.sum2/samples-pow(x.sum/samples,2)));
            r[k+"Peak_pct"]=100*x.peak;r[k+"Travel_pct"]=100*x.travel;
            r[k+"Reversals"]=x.reversals;
        }
        r["Delay_s"]=(queue.size()-1)*step;r["PilotGain"]=gain;r["Authority_pct"]=100*limit;
        r["HeadingGain"]=headingGain;r["WindPeak_mps"]=wind;r["WindAngle_deg"]=direction/rad;
        r[steady?"Ramp_s":"HalfPeriod_s"]=halfPeriod;r["Slew_per_s"]=slew;r["Threshold_pct"]=100*threshold;
        r["Wind_mps"]=windNow;r["HeadingError_deg"]=heading/rad;
        r["PositionRMS_m"]=sqrt(pos2/samples);r["HeightRMS_m"]=sqrt(alt2/samples);
        r["HeadingRMS_deg"]=sqrt(yaw2/samples);r["MaxPosition_m"]=maxPos;
        r["MaxHeight_m"]=maxAlt;r["MaxHeading_deg"]=maxYaw;
        r["InBox_pct"]=100.*inBox/samples;r["PilotLimited_pct"]=100.*saturated/samples;
        r["ActiveUpdates_Hz"]=changes/(samples*step);
        r["CyclicRMS_pct"]=100*sqrt((axes[0].sum2+axes[1].sum2)/samples);
        r["Elapsed_s"]=samples*step;
    }
};

void hoverDerivatives(const Bench &base,Result &out,atomic_bool *cancel){
    auto start=chrono::steady_clock::now();
    // Central differences about trim. Hold relative velocities and angular
    // rates fixed while the production rotors settle at governed speed.
    for(int axis=0;axis<10;axis++){
        double eps=axis<3?.1:axis<6?.01:.005;
        Row row;
        bool valid=true;
        for(int sign:{-1,1}){
            if(cancel&&*cancel)throw runtime_error("Cancelled");
            Bench test=base;
            auto &b=test.v.body;
            auto &h=test.rig.heli;
            V dir=axis%3==0?X:axis%3==1?Y:Z;
            double x=sign*eps;
            if(axis<3)b.velocity=b.attitude.rotate(dir*x);
            else if(axis<6){
                V w=dir*(axis==4?-x:x);
                b.L=b.attitude.rotate({w.x*b.inertia.x,w.y*b.inertia.y,w.z*b.inertia.z});
            }else if(axis==6)test.input.roll=x;
            else if(axis==7)test.input.pitch=x;
            else if(axis==8)test.input.yaw=x;
            else test.input.throttle+=x;
            test.evaluate(0);
            for(int i=0;i<240;i++){
                b.force=b.torque={};h.rpm=h.target;
                h.tick(test.v,test.env,test.rig.radarFeet*.3048,step);
            }
            V moment=b.attitude.inverse().rotate(b.torque);
            V force=b.attitude.inverse().rotate(b.force);
            auto add=[&](string name,double value){row[name]+=value*sign/(2*eps);};
            V rest=moment;
            for(size_t j=0;j<2;j++){
                auto &hub=h.hubs[j];
                valid&=!hub.rejected;
                auto local=[&](V v){return hub.frame.rotate(Helicopter::flip(v));};
                V m=local(hub.load.moment)+hub.mount.cross(local(hub.load.force));
                rest=rest-m;
                string prefix=j?"Tail":"Main";
                add(prefix+"Roll",m.x);add(prefix+"Pitch",-m.y);add(prefix+"Yaw",m.z);
            }
            add("AirframeRoll",rest.x);add("AirframePitch",-rest.y);add("AirframeYaw",rest.z);
            add("RollAccel",moment.x/b.inertia.x);add("PitchAccel",-moment.y/b.inertia.y);
            add("YawAccel",moment.z/b.inertia.z);
            add("ForwardAccel",force.x/b.mass);add("LeftAccel",force.y/b.mass);add("UpAccel",force.z/b.mass);
        }
        row["AxisID"]=axis;row["Perturbation"]=eps;row["Valid"]=valid;
        out.rows.push_back(move(row));
    }
    out.ms=chrono::duration<double,milli>(chrono::steady_clock::now()-start).count();
}

void checkPilot(){
    auto check=[](bool ok,string msg){if(!ok)throw runtime_error("Pilot: "+msg);};
    Request request;
    request.test="pilot-hover";request.vehicle="AH64";request.unit="kt";request.untrimmed=true;
    for(auto &[key,x]:heliDefaults(request.test))request.values[key]=x;
    auto &a=request.values;
    auto calm=run(request).rows.at(0);
    check(calm.at("Completed")&&calm.at("MaxPosition_m")<.1,"calm hover");
    a["speed"]=5;
    auto wind=run(request).rows.at(0);
    auto previous=request;
    previous.overrides["TailTrackFlow"]="0";
    auto oldWind=run(previous).rows.at(0);
    check(oldWind.at("HoverWithinLimits")&&oldWind.at("PedalRMS_pct")>5&&oldWind.at("PedalRMS_pct")<10,"fixed reference crosswind");
    check(wind.at("HoverWithinLimits")&&wind.at("PedalRMS_pct")>1.5&&wind.at("PedalRMS_pct")<3&&
          wind.at("PositionRMS_m")<.3,"tracking crosswind");
    check(wind==run(request).rows.at(0),"repeatability");
    request.test="pilot-steady";
    auto steady=run(request).rows.at(0);
    previous.test="pilot-steady";
    auto oldSteady=run(previous).rows.at(0);
    check(oldSteady.at("Completed")&&abs(oldSteady.at("PedalMean_pct"))>7,"fixed reference steady wind");
    check(steady.at("HoverWithinLimits")&&steady.at("PedalMean_pct")>2.5&&
          steady.at("PedalMean_pct")<4,"tracking steady wind");
    request.hoverRig["cg-forward"]=.1;
    auto shifted=run(request).rows.at(0);
    check(abs(steady.at("PitchTrim")-shifted.at("PitchTrim"))>.005,"CG effect");
    request.hoverRig["cg-forward"]=0;
    request.test="pilot-hover";
    a["duration"]=3;request.trace=true;
    auto trace=run(request);
    check(trace.rows.size()==720,"sample count");
    double prev=0,total=0;
    for(auto &r:trace.rows){
        double x=r.at("PilotPedal_pct");
        if(r.at("Time_s")<r.at("Delay_s"))check(x==0,"delay");
        check(abs(x-prev)<=a.at("beta")*step*100+1e-8,"slew");
        check(abs(x)<=a.at("input")*100&&r.at("YawSAS")==0,"limits");
        total+=x*x;prev=x;
    }
    check(abs(sqrt(total/720)-trace.rows.back().at("PedalRMS_pct"))<1e-8,"RMS");
    request.trace=false;
    a["speed"]=0;a["input"]=0;
    auto off=run(request).rows.at(0);
    check(!off.at("CyclicRMS_pct")&&!off.at("PedalRMS_pct"),"zero authority");
    request.test="hover-drift";
    for(auto &[key,x]:heliDefaults(request.test))a[key]=x;
    a["duration"]=3;
    auto free=run(request).rows.at(0);
    check(abs(free.at("Drift_m")-off.at("Drift_m"))<1e-10,"unassisted parity");
    request.test="hover-derivatives";
    auto deriv=run(request);
    check(deriv.rows.size()==10&&deriv.rows[3].at("RollAccel")<0&&deriv.rows[5].at("YawAccel")<0&&
          deriv.rows[8].at("TailYaw")>0,"rate derivatives");
}
