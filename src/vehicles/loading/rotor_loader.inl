// Included in fleet::legacy after the PCFS XML helpers.
// Read the angle/value keys of the supplied Unity polar curves. No Unity runtime required.
inline shared_ptr<const BladePolar> readBladePolar(const fs::path &path){
    ifstream file(path);
    if(!file)throw runtime_error("Cannot read blade polar "+path.string());
    vector<pair<double,double>> curves[2];
    string line;
    int channel=-1;
    bool pending=false;
    double angle=0;
    if(path.extension()==".csv"){
        if(!getline(file,line)||line!="Alpha_deg,CL,CD")
            throw runtime_error("Expected Alpha_deg,CL,CD header in "+path.string());
        while(getline(file,line)){
            if(line.empty())continue;
            auto i=line.find(','),j=line.rfind(',');
            if(i==j||line.find(',',i+1)!=j)throw runtime_error("Invalid blade CSV row in "+path.string());
            angle=number(line.substr(0,i),"blade angle");
            curves[0].emplace_back(angle,number(line.substr(i+1,j-i-1),"lift coefficient"));
            curves[1].emplace_back(angle,number(line.substr(j+1),"drag coefficient"));
        }
    }else while(getline(file,line)){
        if(!line.empty()&&line.back()=='\r')line.pop_back();
        if(line.size()>2&&line.starts_with("  ")&&line[2]!=' '){
            if(pending)throw runtime_error("Missing blade polar value");
            channel=line=="  liftCurve:"?0:line=="  dragCurve:"?1:-1;
        }
        if(channel<0)continue;
        if(line.starts_with("      time: ")){
            if(pending)throw runtime_error("Duplicate blade polar angle");
            angle=number(line.substr(12),"blade angle");
            pending=true;
        }else if(line.starts_with("      value: ")){
            if(!pending)throw runtime_error("Missing blade polar angle");
            curves[channel].emplace_back(angle,number(line.substr(13),"blade coefficient"));
            pending=false;
        }
    }
    auto polar=make_shared<BladePolar>();
    if(pending||curves[0].size()<2||curves[0].size()!=curves[1].size())
        throw runtime_error("Expected matching lift and drag curves in "+path.string());
    for(size_t i=0;i<curves[0].size();i++){
        auto [x,cl]=curves[0][i];
        auto [y,cd]=curves[1][i];
        if(!isfinite(x+cl+cd)||x!=y||cd<0||(i&&x<=curves[0][i-1].first))
            throw runtime_error("Invalid blade polar keys in "+path.string());
        polar->points.push_back({x,cl,cd});
    }
    if(polar->points.front().angle>=0||polar->points.back().angle<=0)
        throw runtime_error("Polar must cover positive and negative incidence");
    return polar;
}
inline map<string,double*> helicopterParameters(Helicopter &h){
    auto &main=h.hubs.at(0);
    auto &st=h.stabilator;
    map<string,double*> fields={{"MainSolver",&main.blade.mode},
        {"StabMode",&st.mode},{"StabLowKt",&st.lowKt},{"StabHighKt",&st.highKt},
        {"StabLowDeg",&st.lowDeg},{"StabHighDeg",&st.highDeg},{"StabSlew",&st.slew},
        {"StabCollectiveGain",&st.collectiveGain},{"StabReferenceDeg",&st.referenceDeg},
        {"StabPitchRateGain",&st.pitchRateGain},
        {"RadialStations",&main.blade.radial},{"AzimuthStations",&main.blade.azimuth},
        {"MainTrackFlow",&main.trackFlow},
        {"MainFlapDynamics",&main.flapDynamics},{"MainHubModel",&main.hubModel},
        {"MainFlapInertia",&main.I_beta},{"MainHingeOffset",&main.e},{"MainFlapStiffness",&main.k_beta},
        {"MainBladeCount",&main.configuredBlades},{"MainLiftSlope",&main.a},{"MainLiftOffset",&main.cl0},
        {"RollGain",&h.rateGain.x},{"PitchGain",&h.rateGain.y},{"YawGain",&h.rateGain.z},
        {"SasAuthority",&h.authority},{"ServoSeconds",&h.response},{"GovernorGain",&h.gain},
        {"GovernorLimit",&h.limit},{"DragX",&h.dragArea.x},{"DragY",&h.dragArea.y},{"DragZ",&h.dragArea.z},
        {"MainEffectiveRadius",&h.hubs.at(0).B},{"MainProfileDrag",&h.hubs.at(0).cd0}};
    if(h.hubs.size()>1){
        fields["TailSolver"]=&h.hubs[1].blade.mode;
        fields["TailTrackFlow"]=&h.hubs[1].trackFlow;
    }
    return fields;
}
inline void applyHelicopter(Helicopter &h,const map<string,string> &settings){
    auto fields=helicopterParameters(h);
    for(auto &[key,value]:settings){
        if(!fields.count(key))throw runtime_error("Unknown helicopter parameter "+key);
        double x=number(value,key);
        double minimum=key=="MainLiftOffset"?-2.:key=="StabLowDeg"||key=="StabHighDeg"||
            key=="StabCollectiveGain"||key=="StabPitchRateGain"||key=="StabReferenceDeg"?-10.:0.;
        if(!isfinite(x)||x<minimum||x>100000)throw runtime_error("Invalid helicopter parameter "+key);
        *fields.at(key)=x;
    }
    auto &main=h.hubs.at(0);
    auto integer=[](double x,int lo,int hi){return x>=lo&&x<=hi&&floor(x)==x;};
    auto &st=h.stabilator;
    if(!integer(st.mode,0,2)||st.highKt<=st.lowKt||st.highKt>500||st.slew<=0||st.slew>180||
       max({st.lowDeg,st.highDeg,st.referenceDeg})>35||max(abs(st.collectiveGain),abs(st.pitchRateGain))>10)
        throw runtime_error("Invalid stabilator mode, breakpoints, angles, gains or slew rate");
    if(!integer(main.configuredBlades,1,12)||!integer(main.blade.radial,4,96)||
       !integer(main.blade.azimuth,8,180)||main.a<=0||main.I_beta<=0||main.e>=1)
        throw runtime_error("Check blade count, hinge offset, inertia, lift slope and resolution");
    if(!integer(main.flapDynamics,0,1)||!integer(main.hubModel,0,1))
        throw runtime_error("MainFlapDynamics and MainHubModel accept 0 or 1");
    if(main.flapDynamics&&(!main.blade.mode||!main.cyclic||!main.dynamic))
        throw runtime_error("Transient flapping requires MainSolver 1-5, cyclic flapping and dynamic inflow");
    main.blades=int(main.configuredBlades);
    for(auto &hub:h.hubs){
        if(!integer(hub.trackFlow,0,1))throw runtime_error("TrackFlow must be 0 or 1");
        auto &model=hub.blade;
        if(!integer(model.mode,0,5))throw runtime_error("Rotor solver must be an integer from 0 through 5");
        model.radial=main.blade.radial;
        model.azimuth=main.blade.azimuth;
        if(model.mode==2||model.mode>=4){
            for(auto &station:model.stations){
                if(station.file.empty())throw runtime_error("Blade polar path missing");
                if(!station.polar)station.polar=readBladePolar(station.file);
            }
        }
    }
    if(h.authority>.1||h.response<.001||h.response>2||h.rateGain.length()>10||
       h.gain<=0||h.limit<=0||h.hubs[0].B<=h.hubs[0].R0||h.hubs[0].B>1)
        throw runtime_error("Check SAS, governor and effective radius limits");
}
inline void readHelicopter(const E &root, Rig &r, Spec &s, const Assets &assets,const fs::path &folder)
{
    auto &h = r.heli;
    auto &aero = root.child("Aerodynamics");
    auto &engine = root.child("Motors").child("Motors").children.at(r.rotorMotor);
    auto &trans = engine.child("Transmission");
    auto &links = trans.child("RotorLinks").children;
    auto &groups = trans.child("Groups").children;
    auto &xml = aero.child("Rotors").children;
    bool twin=engine.attr("Type")=="TurboshaftEngine";
    if (xml.empty() || links.size()!=xml.size() || groups.size()!=links.size() ||
        (!twin && engine.attr("Type") != "PistonEngine"))
        throw runtime_error("Expected one transmission link and animation group per rotor");
    for (auto &e : xml)
    {
        auto &b = h.hubs.emplace_back();
        b.blades = index(num(e, "bladeCount"));
        b.R = num(e, "radius");
        b.B = num(e, "effectiveRadius");
        // Some Silantro tail disks specify the effective radius in metres.
        if(twin && b.B>1 && b.R>0)b.B/=b.R;
        b.R0 = num(e, "effectiveRootCutout");
        b.c = num(e, "chord");
        b.k = num(e, "twist");
        b.a = num(e, "liftSlope");
        b.cl0 = num(e, "liftOffset");
        b.cd0 = num(e, "drag");
        b.configuredBlades=b.blades;
        auto &model=b.blade;
        model.mode=e.child("useAirfoilPolars").text=="true"?2:0;
        auto station=[&](double x,double chord,double twist,string name){
            if(x<0||x>1||chord<=0||(!model.stations.empty()&&x<=model.stations.back().radius))
                throw runtime_error("Invalid blade station geometry");
            model.stations.push_back({x,chord,twist,name.empty()?fs::path{}:folder/name,{}});
        };
        for(auto &item:e.child("BladeAerodynamics").child("Sections").children)
            station(attr(item,"Radius"),attr(item,"Chord"),attr(item,"Twist")*rad,item.attr("Airfoil"));
        if(model.stations.empty()){
            station(0,b.c,0,e.child("RootAirfoil").text);
            station(1,b.c,-b.k,e.child("TipAirfoil").text);
        }
        if(model.stations.size()<2)throw runtime_error("Expected at least two blade stations");
        b.e = num(e, "effectiveHingeOffset");
        b.theta_beta = num(e, "pitchFlapCoupling");
        b.I_beta = num(e, "flapInertia");
        b.k_beta = num(e, "flapStiffness");
        b.designRPM = num(e, "designRPM");
        b.inertia = num(e, "rotationalInertia");
        b.cyclic = e.child("cyclicFlapping").text == "true";
        b.dynamic = e.child("useDynamicInflow").text == "true";
        b.mount = position(e.child("Position"));
        auto &o = e.child("Orientation");
        b.frame = Q::rotation(Z * (num(o, "Y") * rad)) * Q::rotation(Y * (num(o, "X") * rad)) *
                  Q::rotation(X * (-num(o, "Z") * rad));
        if (b.blades < 1 || min({b.R, b.c, b.a, b.I_beta, b.inertia, b.designRPM}) <= 0 || b.B <= b.R0 || b.R0 < 0 ||
            b.B > 1 || b.e >= 1 || b.e < 0)
            throw runtime_error("Invalid rotor " + e.attr("Name"));
    }
    h.inertia = num(engine, "MomentOfInertia");
    h.friction = num(engine, "EngineFriction");
    h.cap = num(engine, "MaxFrictionTorque");
    if(!twin){
    h.idlePressure = num(engine, "IdleManifoldInHg");
    h.ratedPressure = num(engine, "RatedManifoldInHg");
    }
    for (auto &cmd : root.child("Commands").child("Cmds").children)
        if(!twin && cmd.attr("Onpress")=="TogglePistonClutch" && cmd.attr("Id")=="C")
            h.beltClutch=true;
        else if (cmd.attr("Onpress") == "SetEngineStarterOn" && cmd.attr("Id").size() == 1)
            h.startKey = char(toupper((unsigned char)cmd.attr("Id")[0]));
    if(!twin){
    h.starterTorque = num(engine, "StarterTorque");
    h.cutout = num(engine, "StarterCutoutRPM");
    if (min(h.starterTorque, h.cutout) <= 0)
        throw runtime_error("Invalid helicopter starter");
    h.idle = num(engine, "IdleRPM");
    h.idleTorque = num(engine, "IdleTorque");
    if(h.beltClutch && !(h.idlePressure>0 && h.ratedPressure>h.idlePressure))
        throw runtime_error("Invalid IdleManifoldInHg or RatedManifoldInHg");
    if(h.beltClutch && (h.idle<=h.cutout || h.idleTorque<=0))
        throw runtime_error("Invalid belt clutch idle or cutout");
    r.engines.at(r.rotorMotor).maxRPM = num(engine, "MaxRPM");
    for (auto &t : engine.child("Torque").child("TorqueCurve").children)
        h.curve.push_back(number(t.text, "TorqueCurve"));
    }
    for (auto &action : root.child("Avionics").child("Actions").children)
        if (action.child("Name").text == "RpmGovernor" && action.child("Active").text == "true")
        {
            auto &args = action.child("Arguments").children;
            h.rpm = h.target = number(args.at(0).text, "Governor RPM");
            h.gain = number(args.at(1).text, "Governor gain");
            h.limit = number(args.at(2).text, "Governor limit");
        }
    if(twin){
        r.hasParking=!root.child("Chassis").child("Wheels").children.empty();
        h.inertia=h.friction=h.cap=0;
        size_t i=0;
        for(auto &m:root.child("Motors").child("Motors").children){
            auto &e=r.engines.at(i++);
            e.jet=false;e.pounds=num(m,"FuelLbs");e.capacity=num(m,"MaxFuelLbs");
            e.idlePph=num(m,"IdleFuelFlowPph");e.maxRPM=num(m,"MaxRPM");e.idle=num(m,"IdleRatio")*e.maxRPM;
            auto watts=num(m,"RatedPower"),psfc=num(m,"Psfc");
            if(min({watts,psfc,h.target,e.maxRPM})<=0||e.idlePph<0||e.capacity<e.pounds||num(m,"PowerLapseExponent")<0||abs(num(m,"DesignRPM")-h.target)>1||e.pounds<0)
                throw runtime_error("Invalid coupled turboshaft ratings");
            h.shafts.push_back({watts,num(m,"PowerLapseExponent"),psfc,watts*30/(pi*h.target)});
            h.inertia+=num(m,"MomentOfInertia");h.friction+=num(m,"EngineFriction");h.cap+=num(m,"MaxFrictionTorque");
        }
        // Combined starter and light-off approximation for the shared gearbox.
        double seconds=num(engine,"StarterSpoolTimeSec");
        double starterN2=num(engine,"StarterMaxN2");
        h.cutout=h.target*num(engine,"LightOffN2");
        if(seconds<=0||h.cutout<=0||starterN2*h.target<h.cutout)throw runtime_error("Invalid turboshaft starter");
        h.starterTorque=h.inertia*h.target*starterN2*pi/30/seconds+h.cap;
    }
    if ((!twin && h.curve.size() != 20) || min({h.target, h.inertia, h.gain, h.limit}) <= 0)
        throw runtime_error("Invalid rotor torque curve or governor");
    for (size_t j = 0; j < links.size(); j++)
    {
        int i = index(num(links[j], "RotorIndex"));
        auto &b = h.hubs.at(i);
        b.ratio = num(links[j], "GearRatio");
        h.inertia += b.inertia * b.ratio * b.ratio;
        for (auto &g : r.groups)
            if (g.name == groups[j].text)
            {
                g.source = "RotorTurn";
                g.index = i;
                // Drive the blades from the actual shaft phase instead of the legacy approximate visual multiplier.
                for (auto &l : g.links)
                    l.scale = 1;
            }
    }
    if(any_of(h.hubs.begin(),h.hubs.end(),[](auto &b){return b.ratio<=0;}))
        throw runtime_error("Invalid rotor links");
    s.kind = Kind::Rotor;
    s.engine = twin ? Engine::Turbine : Engine::Piston;
    s.span = h.hubs[0].R * 2;
    s.bodyRadius = s.span * .6;
    s.rating = h.target * pi / 30 * h.available();
    s.gear = 1 / h.hubs[0].ratio;
    s.consumption = 0;
    s.fuel = num(engine, "FuelLbs") * .45359237;
    s.area = num(aero.child("CrossSectionAreas"), "Z") * .3048 * .3048;
    auto area = [&](string axis) {
        return .3048 * .3048 * num(aero.child("CrossSectionAreas"), axis) *
               num(aero.child("CrossSectionDragCoefficients"), axis);
    };
    h.dragArea = {area("Z"), area("X"), area("Y")};
    s.aero.drag = 0; // Per-axis body drag is applied with the hub forces.
    for (auto &f : aero.child("Airfoils").children)
        if (f.attr("Ignore") != "true" && f.attr("Role")!="Wing")
        {
            double ar = attr(f, "AR");
            h.stabilizers.push_back(
                {position(f.child("Position")), Q::rotation(X * (attr(f, "Dihedral") * rad)).rotate(Z),
                 attr(f, "Area") * .3048 * .3048, attr(f, "Cd"), attr(f, "K"), 2 * pi * ar / (ar + 2)});
        }
    applyHelicopter(h,root.child("HelicopterDynamics").attrs);
    for(auto &hub:h.hubs)for(auto &st:hub.blade.stations)
        if(st.polar)s.polarFiles.emplace_back(st.file,fs::last_write_time(st.file));
    if(s.rating<=0)throw runtime_error("Invalid rotor power");
}
inline void readSkids(const E &root,Spec &s,const Assets &assets){
    auto &ground = root.child("GroundPoints");
    for (auto &p : ground.child("Points").children)
    {
        Wheel w;
        if (p.attr("SubmeshName").empty())
            w.mount = position(p.child("Point"));
        else
        {
            w.mount = assets.contacts.at({p.attr("SubmeshName"), vertexIndex(p)});
            if (w.mount.length() == 0)
                throw runtime_error("Unresolved ground point " + p.attr("SubmeshName"));
        }
        w.radius = 0;
        w.spring = attr(ground, "Reaction");
        w.damper = attr(ground, "Damping");
        s.wheels.push_back(w);
    }

}
