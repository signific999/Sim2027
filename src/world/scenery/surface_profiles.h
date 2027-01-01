#pragma once
#include <array>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <stdexcept>

namespace surface_detail {
// Serialized body IDs. Zero material preserves the underlying terrain.
struct Profile {
    unsigned material=0, flora=0;
    float abundance=1, size=1, windEast=0, windNorth=0;
};
using Profiles=std::array<Profile,19>;
inline Profiles defaults(){
    Profiles result{};
    result[0].flora=1;
    result[1].material=1;
    result[2].material=2;
    result[3].material=3;
    result[4].material=10;
    result[6].material=8;
    for(int id : {7,8,9,11,12,13,14,15})result[id].material=4;
    result[16].material=6;
    return result;
}
inline Profiles read(std::istream &in){
    Profiles result=defaults();
    std::array<bool,19> seen{};
    std::string line;
    for(int row=1;std::getline(in,line);++row){
        std::istringstream fields(line.substr(0,line.find('#')));
        if((fields>>std::ws).eof())continue;
        Profile p;
        unsigned id;
        std::string extra;
        if(!(fields>>id>>p.material>>p.flora>>p.abundance>>p.size>>p.windEast>>p.windNorth) ||
           (fields>>extra) || id>=result.size() || seen[id] || p.material>10 || p.flora>3 ||
           (id==0 && p.material!=0) || (id!=0 && p.flora==1) || (id>2 && p.flora!=0) ||
           id==5 || id==10 || id==17 || id==18 ||
           !(p.abundance>=0 && p.abundance<=2 && p.size>=.25f && p.size<=2 &&
             std::abs(p.windEast)<=100 && std::abs(p.windNorth)<=100))
            throw std::runtime_error("Invalid surface population at row "+std::to_string(row));
        seen[id]=true;
        result[id]=p;
    }
    if(in.bad())throw std::runtime_error("Surface profile read failed");
    return result;
}
inline Profiles load(const std::filesystem::path &file){
    if(!std::filesystem::exists(file))return defaults();
    std::ifstream in(file);
    if(!in)throw std::runtime_error("Cannot open "+file.string());
    return read(in);
}
}
