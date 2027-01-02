#pragma once
#include "vehicle_cache.h"
#include "vehicle_definition.h"
#include "src/input/action_schema.h"
namespace fleet::legacy
{
inline double number(string value, string key)
{
    char *end = nullptr;
    double x = strtod(value.c_str(), &end);
    if (end == value.c_str() || *end || !isfinite(x))
        throw runtime_error("Missing or invalid " + key + " '" + value + "'");
    return x;
}
inline double num(const E &e, string k)
{
    return number(e.child(k).text, k);
}
inline double attr(const E &e, string k)
{
    return number(e.attr(k), k);
}
#include "vehicle_options.inl"
inline int index(double x)
{
    if (abs(x) > 100000 || trunc(x) != x)
        throw runtime_error("Invalid PCFS index");
    return int(x);
}
// FBX vertex IDs can be much larger than vehicle component indices.
inline int vertexIndex(const E &point)
{
    double value = attr(point, "Index");
    if (value < -1 || value > INT_MAX || trunc(value) != value)
        throw runtime_error("Invalid contact vertex index");
    return int(value);
}
inline V position(const E &e)
{
    return V{num(e, "Z"), -num(e, "X"), num(e, "Y")} * .3048;
}
#include "fixed_guns.inl"
#include "damage_profile.inl"
#include "prop_loader.inl"
#include "panel_loader.inl"
inline map<string,double*> flightParameters(Aero &a){
    return {{"LiftScale",&a.liftScale},{"Downwash",&a.downwash},{"Cd0",&a.drag},{"Induced",&a.induced},{"CL0",&a.zeroLift},{"LiftSlope",&a.liftSlope},
        {"MaxLift",&a.maxLift},{"FlapMaxLift",&a.flapMaxLift},{"IncidenceDrag",&a.incidenceDrag},{"RollAuthority",&a.authority.x},{"PitchAuthority",&a.authority.y},
        {"YawAuthority",&a.authority.z},{"RollDamping",&a.damping.x},{"PitchDamping",&a.damping.y},
        {"YawDamping",&a.damping.z},{"PitchStability",&a.pitchStability},{"YawStability",&a.yawStability}};
}
inline map<string,double*> roadParameters(RoadDynamics &p){
    return {{"DirtGrip",&p.dirtGrip},{"GrassGrip",&p.grassGrip},{"RockGrip",&p.rockGrip},
        {"FrontGrip",&p.frontGrip},{"RearGrip",&p.rearGrip},{"LongGrip",&p.longGrip},
        {"FrontSlope",&p.frontSlope},{"RearSlope",&p.rearSlope},{"SlipStiffness",&p.stiffness},
        {"LoadSensitivity",&p.loadSensitivity},{"SlidingGrip",&p.slide},{"Ackermann",&p.ackermann},
        {"FrontBar",&p.frontBar},{"RearBar",&p.rearBar},{"FrontSpring",&p.frontSpring},{"RearSpring",&p.rearSpring},
        {"FrontDamper",&p.frontDamper},{"RearDamper",&p.rearDamper},{"RollInertia",&p.rollScale},
        {"PitchInertia",&p.pitchScale},{"YawInertia",&p.yawScale},{"BrakeScale",&p.brakeScale},{"ABS",&p.absSlip}};
}
inline void applyRoad(RoadDynamics &p,const map<string,string> &values){
    auto fields=roadParameters(p);
    for(auto &[key,text]:values){
        if(!fields.count(key))throw runtime_error("Unknown RoadDynamics parameter "+key);
        double x=number(text,key);
        double lo=.05,hi=3;
        if(key=="DirtGrip"||key=="GrassGrip"||key=="RockGrip"){lo=.5;hi=1.5;}
        if(key.ends_with("Slope")||key=="SlipStiffness"){lo=1;hi=40;}
        if(key.ends_with("Bar")){lo=0;hi=250000;}
        if(key=="Ackermann"||key=="LoadSensitivity"||key=="ABS"){lo=0;hi=key=="Ackermann"?1:.4;}
        if(key=="SlidingGrip")hi=1;
        if(x<lo||x>hi)throw runtime_error("Outside road parameter range: "+key);
        *fields.at(key)=x;
    }
    p.enabled=true;
}
inline void applyFlightDynamics(Aero &a,const map<string,string> &parameters){
    auto fields=flightParameters(a);
    for(auto &[key,value]:parameters){
        if(!fields.count(key))throw runtime_error("Unknown FlightDynamics parameter "+key);
        *fields.at(key)=number(value,key);
    }
    if(a.liftScale<=0 || a.downwash<0 || a.downwash>1) throw runtime_error("Invalid lift scale or downwash");
    if(!parameters.empty()&&(min({a.drag,a.induced,a.incidenceDrag,a.flapMaxLift,a.damping.x,a.damping.y,a.damping.z})<0||
       min({a.zeroLift,a.maxLift,a.liftSlope,a.authority.x,a.authority.y,a.authority.z})<=0))
        throw runtime_error("Invalid FlightDynamics coefficients");
}
inline void readExterior(const E &root,Rig &r,Assets &assets,const map<string,int>&acts,
                         const map<string,int>&sections,bool cruiser){
    auto lookup=[](const map<string,int>&ids,string name){
        if(!ids.count(name))throw runtime_error("Unknown light binding "+name);
        return ids.at(name);
    };
#include "aircraft_lights.inl"
}
inline void controls(const E &root, Rig &r, Assets &assets)
{
    auto &av = root.child("Avionics");
    auto &control = root.child("Controls");
    for(auto &config:av.children){
        if(config.tag=="OxygenSupply"){
            if(r.oxygenLitres>0)throw runtime_error("Duplicate OxygenSupply");
            r.oxygenLitres=attr(config,"Litres");
            r.oxygenLitresPerHour=attr(config,"LitresPerHour");
            if(r.oxygenLitres<=0 || r.oxygenLitresPerHour<0)throw runtime_error("Invalid OxygenSupply");
        }
        if(config.tag!="Approach")continue;
        if(r.approach)throw runtime_error("Duplicate Approach");
        auto &a=r.approach.emplace();
        string airport=config.attr("Airport"), runway=config.attr("Runway"), radio=config.attr("Radio");
        a.rangeNm=attr(config,"RangeNm");
        if(airport.empty() || runway.empty() || radio.empty() || a.rangeNm<=0 || a.rangeNm>200)
            throw runtime_error("Invalid Approach");
        for(auto &rx:av.child("Radios").children)if(rx.child("Name").text==radio){
            if(a.mhz>0)throw runtime_error("Duplicate Approach radio "+radio);
            a.mhz=num(rx,"FrequencyStart");
            if(a.mhz<=0 || a.mhz<num(rx,"FrequencyMin") || a.mhz>num(rx,"FrequencyMax"))
                throw runtime_error("Invalid Approach frequency");
        }
        if(!a.mhz)throw runtime_error("Unknown Approach radio "+radio);
        for(auto &site:airfield::catalog().sites)if(site.id==airport){
            for(auto &strip:site.strips){
                auto sep=strip.name.find('/');
                if(strip.name.substr(0,sep)!=runway && strip.name.substr(sep+1)!=runway)continue;
                if(a.strip || strip.options.y)throw runtime_error("Ambiguous or closed Approach runway "+runway);
                a.strip=&strip;
                a.reverse=strip.name.substr(sep+1)==runway;
                a.course=fmod(atan2(double(strip.axis.z),double(strip.axis.w))/rad+(a.reverse?540.:360.),360.);
            }
            if(!a.strip)throw runtime_error("Unknown Approach runway "+runway);
        }
        if(!a.strip)cerr<<"Approach unavailable, missing airport "<<airport<<endl;
    }
    map<string, int> acts, sections;
    auto add = [](map<string, int> &ids, string name) {
        if (name.empty() || !ids.emplace(name, int(ids.size())).second)
            throw runtime_error("Missing or duplicate ID " + name);
    };
    auto lookup = [](const map<string, int> &ids, string name) {
        if (!ids.count(name))
            throw runtime_error("Unknown control reference " + name);
        return ids.at(name);
    };
    map<string, pair<string, int>> sources;
    set<string> pairedDial;
    string flapLink, flapKind;
    for (auto &e : av.child("Actions").children)
        if (e.child("Active").text == "true")
        {
            if (e.child("Name").text == "F14SweepGoverner")
            {
                auto &args = e.child("Arguments").children;
                r.sweepThreshold = args.empty() ? .05 : number(args[0].text, "flap threshold");
                r.sweepRate = args.size() < 2 ? 15 : number(args[1].text, "sweep rate");
                r.sweepLimit = args.size() < 3 ? 20 : number(args[2].text, "flap sweep limit");
                if (r.sweepRate <= 0)
                    throw runtime_error("Invalid sweep rate");
                auto &links = e.child("Data").children;
                if (links.empty())
                    throw runtime_error("Missing sweep control group");
                sources[links[0].text] = {"F14SweepGoverner", 0};
                if (links.size() > 1)
                    flapLink = links[1].text;
                if (links.size() > 2)
                    flapKind = links[2].text;
                continue;
            }
            int i = 0;
            if(e.child("Name").text=="AirspeedIndicatorController" && e.child("Data").children.size()==2)
                for(auto &channel:e.child("Data").children)pairedDial.insert(channel.text);
            if(e.child("Name").text=="EngineRPMController"||e.child("Name").text=="ManifoldPressureIndicatorController"||
               e.child("Name").text=="PropPitchMeterController"){
                i=index(number(e.child("Arguments").children.at(0).text,"motor index"));
                if(i<0||i>=int(r.engines.size()))throw runtime_error("Invalid instrument motor");
            }
            for (auto &v : e.child("Data").children)
                sources[v.text] = {e.child("Name").text, i++};
        }
    map<string, string> units;
    for (auto &e : av.child("Inputs").children)
        for (auto &g : e.child("Groups").children)
        {
            units[g.text] = e.child("Units").text;
            sources[g.text] = {e.child("Source").text, index(num(e, "Index"))};
        }
    for (auto &e : root.child("StartupProfiles").children)
    {
        auto name=e.attr("Name");
        auto &p=r.profiles[name];
        for(auto &control:e.children)if(control.tag=="Autopilot"){
            if(p.hold || !control.children.empty())throw runtime_error("Expected one Autopilot in "+name);
            p.hold.emplace().read(control.attrs);
        }
        for(auto &g:e.child("Groups").children)p.groups[g.attr("Name")]=attr(g,"Value");
        for(auto &m:e.child("Motors").children){
            int i=index(attr(m,"Index"));
            if(i<0||i>=int(r.engines.size()))throw runtime_error("Invalid startup motor");
            p.motors[i]=m.attr("State");
        }
        for(auto &t:e.child("Transmissions").children)p.gears[index(attr(t,"MotorIndex"))]=index(attr(t,"Gear"));
        if(name=="Ready for Takeoff"||name=="Parked"||(e.attr("Environment")=="Ground"&&e.attr("Default")=="true")){
            r.groundProfile=name;r.runwayProfile=p.groups;
        }
        if(e.attr("Default")=="true"&&e.attr("Environment")!="Ground"){r.airProfile=name;r.flightProfile=p.groups;}
    }
    auto &actuators = av.child("Actuators").children;
    for (auto &e : actuators)
        add(acts, e.child("Name").text);
    // Keep device mapping in Sim2027. Resolve the corresponding legacy actuator lists from the file.
    for (auto &cmd : root.child("Commands").child("Cmds").children)
        if (cmd.attr("Onpress") == "ToggleActuator" &&
            (cmd.attr("Id") == "G" || cmd.attr("Id") == "B" || cmd.attr("Id") == "C" ||
             (!r.deckFaces.empty() && cmd.attr("Id").starts_with("D")) ||
             (r.launchSpeed && cmd.attr("Id")=="J") || (r.tailHook.length() && cmd.attr("Id")=="H")))
            for (auto &arg : cmd.child("Arguments").children)
            {
                lookup(acts, arg.text);
                r.actuatorCommands[cmd.attr("Id")].push_back(arg.text);
            }
    for (auto &e : actuators)
    {
        auto &a = r.actuators.emplace_back();
        a.name = e.child("Name").text;
        a.target = a.value = attr(e, "Value");
        a.rate = attr(e, "Rate");
        for (auto &step : e.child("Steps").children)
            a.steps.push_back(number(step.text, "actuator step"));
        if (a.rate < 0 || !is_sorted(a.steps.begin(), a.steps.end()))
            throw runtime_error("Invalid actuator " + a.name);
        a.open = number(e.attr("Openvalue", "1"), "Openvalue");
        a.shut = number(e.attr("Closevalue", "0"), "Closevalue");
        if (a.name == "Nose Gear" && !acts.count("Gear Struts"))
            r.gearName = a.name;
        for (auto &g : e.child("Groups").children)
            sources[g.text] = {"Actuator", acts.at(a.name)};
        auto trigger=[&](string tag,string &fn, vector<int> &ids){
            auto &event=e.child(tag);
            fn=event.child("Name").text;
            for(auto &n:event.child("Arguments").children)
                if(acts.count(n.text))ids.push_back(lookup(acts,n.text));
        };
        trigger("OnOpened",a.onOpen,a.opened);
        trigger("OnClosed",a.onClose,a.closed);
        trigger("OnStepped",a.onStep,a.stepped);
    }
    if(!acts.count(r.gearName)&&r.actuatorCommands.count("G")&&!r.actuatorCommands.at("G").empty())r.gearName=r.actuatorCommands.at("G").front();
    if (acts.count("Gear Struts"))
        for (auto k : {"GearSafeL", "GearSafeR", "GearSafeN"})
            sources[k] = {"Actuator", acts.at("Gear Struts")};
    for (auto &e : control.child("Sections").children)
    {
        auto &s = r.sections.emplace_back();
        s.name = e.attr("Name");
        add(sections, s.name);
        s.behavior = e.child("Behavior").text;
        if (s.behavior != "Rotate" && s.behavior != "Translate" && s.behavior != "UVOffsets" &&
            s.behavior != "Visibility" && s.behavior != "Scale")
            throw runtime_error("Unsupported behavior " + s.behavior + " in " + s.name);
        auto axis = e.child("RotationType").text;
        if (axis.empty() || string("XYZ").find(axis[0]) == string::npos)
            throw runtime_error("Invalid axis " + s.name);
        s.axis = axis[0] - 'X';
        s.gain = num(e, "Gain");
        if (!e.child("Scaler").text.empty())
            s.visualScale = num(e, "Scaler");
        auto &visual = e.child("VisualMap");
        if (visual.child("Enabled").text == "true")
        {
            auto &map = s.visualMap.emplace();
            map.logarithmic = visual.child("Kind").text == "Logarithmic";
            if (map.logarithmic)
            {
                auto parameter = [&](string key, double fallback) {
                    return visual.child(key).text.empty() ? fallback : num(visual, key);
                };
                double a = parameter("InputMinimum", 1), b = parameter("InputMaximum", 100);
                if (!(a > 0 && b > a))
                    throw runtime_error("Invalid logarithmic visual map in " + s.name);
                map.points = {{a, parameter("OutputAtMinimum", 0)}, {b, parameter("OutputAtMaximum", 300)}};
            }
            else
            {
                for (auto &point : visual.child("Points").children)
                    map.points.emplace_back(attr(point, "Input"), attr(point, "Output"));
                stable_sort(map.points.begin(), map.points.end(),
                            [](auto &a, auto &b) { return a.first < b.first; });
            }
        }
        s.low = num(e, "Min");
        s.high = num(e, "Max");
        s.pre = num(e, "PreOffset");
        s.scale = num(e, "Scale");
        s.offset = num(e, "Offset");
        s.exponent = num(e, "Exponent");
        if(e.child("InputRangeFilter").text=="true"){
            s.range=true;s.from=num(e,"InputRangeLow");s.to=num(e,"InputRangeHigh");
            if(s.to<s.from)throw runtime_error("Inverted input range "+s.name);
        }
        s.squared = e.child("Squared").text == "true";
        auto &stairs = e.child("Stairstep");
        s.steps = stairs.child("Active").text == "true" ? index(num(stairs, "Steps")) : 0;
        s.speedScale = num(e, "SpeedScale");
        s.inertia = num(e, "Inertia");
        s.damping = num(e, "Damping");
        s.quantize = num(e, "Floor");
        s.percent = num(stairs, "Percent");
        if (!s.scale || s.low > s.high)
            throw runtime_error("Invalid section " + s.name);
        if(s.behavior=="Visibility"){
            s.setVisibility(e.child("VisibilityFilter").text);
            // XMLObject omits scalar values equal to the serializer default of one.
            s.threshold=e.child("VisibilityValue").text.empty()?1:num(e,"VisibilityValue");
            if(!e.child("VisibilityValueLow").text.empty())s.visibilityLow=num(e,"VisibilityValueLow");
            if(!e.child("VisibilityValueHigh").text.empty())s.visibilityHigh=num(e,"VisibilityValueHigh");
            if(s.visibilityLow>s.visibilityHigh)throw runtime_error("Inverted visibility range "+s.name);
        }
        auto &a = e.child("Affects");
        s.target = a.child("Disabled").text == "true" ? "None" : a.child("Target").text;
        if (s.target == "ParkBrakes")
        {
            r.hasParking = true;
            sources["ParkBrake"] = {"ParkingBrake", 0};
        }
        s.index = index(num(a, s.target == "Motor" ? "MotorIndex" : "Index"));
        if (s.target == "Motor" && s.index == -1 && !r.engines.empty())
            s.index = 0;
        s.mult = num(a, "Scaler");
        s.bias = num(a, "Offset");
        s.item=a.child("Item").text;
        int limit = s.target=="Rotor"?int(root.child("Aerodynamics").child("Rotors").children.size()):(s.target=="MarineRudder"||s.target=="Motor") ? int(r.engines.size())
                    : s.target == "Wheel"   ? int(r.parent.size())
                    : s.target == "Airfoil" ? int(r.foilNames.size())
                                            : 0;
        if (limit ? (s.index < 0 || s.index >= limit)
                  : (s.target != "None" && s.target != "Steering" && s.target != "ParkBrakes" &&
                     s.target != "MainBrakes" && s.target != "ParasiteBody"))
            throw runtime_error("Unsupported target " + s.target + " in " + s.name);
        if(s.target=="Motor")r.engines.at(s.index).controlled=true;
        if (s.target == "Airfoil")
        {
            string name = r.foilNames.at(s.index);
            bool start=true;
            for(auto &c:name){if(start)c=char(toupper((unsigned char)c));start=c==' ';}
            s.side = name.starts_with("Right") ? -1 : 1;
            if (name.find("Aileron") != string::npos || (r.flcs.installed && s.name.ends_with("Aileron")))
                s.surface = Rig::Section::SurfaceRole::Aileron;
            else if (name.find("Stabilator") != string::npos || name.find("Elevator") != string::npos)
                s.surface = Rig::Section::SurfaceRole::Elevator;
            else if (name.find("Tail") != string::npos || name.find("Rudder") != string::npos)
                s.surface = Rig::Section::SurfaceRole::Rudder;
            else if (a.child("Item").text == "TrailingAppendage")
                s.surface = Rig::Section::SurfaceRole::Flap;
            else if (name.find("Airbrake") != string::npos)
                s.surface = Rig::Section::SurfaceRole::Airbrake;
        }
        for (auto &n : e.child("NodeNames").children)
        {
            Binding key{e.child("MeshIndex").text.empty() ? 0 : index(num(e, "MeshIndex")), n.attr("Name")};
            if (assets.ids.count(key))
                s.nodes.push_back(assets.ids.at(key));
            else
                cerr << "Unbound visual node " << key.second << " in section " << s.name << endl;
        }
    }
    set<string> unsupported;
    map<string, int> groups;
    for (auto &e : control.child("Groups").children)
    {
        auto &g = r.groups.emplace_back();
        g.name = e.attr("Name");
        g.units = units[g.name];
        g.pairedDial=pairedDial.count(g.name)!=0;
        r.combinedAirspeed |= g.pairedDial;
        if (r.wheelRimsOutward)
            g.exponent = attr(e, "Exponent");
        if (!g.name.empty() && !groups.emplace(g.name, int(r.groups.size() - 1)).second)
            throw runtime_error("Duplicate group " + g.name);
        if (!g.name.empty() && sources.count(g.name))
            tie(g.source, g.index) = sources.at(g.name);
        else
        {
            g.source = e.attr("Source");
            g.index = index(attr(e, "SourceIndex"));
        }
        // Resolve legacy aliases by affected section, never by category.
        auto &links=e.child("Sections").children;
        if(g.source=="Aileron"&&!links.empty()&&all_of(links.begin(),links.end(),[&](auto &link){
            return r.sections.at(lookup(sections,link.attr("SectionName"))).target=="Steering";
        }))g.source="Steering";
        for(auto &alias:root.child("InputAliases").children)if(alias.attr("Source")==g.source)g.source=alias.attr("Input");
        static const set<string> supported{"WheelRPM","Accelerator","Brake",
                                           "ApproachFrequency","ApproachCourse","ApproachBearing","ApproachRange",
                                           "ApproachDeviation","ApproachGlide","OxygenLitres",
                                           "Steering",
                                           "TaxiSteering",
                                           "ManifoldPressure","EngineRPMController","ManifoldPressureIndicatorController",
                                           "BankAngle","BodyTurnRate","SideslipAngle",
                                           "PitchAngle",
                                           "DirectionGyro",
                                           "ShaftRotationVelocity",
                                           "Throttle2","PropThrottle","PropGovernorLever","PropMixture","PropPitchMeterController",
                                           "RadarAltitude",
                                           "ParkingBrake",
                                           "F14SweepGoverner",
                                           "WingSweep",
                                           "EngineTemp",
                                           "AirspeedIndicatorController",
                                           "ClockController",
                                           "AltitudeMSL",
                                           "Acceleration",
                                           "VerticalVelocity",
                                           "TwoAxisInputController",
                                           "None",
                                           "Aileron",
                                           "Elevator",
                                           "Rudder",
                                           "Throttle",
                                           "LeftToe",
                                           "RightToe",
                                           "Actuator",
                                           "AttdGyroController",
                                           "AltimeterController",
                                           "VerticalSpeedIndicatorController",
                                           "AccelerometerController",
                                           "DirectionGyroController",
                                           "ShipDisplayDigit",
                                           "ShipTurnRate",
                                           "Airspeed",
                                           "FuelQty",
                                           "EngineSpeed",
                                           "FuelFlow",
                                           "WingAOA",
                                           "Time"};
        if(g.source.starts_with("Approach") && supported.count(g.source) && !r.approach)
            throw runtime_error("Missing Approach for "+g.name);
        if(g.source=="OxygenLitres" && !r.oxygenLitres)throw runtime_error("Missing OxygenSupply for "+g.name);
        if (!supported.count(g.source))
            unsupported.insert(g.source+" (group "+g.name+")");
        if((g.source=="PropThrottle" || g.source=="PropGovernorLever" || g.source=="PropMixture" ||
            g.source=="PropPitchMeterController") && (g.index<0 || g.index>=int(r.engines.size())))
            throw runtime_error("Invalid propeller control motor "+g.name);
        if ((g.source == "Actuator" && (g.index < 0 || g.index >= int(acts.size()))) ||
            ((g.source == "EngineTemp" || g.source == "EngineSpeed" || g.source == "FuelFlow" ||
              g.source == "FuelQty") &&
             (g.index >= int(r.engines.size()) || g.index < (g.source == "FuelQty" ? -1 : 0))))
            throw runtime_error("Invalid source index for " + g.name);
        for (auto &l : e.child("Sections").children)
            g.links.push_back(
                {lookup(sections, l.attr("SectionName")), attr(l, "Scaler"), l.attr("Relative") == "true"});
        if(g.source=="VerticalVelocity" && g.units=="FeetPerMinute" && g.links.size()==3){
            double lo=0,hi=0;
            bool segmented=true;
            for(auto &link:g.links){
                auto &s=r.sections.at(link.section);
                segmented &= s.range && s.behavior=="Rotate" && link.scale==1 && !link.relative;
                lo=min(lo,s.from);
                hi=max(hi,s.to);
            }
            if(segmented && hi==-lo)g.vsiLimit=hi;
        }
    }
    if (!flapLink.empty())
    {
        if (flapKind == "section")
            r.flapSection = lookup(sections, flapLink);
        else if (flapKind == "actuator")
            r.flapActuator = lookup(acts, flapLink);
        else
        {
            auto &links = r.groups.at(lookup(groups, flapLink)).links;
            if (!links.empty())
                r.flapSection = links.front().section;
        }
    }
    readExterior(root,r,assets,acts,sections,assets.cruiser);
    for (auto &source : unsupported)
        cerr << "Inactive PCFS source: " << source << endl;
}
#include "car_loader.inl"
#include "rotor_loader.inl"
// Shared bind-pose geometry for the simulator and the editor. No flight model is required for preview.
Assets prepareVehicle(const fs::path &file, const E &root, Model &model, bool car, bool collectContacts, bool inspect = false,const string &livery = {},bool physicsOnly=false);
#include "munition_stores.inl"
inline Model assembleResolved(const fs::path &file,const E &root,const string &livery = {},bool physicsOnly=false)
{
    auto &motors = root.child("Motors").child("Motors").children;
    auto &wheels = root.child("Chassis").child("Wheels").children;
    auto &meshes = root.child("MeshList").children;
    auto &foils = root.child("Aerodynamics").child("Airfoils").children;
    auto &seats = root.child("Interior").child("OperatorPositions").children;
    auto &hull = root.child("Buoyancy");
    if(!root.child("Munition").tag.empty())
        return munitionModel(file,root,physicsOnly).first;
    if (motors.empty() && hull.tag.empty())
        throw runtime_error("No motors or buoyant hull defined");
    if (meshes.empty())
        throw runtime_error("Empty MeshList");
    auto options=vehicleOptions(file,root);
    if(root.attr("FlightSystem")=="Raceta"){
        Model ship;
        ship.options=options;
        ship.pcfs=ship.raceta=true;
        ship.native=make_shared<Rig>();
        // The cruiser flight computer owns rocket thrust. Rig defaults to two
        // unconfigured legacy jets, which the launcher evaluates even at dt=0.
        ship.native->engines.clear();
        auto &s=ship.spec;
        s.kind=Kind::Space;
        s.engine=Engine::Rocket;
        s.dry=attr(root.child("Properties"),"Mass_Empty")*.45359237;
        s.rating=0;
        for(auto &motor:motors)s.rating+=num(motor,"DryThrust")*4.44822;
        auto &tensor=root.child("Properties").child("Inertia");
        s.inertia=V{num(tensor,"Z"),num(tensor,"X"),num(tensor,"Y")}*1.35581795;
        if(min({s.inertia.x,s.inertia.y,s.inertia.z})<=0)throw runtime_error("Invalid cruiser inertia");
        if(s.dry<=0 || s.rating<=0 || seats.empty())throw runtime_error("Invalid cruiser");
        auto shipAssets=prepareVehicle(file,root,ship,false,false,false,livery,physicsOnly);
        readExterior(root,*ship.native,shipAssets,{},{},true);
        auto &motion=ship.native->cruiserMotion;
        for(auto &a:root.child("Lights").child("LightArrays").children)if(a.attr("Name")=="CabinCeiling"){
            motion.lightScale=clamp(number(a.attr("Intensity","1.5"),"Cabin intensity"),0.,8.);
            motion.lightsOn=a.attr("On")=="true";
            istringstream rgb(a.attr("ColorRGB","255,240,220"));
            double r,g,b;char sep;
            auto linear=[](double c){return pow(clamp(c/255.,0.,1.),2.2);};
            if(rgb>>r>>sep>>g>>sep>>b)motion.lightColor={linear(r),linear(g),linear(b)};
        }
        auto &av=root.child("Avionics");
        for(auto &a:av.child("Actions").children)if(a.child("Name").text=="AirlockController"){
            auto &args=a.child("Arguments").children;
            if(args.size()>=3){
                motion.seconds=number(args[1].text,"lock duration");
                motion.cabin=number(args[2].text,"cabin pressure");
                if(motion.seconds<=0||motion.cabin<=0)throw runtime_error("Invalid airlock parameters");
            }
        }
        const string channels[]={"AirlockDoors","RearDoor","RearDoorRamp","GearDoors","GearLeftAndRight","GearNose"};
        auto &control=root.child("Controls");
        map<string,int> sectionChannel;
        for(int i=0;i<Rig::CruiserMotion::Count;i++){
            for(auto &a:av.child("Actuators").children)if(a.child("Name").text==channels[i])
                motion.rate[i]=attr(a,"Rate");
            for(auto &g:control.child("Groups").children)if(g.attr("Name")==channels[i])
                for(auto &l:g.child("Sections").children)sectionChannel[l.attr("SectionName")]=i;
        }
        for(auto &section:control.child("Sections").children){
            auto it=sectionChannel.find(section.attr("Name"));
            if(it==sectionChannel.end())continue;
            int axis=int(string("XYZ").find(section.child("RotationType").text.at(0)));
            if(axis<0||axis>2)throw runtime_error("Invalid Raceta actuator axis");
            for(auto &name:section.child("NodeNames").children)
                for(size_t j=0;j<ship.native->nodes.size();j++)
                    if(ship.native->nodes[j].name==name.attr("Name"))
                        motion.links.push_back({j,it->second,axis,section.child("Behavior").text=="Rotate",num(section,"Gain")});
        }
        for(auto &seat:seats){
            V eye=position(seat.child("Location"));
            ship.native->views.push_back({seat.attr("Name"),eye,eye,-5,openSide(seat)});
        }
        ship.native->selectView(0);
        if(!root.child("DamageModel").tag.empty()){
            if(count_if(root.children.begin(),root.children.end(),[](auto &n){return n.tag=="DamageModel";})!=1)
                throw runtime_error("Duplicate DamageModel");
            ship.native->damageProfile=damageProfile(root.child("DamageModel"),*ship.native,false);
        }
        ship.native->resolveAuxiliary(ship.options);
        return ship;
    }
    bool shafts=motors.size()==2 && all_of(motors.begin(),motors.end(),[](auto &m){return m.attr("Type")=="TurboshaftEngine";});
    auto version=root.child("Aerodynamics").child("RotorVersion").text;
    bool helicopter=!root.child("Aerodynamics").child("Rotors").children.empty()&&(version=="HeliSharp"||(shafts&&version=="Silantro"));
    vector<size_t> drives,jets,marine,rotorDrives,propDrives;
    for(size_t i=0;i<motors.size();++i){
        auto &motor=motors[i];auto &trans=motor.child("Transmission");
        auto type=motor.attr("Type");
        if(shafts){
            if(!trans.child("RotorLinks").children.empty())rotorDrives.push_back(i);
        }else if(type=="TurbofanEngine"||type=="AdvancedTurbofanEngine")jets.push_back(i);
        else if(type=="TurboPistonEngine")propDrives.push_back(i);
        else if(type=="MarinePropeller")marine.push_back(i);
        else if(type=="ElectricMotor")drives.push_back(i);
        else if(type=="PistonEngine"){
            if(!trans.child("RotorLinks").children.empty())rotorDrives.push_back(i);
            else if(!trans.child("GearRatios").children.empty())drives.push_back(i);
            else throw runtime_error("Piston motor requires wheel or rotor links");
        }else throw runtime_error("Unsupported motor "+type);
    }
    if((shafts&&!helicopter)||rotorDrives.size()!=size_t(helicopter))throw runtime_error("Rotorcraft require one linked transmission");
    bool car=!drives.empty();
    Model model;
    model.options=options;
    model.pcfs = true;
    model.native = make_shared<Rig>();
    auto &r = *model.native;
    loadFixedGuns(root.child("Weapons"),r);
    loadMunitionStores(file,root.child("Weapons"),r,physicsOnly);
    if(root.attr("FlyByWire")=="F16"){
        auto &c=r.flcs;
        c.installed=c.active=true;
        for(auto &ap:root.child("Avionics").child("AutoPilots").children)
            if(ap.child("CustomForce").text=="PCFS7.Modules.F16FlyByWire")
                for(auto &item:ap.child("Arguments").children){
                    auto pos=item.text.find('=');
                    if(pos==string::npos)continue;
                    auto key=item.text.substr(0,pos);
                    auto read=[&](){double x=number(item.text.substr(pos+1),key);
                        if(!(x>0 && x<100))throw runtime_error("Invalid FBW "+key);
                        return x;};
                    if(key=="MaxPitchRate")c.pitchRate=read();
                    if(key=="MaxNegPitchRate")c.negativeRate=read();
                    if(key=="RollRateGain")c.rollGain=read();
                    if(key=="MaxRollRate")c.rollRate=read();
                    if(key=="InputSlewRate")c.slew=read();
                    if(key=="HighAoaPitchLimitDeg")c.alphaLimit=read();
                }
    }
    // Legacy panel adapters. The old mesh numbers can predate FBX consolidation.
    for(auto &panel:root.child("Interior").child("Panels").children)
        for(auto &inst:panel.child("Instruments").children){
            if(inst.child("Disabled").text=="true")continue;
            auto &name=inst.child("Name").text;
            auto &args=inst.child("Arguments").children;
            using Display=Rig::OpticalDisplay;
            auto &o=r.optic;
            if(name=="HUD2" || name=="HUD" || name=="F14HUD"){
                o.style=name=="F14HUD"?Display::Legacy:Display::Digital;
                o.surface=args.at(1).text;
            }else if(name=="K14Sight"){
                o.style=Display::Gyro;
                o.material=true;
                o.surface=args.at(0).text;
                o.spanFt=number(args.at(2).text,"target span");
                o.rangeYd=number(args.at(3).text,"sight range");
            }else continue;
            if(o.surface.empty() || o.spanFt<=0 || o.rangeYd<=0)
                throw runtime_error("Invalid optical instrument "+name);
        }
    auto &s = model.spec;
    if (!hull.tag.empty())
    {
        Attributes attrs{hull.attrs};
        s.hull=readHull(attrs);
    }
    s.nativeComponents=true;
    if(!propDrives.empty()&&foils.empty())throw runtime_error("PropTransmission requires airfoils");
    s.wings=!foils.empty()&&(!helicopter||any_of(foils.begin(),foils.end(),[](auto &f){return f.attr("Role")=="Wing";}));
    r.hasJets=!jets.empty();
    r.engines.resize(motors.size());
    for(auto i:marine){
        auto &e=r.engines[i]; auto &m=motors[i];
        e.jet=false;e.maxRPM=attr(m,"ShaftRPM");
        e.watts=1000*attr(m,"ShaftPowerKW")*attr(m,"Efficiency");
        e.disk=attr(m,"Propellers")*pi*pow(attr(m,"DiameterM")*.5,2);
        if(min({e.watts,e.disk,e.maxRPM,s.hull.volume})<=0)throw runtime_error("Invalid marine propulsion");
    }
    for (auto &f : foils)
        r.foilNames.push_back(f.attr("Name"));
    for(auto i:drives)readDrive(root,r,i,drives.size()==1);
    // Legacy aircraft can reference obsolete render indices. Only opt in
    // when the named points have been matched to exterior FBX control points.
    bool meshContacts=s.wings && root.child("GroundPoints").attr("MeshContacts")=="true";
    Assets assets = prepareVehicle(file,root,model,car,helicopter || car || meshContacts,false,livery,physicsOnly);
    controls(root, r, assets);
    auto &props = root.child("Properties");
    auto &inertia = props.child("Inertia");
    s.engine=jets.empty()?Engine::Piston:Engine::Turbofan;
    s.gear=1;
    s.rating=s.fuel=0;
    s.area=2.2;s.aero.drag=.32;
    auto &drag=root.child("BodyAerodynamics");
    if(!drag.child("FrontalAreaM2").text.empty())s.area=num(drag,"FrontalAreaM2");
    if(!drag.child("DragCoefficient").text.empty())s.aero.drag=num(drag,"DragCoefficient");
    s.dry = attr(props, "Mass_Empty") * .45359237;
    double beltMass=0;
    for(auto &gun:r.guns)beltMass+=gun.mass*gun.rounds;
    if(beltMass>=s.dry)throw runtime_error("FixedGuns exceed operating mass");
    for(auto &store:r.stores)beltMass+=store.mass;
    if(beltMass>=s.dry)throw runtime_error("Loaded stores exceed operating mass");
    s.inertia = V{num(inertia, "Z"), num(inertia, "X"), num(inertia, "Y")} * 1.35581795;
    if(!r.stores.empty()){
        V residual=s.inertia;
        for(auto &store:r.stores){
            auto p=store.position;
            residual=residual-V{p.y*p.y+p.z*p.z,p.x*p.x+p.z*p.z,p.x*p.x+p.y*p.y}*store.mass;
        }
        if(min({residual.x,residual.y,residual.z})<=0)throw runtime_error("Loaded stores exceed operating inertia");
    }
    if(s.hull.gm>0){
        double radius=s.hull.beam*s.hull.rollRadius;
        s.inertia.x=s.dry*radius*radius*(1+s.hull.rollAdded);
    }
    if(helicopter){
        r.rotorMotor=rotorDrives.front();
        readHelicopter(root,r,s,assets,file.parent_path());
        if(!shafts){auto &e=r.engines[r.rotorMotor];e.jet=false;e.pounds=s.fuel/.45359237;}
    }
    s.kind=s.wings?Kind::Wing:helicopter?Kind::Rotor:Kind::Car;
    s.bodyRadius=max(.1,assets.radius);
    r.bodySpan=assets.span;
    if(s.wings)
    {
        auto ref=find_if(foils.begin(),foils.end(),[](auto &f){return f.attr("IsProp")!="true"&&f.attr("Ignore")!="true";});
        if(ref==foils.end())throw runtime_error("Missing lifting surface");
        s.span = assets.span;
        s.area = 0;
        for (auto &f : foils)
            if (f.attr("Ignore") != "true" && f.attr("IsProp")!="true" &&
                (f.attr("Role")=="Wing" || f.attr("Name").find("Wing") != string::npos || f.attr("Name").find("main") != string::npos || f.attr("Name").find("Main") != string::npos ||
                 f.attr("Name").find("Glove") != string::npos || f.attr("Name") == "Body"))
                s.area += attr(f, "Area") * .3048 * .3048;
        if (!s.area)
            s.area = attr(*ref, "Area") * .3048 * .3048;
        s.aero.drag = attr(*ref, "Cd");
        s.aero.induced = attr(*ref, "K");
        if(!propDrives.empty()){
            readProps(root,r,s,assets,propDrives);
            // Convert frontal drag area to the aggregate wing reference area.
            auto &a=root.child("Aerodynamics");
            double body=num(a.child("CrossSectionAreas"),"Z")*.3048*.3048*num(a.child("CrossSectionDragCoefficients"),"Z");
            double aspect=attr(*ref,"AR");
            if(aspect<=0||s.area<=0)throw runtime_error("Invalid wing planform");
            s.aero.drag=.013+body/s.area;
            s.aero.induced=1/(pi*.82*aspect);
        }
    }
    readPanels(file,root.child("Aerodynamics"),r,s);
    applyFlightDynamics(s.aero,root.child("FlightDynamics").attrs);
    s.fuel=0;
    for(auto &motor:r.engines)if(!motor.jet)s.fuel+=motor.pounds*.45359237;
    for(auto i:jets){
            auto &m = motors[i];
            auto &e = r.engines[i];
            bool controlled=e.controlled;
            e = {num(m, "DryThrust"),
                 num(m, "Afterburner"),
                 num(m, "MaxMilitaryThrottlePosition"),
                 num(m, "IdleRPM"),
                 num(m, "MaxRPM"),
                 num(m, "NormalFuelRate"),
                 num(m, "AfterburnerFuelRate"),
                 num(m, "FuelLbs")};
            e.controlled=controlled;
            if(auto key=m.attr("JetStartKey");!key.empty())e.jetStartKey=key.front();
            e.configured=true;
            e.metered=e.rate>0||e.abRate>0;
            for(auto &n:m.child("Nozzles").children){
                auto yaw=number(n.attr("Yaw","0"),"Yaw")*rad,pitch=number(n.attr("Pitch","0"),"Pitch")*rad;
                auto axis=(Q::rotation(Z*(-yaw))*Q::rotation(Y*(-pitch))).rotate(X);
                e.outlets.push_back({position(n.child("Position")),axis,number(n.attr("Percent","100"),"Percent")*.01,
                                     number(n.attr("Diameter","3"),"Diameter")*.3048,
                                     number(n.attr("VisualOffsetM","0"),"VisualOffsetM")});
            }
            e.capacity = m.child("MaxFuelLbs").text.empty() ? e.pounds : num(m, "MaxFuelLbs");
            if (m.attr("Type") == "AdvancedTurbofanEngine")
            {
                e.idlePph = num(m, "IdleFuelFlowPph");
                e.up = num(m, "SpoolUpTimeSec") / 3;
                e.down = num(m, "SpoolDownTimeSec") / 3;
                e.idleForce = num(m, "IdleThrustFraction");
                e.egtIdle = num(m, "IdleEgtC");
                e.egtMil = num(m, "MilEgtC");
                e.egtAb = num(m, "AbEgtC");
                if(!m.child("EgtLagSec").text.empty()){
                    e.egtLag=num(m,"EgtLagSec");
                    if(e.egtLag<0)throw runtime_error("Negative EgtLagSec");
                }
            }
            if (min(e.up, e.down) <= 0 || e.maxRPM <= 0 || e.mil <= 0 || e.mil >= 1 || e.pounds < 0)
                throw runtime_error("Invalid turbofan limits");
            s.fuel += e.pounds * .45359237;
            s.rating += (e.dry + e.extra) * 4.448221615;
        auto &engine=motors[i];
        e.ceiling=num(engine,"FlameoutAltitudeFt");e.minDensity=num(engine,"FlameoutDensityRatio");
        e.lapse=num(engine,"ThrustLapseExponent");e.ramDrag=engine.child("RamDragEnabled").text=="true";
        auto curve = [&](Rig::Table &table, string key, string x) {
            for (auto &row : engine.child(key).children)
            {
                double value = attr(row, x);
                if (!table.empty() && table.back().first >= value)
                    throw runtime_error("Invalid " + key);
                table.emplace_back(value, attr(row, "Multiplier"));
            }
            if (table.empty())
                throw runtime_error("Missing " + key);
        };
        curve(e.altitude, "ThrustAltitudeTableAb", "AltitudeFt");
        curve(e.mach, "ThrustMachTable", "Mach");
    }
    if(min({s.dry,s.inertia.x,s.inertia.y,s.inertia.z})<=0||s.area<0||s.aero.drag<0||s.fuel<0)
        throw runtime_error("Invalid mass, inertia, fuel or aerodynamic data");
    for (auto &seat : seats)
    {
        auto eye = position(seat.child("Location"));
        r.views.push_back({seat.attr("Name"), eye,
                           seat.child("VRLocation").tag.empty() ? eye : position(seat.child("VRLocation")),
                           num(seat.child("Orientation"), "X"),openSide(seat)});
    }
    if (helicopter || car || r.hasProps || s.hull.volume)
        for (auto &view : r.views)
            if (view.vr.length() == 0)
                view.vr = view.eye;
    if (!r.views.empty())
    {
        r.seat = r.views[0].eye;
        r.vrSeat = r.views[0].vr;
        r.pitch = r.views[0].pitch;
    }
    else
    {
        r.seat = r.vrSeat = Z;
        r.pitch = 0;
    }
    auto connect=[&](WheelDrive &drive){for(auto link:drive.links)s.wheels.at(link.wheel).driven=true;};
    if(car&&!root.child("RoadDynamics").tag.empty())
        applyRoad(s.road,root.child("RoadDynamics").attrs);
    if(car){
        for(auto &w:s.wheels)w.driven=false;
        connect(r.car);for(auto &d:r.car.extra)connect(d);
    }
    if(helicopter)readSkids(root,s,assets);
    else if(s.wings || car){
        // Body contacts remain active independently of the wheels.
        auto &ground=root.child("GroundPoints");
        for(auto &point:ground.child("Points").children){
            auto name=point.attr("SubmeshName");
            if(!name.empty() && !car && !meshContacts)continue;
            auto &c=s.contacts.emplace_back();
            if(name.empty())c.mount=position(point.child("Point"));
            else {
                c.mount=assets.contacts.at({name,vertexIndex(point)});
                if(c.mount.length()==0)throw runtime_error("Unresolved body contact "+name+" "+point.attr("Index"));
                auto node=assets.ids.find({assets.exterior,name});
                if(meshContacts && node!=assets.ids.end())
                    r.movingContacts.push_back({s.contacts.size()-1,node->second,c.mount});
            }
            c.spring=attr(ground,"Reaction");
            c.damping=attr(ground,"Damping");
            c.friction=attr(ground,"Friction");
            if(c.spring<=0||min(c.damping,c.friction)<0)throw runtime_error("Invalid body contact");
        }
    }
    auto &profile=root.child("DamageModel");
    if(!profile.tag.empty()){
        if(count_if(root.children.begin(),root.children.end(),[](auto &v){return v.tag=="DamageModel";})!=1||(!s.wings&&profile.attr("type")!="Body"))
            throw runtime_error("Invalid DamageModel count or vehicle topology");
        r.damageProfile=damageProfile(profile,r,false);
    }
    if(!root.child("Structure").tag.empty()){
        if(!s.wings||r.damageProfile.ids.empty()||r.damageProfile.bodyOnly||
           count_if(root.children.begin(),root.children.end(),[](auto &n){return n.tag=="Structure";})!=1)
            throw runtime_error("Structure requires a fixed-wing aircraft damage model");
        loadStructure(root.child("Structure"),r,s,physicsOnly);
    }
    r.resolveAuxiliary(model.options);
    return model;
}
// Editor and lab callers can supply an unsaved definition.
inline Model assemble(const fs::path &file,const E &definition,const string &livery = {},bool physicsOnly=false)
{
    if(!definition.attr("CarrierBase").empty() || cargoStore(definition,"DetachableCargo"))
        return assembleResolved(file,cargoDefinition(file,definition),livery,physicsOnly);
    return assembleResolved(file,definition,livery,physicsOnly);
}
} // namespace fleet::legacy
namespace fleet
{
inline Model loadNative(const fs::path &file,const string &livery)
{
    try
    {
        return legacy::assembleResolved(file,resolvedVehicle(file),livery);
    }
    catch (const exception &e)
    {
        throw runtime_error(file.string() + ": " + e.what());
    }
}
} // namespace fleet
