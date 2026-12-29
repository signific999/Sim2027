#pragma once
#include "src/vehicles/pcfs.h"
#include "lunar_hub.h"

namespace fleet
{
struct PlanetSite
{
    Resource distant;
    unsigned opaqueCount=0,glassCount=0;
    Resource station;
    array<unsigned,49> ranges{};
    void meridianDraw(GPU &gpu,XMFLOAT4 origin,XMFLOAT4 east,XMFLOAT4 north,XMFLOAT4 up,
                      const lunar::Hub &lock,const Camera &c){
        if(!station){
            auto data=readFile("data/mars/meridian.mesh");
            constexpr size_t header=10*sizeof(unsigned);
            if(data.size()<=header)throw runtime_error("Empty Jezero settlement");
            for(int i=0;i<10;i++){
                unsigned count;
                memcpy(&count,data.data()+i*4,4);
                if(count%3 || count>(data.size()-header)/48-ranges[i])throw runtime_error("Jezero batch length");
                ranges[i+1]=ranges[i]+count;
            }
            if(header+48ull*ranges[10]!=data.size())throw runtime_error("Jezero geometry length");
            station=gpu.buffer(data.size()-header);
            void *dst;
            DX(station->Map(0,nullptr,&dst));
            memcpy(dst,data.data()+header,data.size()-header);
            station->Unmap(0,nullptr);
        }
        auto draw=[&](int i,double slide=0.){
            XMFLOAT4 p=origin;
            p.x+=float(slide)*north.x;p.y+=float(slide)*north.y;p.z+=float(slide)*north.z;
            gpu.meshes.push_back({{p,east,north,up,{0,0,0,i==1?.014f:0.f}},ranges[i],ranges[i+1]-ranges[i],
                i==1,false,{station->GetGPUVirtualAddress(),UINT(station->GetDesc().Width),48}});
        };
        draw(0);
        for(int i=0;i<4;i++)draw(2+i,(i%2?1:-1)*1.36*(i<2?lock.outer:lock.inner));
        auto eye=meridian::point(c);
        // Keep the portal walls visible through the doors, including the upper landing.
        bool inRock=eye.z<-.3 && eye.y>35;
        if(eye.z<14 && abs(eye.x)<102 && eye.y>-52 && eye.y<60)draw(7);
        if(!inRock && abs(eye.x)<250 && abs(eye.y)<250 && eye.z<140){
            if(eye.z>0 || abs(eye.x)<27)draw(6);
            // Both vaults have solid side walls and south-facing glass.
            if(eye.y< -37 || eye.z>9 || abs(eye.x-72)<32)draw(8);
            if(eye.y< -37 || eye.z>9 || abs(eye.x+72)<32)draw(9);
        }
        draw(1);
    }
    void stationDraw(GPU &gpu,XMFLOAT4 origin,XMFLOAT4 east,XMFLOAT4 north,XMFLOAT4 up,
                     const lunar::Hub &lock,double distance){
        if(!station){
            auto raw=readFile("data/moon/copernicus.mesh");
            constexpr size_t header=48*sizeof(unsigned);
            if(raw.size()<=header)throw runtime_error("Missing station geometry");
            for(int i=0;i<48;i++){
                unsigned n;
                memcpy(&n,raw.data()+4*i,4);
                if(n%3 || n>(raw.size()-header)/48-ranges[i])throw runtime_error("Invalid station mesh");
                ranges[i+1]=ranges[i]+n;
            }
            if(header+48ull*ranges.back()!=raw.size())throw runtime_error("Station mesh length");
            station=gpu.buffer(raw.size()-header);
            void *p;
            DX(station->Map(0,nullptr,&p));
            memcpy(p,raw.data()+header,raw.size()-header);
            station->Unmap(0,nullptr);
        }
        auto part=[&](int i,double shift=0.){
            XMFLOAT4 at=origin;
            auto axis=i==45?up:i>=43?north:east;
            at.x+=float(shift)*axis.x;at.y+=float(shift)*axis.y;at.z+=float(shift)*axis.z;
            gpu.meshes.push_back({{at,east,north,up,{0,0,0,i==1?.08f:0.f}},ranges[i],ranges[i+1]-ranges[i],
                i==1,false,{station->GetGPUVirtualAddress(),UINT(station->GetDesc().Width),48}});
        };
        part(0);part(42);part(43,-10.3*lock.hangar);part(44,10.3*lock.hangar);
        // Cull sealed furnishings and subsurface galleries for outdoor stereo views.
        auto local=[&](XMFLOAT4 axis){return -origin.x*axis.x-origin.y*axis.y-origin.z*axis.z;};
        dyn::V eye{local(east),local(north),local(up)};
        bool interior=eye.z<.5 || (abs(eye.x-85)<21 && abs(eye.y)<62 && eye.z<7);
        if(eye.z<7)for(auto &m:lunar::rooms)interior|=lunar::within(eye,m,20);
        if(interior){part(46);part(47);}
        if(lock.shutter<1)part(45,3.18*lock.shutter);
        for(int i=0;i<4;i++)part(2+i,((i%2)?1:-1)*1.32*(i<2?lock.outer:lock.inner));
        if(distance<120){
            int kpa=int(round(lock.pressure*101));
            part(10+kpa/100);part(20+kpa/10%10);part(30+kpa%10);
            part(lock.hiss>0 || lock.moving?40:41);
            part(lock.request==1?7:6);part(lock.request==2?9:8);
        }
        part(1);
    }
    // The two distant batches are cooked from this settlement's exterior
    // geometry. They need neither the interior light atlas nor a vehicle rig.
    void drawDistant(GPU &gpu,bool moon,XMFLOAT4 origin,XMFLOAT4 east,XMFLOAT4 north,XMFLOAT4 up){
        if(!distant){
            auto data=readFile(moon?"data/moon/copernicus.lod":"data/mars/meridian.lod");
            if(data.size()<=8 || data.size()>UINT_MAX)throw runtime_error("Invalid settlement LOD");
            memcpy(&opaqueCount,data.data(),4);
            memcpy(&glassCount,data.data()+4,4);
            if(!opaqueCount || opaqueCount%3 || glassCount%3 ||
               8+48ull*(size_t(opaqueCount)+glassCount)!=data.size())
                throw runtime_error("Invalid settlement LOD batches");
            distant=gpu.buffer(data.size()-8);
            void *dst;
            DX(distant->Map(0,nullptr,&dst));
            memcpy(dst,data.data()+8,data.size()-8);
            distant->Unmap(0,nullptr);
        }
        D3D12_VERTEX_BUFFER_VIEW vb{distant->GetGPUVirtualAddress(),UINT(distant->GetDesc().Width),48};
        gpu.meshes.push_back({{origin,east,north,up,{}},0,opaqueCount,false,false,vb});
        gpu.meshes.push_back({{origin,east,north,up,{0,0,0,moon?.08f:.014f}},opaqueCount,glassCount,true,false,vb});
    }

    void draw(GPU &gpu, const World &w, const Camera &c,const lunar::Hub &lock={})
    {
        if (w.body == Body::Earth || w.local.empty())
            return;
        if(c.alt-w.ground(c.lon,c.lat)<450){
            w.rocks(c.lon,c.lat,225,[&](double x,double y,double h,double r,double angle,double aspect){
                double d=hypot(x,y);
                double cutoff=min(225.,45+135*r);
                if(d>=cutoff)return;
                double f=clamp((cutoff-d)/30,0.,1.);
                float a=float(r*cos(angle)),b=float(r*sin(angle));
                float shade=float(.09+.12*aspect);
                XMFLOAT4 color=w.body==Body::Moon?XMFLOAT4{shade,shade,shade*1.04f,1}:
                                                    XMFLOAT4{shade,shade*.47f,shade*.26f,1};
                double scale=1+h/bodyRadius(w.body);
                gpu.parts.push_back({{float(x*scale),float(h-c.alt-d*d/(2*bodyRadius(w.body))-r*1.6*(1-f)),float(y*scale),5},
                    {a,0,b,0},{-b*.83f,0,a*.83f,0},{0,float(r*aspect),0,0},color});
            });
        }
        // Small, partially buried fragments give binocular depth cues near
        // the viewer. These are visual only and fade into the soil shader.
        if(c.alt-w.ground(c.lon,c.lat)<12 && abs(c.lat)<80){
            double m=rad*bodyRadius(w.body),pitch=1.45;
            double row=floor(c.lat*m/pitch);
            for(int j=-7;j<=7;j++){
                double base=(row+j)*pitch/m;
                double east=m*cos(base*rad);
                double col=floor(c.lon*east/pitch);
                for(int i=-7;i<=7;i++){
                    unsigned hash=unsigned(int(row+j))*4131587u ^ unsigned(int(col+i))*73856093u;
                    auto randUnit=[&](){
                        hash=hash*1664525u+1013904223u;
                        hash^=hash>>16;
                        return hash/4294967296.;
                    };
                    double lon=(col+i+randUnit())*pitch/east,lat=base+randUnit()*pitch/m;
                    double x=(lon-c.lon)*east,y=(lat-c.lat)*m;
                    double distance=hypot(x,y);
                    if(distance>=9)continue;
                    if(abs((lon-w.siteLon())*east)<350 && abs((lat-w.siteLat())*m)<290)continue;
                    double size=randUnit();
                    double r=(.019+.077*size*size)*clamp((9-distance)/3.,0.,1.);
                    if(r<.01)continue;
                    double theta=randUnit()*6.283185;
                    float a=float(r*cos(theta)),b=float(r*sin(theta)),h=float(r*(.41+.54*randUnit()));
                    float shade=float(.08+.19*randUnit());
                    auto colr=w.body==Body::Moon?XMFLOAT4{shade,shade,shade*1.04f,1}:
                        XMFLOAT4{shade,shade*.48f,shade*.25f,1};
                    gpu.parts.push_back({{float(x),float(w.ground(lon,lat)-c.alt)-h*.19f,float(y),5},
                        {a,0,b,0},{-b*.72f,0,a*.72f,0},{0,h,0,0},colr});
                }
            }
        }
        double lat = c.lat * rad, site = w.siteLat() * rad, delta = wrap(w.siteLon() - c.lon) * rad;
        if (abs(delta) > .05 || abs(site - lat) > .05)
            return;
        double r = bodyRadius(w.body), height = w.ground(w.siteLon(), w.siteLat());
        // Site tangent basis expressed in camera east/up/north coordinates.
        XMFLOAT4 east{float(cos(delta)), float(-cos(lat) * sin(delta)), float(sin(lat) * sin(delta)), 0};
        XMFLOAT4 north{float(-sin(site) * sin(delta)), float(cos(site) * sin(lat) - sin(site) * cos(delta) * cos(lat)),
                       float(cos(site) * cos(lat) + sin(site) * cos(delta) * sin(lat)), 0};
        double x = cos(site) * sin(delta), y = sin(site) * sin(lat) + cos(site) * cos(delta) * cos(lat);
        double z = sin(site) * cos(lat) - cos(site) * cos(delta) * sin(lat);
        double dx = (r + height) * x, dy = (r + height) * y - (r + c.alt), dz = (r + height) * z;
        double distance = sqrt(dx * dx + dy * dy + dz * dz);
        if (distance >= 35000)
            return;
        bool moon=w.body==Body::Moon;
        XMFLOAT4 origin{float(dx),float(dy),float(dz),0},up{float(x),float(y),float(z),0};
        if(distance>=4000){
            drawDistant(gpu,moon,origin,east,north,up);
            return;
        }
        // Reserve an atlas descriptor range in the same eviction cycle as
        // vehicles, without loading legacy geometry or its paint textures.
        string key=moon?"data/moon/copernicus.rg":"data/mars/meridian.rg";
        auto it=gpu.meshCache.find(key);
        if(it==gpu.meshCache.end()){
            bool used[GPU::maxModels]{};
            for(auto &[_,res]:gpu.meshCache)used[res.base/GPU::modelStride]=true;
            UINT index=0;
            while(index<GPU::maxModels && used[index])++index;
            if(index==GPU::maxModels)throw runtime_error("Settlement texture descriptor budget exhausted");
            auto pixels=readFile(key);
            if(pixels.size()!=4096*2048*2)throw runtime_error("Station lightmap dimensions");
            UINT base=index*GPU::modelStride;
            gpu.texture(GPU::paints+base+95,4096,2048,pixels.data(),pixels.size(),false,1,false,false,1,DXGI_FORMAT_R8G8_UNORM);
            it=gpu.meshCache.try_emplace(key).first;
            it->second.base=base;
        }
        it->second.last=gpu.generation;
        up.w=float(it->second.base);
        if(moon)stationDraw(gpu,origin,east,north,up,lock,distance);
        else meridianDraw(gpu,origin,east,north,up,lock,c);
    }
};
} // namespace fleet
