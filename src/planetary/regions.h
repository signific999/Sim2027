#pragma once
#include "surface.h"
#include <vector>

namespace planet {
// Immutable, north-first, byte-valued equirectangular material overlays.
// REG1 stores little-endian numbers without alignment padding. Zero is void.
struct Region {
    double west,north,spanX,spanY;
    unsigned width,height,kind;
    std::span<const unsigned char> pixels;
};
inline std::vector<Region> regions(std::span<const unsigned char> bytes){
    std::vector<Region> result;
    auto read=[&]<class T>(T& x){
        if(bytes.size()<sizeof x)throw std::invalid_argument("Truncated region");
        std::memcpy(&x,bytes.data(),sizeof x);
        bytes=bytes.subspan(sizeof x);
    };
    if(bytes.size()<8||std::memcmp(bytes.data(),"REG1",4))throw std::invalid_argument("Invalid region version");
    bytes=bytes.subspan(4);
    unsigned count;
    read(count);
    if(count>256)throw std::invalid_argument("Region count");
    while(count--){
        char name[16];
        read(name);
        Region r{};
        read(r.west);read(r.north);read(r.spanX);read(r.spanY);
        read(r.width);read(r.height);read(r.kind);
        if(!(std::abs(r.west)<=180 && std::abs(r.north)<=90 && r.spanX>0 && r.spanX<=360 &&
             r.spanY>0 && r.north-r.spanY>=-90 && r.width>=2 && r.height>=2 &&
             r.width<=16384 && r.height<=16384 && r.kind<=255 && bytes.size()>=size_t(r.width)*r.height))
            throw std::invalid_argument("Invalid region extent");
        r.pixels=bytes.first(r.width*r.height);
        bytes=bytes.subspan(r.pixels.size());
        result.push_back(r);
    }
    if(!bytes.empty())throw std::invalid_argument("Trailing region bytes");
    return result;
}

// Four 16K rows form a one-degree geographic index. Lists link only
// regions touching the cell. Pixel payloads start on row boundaries.
struct RegionCache {
    struct Item { Region region; int address; };
    std::vector<Item> items;
    std::vector<std::int16_t> directory;
    int row=0,stride=0,slots[3]={-1,-1,-1};

    // Rank by distance to footprint, wrapping longitudes. Keep old entries
    // in spare slots until needed. The caller uploads only changed slots.
    template<class Upload>
    void stream(double lon,double lat,double radius,Upload upload){
        int nearest[3]={-1,-1,-1};
        double limit[3]={150000,150000,150000};
        for(int i=0;i<int(items.size());++i){
            auto& r=items[i].region;
            double dx=std::max(0.,std::abs(std::remainder(lon-r.west-r.spanX/2,360.))-r.spanX/2);
            double dy=std::max(0.,std::abs(lat-r.north+r.spanY/2)-r.spanY/2);
            double d=radius*radians*std::hypot(dx*std::cos(lat*radians),dy);
            int candidate=i;
            for(int j=0;j<3;++j)if(d<limit[j]){
                std::swap(d,limit[j]);std::swap(candidate,nearest[j]);
            }
        }
        bool changed=false;
        for(int i:nearest){
            if(i<0||std::find(slots,slots+3,i)!=slots+3)continue;
            int slot=0;
            while(slot<3 && slots[slot]>=0 && std::find(nearest,nearest+3,slots[slot])!=nearest+3)++slot;
            if(slot==3)throw std::logic_error("Region cache selection");
            int dest=row+1+slot*stride;
            upload(dest,items[i].region.pixels);
            if(slots[slot]>=0)directory[items[slots[slot]].address]=0;
            slots[slot]=i;
            directory[items[i].address]=std::int16_t(dest);
            changed=true;
        }
        if(changed)upload(row,std::span<const std::int16_t>(directory));
    }
};
inline int appendRegions(std::vector<std::int16_t>& atlas,std::span<const Region> layers,RegionCache& cache){
    constexpr int W=16384;
    if(layers.empty())return 0;
    if(atlas.size()%W||atlas.size()/W+5>W)throw std::invalid_argument("Region atlas alignment");
    int first=int(atlas.size()/W);
    size_t start=atlas.size(),dir=start+4*W;
    atlas.resize(dir+W);
    int cursor=1;
    for(auto& r:layers){
        int entry=cursor;
        auto put=[&](int v){
            if(cursor>=W)throw std::length_error("Region index full");
            atlas[dir+cursor++]=std::int16_t(v);
        };
        for(double deg:{r.west,r.north,r.spanX,r.spanY}){
            put(int(deg));put(int(std::round((deg-int(deg))*30000)));
        }
        put(r.width);put(r.height);put(r.kind);
        cache.items.push_back({r,cursor});
        put(0);
        cache.stride=std::max(cache.stride,int((r.pixels.size()+W-1)/W));
        int left=int(std::floor(r.west+180));
        int right=std::min(left+360,int(std::ceil(r.west+180+r.spanX)));
        for(int y=int(std::floor(90-r.north));y<std::min(180,int(std::ceil(90-r.north+r.spanY)));++y)
            for(int x=left;x<right;++x){
                auto& head=atlas[start+y*360+x%360];
                put(entry);put(head);head=std::int16_t(cursor-2);
            }
    }
    cache.row=first+4;
    cache.directory.assign(atlas.begin()+dir,atlas.end());
    if(cache.row+1+3*cache.stride>W)throw std::length_error("Region cache full");
    atlas.resize((cache.row+1+3*cache.stride)*W);
    return first;
}

// Tangent-plane signed elevation tiles. Both simulation and streaming
// sample the same decoded heights, feathering around the inner site.
inline float regionalHeight(std::span<const short> data,int side,float spacing,float datum,
                            float scale,float x,float z,float fallback,float inner,float outer,
                            float fadeIn,float fadeOut){
    float extent=std::max(std::abs(x),std::abs(z));
    if(data.empty()||extent<=inner||extent>=outer)return fallback;
    float u=x/spacing+side/2,v=z/spacing+side/2;
    if(u<0||v<0||u>=side-1||v>=side-1||data.size()!=size_t(side)*side)return fallback;
    auto p=data.data()+int(v)*side+int(u);
    u-=int(u);v-=int(v);
    float h=datum+((p[0]*(1-u)+p[1]*u)*(1-v)+(p[side]*(1-u)+p[side+1]*u)*v)*scale;
    auto fade=[](float t){t=std::clamp(t,0.f,1.f);return t*t*(3-2*t);};
    return fallback+(h-fallback)*fade((extent-inner)/fadeIn)*fade((outer-extent)/fadeOut);
}
}
