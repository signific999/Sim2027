#pragma once
#include "src/core/xml_element.h"

namespace input {
using namespace std;
inline const map<string,vector<string>>& actionChoices(){
    static const auto choices=[]{
        map<string,vector<string>> result;
        for(auto key:{"PrimaryTrigger","SecondaryTrigger","ModeCycle","Increase","Decrease","Auxiliary1","Auxiliary2"}){
            auto &options=result[key];
            options={"None","FireMachineGuns","FireCannon","FireAllGuns","CycleWeapon",
                     "ShiftUp","ShiftDown","ParkingBrake","Gear","Canopy","Flaps","Airbrake",
                     "Stabilize","AtmosphericAssist","RateDamping","ReverseThrust","RadarBoresight","RadarMode"};
            if(string_view(key)=="PrimaryTrigger")options.push_back("FireSelectedWeapon");
            if(string_view(key).starts_with("Auxiliary")){
                options.push_back("ToggleAccessory");
                options.push_back("ToggleActuator");
            }
        }
        result["PrimaryX"]={"None","Roll","Steering","Rudder"};
        result["PrimaryY"]={"None","Pitch","Roll","Rudder"};
        result["PowerLever"]={"None","Throttle","Collective","Accelerator","EngineLever"};
        return result;
    }();
    return choices;
}
inline auto parseActions(const pilot::Element &root){
    map<string,pair<string,string>> routes;
    bool seen=false;
    for(auto &section:root.children)if(section.tag=="InputActions"){
        if(seen)throw runtime_error("Duplicate InputActions section");
        seen=true;
        for(auto &row:section.children){
            auto key=row.attr("Name"),fn=row.attr("Function"),target=row.attr("Target");
            auto it=actionChoices().find(key);
            if(row.tag!="Action" || it==actionChoices().end() ||
               find(it->second.begin(),it->second.end(),fn)==it->second.end())
                throw runtime_error("Unsupported InputActions binding: "+key+" / "+fn);
            if((fn=="ToggleAccessory"||fn=="ToggleActuator")!=!target.empty())
                throw runtime_error("Check InputActions Target for "+key);
            if(!routes.emplace(key,make_pair(fn,target)).second)
                throw runtime_error("Duplicate InputActions name: "+key);
        }
    }
    return routes;
}
// The editor inspects a partial rig. Check target names against the same
// resolved definition that the runtime uses to build its actuator/switch tables.
inline void validateActions(const pilot::Element &root){
    for(auto &[name,route]:parseActions(root)){
        auto &[fn,target]=route;
        if(fn=="ToggleActuator"){
            auto &rows=root.child("Avionics").child("Actuators").children;
            if(none_of(rows.begin(),rows.end(),[&](const auto &a){return a.child("Name").text==target;}))
                throw runtime_error(name+" references unknown actuator '"+target+"'");
        }else if(fn=="ToggleAccessory"){
            auto &rows=root.child("Commands").child("Cmds").children;
            if(none_of(rows.begin(),rows.end(),[&](const auto &cmd){
                auto event=cmd.attr("Onpress");
                if(event.empty())event=cmd.attr("Onheld");
                auto &args=cmd.child("Arguments").children;
                return event=="ToggleAccessory"&&!args.empty()&&args.front().text==target;
            }))throw runtime_error(name+" references unknown accessory '"+target+"'");
        }
    }
}
}
