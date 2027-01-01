#pragma once
#include "river_patch.h"

// Optional north-first grid posts, WGS84 longitude/latitude in degrees.
// Signed sixths of a metre above the geoid. Bit 0 selects inland water.
// A filtered overview follows the full survey. CPU queries (including road
// and fixture jobs) always see the original posts, even outside the GPU crop.
namespace scenery {
struct RegionalDEM {
    struct Header {
        char magic[4];
        int width,height,ppd;
        double west,north;
    } header{};
    static constexpr int window=4096, step=5;
    planet::MappedAsset map;
    const short* posts=nullptr;
    explicit RegionalDEM(const string& file):map(file){
        static_assert(sizeof(Header)==32);
        if(map.size()<sizeof(Header))throw runtime_error("short survey");
        memcpy(&header,map.data(),sizeof(Header));
        auto &s=header;
        if(memcmp(s.magic,"DEM1",4) || s.width<window || s.width>20480 ||
           s.height<window || s.height>10240 || s.width%step || s.height%step ||
           s.ppd<1200 || s.ppd>10800 || !isfinite(s.west) || !isfinite(s.north) ||
           abs(s.west)>180 || s.north>90 || s.north-double(s.height)/s.ppd< -90 ||
           map.size()!=sizeof(Header)+2*(size_t(s.width)*s.height+(s.width/step)*(s.height/step)))
            throw runtime_error("invalid survey header or extent");
        posts=reinterpret_cast<const short*>(map.data()+sizeof(Header));
    }
    pair<double,double> grid(double lon,double lat) const{
        return {wrap(lon-header.west)*header.ppd,(header.north-lat)*header.ppd};
    }
    double margin(double x,double y) const{
        return min(min(x,y),min(header.width-1-x,header.height-1-y));
    }
    static const RegionalDEM* at(double lon,double lat,double pad=0){
        if(!planet::earth::shared)return nullptr;
        static const auto catalog=[]{
            vector<unique_ptr<RegionalDEM>> result;
            const filesystem::path root="data/surveys";
            if(!filesystem::is_directory(root))return result;
            vector<string> files;
            for(auto &entry:filesystem::directory_iterator(root))
                if(entry.path().extension()==".dem")files.push_back(entry.path().string());
            sort(files.begin(),files.end());
            for(auto &file:files){
                if(result.size()>=32)break;
                try{result.push_back(make_unique<RegionalDEM>(file));}
                catch(const runtime_error &e){cerr<<"Skipping "<<file<<": "<<e.what()<<endl;}
            }
            return result;
        }();
        const RegionalDEM* best=nullptr;
        double distance=-pad;
        for(auto &d:catalog){
            auto [x,y]=d->grid(lon,lat);
            double m=d->margin(x,y)/d->header.ppd;
            if(m>distance){distance=m;best=d.get();}
        }
        return best;
    }
    double height(double lon,double lat,double parent) const{
        auto [x,y]=grid(lon,lat);
        double w=clamp(margin(x,y)/160.,0.,1.);
        if(!w)return parent;
        auto p=posts+int(y)*header.width+int(x);
        double a=lerp(double(p[0]),double(p[1]),x-int(x));
        p+=header.width;
        double b=lerp(double(p[0]),double(p[1]),x-int(x));
        return lerp(parent,lerp(a,b,y-int(y))/6.,w*w*(3-2*w));
    }
    // Return false only when the parent hydrography should be used.
    bool water(double lon,double lat,double h,int id,WaterColumn& column,bool dryBank=false) const{
        auto [x,y]=grid(lon,lat);
        if(margin(x,y)<160)return false;
        int sample=posts[int(y+.5)*header.width+int(x+.5)];
        double level=sample/6.;
        column=!dryBank && (sample&1) && h<level+5 ?
            WaterColumn{level,level-12,true,id?id:1427689}:WaterColumn{h,h};
        if(auto river=RiverPatch::at(lon,lat))river->refine(lon,lat,h,id,column);
        return true;
    }
    pair<int,int> origin(double lon,double lat) const{
        auto [x,y]=grid(lon,lat);
        return {clamp(int(x)-window/2,0,header.width-window),
                clamp(int(y)-window/2,0,header.height-window)};
    }
    static bool refresh(int col,int row,double lon,double lat){
        double x=col/240.-180,y=90-row/240.;
        auto from=at(x,y,1.5);
        // Compare the same quantized anchors the patch loader will use.
        // Otherwise a fractional post at a preload boundary can request
        // the identical parent patch continuously while stationary.
        lon=floor((lon+180)*240)/240.-180;
        lat=90-floor((90-lat)*240)/240.;
        auto to=at(lon,lat,1.5);
        if(from!=to)return true;
        if(!to)return false;
        if(RiverPatch::at(x,y,.35)!=RiverPatch::at(lon,lat,.35))return true;
        auto [i,j]=from->origin(x,y);
        auto [u,v]=to->origin(lon,lat);
        return max(abs(u-i),abs(v-j))>1024;
    }
    static void upload(GPU& gpu,int col,int row){
        double lon=col/240.-180,lat=90-row/240.;
        auto d=at(lon,lat,1.5);
        gpu.riverGrid={};
        gpu.riverFlowRow=0;
        if(!d){
            short zero=0;
            gpu.surveyBounds=gpu.surveyWindow={};
            gpu.texture(GPU::demSlot,1,1,&zero,sizeof zero);
            return;
        }
        auto [i,j]=d->origin(lon,lat);
        auto &s=d->header;
        auto river=RiverPatch::at(lon,lat,.35);
        int rows=window+s.height/step+(river?RiverPatch::rows:0);
        if(river && river->header.flow){
            gpu.riverFlowRow=rows;
            rows+=RiverPatch::flowRows;
        }
        vector<short> atlas(size_t(window)*rows);
        for(int r=0;r<window;++r)
            copy_n(d->posts+(j+r)*s.width+i,window,atlas.data()+r*window);
        auto coarse=d->posts+s.width*s.height;
        for(int r=0;r<s.height/step;++r)
            copy_n(coarse+r*(s.width/step),s.width/step,atlas.data()+(r+window)*window);
        gpu.surveyBounds={float(s.west),float(s.north),float(s.width),float(s.height)};
        if(river){
            auto &r=river->header;
            gpu.riverGrid={float(r.west),float(r.north),float(r.eastPPD),float(r.northPPD)};
            river->pack(atlas.data()+size_t(window)*(window+s.height/step));
        }
        gpu.surveyWindow={float(i),float(j),float(s.ppd),1.f/rows};
        gpu.texture(GPU::demSlot,window,rows,atlas.data(),atlas.size()*sizeof(short));
    }
};
}
