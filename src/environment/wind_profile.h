#pragma once
#include <algorithm>
#include <array>
#include <istream>
#include <ostream>
#include <stdexcept>

// Earth wind settings. Heights are above local terrain/water, bearings are
// meteorological (degrees from north). An empty profile preserves legacy wind.
struct WindProfile {
    float gustKts=-1,gustRate=1,variability=1,turbulence=1,vertical=1;
    struct Layer { float height=1000,speed=20,from=270; };
    int count=0;
    std::array<Layer,3> layers{};

    void check() const {
        if(!((gustKts==-1 || (gustKts>=0 && gustKts<=200)) &&
             gustRate>=.1f && gustRate<=5 && variability>=0 && variability<=5 &&
             turbulence>=0 && turbulence<=5 && vertical>=0 && vertical<=5 &&
             count>=0 && count<=int(layers.size())))
            throw std::runtime_error("Check gust speed (automatic or 0-200 kt), rate (0.1-5), variability, turbulence and vertical scales (0-5) and wind layer count (0-3).");
        float previous=10;
        for(int i=0;i<count;i++){
            auto &l=layers[i];
            if(!(l.height>previous && l.height<=20000 && l.speed>=0 && l.speed<=200 &&
                 l.from>=0 && l.from<=360))
                throw std::runtime_error("Wind layers must increase above 10 m AGL up to 20000 m, with speed 0-200 kt and direction 0-360 degrees.");
            previous=l.height;
        }
    }
    void write(std::ostream &out) const {
        check();
        out<<" "<<gustKts<<" "<<gustRate<<" "<<variability<<" "<<turbulence<<" "<<vertical<<" "<<count;
        for(int i=0;i<count;i++){
            auto &l=layers[i];
            out<<" "<<l.height<<" "<<l.speed<<" "<<l.from;
        }
    }
    void read(std::istream &in){
        WindProfile p;
        if(!(in>>p.gustKts>>p.gustRate>>p.variability>>p.turbulence>>p.vertical>>p.count) ||
            p.count<0 || p.count>int(p.layers.size()))
            throw std::runtime_error("Invalid wind settings or wind layer count.");
        for(int i=0;i<p.count;i++){
            auto &l=p.layers[i];
            if(!(in>>l.height>>l.speed>>l.from))throw std::runtime_error("Incomplete wind layer.");
        }
        p.check();
        *this=p;
    }
};

// Sample each aircraft's own altitude. Above the troposphere, preserve
// the standard atmosphere's lapse rates with the offset reached at 11 km.
struct WeatherTemperature {
    double seaLevel=15,lapse=6.5;
    double offsetK(double msl) const {
        return std::clamp(seaLevel-15.+(6.5-lapse)*std::clamp(msl,-1000.,11000.)*.001,-80.,80.);
    }
    double celsius(double msl) const {
        return 15.-std::clamp(msl,-1000.,11000.)*.0065+offsetK(msl);
    }
};
inline WeatherTemperature weatherTemperature;
