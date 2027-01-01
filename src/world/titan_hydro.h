#pragma once
#include <filesystem>
#include <optional>
#include "src/planetary/surface.h"
#include "src/planetary/mapped_asset.h"

namespace roaming {
// Optional signed distance field, metres to the reconstructed bank.
// Pixel centres and projection match tools/planetary/titan_hydro.py.
struct TitanHydro {
    static constexpr int side=2304, spacing=128;
    static constexpr double outside=30000;
    static constexpr double reach=10700;
    std::optional<planet::MappedAsset> file;
    const short* samples=nullptr;
    static const short* decode(const char* data,size_t size){
        constexpr unsigned header[]={side,spacing};
        if(size!=16+2*side*side || memcmp(data,"THYDRO01",8)
           || memcmp(data+8,header,sizeof header))
            throw std::runtime_error("Invalid Titan hydrographic grid");
        return reinterpret_cast<const short*>(data+16);
    }
    void load(const char* path="data/orbit/TitanHydro.bin"){
        if(!std::filesystem::exists(path))return;
        file.emplace(path);
        samples=decode(file->data(),file->size());
    }
    double distance(double lon,double lat)const{
        if(!samples)return outside;
        constexpr double pixels=2574730*planet::radians/spacing;
        double y=side/2+(74.9-lat)*pixels;
        if(!(y>=0 && y<side-1))return outside;
        double x=side/2+std::remainder(lon-116.,360.)*pixels*std::cos(74.9*planet::radians);
        if(!(x>=0 && x<side-1))return outside;
        auto p=samples+int(y)*side+int(x);
        x-=int(x);y-=int(y);
        return ((1-x)*p[0]+x*p[1])*(1-y)+((1-x)*p[side]+x*p[side+1])*y;
    }
    // One bit per 13.1 km square across the rolling 65.5 km terrain page.
    // At these latitudes the projected half diagonal is <10.7 km. The
    // dry collar exceeds two half diagonals, so no mask edge cuts water
    // or clamps a below-datum dry depression. See titanBasin in world.hlsl.
    unsigned coverage(const planet::Chart& chart)const{
        if(!samples)return 0;
        unsigned mask=0;
        for(int j=0;j<5;++j)for(int i=0;i<5;++i){
            auto [lon,lat]=chart.ll((i-2)*13107.2,(j-2)*13107.2);
            if(distance(lon,lat)<reach)mask|=1u<<(5*j+i);
        }
        return mask;
    }
    static double relief(double d,double lat,double base,double fold,double warp,double detail,double fine){
        auto smooth=[](double t){
            t=std::clamp(t,0.,1.);
            return t*t*(3-2*t);
        };
        // The lower canyon flares into a gently sloping inlet.
        // No bathymetry inferred from radar. The bed is only used to
        // locate the liquid edge; rendering and contact see the same plane.
        double canyon=smooth((74.43-lat)/.28);
        d+=38*detail+28*warp+2*fine;
        if(d<0)return std::max(-120.,.19*d);
        double wall=smooth(d/365.);
        double terrace=(368+68*warp+45*fold+32*detail)*wall;
        double beach=(35+12*warp+7*detail)*smooth(d/1600.);
        double bank=terrace*canyon+beach*(1-canyon)
                    +std::min(18.,d*.085)+smooth(d/85.)*fine;
        // Leave a dry collar around the zero datum to separate liquid
        // from unrelated depressions. Then feather into global relief.
        double dry=bank+(std::max(24.,base)-bank)*smooth((d-950)/5200);
        return dry+(base-dry)*smooth((d-22000)/2000);
    }
};
}
