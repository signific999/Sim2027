#pragma once
// Body-fixed coordinates in degrees east and north. Distances are metres.
// All views borrow immutable data. The provider owns the backing storage.
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <span>
#include <stdexcept>
#include <utility>

namespace planet {
inline constexpr double radians=.017453292519943295;
struct Chart {
    double lon,lat,r,shiftX=0,shiftZ=0;
    std::pair<double,double> ll(double x,double z) const {
        x+=shiftX; z+=shiftZ;
        double a=lat*radians,b=lon*radians;
        double u=r*std::cos(a)-z*std::sin(a),v=r*std::sin(a)+z*std::cos(a);
        return {std::remainder(b+std::atan2(x,u),360*radians)/radians,std::atan2(v,std::hypot(u,x))/radians};
    }
    std::pair<float,float> xy(double longitude,double latitude) const {
        double a=lat*radians,b=latitude*radians,d=(longitude-lon)*radians;
        double k=std::sin(a)*std::sin(b)+std::cos(a)*std::cos(b)*std::cos(d);
        if(k<=0)return {1e9f,1e9f};
        return {float(r*std::cos(b)*std::sin(d)/k-shiftX),
                float(r*(std::cos(a)*std::sin(b)-std::sin(a)*std::cos(b)*std::cos(d))/k-shiftZ)};
    }
};
struct Sample {
    double base=0, residual=0, radar=126;
    bool valid=false, hasMaterial=false, hasResidualTile=false;
    double height() const {return base+residual;}
};

// Row-major signed little-endian grids. Pixel centers, periodic longitude,
// replicated terminal latitude. Voids contribute neither height nor weight.
class GlobalGrid {
    std::span<const unsigned char> bytes,material;
    int width;
    double west,scale,offset;
public:
    GlobalGrid(std::span<const unsigned char> data,int columns,double westEdge,
               double metresPerUnit,double zero,std::span<const unsigned char> rgba={})
        :bytes(data),material(rgba),width(columns),west(westEdge),scale(metresPerUnit),offset(zero) {
        if(width<2 || width%2 || bytes.size()!=size_t(width)*width ||
           (!rgba.empty() && rgba.size()!=2*bytes.size()))
            throw std::invalid_argument("Invalid planetary grid size");
    }
    Sample sample(double lon,double lat) const {
        if(!std::isfinite(lon)||!std::isfinite(lat)||std::abs(lat)>90)return {};
        double u=(std::abs(lon)>360?std::remainder(lon,360.):lon)-west;
        u=u*width/360.-.5;
        double v=std::clamp((90-lat)*width/360.-.5,0.,width*.5-1.);
        int i=(int(std::floor(u))+width*2)%width,j=int(v);
        u-=std::floor(u); v-=j;
        double total=0,weight=0,backscatter=0;
        for(int y=0;y<2;++y)for(int x=0;x<2;++x){
            int index=std::min(j+y,width/2-1)*width+(i+x)%width;
            std::int16_t h;
            std::memcpy(&h,bytes.data()+2*index,2);
            if(h<=-30000)continue;
            double w=(x?u:1-u)*(y?v:1-v);
            total+=h*w; weight+=w;
            if(!material.empty())backscatter+=w*material[4*index];
        }
        if(weight<1e-9)return {};
        return {total/weight*scale+offset,0,material.empty()?126:backscatter/weight,true,!material.empty(),false};
    }
};

struct StreamPolicy {
    float prefetch,commit=490,contactLimit=850,overviewLimit=16000;
    float limit(bool overview) const {return overview?overviewLimit:contactLimit;}
    enum class Decision {Publish,Discard,Rebuild};
    Decision assess(float current,float candidate,bool overview) const {
        if(candidate<=480)return Decision::Publish;
        if(current>=limit(overview))return Decision::Rebuild;
        return overview && candidate<current ? Decision::Publish : Decision::Discard;
    }
    static Chart next(Chart home,Chart active,double lon,double lat) {
        auto [sx,sz]=home.xy(lon,lat);
        auto [x,z]=active.xy(lon,lat);
        auto snap=[](double a){return std::round(a/512)*512;};
        Chart c=active;
        if(std::max(std::abs(sx),std::abs(sz))<7800){
            c=home; c.shiftX=snap(sx); c.shiftZ=snap(sz);
        }else if(std::max(std::abs(x),std::abs(z))>1300 || std::abs(c.shiftX)>7200 || std::abs(c.shiftZ)>7200)
            c={lon,lat,home.r};
        else {c.shiftX+=snap(x); c.shiftZ+=snap(z);}
        return c;
    }
};

// Reuse strips only on the same tangent plane and lattice. Callers with
// authored overrides must include those overrides in the fill callback.
template<class Fill>
void fillGridIndexed(int side,int spacing,const Chart& chart,const Chart* prior,
              std::span<const float> old,std::span<float> out,Fill fill) {
    if(side<2 || spacing<1 || out.size()!=size_t(side)*side)
        throw std::invalid_argument("Invalid terrain page");
    int col=0,row=0;
    bool reuse=prior && old.size()==out.size() && prior->lon==chart.lon &&
               prior->lat==chart.lat && prior->r==chart.r;
    if(reuse){
        double dx=chart.shiftX-prior->shiftX,dz=chart.shiftZ-prior->shiftZ;
        reuse=std::remainder(dx,spacing)==0 && std::remainder(dz,spacing)==0 &&
              std::max(std::abs(dx),std::abs(dz))<side*spacing;
        if(reuse){col=int(dx)/spacing;row=int(dz)/spacing;}
    }
    for(int y=0;y<side;++y){
        int from=0,to=0;
        auto dest=out.data()+y*side;
        if(reuse && y+row>=0 && y+row<side){
            from=std::max(0,-col);to=std::min(side,side-col);
            std::copy_n(old.data()+(y+row)*side+(from+col),to-from,dest+from);
        }
        auto strip=[&](int begin,int end){
            for(int x=begin;x<end;++x){
                auto [lon,lat]=chart.ll((x-side/2)*spacing,(y-side/2)*spacing);
                dest[x]=fill(lon,lat,(x-side/2)*spacing,(y-side/2)*spacing);
            }
        };
        strip(0,from);strip(to,side);
    }
}

template<class Fill>
void fillGrid(int side,int spacing,const Chart& chart,const Chart* prior,
              std::span<const float> old,std::span<float> out,Fill fill) {
    fillGridIndexed(side,spacing,chart,prior,old,out,
        [&](double lon,double lat,int,int){return fill(lon,lat);});
}

template<class Vertex>
float triangle(float x,float z,Vertex vertex) {
    float i=std::floor(x),j=std::floor(z),u=x-i,v=z-j;
    float a=vertex(i+1,j),b=vertex(i,j+1);
    return u+v<=1?vertex(i,j)*(1-u-v)+a*u+b*v:vertex(i+1,j+1)*(u+v-1)+a*(1-v)+b*(1-u);
}
} // namespace planet
