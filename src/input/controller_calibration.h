#pragma once

#include <algorithm>
#include <functional>
#include <iomanip>
#include <map>
#include <sstream>
#include <stdexcept>
#include <string>
#include <string_view>

namespace input {
// DirectInput counts after DIPROP_RANGE. Calibrate a physical axis once per
// actor, leaving direction in each action's full / reverse binding.
struct AxisCalibration {
    int low=-10000, neutral=0, high=10000, deadZone=0;
    bool centered=false;
    bool operator==(const AxisCalibration &) const = default;

    bool valid() const {
        return low>=-10000 && low<neutral && neutral<high && high<=10000 &&
               high-low>=3500 && deadZone>=0 && deadZone<=30 &&
               (!centered || (neutral-low>=1800 && high-neutral>=1800));
    }
    double normalized(int raw) const {
        double dead=deadZone*.01;
        if(!centered){
            // Lever dead bands are at idle and maximum, never at half power.
            double travel=double(raw-low)/(high-low);
            return 2*std::clamp((travel-dead)/(1-2*dead),0.,1.)-1;
        }
        double part=raw<neutral ? double(neutral-raw)/(neutral-low) : double(raw-neutral)/(high-neutral);
        return (raw<neutral?-1.:1.)*std::clamp((part-dead)/(1-dead),0.,1.);
    }
};
using Calibrations=std::map<std::string,AxisCalibration,std::less<>>;
inline Calibrations calibrations;
inline std::string_view calibrationKey(std::string_view code){
    for(std::string_view suffix:{"reverse","full","+","-"})
        if(code.ends_with(suffix))return code.substr(0,code.size()-suffix.size());
    return code;
}
inline bool calibratedCenter(const Calibrations &data,std::string_view code){
    if(data.empty() || !code.starts_with("joy"))return false;
    auto it=data.find(calibrationKey(code));
    return it!=data.end() && it->second.centered;
}
inline double calibratedAxis(const Calibrations &data,std::string_view key,int raw){
    raw=std::clamp(raw,-10000,10000);
    auto it=data.find(key);
    return it==data.end()?raw/10000.:it->second.normalized(raw);
}
inline void saveCalibrations(std::ostream &out,const Calibrations &data){
    for(auto &[key,c]:data){
        if(!c.valid())throw std::runtime_error("Invalid axis calibration for "+key);
        out<<"@calibration "<<std::quoted(key)<<' '<<c.low<<' '<<c.neutral<<' '<<c.high
           <<' '<<c.deadZone<<' '<<int(c.centered)<<'\n';
    }
}
inline void loadCalibration(std::istream &in,Calibrations &data){
    std::string line,key,extra;
    std::getline(in,line);
    std::istringstream row(line);
    AxisCalibration c;
    if(!(row>>std::quoted(key)>>c.low>>c.neutral>>c.high>>c.deadZone>>c.centered) ||
       !c.valid() || !key.starts_with("joy") || key.size()>128 || (row>>extra))
        throw std::runtime_error("Invalid controller calibration");
    auto slash=key.find('/');
    auto offset=key.substr(slash+1);
    if(slash==std::string::npos || slash<=3 || offset.empty() || offset.size()>2 ||
       offset.find_first_not_of("0123456789")!=std::string::npos ||
       std::stoi(offset)>28 || std::stoi(offset)%4 || data.contains(key))
        throw std::runtime_error("Invalid or duplicate axis calibration for "+key);
    data.emplace(key,c);
}
}
