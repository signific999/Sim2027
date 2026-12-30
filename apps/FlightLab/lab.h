#pragma once
#include <string>
#include <vector>
#include <map>
#include <atomic>
#include <filesystem>
#include <stdexcept>
#include <functional>
namespace lab
{
using namespace std;
namespace fs = std::filesystem;
using Row = map<string, double>;
struct Request
{
    string vehicle = "P51", test = "polar", unit = "mph", sweep, parameter;
    string range, altitudes, surface="pavement", planet="earth";
    map<string, string> overrides;
    Row values = {
        {"speed", 250},  {"altitude", 10000}, {"isa", 0},      {"alpha", 0}, {"beta", 0},  {"fuel", .5},  {"prop", 1},
        {"ballast", 0},
        {"throttle", 1}, {"roll", 0},         {"pitch", 0},    {"yaw", 0},   {"p", 0},     {"q", 0},      {"r", 0},
        {"flaps", 0},    {"gear", 0},         {"duration", 6}, {"hold", 2},  {"input", 1}, {"settle", 10}};
    double headingGain=1;
    double brakeAt=0, leftToe=0, rightToe=0;
    // Lab-only geometry and inertia perturbations. Never exported as vehicle tuning.
    Row hoverRig={{"cg-forward",0},{"cg-left",0},{"cg-up",0},{"ixx-scale",1},{"iyy-scale",1},
                  {"izz-scale",1},{"fin-scale",1}};
    int jobs = 0;
    bool trace = false, untrimmed = false, reload = false;
};
struct Result
{
    string x, y;
    vector<Row> rows;
    Row parameters, startup;
    double ms = 0;
    string source;
    size_t columns = 0;
    fs::file_time_type modified;
};
inline const vector<string> tests = {"polar",    "tunnel",  "trim",      "roll-rate",  "pitch-rate",
                                     "yaw-rate", "doublet", "propeller", "envelope",   "map",
                                     "climb",    "stall",   "max-speed", "sensitivity","taxi","takeoff","throttle-step","gear-roll"};
inline const vector<string> heliTests={"hover","level-power","lift-ramp","transition-trim","forward-roll-pulse","forward-pitch-pulse","forward-yaw-pulse","rotor-stand","rotor-disc","tail-stand","hover-drift","pilot-hover","pilot-steady","hover-derivatives","head-roll-pulse","head-pitch-pulse","roll-pulse","pitch-pulse","yaw-pulse","collective-pulse","roll-doublet","pitch-doublet","yaw-doublet","rate-release","bank-release","pitch-release","engine-out","gust"};
inline bool heliTest(const string &name){
    for(auto &t:heliTests)if(t==name)return true;
    return false;
}
inline bool heliStatic(string t){return t=="transition-trim"||t=="hover-derivatives"||t=="rotor-disc"||t=="hover"||t=="level-power"||t.ends_with("-stand");}
// Reuse the lab form slots. Pilot settings belong only to the request.
inline const map<string,string> pilotSlots={{"delay","prop"},{"gain","throttle"},{"authority","input"},
    {"slew","beta"},{"threshold","gear"},{"direction","flaps"}};
inline bool pilotTest(const string &t){return t=="pilot-hover"||t=="pilot-steady";}
inline Row heliDefaults(string t){
    if(t=="lift-ramp"||t=="transition-trim"||t.starts_with("forward-")){
        auto a=heliDefaults("hover");
        a["duration"]=t=="lift-ramp"?12:8;
        a["hold"]=t=="lift-ramp"?10:.5;
        a["input"]=.02;
        a["speed"]=t=="lift-ramp"?60:100;
        return a;
    }
    if(pilotTest(t))return {{"alpha",100},{"altitude",0},{"duration",60},{"hold",5},{"input",.5},
        {"prop",.18},{"throttle",1},{"beta",.6},{"gear",.002},{"flaps",90},{"fuel",.5},{"speed",t=="pilot-steady"?5.:0.},
        {"p",0},{"q",0},{"r",0},{"isa",0}};
    return {{"alpha",100},{"altitude",0},{"duration",t.starts_with("head-")?2.:10.},{"hold",.5},{"input",(t=="rotor-stand"||t=="rotor-disc")?.6:t.ends_with("-release")?.5:.05},
        {"prop",1},{"fuel",.5},{"speed",t=="gust"?10.:0.},{"p",t=="rate-release"?10.:0.},
        {"q",0},{"r",0},{"gear",0},{"flaps",0},{"isa",0},{"beta",0},{"throttle",1}};
}
inline const vector<string> roadSurfaces={"pavement","dirt","grass","ice","rock","regolith"};
inline const vector<string> roadTests={"acceleration","braking","coast","skidpad","step-steer","bump","lane-change","slalom","tire"};
inline bool roadTest(const string &t){
    for(auto &name:roadTests)if(name==t)return true;
    return false;
}
inline Row roadDefaults(string t,const string &vehicle,string planet="earth"){
    Row a={{"speed",t=="acceleration"?0.:t=="skidpad"?20.:t=="braking"?70.:t=="bump"?30.:t=="slalom"?35.:t=="lane-change"?40.:60.},
        {"duration",t=="skidpad"?32.:t=="acceleration"?18.:t=="bump"?4.:8.},
        {"hold",2},{"input",t=="braking"?1.:t=="step-steer"?.18:t=="bump"?.05:t=="tire"?0.:.1},
        {"gear",t=="acceleration"?0.:t=="skidpad"?2.:t=="coast"?2.:3.},
        {"altitude",0},{"isa",0},{"fuel",1},{"throttle",t=="acceleration"?1.:0.},
        {"alpha",45.72},{"beta",t=="bump"?1.5:27.},{"prop",1},{"flaps",0}};
    auto path=fs::path(vehicle);
    if(path.stem()=="ArmoredCar"||path.parent_path().filename()=="ArmoredCar"){
        if(t=="acceleration")a["duration"]=35;
        if(t=="braking"||t=="coast"||t=="step-steer")a["speed"]=50;
        if(t=="slalom")a["speed"]=30;
        if(t=="skidpad"||t=="coast"||t=="braking"||t=="step-steer"||t=="lane-change")a["gear"]=4;
    }
    bool ev=path.stem().string().starts_with("ArmoredCarEV");
    if(ev||planet!="earth"){
        if(t!="acceleration")a["speed"]=t=="skidpad"?6.:t=="slalom"?8.:t=="lane-change"?10.:t=="bump"?8.:15.;
        a["duration"]=t=="acceleration"||t=="skidpad"?45.:t=="braking"?40.:t=="bump"?6.:12.;
        if(ev)a["gear"]=1;
    }
    return a;
}


inline bool runwayTest(const string &t){return t=="gear-roll" || t=="taxi" || t=="takeoff";}
inline Row runwayDefaults(const string &t)
{
    if(t=="gear-roll") return {{"duration",12},{"hold",5},{"input",.1},{"altitude",0},
                               {"fuel",1},{"throttle",1},{"gear",1},{"speed",0}};
    return {{"duration",t=="taxi"?24.:40.},{"hold",t=="taxi"?2.:6.},{"altitude",0},
            {"input",t=="taxi"?.54:.35},{"fuel",1},{"throttle",t=="taxi"?.475:1.},{"gear",1},{"speed",0}};
}
double numeric(string s);
Result run(Request request, atomic_bool *cancel = nullptr);
void checkParity(string id);
void checkDrag(string id);
void checkAirbrake(string id);
void checkInflow();
void checkHead();
void checkPilot();
void csv(const Result &r, ostream &out);
Result readCSV(const fs::path &file, string x, string y);
void saveVariant(const Result &r, const fs::path &file);
int window(bool verify = false, string initial = "");
fs::path definition(string id);
} // namespace lab
