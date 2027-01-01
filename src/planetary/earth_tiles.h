#pragma once
#include "mapped_asset.h"
#include <filesystem>
#include <vector>
#include <memory>
#include <cmath>
#include <algorithm>
#include <cstring>
#include <iostream>

namespace planet::earth {
struct TileLayer {
    int columns,rows,priority;
    double west,north,spanX,spanY;
    bool airport;
    std::shared_ptr<MappedAsset> asset;
    bool pyramid=false;
    // Effective metres above sea level at which the optical fade is complete.
    double releaseHeight()const{
        return pyramid ? std::min(65000.,spanY*111000/(rows*512.)*2000.) : 10000.;
    }
};
struct Window {
    int layer,x,y,width,height;
    bool operator==(const Window&) const=default;
};
using Selection=std::vector<Window>;
// Slices are packed in window order. Only exact page identities can
// be reused, even when two layers cover the same ground.
inline int previousSlice(const Selection& active,int layer,int x,int y){
    int base=0;
    for(const auto &w:active){
        if(layer==w.layer && x>=w.x && x<w.x+w.width && y>=w.y && y<w.y+w.height)
            return base+(y-w.y)*w.width+x-w.x;
        base+=w.width*w.height;
    }
    return -1;
}
inline constexpr int tileWidth=520;
inline constexpr size_t tileBytes=4ull*(520*520+260*260+130*130);

struct TileCatalog {
    std::vector<TileLayer> layers;
    bool airport=false;
    explicit TileCatalog(const std::filesystem::path& root){
        if(!std::filesystem::is_directory(root))return;
        std::vector<std::filesystem::path> files;
        for(auto& f:std::filesystem::recursive_directory_iterator(root,std::filesystem::directory_options::skip_permission_denied))
            if(f.is_regular_file()&&!f.is_symlink()&&f.path().extension()==".etile")files.push_back(f.path());
        std::sort(files.begin(),files.end());
        for(auto& path:files)try{
            auto file=std::make_shared<MappedAsset>(path.string());
            const char* p=file->data();
            if(file->size()<52 || std::memcmp(p,"ET01",4))throw std::invalid_argument("bad header");
            auto number=[p]<class T>(int offset,T){T n;std::memcpy(&n,p+offset,sizeof n);return n;};
            TileLayer l{number(4,0),number(8,0),number(12,0),number(16,0.),number(24,0.),
                number(32,0.),number(40,0.),number(48,0)==1,file,number(48,0)==2};
            if(l.columns<1||l.rows<1||size_t(l.columns)*l.rows>4096 ||
               file->size()!=52+tileBytes*l.columns*l.rows || !(l.west>=-180 && l.spanX>0 &&
               l.west+l.spanX<=180 && l.north<=90 && l.spanY>0 && l.north-l.spanY>=-90) ||
               (number(48,0)!=0 && !l.airport && !l.pyramid) || layers.size()>=128)
                throw std::invalid_argument("bad extent or payload");
            if(l.airport && (airport||l.columns!=32||l.rows!=22||std::abs(l.west+111.999)>1e-8||
                std::abs(l.north-40.811)>1e-8||std::abs(l.spanX-.116)>1e-8||std::abs(l.spanY-.060)>1e-8))
                throw std::invalid_argument("invalid airport refinement");
            for(auto &a:layers)if(a.priority==l.priority && l.airport==a.airport &&
                std::max(a.west,l.west)<std::min(a.west+a.spanX,l.west+l.spanX) &&
                std::min(a.north,l.north)>std::max(a.north-a.spanY,l.north-l.spanY))
                throw std::invalid_argument("ambiguous equal priority overlap");
            layers.push_back(l);airport|=l.airport;
        }catch(const std::exception& e){std::cerr<<"Skipping "<<path<<": "<<e.what()<<'\n';}
        std::stable_sort(layers.begin(),layers.end(),[](auto& a,auto& b){return a.priority<b.priority;});
    }
    Selection select(double lon,double lat,double h,double budget,int quality,const Selection& active={})const{
        Selection out;
        if(h>65000||quality<=0||!std::isfinite(lon)||!std::isfinite(lat)||!std::isfinite(h))return out;
        lon=std::remainder(lon,360.);
        int extent=budget>=16000?12:budget>=8000?8:budget>=5000?6:4;
        int available=extent*extent;
        // ET01 mode 2 reserves pages for the coarser photographs under a
        // fine inset. Keep parents visible when the shader fades a window
        // at its boundary or a high-altitude view minifies the local image.
        auto nearby=[&](const TileLayer& a){
            double u=(lon-a.west)*a.columns/a.spanX,v=(a.north-lat)*a.rows/a.spanY;
            return h<=a.releaseHeight() && u>=-1.5 && v>=-1.5 &&
                   u<=a.columns+1.5 && v<=a.rows+1.5;
        };
        int remaining=0;
        for(auto &a:layers)if(a.pyramid && nearby(a))++remaining;
        for(int i=int(layers.size())-1;i>=0 && available;--i){
            const auto& a=layers[i];
            if(!a.pyramid && h>a.releaseHeight())continue;
            if(a.airport && quality<2)continue;
            double u=(lon-a.west)*a.columns/a.spanX,v=(a.north-lat)*a.rows/a.spanY;
            if(u < -extent || v < -extent || u>a.columns+extent || v>a.rows+extent)continue;
            int share=available;
            if(a.pyramid){
                if(!nearby(a))continue;
                share=available/remaining--;
                if(share<4)continue;
            }
            int side=a.pyramid?int(std::sqrt(double(share))):extent;
            int width=std::min({side,a.columns,share}),height=std::min({extent,a.rows,share/width});
            auto origin=[&](double p,int width,int count){
                int start=a.pyramid?int(std::round(p-width*.5)):int(std::round(p/2))*2-width/2;
                return std::clamp(start,0,count-width);
            };
            int x=origin(u,width,a.columns),y=origin(v,height,a.rows);
            // Keep the resident window while the camera is in its central
            // half. A short turn or taxi across a quantization boundary
            // should not replace all of the overlapping pages.
            for(const auto& prev:active){
                if(prev.layer!=i || prev.width!=width || prev.height!=height)continue;
                if(std::abs(u-(prev.x+width*.5))<=width*.25 &&
                   std::abs(v-(prev.y+height*.5))<=height*.25){
                    x=prev.x;
                    y=prev.y;
                }
                break;
            }
            out.push_back({i,x,y,width,height});
            available-=width*height;
        }
        std::reverse(out.begin(),out.end());
        return out;
    }
};
inline const TileCatalog& tiles(){
    static const TileCatalog catalog("PlanetaryContent/Earth/Regions");
    return catalog;
}
}
