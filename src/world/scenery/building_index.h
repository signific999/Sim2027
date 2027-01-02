#pragma once
#include "src/simulation/dynamics/dynamics.h"
#include <unordered_map>

// Immutable after scenery publication. ENU metres relative to each roof
// centroid, at full detail regardless of eye, camera distance or shadow LOD.
struct BuildingIndex {
    using V=dyn::V;
    struct Face { XMFLOAT3 a,b,c; bool roof; };
    struct Block {
        double lon,lat,east,north;
        float altitude;
        unsigned begin,end;
        XMFLOAT3 low{},high{};
    };
    vector<Face> faces;
    vector<Block> blocks;
    unordered_map<uint64_t,vector<unsigned>> cells;
    double ceiling=-1e9;
    static int cell(double degrees){return int(floor(degrees*2000));}
    static uint64_t key(int x,int y){
        return (uint64_t(uint32_t((x%720000+720000)%720000))<<32)|uint32_t(y);
    }
    explicit BuildingIndex(const vector<XMFLOAT4>& data){
        auto pack=[](V v){return XMFLOAT3(float(v.x),float(v.y),float(v.z));};
        for(size_t i=0;i+2<data.size();i+=3){
            auto a=data[i],b=data[i+1],c=data[i+2];
            if(a.w<10||a.w>17)continue;
            double lon=double(a.x)+b.x,lat=double(a.y)+b.y;
            if(!isfinite(lon)||!isfinite(lat)||abs(lon)>180||abs(lat)>90||!isfinite(a.z))
                throw runtime_error("Invalid building origin");
            if(blocks.empty()||blocks.back().lon!=lon||blocks.back().lat!=lat||blocks.back().altitude!=a.z){
                double q=sqrt(1-.00669438*pow(sin(lat*rad),2));
                blocks.push_back({lon,lat,(6378137/q+a.z)*rad*cos(lat*rad),
                    (6335439.327/(q*q*q)+a.z)*rad,a.z,unsigned(faces.size()),unsigned(faces.size())});
            }
            auto add=[&](V x,V y,V z,bool roof){
                faces.push_back({pack(x),pack(y),pack(z),roof});
                ++blocks.back().end;
            };
            V x{b.z,b.w,0},y{c.x,c.y,0};
            if(a.w==17){
                double span=y.length();
                if(span<.01)continue;
                V u=y*(1/span),v{-u.y,u.x,0},half=v*(c.z*.5);
                V ridge=u*max(0.,(span-c.z)*.5),top=x+V{0,0,c.w};
                for(double side:{-1.,1.}){
                    V l=x-y*.5+half*side,r=x+y*.5+half*side;
                    add(l,r,top+ridge,true);
                    add(l,top+ridge,top-ridge,true);
                    V e=x+y*(.5*side);
                    add(e-half,e+half,top+ridge*side,true);
                }
            }else if(a.w==10||a.w==13||a.w==15)add(x,y,{c.z,c.w,0},true);
            else{
                V down{0,0,a.w>=14?-double(c.z)-4:-38.};
                add(x,y,x+down,false);
                add(y,y+down,x+down,false);
            }
        }
        for(unsigned id=0;id<blocks.size();id++){
            auto &b=blocks[id];
            double l=0,r=0,s=0,n=0;
            for(unsigned j=b.begin;j<b.end;j++){
                auto &f=faces[j];
                for(auto p:{f.a,f.b,f.c}){
                    if(!(abs(p.x)<20000&&abs(p.y)<20000&&abs(p.z)<20000))
                        throw runtime_error("Invalid building extent");
                    l=min(l,double(p.x));r=max(r,double(p.x));
                    s=min(s,double(p.y));n=max(n,double(p.y));
                    ceiling=max(ceiling,double(b.altitude)+p.z);
                    b.low.z=min(b.low.z,p.z);b.high.z=max(b.high.z,p.z);
                }
            }
            b.low.x=float(l);b.low.y=float(s);b.high.x=float(r);b.high.y=float(n);
            if(b.east<1)throw runtime_error("Unsupported polar building");
            int x0=cell(b.lon+l/b.east),x1=cell(b.lon+r/b.east);
            int y0=cell(b.lat+s/b.north),y1=cell(b.lat+n/b.north);
            if(int64_t(x1-x0+1)*(y1-y0+1)>65536)throw runtime_error("Building grid overflow");
            for(int x=x0;x<=x1;x++)for(int y=y0;y<=y1;y++)cells[key(x,y)].push_back(id);
        }
    }
    bool intersect(double lon,double lat,double alt,V step,double &first,V &normal,bool &roof)const{
        if(alt+min(0.,step.z)>ceiling)return false;
        bool found=false;
        double dx=step.x/max(1.,110000*cos(lat*rad)),dy=step.y/110000;
        auto unpack=[](XMFLOAT3 p){return V{p.x,p.y,p.z};};
        for(int x=cell(lon+min(0.,dx));x<=cell(lon+max(0.,dx));x++)
        for(int y=cell(lat+min(0.,dy));y<=cell(lat+max(0.,dy));y++){
            auto it=cells.find(key(x,y));
            if(it==cells.end())continue;
            for(unsigned id:it->second){
                auto &b=blocks[id];
                double z=alt-b.altitude;
                if(z+min(0.,step.z)>b.high.z||z+max(0.,step.z)<b.low.z)continue;
                double north=(lat-b.lat)*b.north;
                if(north+min(0.,step.y)>b.high.y||north+max(0.,step.y)<b.low.y)continue;
                double east=wrap(lon-b.lon)*b.east;
                if(east+min(0.,step.x)>b.high.x||east+max(0.,step.x)<b.low.x)continue;
                V start{east,north,z};
                for(unsigned j=b.begin;j<b.end;j++){
                    auto &f=faces[j];
                    V a=unpack(f.a),u=unpack(f.b)-a,v=unpack(f.c)-a;
                    V p=step.cross(v),d=start-a;
                    double det=u.dot(p);
                    if(abs(det)<1e-9)continue;
                    double h=d.dot(p)/det;
                    if(h< -1e-8||h>1.00000001)continue;
                    V q=d.cross(u);
                    double k=step.dot(q)/det;
                    if(k< -1e-8||h+k>1.00000001)continue;
                    double t=v.dot(q)/det;
                    if(t<0||t>1||t>=first)continue;
                    first=t;roof=f.roof;found=true;
                    normal=u.cross(v).unit()*(det>0?1.:-1.);
                }
            }
        }
        return found;
    }
};
