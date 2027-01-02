// Included inside fleet::legacy. Only pre-profile files need identity aliases.
inline string soundProfile(const fs::path &file,const E &root){
    if(root.attrs.contains("SoundProfile")){
        auto value=root.attr("SoundProfile");
        for(auto key:{"Standard","Sport","Diesel","V8","PistonRotor","F110","GearedV12","TurboV12","TwinTurboshaft"})
            if(value==key)return value;
        throw runtime_error("Unknown SoundProfile '"+value+"'");
    }
    auto folder=file.parent_path().filename().string();
    if(!_stricmp(folder.c_str(),"Bavaria"))return "Sport";
    if(!_stricmp(folder.c_str(),"ArmoredCar"))return "Diesel";
    if(!_stricmp(folder.c_str(),"Corvette"))return "V8";
    if(!_stricmp(folder.c_str(),"R44"))return "PistonRotor";
    if(folder=="F14B"||folder=="F15D"||folder=="F16")return "F110";
    return "Standard";
}
inline bool dynamicWind(const E &root){
    auto mode=root.child("Aerodynamics").child("WindSound").attr("Response","Standard");
    if(mode!="Standard" && mode!="Dynamic")
        throw runtime_error("Unknown WindSound Response '"+mode+"'");
    return mode=="Dynamic";
}
inline int openSide(const E &seat){
    auto side=seat.attr("AcousticOpening","None");
    if(side=="None")return 0;
    if(side=="Left")return -1;
    if(side=="Right")return 1;
    throw runtime_error("Invalid AcousticOpening '"+side+"'");
}
inline string vortexRecording(const E &root){
    auto &aero=root.child("Aerodynamics");
    if(!aero.attrs.contains("RotorVortexFile"))return {};
    auto file=aero.attr("RotorVortexFile");
    if(aero.child("Rotors").children.empty() || file.find_first_of(":/\\")!=string::npos ||
       fs::path(file).extension()!=".wav")
        throw runtime_error("RotorVortexFile requires rotors and a local .wav filename");
    return file;
}
inline VehicleOptions vehicleOptions(const fs::path &file,const E &root){
    if(root.tag!="XMLObject")throw runtime_error("Expected XMLObject root");
    for(auto key:{"DefaultVariant","ExpeditionMast"})
        if(root.attr(key,"false")!="false" && root.attr(key)!="true")
            throw runtime_error(string("Expected true or false for ")+key);
    if(root.attrs.contains("FlightSystem") && root.attr("FlightSystem")!="Raceta")
        throw runtime_error("Unknown FlightSystem '"+root.attr("FlightSystem")+"'");
    if(root.attrs.contains("FlyByWire") && (root.attr("FlyByWire")!="F16" || root.attrs.contains("FlightSystem")))
        throw runtime_error("Invalid or incompatible FlyByWire '"+root.attr("FlyByWire")+"'");
    VehicleOptions o;
    o.inputActions=input::parseActions(root);
    o.sound=soundProfile(file,root);
    auto &aero=root.child("Aerodynamics");
    if(aero.attrs.contains("MainSoundBlades")){
        double blades=attr(aero,"MainSoundBlades");
        if(o.sound!="PistonRotor" || aero.child("Rotors").children.empty() ||
           blades<1 || blades>12 || blades!=floor(blades))
            throw runtime_error("MainSoundBlades requires PistonRotor and an integer from 1 to 12");
        o.mainSoundBlades=int(blades);
    }
    o.twinShaft=o.sound=="TwinTurboshaft";
    if(o.twinShaft){
        auto &motors=root.child("Motors").child("Motors").children;
        auto &aero=root.child("Aerodynamics");
        if(motors.size()!=2 || aero.child("Rotors").children.size()!=2 ||
           aero.child("RotorVersion").text!="Silantro" ||
           !all_of(motors.begin(),motors.end(),[](auto &m){return m.attr("Type")=="TurboshaftEngine";}))
            throw runtime_error("TwinTurboshaft SoundProfile needs two turboshafts and main and tail rotors");
        int mainLoops=0;
        for(auto &motor:motors)for(auto &clip:motor.child("Sounds").children){
            if(!clip.attrs.contains("SoundRole"))continue;
            if(clip.attr("SoundRole")!="MainRotor" || clip.child("SoundSource").text!="RPM" ||
               clip.child("SoundFile").text.empty())throw runtime_error("Invalid rotor SoundRole");
            ++mainLoops;
        }
        if(mainLoops!=1)throw runtime_error("TwinTurboshaft needs one SoundRole MainRotor RPM recording");
    }
    if(o.sound=="GearedV12" || o.sound=="TurboV12"){
        const auto &motors=root.child("Motors").child("Motors").children;
        if(motors.empty() || motors.size()>4 || !all_of(motors.begin(),motors.end(),[](auto &m){
            return m.attr("Type")=="TurboPistonEngine" &&
                   m.child("Transmission").child("AirfoilLinks").children.size()==1;
        }))throw runtime_error("V12 SoundProfile requires 1-4 turbo piston engines with one propeller each");
    }
    const auto &jetMotors=root.child("Motors").child("Motors").children;
    for(auto &motor:jetMotors)if(motor.attrs.contains("JetStartKey")){
        auto key=motor.attr("JetStartKey");
        if(jetMotors.size()!=1 || motor.attr("Type")!="TurbofanEngine" || o.sound!="F110" ||
           key.size()!=1 || key[0]<'A' || key[0]>'Z')
            throw runtime_error("JetStartKey requires A-Z on a single F110 turbofan");
    }
    for(auto &act:root.child("Avionics").child("Actuators").children)
        if(act.attrs.contains("SoundRole") && (act.attr("SoundRole")!="PoweredCanopy" ||
           act.child("Name").text!="Canopy"))
            throw runtime_error("Expected SoundRole PoweredCanopy on the canopy actuator");
    o.dynamicAir=dynamicWind(root);
    vortexRecording(root);
    o.legacySound=!root.attrs.contains("SoundProfile") && o.sound!="Standard";
    bool electric=false;
    for(auto &motor:root.child("Motors").child("Motors").children)
        electric|=motor.attr("Type")=="ElectricMotor";
    bool configured=false;
    for(auto key:{"ExpeditionMast","SuspensionReferenceGravity","SuspensionScale","TitanPowerScale","TitanSlipAllowance"})
        configured|=root.attrs.contains(key);
    if(!configured && electric && (file.stem()=="Kestrel" || file.parent_path().filename()=="Kestrel")){
        o.legacyRover=o.mast=true;
        o.referenceGravity=surfaceGravity(Body::Titan);
        o.suspensionScale=.64;
        o.titanPower=1.25;
        o.titanSlip=.65;
    }
    if(configured){
        if(!electric)throw runtime_error("Expedition settings require ElectricMotor");
        o.mast=root.attr("ExpeditionMast")=="true";
        if(root.attrs.contains("SuspensionScale")&&!root.attrs.contains("SuspensionReferenceGravity"))
            throw runtime_error("SuspensionScale requires SuspensionReferenceGravity");
        auto positive=[&](string key,double fallback){
            if(!root.attrs.contains(key))return fallback;
            double x=attr(root,key);
            if(x<=0)throw runtime_error("Expected positive "+key);
            return x;
        };
        o.referenceGravity=positive("SuspensionReferenceGravity",0);
        o.suspensionScale=positive("SuspensionScale",1);
        o.titanPower=positive("TitanPowerScale",1);
        if(root.attrs.contains("TitanSlipAllowance")){
            o.titanSlip=attr(root,"TitanSlipAllowance");
            if(o.titanSlip<0||o.titanSlip>1)throw runtime_error("TitanSlipAllowance outside [0,1]");
        }
    }
    bool hasMount=false;
    for(auto &m:root.children)if(m.tag=="ExpeditionMount"){
        if(hasMount || !o.mast || !electric)
            throw runtime_error("Expected a single ExpeditionMount with ExpeditionMast on an electric drive");
        hasMount=true;
        auto point=[&](const char *key){
            istringstream in(m.attr(key));
            V v;
            string extra;
            if(!(in>>v.x>>v.y>>v.z) || in>>extra || !(v.length()<100))
                throw runtime_error(string("Invalid ExpeditionMount ")+key);
            return v;
        };
        o.mastForward=point("Forward");
        o.mastAft=point("Aft");
        o.surveyCenter=point("Screen");
        o.surveyWidth=attr(m,"Width");
        double tilt=attr(m,"Tilt");
        if(!(o.surveyWidth>=.1 && o.surveyWidth<=2 && abs(tilt)<=85 &&
             (o.mastForward-o.mastAft).length()>.01))
            throw runtime_error("Invalid ExpeditionMount dimensions");
        o.surveyUp={sin(tilt*rad),0,cos(tilt*rad)};
    }
    return o;
}
