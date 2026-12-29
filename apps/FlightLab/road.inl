// Automobile bench. All dynamic maneuvers use the production powertrain and contact solver.
Result roadRun(Model &m,Request req,atomic_bool *cancel){
    auto begin=chrono::steady_clock::now();
    if(!m.native->car.active()||m.spec.wheels.size()<4)throw runtime_error("Select an automobile with four or more wheels");
    if(req.unit!="mph"&&req.unit!="mps")throw runtime_error("Use mph or mps on the road");
    auto it=find(roadSurfaces.begin(),roadSurfaces.end(),req.surface);
    if(it==roadSurfaces.end())throw runtime_error("Choose pavement, dirt, grass, ice, rock or regolith");
    const Surface kinds[]={Surface::Pavement,Surface::Dirt,Surface::Grass,Surface::Ice,Surface::Rock,Surface::Regolith};
    const auto terrain=kinds[it-roadSurfaces.begin()];
    if(req.planet!="earth"&&req.planet!="moon"&&req.planet!="mars")throw runtime_error("Use earth, moon or mars");
    Planet world=req.planet=="moon"?Planet::Moon:req.planet=="mars"?Planet::Mars:Planet::Earth;
    double radius=world==Planet::Moon?1737400.:world==Planet::Mars?3396190.:6371000.;
    double gravity=world==Planet::Moon?1.62:world==Planet::Mars?3.71:9.80665;
    Result out;
    out.source=definition(req.vehicle).string();out.modified=fs::last_write_time(out.source);
    auto t=req.test;
    bool accel=t=="acceleration",stop=t=="braking",circle=t=="skidpad",bump=t=="bump",tire=t=="tire";
    if(!req.overrides.empty())legacy::applyRoad(m.spec.road,req.overrides);
    for(auto [name,p]:legacy::roadParameters(m.spec.road))out.parameters[name]=*p;
    bool sweep=!req.range.empty();
    if(sweep&&req.trace)throw runtime_error("Choose a sweep or time history");
    auto points=sweep?rangeValues(req.range):vector<double>{req.values.at("speed")};
    if(points.size()>200)throw runtime_error("Limit road sweeps to 200 points");
    out.x=sweep?req.sweep:req.trace?"Time_s":"Start_mph";
    out.y=accel?"Speed_mph":stop?"Distance_ft":t=="coast"?"RPM":bump?"Vertical_g":circle&&!req.trace?"Sustained_g":"Lateral_g";
    for(double point:points){
        Row a=req.values;
        if(sweep)a.at(req.sweep)=point;
        auto val=[&](string k,double lo,double hi){
            double n=a.at(k);if(!(n>=lo&&n<=hi))throw runtime_error("Check "+k+" for "+t);return n;
        };
        Rig rig=*m.native;Vehicle v(m.spec);v.manualCar=true;
        auto &d=rig.car;auto &engine=rig.engines.at(d.motor);auto &b=v.body;auto &w=v.spec.wheels;
        double ms=req.unit=="mph"?.44704:1,initial=val("speed",0,300)*ms;
        double duration=val("duration",.1,60),hold=val("hold",.05,60),input=val("input",-1,1);
        double throttle=val("throttle",0,1),r=val("alpha",5,1000),spacing=val("beta",.2,500);
        double gear=val("gear",0,d.gears.size()-2);
        if(gear!=floor(gear))throw runtime_error("Use an integer gear");
        if((bump||stop)&&input<0)throw runtime_error("Use a positive maneuver input");
        Environment env;Camera cam;
        env.planet=world;cam.planet=decltype(cam.planet)(int(world));
        env.altitude=cam.alt=val("altitude",-1500,25000)*.3048;
        env.gravity=gravity*pow(radius/(radius+env.altitude),2);
        double nominal=b.mass*9.80665/w.size();
        if(tire){
            if(!m.spec.road.enabled||initial<=0)throw runtime_error("Tire rig needs RoadDynamics and positive speed");
            double load=b.mass*env.gravity/w.size()*val("prop",.05,4),ratio=val("flaps",-1,1);
            out.x=sweep?req.sweep:"Angle_deg";out.y=sweep&&req.sweep=="flaps"?"Fx_N":"Fy_N";
            for(int i=sweep?0:-72;i<=(sweep?0:72);++i){
                double angle=sweep?18*input:i*.25;
                auto f=tireForces(m.spec.road,gear!=0,initial,ratio*initial,-initial*tan(angle*rad),load,nominal,terrain);
                Row row={{"Valid",1},{"Angle_deg",angle},{"SlipRatio",ratio},{"Load_N",load},{"Speed_mph",initial/.44704},{"Grip",hypot(f.longitudinal,f.lateral)/load},{"Fx_N",f.longitudinal},{"Fy_N",f.lateral},{"Utilization",f.usage}};
                if(sweep)row[out.x]=point;
                out.rows.push_back(row);
            }
            continue;
        }
        bool automatic=accel&&gear==0;

        env.isaOffsetK=val("isa",-60,60);
        auto ground=[&](V p){
            Ground g;g.material=terrain;
            if(bump&&p.x>initial&&p.x<initial+spacing)
                g.height=input*pow(sin(pi*(p.x-initial)/spacing),2);
            return g;
        };
        rig.startup(true,"",&v);rig.parking=false;
        engine.pounds*=val("fuel",0,1);
        if(d.electric)d.energy=d.capacityKWh*a.at("fuel");
        d.running=true;engine.rpm=d.idle;v.gear=0;
        double front=-1e5,rear=1e5;
        for(auto &e:w){
            b.position.z=max(b.position.z,e.radius-e.mount.z);
            front=max(front,e.mount.x);rear=min(rear,e.mount.x);
        }
        bool pathControl=circle||t=="slalom"||t=="lane-change";
        auto tick=[&](double gas,double brake,double steer){
            Controls u{};u.rightToe=gas;u.leftToe=u.brake=brake;u.steer=steer;
            if(engine.controlled)engine.throttle=gas;
            auto cmd=rig.evaluate(u,v,cam,env,step);
            if(pathControl)cmd.steer=steer; // prescribed road wheel command, independent of joystick curves
            v.tick(cmd,env,ground);
            return .5*cmd.steer;
        };
        for(int k=0;k<480;k++)tick(0,1,0);
        double height=b.position.z,base=front-rear;
        b.position.x=b.position.y=0;b.velocity=X*initial;b.L={};
        v.gear=automatic?1:int(gear);
        double wheelRPM=0;
        for(auto &e:w)e.rate=initial/e.radius;
        for(auto link:d.links)wheelRPM+=w.at(link.wheel).rate*link.ratio/d.links.size();
        engine.rpm=clamp(wheelRPM*d.gears[v.gear+1]*d.finalDrive*30/pi,d.idle,d.maxRPM);
        
        Row row;
        double dist=0,peak=0,rollPeak=0,yawPeak=0,peakSpeed=0,peakZ=0,steer=0,shift=0;
        double t10=-1,t15=-1,t30=-1,t60=-1,t70=-1,t100=-1,quarter=-1,trap=0,braking=-1;
        double sustained=0,peakOffset=0,settled=0,integral=0;
        double smoothY=0,under=0,lastSpeed=initial;
        double radialI=0,steady=0;int steadyTicks=0;
        for(int k=0;k<int(round(duration/step));k++){
            if(cancel&&*cancel)throw runtime_error("Cancelled");
            double time=k*step;
            auto q=b.attitude;V vel=q.inverse().rotate(b.velocity);
            double speed=hypot(b.velocity.x,b.velocity.y);
            double heading=atan2(q.rotate(X).y,q.rotate(X).x);
            double gas=throttle,brake=0,target=0,error=0;
            if(automatic&&engine.rpm>.952*d.maxRPM&&v.gear+2<int(d.gears.size())&&time>shift+.25){
                v.gear++;shift=time+.16;
            }
            if(time<shift)gas=0;
            if(stop){brake=input;gas=0;}
            if(t=="step-steer"&&time>=.5&&time<.5+hold)target=input;
            if(circle||t=="lane-change"||t=="slalom"||bump||t=="step-steer"){
                double desired=initial;
                if(circle){
                    desired+=max(0.,time-4)*.53;
                    double radial=hypot(b.position.x,r-b.position.y);
                    error=radial-r;
                    double tangent=atan2(b.position.x,r-b.position.y);
                    double direction=remainder(tangent-heading,2*pi);
                    radialI=clamp(radialI+step*error,-4.,4.);
                    target=2*(atan(base/r)+.037*error+.74*direction+.012*radialI);
                }else if(t=="slalom"||t=="lane-change"){
                    double lead=clamp(speed*.38,3.,spacing*.42+3.);
                    auto path=[&](double x){
                        double u=(x-.6*initial)/spacing;
                        if(u<0)return 0.;
                        if(t=="slalom")return 3.*sin(pi*u)*min(1.,u);
                        return u<2?1.8*(1-cos(pi*u)):0.;
                    };
                    error=path(b.position.x)-b.position.y;
                    double bearing=atan2(path(b.position.x+lead)-b.position.y,lead);
                    target=2*atan(2*base*sin(bearing-heading)/lead);
                }
                integral=clamp(integral+step*(desired-speed),-.8,2.);
                gas=clamp(.09+.21*(desired-speed)+.21*integral,0.,1.);
            }
            steer+=clamp(target-steer,-step*1.7,step*1.7);
            steer=clamp(steer,-1.,1.);
            V old=b.velocity;
            double delta=tick(gas,brake,steer);
            if(!isfinite(b.velocity.length())||!isfinite(b.position.length()))throw runtime_error("Road integration diverged");
            V g=q.inverse().rotate((b.velocity-old)*(1/(step*9.80665)));
            double yaw=q.inverse().rotate(b.omega(q,b.L)).z;
            double roll=atan2(q.rotate(Y).z,q.rotate(Z).z)/rad;
            double mph=hypot(b.velocity.x,b.velocity.y)/.44704;
            time+=step;dist+=.5*(speed+mph*.44704)*step;
            auto cross=[&](double threshold,double &stamp){
                if(stamp<0&&initial/.44704<threshold&&mph>=threshold)
                    stamp=time-step*clamp((mph-threshold)/max(.00001,mph-lastSpeed/.44704),0.,1.);
            };
            cross(10,t10);cross(15,t15);cross(30,t30);cross(60,t60);cross(70,t70);cross(100,t100);lastSpeed=mph*.44704;
            if(quarter<0&&dist>=402.336){quarter=time;trap=mph;}
            if(stop&&braking<0&&mph<.25)braking=dist/.3048;
            smoothY+=(g.y-smoothY)*step/.1;
            peak=max(peak,abs(smoothY));peakZ=max(peakZ,abs(g.z));
            rollPeak=max(rollPeak,abs(roll));yawPeak=max(yawPeak,abs(yaw)/rad);peakSpeed=max(peakSpeed,mph);
            peakOffset=max(peakOffset,abs(error));
            if(bump&&(abs(b.position.z-height)>.002||abs(b.velocity.z)>.02))settled=time;
            if(circle&&time>3&&abs(error)<1.0&&abs(yaw-speed/r)<.08){
                steady+=abs(smoothY);steadyTicks++;
                if(steadyTicks==240){
                    if(steady/240>sustained){sustained=steady/240;under=(delta-atan(base/r))/rad;}
                    steady=0;steadyTicks=0;
                }
            }else{steady=0;steadyTicks=0;}
            bool done=(stop&&braking>=0)||(circle&&time>4&&abs(error)>2.);
            if(req.trace||done||k+1==int(round(duration/step))){
                row={{"Valid",1},{"Time_s",time},{"Start_mph",initial/.44704},{"Speed_mph",mph},
                    {"Distance_ft",dist/.3048},{"RPM",engine.rpm},{"Gear",v.gear},{"Throttle",gas},{"Brake",brake},
                    {"Steer_deg",delta/rad},{"Longitudinal_g",g.x},{"Lateral_g",smoothY},{"Vertical_g",g.z},
                    {"Roll_deg",roll},{"Yaw_dps",yaw/rad},{"Sideslip_deg",atan2(vel.y,max(.01,abs(vel.x)))/rad},
                    {"X_m",b.position.x},{"Y_m",b.position.y},{"PathError_m",error},{"PeakError_m",peakOffset},
                    {"Peak_g",peak},{"Sustained_g",sustained},{"ExtraSteer_deg",under},{"PeakRoll_deg",rollPeak},
                    {"PeakYaw_dps",yawPeak},{"PeakVertical_g",peakZ},{"Ride_mm",1000*(b.position.z-height)},
                    {"LastMotion_s",settled},{"Peak_mph",peakSpeed},{"T30_s",t30},{"T60_s",t60},{"T70_s",t70},{"T100_s",t100},
                    {"Quarter_s",quarter},{"Trap_mph",trap},{"Stop_ft",braking},{"StopTime_s",braking>=0?time:-1.},{"Wheelbase_m",base},{"Mass_kg",b.mass},
                    {"Lock",d.lock},{"Torque_Nm",d.transmittedNm},{"FuelCut",d.fuelCut},{"Height_m",height}};
                row["T10_s"]=t10;row["T15_s"]=t15;
                row["LocalLateral_g"]=smoothY*9.80665/env.gravity;
                row["LocalLongitudinal_g"]=g.x*9.80665/env.gravity;
                if(d.electric){
                    row["Battery_kWh"]=d.energy;row["Charge_pct"]=100*d.energy/d.capacityKWh;
                    row["Battery_kW"]=d.batteryKW;
                }
                for(size_t j=0;j<w.size();j++){
                    auto &e=w[j];string p="W"+to_string(j+1)+"_";
                    row[p+"Load_N"]=e.load;row[p+"Compression_mm"]=1000*e.compression;
                    row[p+"Slip_deg"]=atan2(e.sideSlip,max(.5,sqrt(max(0.,e.groundSpeed*e.groundSpeed-e.sideSlip*e.sideSlip))))/rad;
                    row[p+"SlipRatio"]=e.longSlip/max(1.,e.groundSpeed);
                    row[p+"RPM"]=e.rate*30/pi;
                    row[p+"Fx_N"]=e.longitudinalN;row[p+"Fy_N"]=e.lateralN;
                    row[p+"Utilization"]=e.utilization;row[p+"Angle_deg"]=e.roadAngle/rad;row[p+"Pressure"]=e.absPressure;
                }
                if(sweep)row[out.x]=point;
                out.rows.push_back(row);
            }
            if(done)break;
        }
    }
    for(auto &sample:out.rows){
        double h=(sweep&&req.sweep=="altitude"?sample.at(out.x):req.values.at("altitude"))*.3048;
        sample["PlanetID"]=int(world);
        sample["Gravity_mps2"]=gravity*pow(radius/(radius+h),2);
        Environment airTest;airTest.planet=world;airTest.altitude=h;
        airTest.isaOffsetK=sweep&&req.sweep=="isa"?sample.at(out.x):req.values.at("isa");
        sample["Density_kgm3"]=airTest.atmosphere().density;
        sample["SurfaceID"]=int(terrain);
        sample["BaseMu"]=friction(terrain);
        sample["TerrainGrip"]=m.spec.road.terrainGrip(terrain);
    }
    out.ms=chrono::duration<double,milli>(chrono::steady_clock::now()-begin).count();
    return out;
}

