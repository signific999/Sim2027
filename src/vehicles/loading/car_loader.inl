inline void readDrive(const E &root, Rig &r, size_t id, bool sole)
{
    auto &car = r.car.active() ? r.car.extra.emplace_back() : static_cast<WheelDrive &>(r.car);
    car.motor = id;
    auto &engine = root.child("Motors").child("Motors").children.at(id);
    auto &t = engine.child("Transmission");
    car.gears = {num(t, "ReverseGearRatio"), 0};
    for (auto &gear : t.child("GearRatios").children)
    {
        if (index(attr(gear, "Gear")) != int(car.gears.size()) - 1 || attr(gear, "Ratio") <= 0)
            throw runtime_error("Invalid gear ratio");
        car.gears.push_back(attr(gear, "Ratio"));
    }
    car.selectedGear = car.initial = index(num(t, "Gear"));
    car.finalDrive = num(t, "DriveRatio");
    car.stall = num(t, "FluidClutchStallRPM");
    car.limited = t.attr("Type") == "LimitedSlip";
    car.peak = num(engine, "PeakTorque");
    // PCFS piston default curve, sampled uniformly from 0 to 10,000 RPM.
    constexpr double profile[] = {350, 362, 374, 384, 392, 398, 400, 400, 394, 382,
                                  366, 346, 322, 294, 258, 214, 167, 111, 55,  0};
    auto &points = engine.child("Torque").child("TorqueCurve").children;
    for (size_t i = 0; i < car.curve.size(); i++)
        car.curve[i] =
            points.size() == car.curve.size() ? number(points[i].text, "TorqueCurve") : profile[i] * car.peak / 400.;
    car.inertia = num(engine, "MomentOfInertia");
    car.friction = num(engine, "EngineFriction");
    car.loss = num(engine, "MaxFrictionTorque");
    car.idle = num(engine, "IdleRPM");
    car.idleTorque = num(engine, "IdleTorque");
    car.starter = num(engine, "StarterTorque");
    car.cutout = num(engine, "StarterCutoutRPM");
    car.lightOff = engine.child("LightOffRPM").text.empty() ? 0 : num(engine, "LightOffRPM");
    if (car.lightOff <= 0)
        car.lightOff = car.cutout;
    car.maxRPM = num(engine, "MaxRPM");
    car.fuelRate = num(engine, "NormalFuelRate") * .45359237 / 3600;
    if(engine.attr("Type")=="ElectricMotor"){
        auto &ev=engine.child("ElectricDrive");
        car.electric=true;
        car.powerKW=attr(ev,"PowerKW");
        car.energy=car.capacityKWh=attr(ev,"BatteryKWh");
        car.regenNm=attr(ev,"RegenNm");
        if(!(car.powerKW>0&&car.capacityKWh>0&&car.regenNm>=0&&car.regenNm<=car.peak
             &&car.gears.size()==3&&car.finalDrive>0&&car.peak>0&&car.maxRPM>0))
            throw runtime_error("Invalid electric drive");
    }
    if (car.initial < -1 || car.initial + 1 >= int(car.gears.size()) || car.gears[0] >= 0 ||
        (!car.electric && min({car.inertia, car.finalDrive, car.stall, car.peak, car.maxRPM, car.starter, car.cutout}) <= 0))
        throw runtime_error("Invalid automobile powertrain");
    auto &wheels = root.child("Chassis").child("Wheels").children;
    set<size_t> used;
    for (auto &w : t.child("WheelLinks").children)
    {
        int k = index(w.attr("WheelIndex").empty() ? num(w, "WheelIndex") : attr(w, "WheelIndex"));
        double ratio =
            w.child("GearRatio").text.empty() ? number(w.attr("GearRatio", "1"), "GearRatio") : num(w, "GearRatio");
        if (k < 0 || k >= int(wheels.size()) || !used.insert(k).second || !ratio)
            throw runtime_error("Invalid or duplicate WheelLink");
        car.links.push_back({size_t(k), ratio});
    }
    if (car.links.empty())
    {
        if (!sole)
            throw runtime_error("Multiple wheel transmissions require explicit WheelLinks");
        for (size_t k = 0; k < wheels.size(); k++)
            if (wheels[k].attr("Drive") == "true")
                car.links.push_back({k, 1.});
    }
    if (car.links.empty())
        throw runtime_error("No driven wheels for transmission");
    if (!t.child("Efficiency").text.empty())
        car.efficiency = num(t, "Efficiency");
    if (!t.child("LockingGain").text.empty())
        car.biasGain = num(t, "LockingGain");
    if (!t.child("LockingLimitNm").text.empty())
        car.biasLimit = num(t, "LockingLimitNm");
    if (car.efficiency < 0 || car.efficiency > 1 || min(car.biasLimit, car.biasGain) < 0)
        throw runtime_error("Invalid transmission parameters");
    // Opt in per transmission. Unspecified vehicles keep legacy fluid slip.
    auto &over=t.child("Overrun");
    if(!over.tag.empty()){
        car.lockRPM=attr(over,"LockRPM");
        car.releaseRPM=attr(over,"ReleaseRPM");
        car.lockSeconds=attr(over,"EngageSeconds");
        car.pumpingNm=attr(over,"PumpingNm");
        if(!(car.idle<car.releaseRPM && car.releaseRPM<car.lockRPM &&
             car.lockRPM<car.maxRPM && car.lockSeconds>0 && car.pumpingNm>=0 &&
             car.efficiency>0))
            throw runtime_error("Invalid transmission Overrun parameters");
    }
    auto &e = r.engines.at(id);
    e.jet = false;
    e.pounds = num(engine, "FuelLbs");
    e.capacity = num(engine, "MaxFuelLbs");
    auto mode = engine.child("FuelSystem").attr("Mode", root.child("FuelSystem").attr("Mode", "Auto"));
    car.metered = mode == "Finite" || (mode == "Auto" && car.fuelRate > 0 && e.capacity > 0);
    e.maxRPM = car.maxRPM;
}
inline void readEquipment(const E &root, Rig &r, Assets &assets)
{
    auto &car = r.car;
    for (auto &cmd : root.child("Commands").child("Cmds").children)
    {
        auto fn = cmd.attr("Onpress");
        if (fn.empty())
            fn = cmd.attr("Onheld");
        auto &args = cmd.child("Arguments").children;
        if (fn == "IncreaseMaterialEmission")
            for (size_t i = 2; i < args.size(); ++i)
                assets.dimmers.insert(args[i].text);
        auto mods = cmd.child("Modifiers").text;
        car.commands.push_back({cmd.attr("Id"), fn, attr(cmd, "Data"), mods.find("Shift") != string::npos, false,
                                args.empty() ? "" : args.front().text, mods.find("Control") != string::npos});
        if (!cmd.attr("MotorIndex").empty())
            car.commands.back().motor = index(attr(cmd, "MotorIndex"));
        else if (fn == "SetEngineStarterOn" && !args.empty() && !args.front().text.empty())
            car.commands.back().motor = index(number(args.front().text, "starter motor"));
        if (fn == "IncreaseValue" && !args.empty())
            car.adjustments[args.front().text] = 0;
    }
    using Input=Automobile::LightInput;
    static const map<string,Input::Kind> channels={
        {"Engine",Input::Engine},{"Brake",Input::Brake},{"Reverse",Input::Reverse},{"Always",Input::Always},
        {"Running",Input::Running},{"DRL",Input::DRL},{"SignalLeft",Input::SignalLeft},{"SignalRight",Input::SignalRight},
        {"LeftActive",Input::LeftActive},{"RightActive",Input::RightActive}};
    set<pair<string,bool>> accessoryKeys;
    for (const auto &cmd : car.commands) {
        if (cmd.fn != "ToggleAccessory") continue;
        if (cmd.target.empty() || channels.count(cmd.target) ||
            cmd.id.size()!=1 || cmd.id[0]<'A' || cmd.id[0]>'Z' || cmd.control ||
            !accessoryKeys.emplace(cmd.id,cmd.shifted).second)
            throw runtime_error("Invalid or duplicate ToggleAccessory key: " + cmd.id);
        car.switches.emplace(cmd.target,false);
    }
    for(auto &panel:root.child("Avionics").children)if(panel.tag=="CarCluster"){
        auto &c=car.cluster;
        if(c.installed || panel.attr("Model")!="Coolant" || !assets.isCar || (!assets.inspect && !car.active()) || car.electric)
            throw runtime_error("Invalid CarCluster model or drivetrain");
        c.installed=true;
        c.lowFuel=number(panel.attr("LowFuelPercent","15"),"LowFuelPercent")*.01;
        if(!(c.lowFuel>0 && c.lowFuel<=1))throw runtime_error("Invalid LowFuelPercent");
        for(auto key:{"Headlamps","HighBeam","Fog","Belt"})
            if(!car.switches.count(key))throw runtime_error(string("Missing CarCluster switch ")+key);
        set<string> names;
        int i=0;
        for(auto key:{"Low","High","Fog","Left","Right","Hazard","Belt","Park","Fuel","Engine"}){
            auto name=panel.attr(key);
            if(name.empty() || !names.insert(name).second)throw runtime_error(string("Invalid CarCluster node ")+key);
            c.names[i++]=name;
            assets.animated.emplace(0,name);
        }
    }
    for (auto &e : root.child("Lights").children) {
        if (e.tag!="Lens" && e.tag!="Spot" && e.tag!="Point") continue;
        auto &f=car.fixtures.emplace_back();
        auto resolveInput=[&](const string &key)->Input{
            auto k=e.attr(key);
            if(k.empty() && key!="Source") return {};
            if(car.switches.count(k)) return {Input::Switch,k};
            if(auto it=channels.find(k);it!=channels.end()) return {it->second,{}};
            throw runtime_error("Unknown light input on "+e.tag+" "+key+" "+k);
        };
        f.source=resolveInput("Source");
        f.requiresOn=resolveInput("Requires");
        f.unlessOn=resolveInput("Unless");
        if (e.tag=="Lens") {
            auto name=e.attr("Material"), mode=e.attr("Mode");
            if (name.empty()) throw runtime_error("Missing lens material");
            f.lens=assets.lenses.emplace(name,int(assets.lenses.size())).first->second;
            f.level=mode=="Dim"?1:mode=="Bright"?2:mode=="White"?3:0;
            if (!f.level || f.lens>=8) throw runtime_error("Invalid lens mode or more than eight lens materials");
            continue;
        }
        auto get=[&](string k){return number(e.attr(k),k);};
        f.at={get("X"),get("Y"),get("Z")};
        f.rgb={get("R"),get("G"),get("B")};
        f.range=get("Range");
        auto optical=[&](string key,string fallback,double low,double high){
            double x=number(e.attr(key,fallback),key);
            if(x<low || x>high)throw runtime_error("Invalid optical parameter "+key);
            return x;
        };
        f.bloom=optical("BloomIntensity","1",0,4);
        f.spread=optical("BloomRadius","1",.5,3);
        f.glare=optical("GlareIntensity","1",0,3);
        f.diffraction=optical("Diffraction",".05",0,1);
        f.size=number(e.attr("Size","0"),"Size");
        f.dayScale=number(e.attr("DayScale","1"),"DayScale");
        f.softRadius=number(e.attr("SoftRadius","0"),"SoftRadius");
        if(f.size<0 || f.size>f.range || f.dayScale<0 || f.dayScale>1 ||
           f.softRadius<0 || f.softRadius>f.range)
            throw runtime_error("Invalid vehicle light size, daylight scale or soft radius");
        if(!e.attr("GlowCone").empty()){
            double angle=get("GlowCone");
            if(e.tag!="Spot" || angle<=0 || angle>=90)throw runtime_error("Invalid spot glow angle");
            f.glowCone=cos(angle*rad);
        }
        if (!(f.range>0 && f.range<=2000 && min({f.rgb.x,f.rgb.y,f.rgb.z})>=0))
            throw runtime_error("Invalid lamp range or color");
        if(e.tag=="Spot"){
            double yaw=get("Yaw")*rad,pitch=get("Pitch")*rad,cone=get("Cone");
            if(!(cone>0 && cone<90))throw runtime_error("Invalid spot half angle");
            f.axis={cos(yaw)*cos(pitch),sin(yaw)*cos(pitch),sin(pitch)};
            f.cone=cos(cone*rad);
        }
        bool island=e.attr("Bake")=="Island";
        if(island || e.attr("Bake")=="Hangar"){
            if(e.tag!="Spot" || f.source.kind!=Input::Always || f.requiresOn.kind || f.unlessOn.kind
               || f.dayScale!=1 || f.size!=0 || f.rgb.x<=0)
                throw runtime_error("Hangar bake requires fixed work lights");
            XMFLOAT4 tint{1,float(f.rgb.y/f.rgb.x),float(f.rgb.z/f.rgb.x),0};
            if(!r.hangarGrid){
                r.hangarGrid=make_shared<vector<XMFLOAT4>>(GPU::hangarSize,XMFLOAT4{0,0,0,0});
                r.hangarTint=tint;
            }
            if(abs(tint.y-r.hangarTint.y)+abs(tint.z-r.hangarTint.z)>.001)
                throw runtime_error("Hangar work lights must share a tint");
            // Integrate each fixed cone once at load time. XYZ stores direction
            // weighted by power, W stores total incident power for broad fill.
            int nx=island?31:133,ny=island?32:27,nz=island?39:9;
            for(int z=0;z<nz;z++)for(int y=0;y<ny;y++)for(int x=0;x<nx;x++){
                V p=island?V{.5*y-12-9*3.87096,5-.5*x-9.14*3.87096,.5*z-16+10.4604*3.87096}
                          :V{2.*x-150,2.*y-26,9.+1.5*z};
                V d=f.at-p;
                double d2=d.dot(d);
                if(d2>=f.range*f.range || d2<1e-8)continue;
                V l=d*(1/sqrt(d2));
                double t=clamp((-l.dot(f.axis)-f.cone)/(.25*(1-f.cone)),0.,1.);
                double a=1-d2/(f.range*f.range);
                double power=f.rgb.x*a*a*t*t*(3-2*t)/(1+d2+f.softRadius*f.softRadius);
                auto &cell=(*r.hangarGrid)[(island?133*27*9:0)+x+nx*(y+ny*z)];
                cell.x+=float(l.x*power);cell.y+=float(l.y*power);
                cell.z+=float(l.z*power);cell.w+=float(power);
            }
            car.fixtures.pop_back();
        }
    }
    set<int> reserved;
    auto assign = [&](int preferred) {
        if (reserved.insert(preferred).second)
            return preferred;
        for (int slot : {4, 5, 0, 1, 3, 2})
            if (reserved.insert(slot).second)
                return slot;
        throw runtime_error("Display budget exceeded (six active feeds)");
    };
    for (auto &mirror : root.child("Mirrors").children)
    {
        string role = mirror.attr("Role", mirror.attr("Name"));
        int side = role.find("Left") != string::npos ? 1 : role.find("Right") != string::npos ? -1 : 0;
        int i = assign(side == 1 ? 0 : side == -1 ? 3 : 1);
        car.side[i] = side;
        car.mirrorZoom[i] = number(mirror.attr("Zoom", "1"), "Zoom");
        if (car.mirrorZoom[i] <= 0)
            throw runtime_error("Invalid mirror zoom");
        car.mirror[i] = mirror.attr("Material");
        assets.displays[car.mirror[i]] = i;
    }
    set<string> backups;
    auto &av = root.child("Avionics");
    for (auto &a : av.child("Actions").children)
    {
        if (a.child("Active").text != "true")
            continue;
        auto &data = a.child("Data").children;
        if (a.child("Name").text == "DriveGearIndicatorController")
        {
            auto &args = a.child("Arguments").children;
            for (size_t j = 0; j < min(data.size(), args.size()); j++)
            {
                car.indicators[data[j].text] = index(number(args[j].text, "gear"));
                assets.animated.emplace(0, data[j].text);
            }
        }
        if (a.child("Name").text == "BackupCameraController" && !data.empty())
            backups.insert(data[0].text);
    }
    for (auto &cam : av.child("Cameras").children)
    {
        if (cam.child("Materials").children.empty())
            continue;
        bool backup = backups.count(cam.attr("Name"));
        auto &condition = cam.child("Activation");
        int slot = assign(backup ? 2 : 4);
        auto &view = car.cameras[slot];
        view.point = position(cam.child("Location"));
        view.yaw = num(cam.child("Orientation"), "X");
        view.pitch = num(cam.child("Orientation"), "Y");
        view.aspect = num(cam, "AspectRatio");
        view.zoom = num(cam, "Zoom");
        view.width = clamp(index(num(cam.child("Size"), "Width")), 16, 2048);
        view.height = clamp(index(num(cam.child("Size"), "Height")), 16, 2048);
        view.gear = backup ? -1 : INT_MIN;
        if (condition.attr("Source") == "SelectedGear")
            view.gear = index(attr(condition, "Value"));
        for (auto &mat : cam.child("Materials").children)
        {
            if (backup)
                car.screen = mat.text;
            assets.displays[mat.text] = slot;
        }
    }
}
