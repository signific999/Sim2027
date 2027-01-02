#pragma once

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <fstream>
#include <vector>

// NOAA NCEP/NCAR Reanalysis 1, 1991-2020 monthly daily extrema at 2 m.
// Geographic east longitude, Gaussian latitudes. Heights are model terrain
// metres MSL, not local survey heights. The caller applies one lapse correction.
struct TemperatureAtlas {
    struct Sample {double low=0,high=0,elevation=0; bool valid=false;};
    bool ready() const {return !cells.empty();}

    // Call once at startup, before worker threads. No I/O from sample().
    bool load(const char *path="data/temperature.bin"){
        if(ready())return true;
        std::ifstream in(path,std::ios::binary);
        std::array<char,8> magic{};
        if(!in.read(magic.data(),magic.size()) ||
            magic!=std::array<char,8>{'S','I','M','T','M','P','0','1'})return false;
        if(!in.read(reinterpret_cast<char*>(rows.data()),sizeof(rows)))return false;
        for(int i=0;i<height;i++)
            if(!(rows[i]>-90 && rows[i]<90 && (!i || rows[i]>rows[i-1])))return false;
        std::vector<Cell> data(width*height);
        if(!in.read(reinterpret_cast<char*>(data.data()),data.size()*sizeof(Cell)) ||
            in.peek()!=std::char_traits<char>::eof())return false;
        for(const auto &cell:data){
            if(cell.msl<-1000 || cell.msl>9000)return false;
            for(auto &m:cell.month)
                if(m.low < -11000 || m.high>7000 || m.low>m.high)return false;
        }
        cells.swap(data);
        return true;
    }

    Sample sample(double lon,double lat,double utcHours) const {
        if(!ready() || !std::isfinite(lon) || !(std::abs(lat)<=90) || !(std::abs(utcHours)<1.e8))
            return {};
        // UTC, interpolate between actual month midpoints including leap years.
        using namespace std::chrono;
        const double t=utcHours/24.;
        constexpr sys_days epoch=year{2026}/June/21;
        auto today=epoch+days{static_cast<int>(std::floor(t))};
        auto monthStart=year_month_day{today};
        auto center=[&](year_month ym){
            auto start=sys_days{ym/1},end=sys_days{(ym+months{1})/1};
            return double((start-epoch).count())+.5*double((end-start).count());
        };
        auto ym=monthStart.year()/monthStart.month();
        if(t<center(ym))ym-=months{1};
        int a=int(unsigned(ym.month()))-1,b=(a+1)%12;
        double f=(t-center(ym))/(center(ym+months{1})-center(ym));

        double x=std::fmod(lon,360.)*(width/360.);
        int west=int(std::floor(x));
        double dx=x-west;
        west=(west+width)%width;
        int east=(west+1)%width;
        int j=int(std::lower_bound(rows.begin(),rows.end(),lat)-rows.begin());
        int south=std::max(0,j-1),north=std::min(height-1,j);
        double dy=north==south?0:(lat-rows[south])/(rows[north]-rows[south]);
        Sample out;
        auto add=[&](int i,int k,double weight){
            auto &c=cells[k*width+i];
            auto &u=c.month[a],&v=c.month[b];
            out.low+=weight*(u.low+(v.low-u.low)*f)*.01;
            out.high+=weight*(u.high+(v.high-u.high)*f)*.01;
            out.elevation+=weight*c.msl;
        };
        add(west,south,(1-dx)*(1-dy));add(east,south,dx*(1-dy));
        add(west,north,(1-dx)*dy);add(east,north,dx*dy);
        out.valid=true;
        return out;
    }
private:
    static constexpr int width=192,height=94;
    struct Cell {
        std::int16_t msl;
        struct Range {std::int16_t low,high;};
        std::array<Range,12> month;
    };
    static_assert(sizeof(Cell)==50);
    std::array<float,height> rows{};
    std::vector<Cell> cells;
};
inline TemperatureAtlas temperatureAtlas;
