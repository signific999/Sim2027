#pragma once
// Synthetic flight controls, independent of installed avionics and operator.
namespace fleet {
struct FlightHold {
    bool configured=false, legacySteering=false;
    bool enabled=false, headingHold=true, altitudeHold=true, autoTrim=false;
    double throttle=-1, heading=-1;
    std::optional<double> altitude;
    string warning;
    double targetHeading=0, targetAltitude=0, pitchBias=0, trimPitch=0, trimRoll=0;
    double collective=0, forwardSpeed=0;
    void read(const map<string,string> &fields,bool overlay=false){
        configured=true;
        Attributes a{fields};
        auto flag=[&](string key,bool fallback){
            auto value=a.get(key,fallback?"1":"0");
            if(value!="0" && value!="1")throw runtime_error("Expected 0 or 1 for autopilot "+key);
            return value=="1";
        };
        enabled=flag("enabled",overlay?enabled:true);
        headingHold=flag("headingHold",headingHold);
        altitudeHold=flag("altitudeHold",altitudeHold);
        autoTrim=flag("autoTrim",overlay?autoTrim:true);
        auto scalar=[&](string key,double low,double high){
            double value=a.num(key);
            if(!(value>=low && value<=high))throw runtime_error("Invalid autopilot "+key);
            return value;
        };
        if(fields.contains("throttle")){
            if(fields.at("throttle")=="automatic"){a.get("throttle");throttle=-1;}
            else throttle=scalar("throttle",0,1);
        }
        if(fields.contains("heading")){
            if(fields.at("heading")=="current"){a.get("heading");heading=-1;}
            else heading=scalar("heading",0,360);
        }
        if(fields.contains("altitude")){
            if(fields.at("altitude")=="current"){a.get("altitude");altitude.reset();}
            else altitude=scalar("altitude",-1000,100000);
        }
        if(!a.fields.empty())throw runtime_error("Unknown autopilot field "+a.fields.begin()->first);
    }
};
}
