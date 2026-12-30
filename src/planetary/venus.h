#pragma once
#include "surface.h"
#include <vector>

namespace planet::venus {
inline constexpr int columns=135,rows=85,tile=128,width=8192;
inline constexpr size_t indexBytes=columns*rows*4, tileBytes=tile*tile*2;
inline constexpr double radius=6051800, west=-1690078.35735304, north=8143885.38509742;
inline constexpr size_t globalBytes=size_t(width)*width;
inline constexpr int atlasWidth=16384, indexRow=2048;

class Stereo {
    std::span<const unsigned char> bytes;
    unsigned block(int k) const {
        std::uint32_t id;
        std::memcpy(&id,bytes.data()+4*k,4);
        return id;
    }
public:
    explicit Stereo(std::span<const unsigned char> data={}):bytes(data) {
        if(data.empty())return;
        if(data.size()<indexBytes)throw std::invalid_argument("Missing stereo index");
        unsigned count=0;
        for(int k=0;k<columns*rows;++k){
            auto n=block(k);
            if(n && n!=++count)throw std::invalid_argument("Invalid stereo tile order");
        }
        if(!count || data.size()!=indexBytes+count*tileBytes)
            throw std::invalid_argument("Invalid stereo payload size");
    }
    void apply(double lon,double lat,Sample& s) const {
        if(bytes.empty()||!s.valid)return;
        double u=(std::remainder(lon,360.)*radius*radians-west)/1200-.5;
        double v=(north-lat*radius*radians)/1200-.5;
        // The outermost center can round a few ulps outside the mosaic.
        if(u< -1e-9||v< -1e-9||u>=17251||v>=10773)return;
        u=std::max(0.,u);v=std::max(0.,v);
        int x=int(u),y=int(v);
        u-=x;v-=y;
        auto value=[&](int i,int j){
            unsigned n=block(j/tile*columns+i/tile);
            if(!n)return 0;
            s.hasResidualTile=true;
            std::int16_t h;
            std::memcpy(&h,bytes.data()+indexBytes+(n-1)*tileBytes+2*((j%tile)*tile+i%tile),2);
            return int(h);
        };
        double top=(1-u)*value(x,y)+u*value(x+1,y);
        double bottom=(1-u)*value(x,y+1)+u*value(x+1,y+1);
        s.residual=(1-v)*top+v*bottom;
    }
    // R16_SNORM texels, linear offsets. The index uses one row even when absent.
    // The GPU decodes the same four residuals as the CPU, without resampling.
    std::vector<std::int16_t> pack(std::span<const unsigned char> base) const {
        if(base.size()!=globalBytes)throw std::invalid_argument("Invalid Venus base grid");
        size_t count=bytes.empty()?0:(bytes.size()-indexBytes)/tileBytes;
        std::vector<std::int16_t> out((indexRow+1+count)*atlasWidth);
        std::memcpy(out.data(),base.data(),base.size());
        if(count){
            for(int k=0;k<columns*rows;++k)out[indexRow*atlasWidth+k]=std::int16_t(block(k));
            std::memcpy(out.data()+(indexRow+1)*atlasWidth,bytes.data()+indexBytes,count*tileBytes);
        }
        return out;
    }
};
} // namespace planet::venus
