#pragma once
#include <optional>
#include "src/planetary/mapped_asset.h"
#include "src/world/venus_survey.h"
#include "src/world/titan_hydro.h"
// Rolling tangent pages. All samples use body-fixed coordinates. Mapping the
// source read-only lets Windows page in only the strips that a route touches.
namespace roaming {
using planet::radians;
using planet::Chart;
inline bool legacyVenus(){
    static const bool enabled=[]{
        char flag[2]{};
        return GetEnvironmentVariableA("SIM2027_LEGACY_VENUS",flag,2)==1 && flag[0]=='1';
    }();
    return enabled;
}
struct Source {
 Body body;
 Chart origin{};
 float datum=0;
    bool continuous=false,surveyOnly=false;
    vector<short> regional;
    // Same texel centres, signed decode and feather as iceHeight in world.hlsl.
    float regionalHeight(float x,float z,float fallback)const{
        if(continuous)return planet::regionalHeight(regional,2048,32,datum,8192.f/32767,x,z,fallback,-1,31500,1,7000);
        return planet::regionalHeight(regional,2048,32,datum,8192.f/32767,x,z,fallback,1900,31500,1700,7000);
    }

 std::optional<planet::MappedAsset> globalAsset;
 std::optional<planet::GlobalGrid> grid;
 TitanHydro hydro;
 unique_ptr<VenusSurvey> magellan;
 int width=0,offset=0;
 vector<geography::Basin> basins;
 Source(const Source&)=delete;
 explicit Source(Body b):body(b){
    for(auto &p:geography::landmarks())if(p.body==b && p.impact.radius>0)basins.emplace_back(p);
    bool titan=b==Body::Titan;
    if(!titan&&b!=Body::Venus&&b!=Body::Mercury)return;
    bool venus=b==Body::Venus;
    if(venus)magellan=make_unique<VenusSurvey>();
    width=venus?8192:23040; offset=venus?0:92981;
    if(titan){width=4096;offset=0;hydro.load();}
    globalAsset.emplace(titan?"data/orbit/Titan.global":venus?"data/orbit/Venus.global":"data/orbit/MercuryDEM.tif");
    auto file=reinterpret_cast<const unsigned char*>(globalAsset->data());
    if(globalAsset->size()!=size_t(offset)+size_t(width)*width||(!titan&&!venus&&(file[0]!='I'||file[1]!='I')))
        throw runtime_error("Invalid global elevation raster");
    grid.emplace(std::span<const unsigned char>(file+offset,size_t(width)*width),width,
        b==Body::Mercury?0.:-180.,1.,venus?-800.:titan?360.:0.,
        magellan?magellan->material.data():std::span<const unsigned char>{});
 }
 planet::Sample measurements(double lon,double lat) const{
    auto sample=grid?grid->sample(lon,lat):planet::Sample{};
    if(magellan)magellan->tiles.apply(lon,lat,sample);
    return sample;
 }
 double survey(double lon,double lat,double* radar=nullptr) const{
    auto s=measurements(lon,lat);
    if(!s.valid)return 0;
    if(radar && s.hasMaterial)*radar=s.radar;
    if(body!=Body::Mercury)return s.height();
    // At a pole every meridian meets. The terminal MESSENGER row
    // varies by up to 484 m. Collapse it to its mean over the inner cap.
    double t=clamp((90-abs(lat))/.125,0.,1.);
    double pole=lat>0?-2266.1437065972223:136.68224826388888;
    return .5*(pole+(s.base-pole)*t*t*(3-2*t))-300;
 }
 static double noise(double x,double y,double z,unsigned seed){
    int a=int(floor(x)),b=int(floor(y)),c=int(floor(z));
    auto smooth=[](double t){return t*t*(3-2*t);};
    x=smooth(x-a);y=smooth(y-b);z=smooth(z-c);
    auto row=[&](int j,int k){
        auto value=[&](int i){
            unsigned h=seed+unsigned(i)*0x9e3779b1u+unsigned(j)*0x85ebca77u+unsigned(k)*0xc2b2ae3du;
            h=(h^(h>>16))*0x7feb352du;h=(h^(h>>15))*0x846ca68bu;
            return double(h^(h>>16))/2147483648.-1;
        };
        return (1-x)*value(a)+x*value(a+1);
    };
    return (1-z)*((1-y)*row(b,c)+y*row(b+1,c))+z*((1-y)*row(b,c+1)+y*row(b+1,c+1));
 }
 double height(double lon,double lat,bool fine)const{
    double r=bodyRadius(body),a=lat*radians,b=lon*radians;
    double x=r*cos(a)*cos(b),y=r*cos(a)*sin(b),z=r*sin(a);
    auto n=[&](double scale){return noise(x/scale,y/scale,z/scale,713u*unsigned(body)+unsigned(scale));};
    double radar=126,h=survey(lon,lat,&radar);
    if(surveyOnly)return h;
    if(magellan){
        // In the survey path, radar controls shading only. Keep physical
        // height independent of view distance, material packs and detail level.
        if(!legacyVenus())return h;
        // Legacy generated relief for comparisons with earlier releases.
        // Cross-cutting ridges in rough uplands, low flow margins on plains.
        double rough=clamp((radar-113)/65.,0.,1.)*clamp((90-abs(lat))/3.,0.,1.);
        double fold=clamp((h+400)/3300.,0.,1.)*(.24+.76*rough);
        double warp=n(1280),detail=n(205);
        double a1=abs(remainder((.73*x+.38*y-.47*z)/1570+.55*warp+.06*detail,1.));
        double a2=abs(remainder((.47*x-.6*y+.65*z)/870+.32*warp,1.));
        double ridge=max(0.,1-5*a1)+.64*max(0.,1-7*a2);
        h+=(6+14*rough)*n(640)+(2+6*rough)*detail+fold*78*(ridge-.29);
        h+=(1-fold)*2.3*tanh(5*(warp+.21*detail));
        return h+(fine?(.46+rough*1.4)*n(64)+(.13+.49*rough)*n(20):0);
    }
    if(body==Body::Titan){
        // Reconcile legacy local zeroes gradually, independently of the active page.
        for(int k=0;k<3;++k){
            auto spec=findSite(Body::Titan,k);
            double dy=(lat-spec->latitude)*r*radians;
            if(abs(dy)>18000)continue;
            double dx=(lon-spec->longitude)*r*radians*cos(a);
            double t=clamp((dx*dx+dy*dy)/324000000.,0.,1.);
            constexpr double correction[]={-225,-85,144};
            h+=correction[k]*(1-t)*(1-t);
        }
        double province=n(18200), warp=n(2300), detail=n(215);
        // Fracture and fold the ridge axes. Use Cartesian coordinates so
        // this field stays continuous at both poles and the date line.
        double hills=noise((.84*x+.54*z)/910+.73*warp,
                           (.84*z-.54*x)/470+.28*detail,y/680+province,4087);
        double branch=n(395);
        double spine=abs(hills+.32*branch+.16*detail);
        double relief=1/(1+14*spine*spine);
        double belt=clamp((34-abs(lat))/14.,0.,1.)*clamp(.45+1.6*province,0.,1.);
        // Wind-aligned crests split, meander and vary in spacing along the belt.
        double phase=z*.009+.0012*x+8*warp+1.25*hills+12*province;
        double crest=.5+.5*cos(phase+.72*sin(.004*y+.007*z+3*branch));
        belt*=clamp(.73+.57*warp+.34*branch,.18,1.);
        double valley=clamp(1-abs(warp+.25*hills+.08*detail)/.14,0.,1.);
        double upland=clamp(.48+h/700.-.43*province,.15,1.);
        h+=54*province+(1-belt)*upland*(135*warp+80*(relief-.42)+43*branch-48*valley*valley)
           +belt*(66*crest*crest-23)+16*detail;
        // Taper the northern reconstruction into dry upland before the
        // local methane plane ends. Negative global heights are valid land.
        if(abs(lat-77)<.15 && abs(lon+110)<.7){
            double dx=(lon+110)*r*radians*cos(a),dy=(lat-77)*r*radians;
            double t=clamp((sqrt(dx*dx+dy*dy)-2700)/4300,0.,1.);
            h+=(max(0.,25-h))*(1-t*t*(3-2*t));
        }
        double grain=fine?3.1*n(64)+.65*n(20):0;
        double bank=hydro.distance(lon,lat);
        if(bank<24100)return TitanHydro::relief(bank,lat,h+grain,branch,warp,detail,grain);
        return h+grain;
    }
    if(!grid){
        for(auto &basin:basins)h+=basin.height(x,y,z,r);
        // Body-fixed bands cut paired ridges on Europa and wider faults on Enceladus.
        if(body==Body::Europa){
            double seam=abs(.74*n(2400)+.22*n(720)+.04*n(245));
            double rim=max(0.,1-abs(seam-.085)/.074);
            h+=34*rim*rim-12*max(0.,1-seam/.04);
        }else if(body==Body::Enceladus){
            double fault=abs(remainder((.65*x-.4*y+.35*z)/4900+.11*n(1750),1.));
            double cliff=max(0.,1-fault/.105);
            h+=31*n(930)-67*cliff*cliff;
        }
        if(body==Body::Ganymede||body==Body::Dione||body==Body::Tethys){
            double width=body==Body::Tethys?4100:body==Body::Dione?2900:1700;
            double fracture=abs(remainder((.53*x+.33*y-.52*z)/width+.09*n(850),1.));
            double lip=max(0.,1-abs(fracture-.085)/.065);
            h+=20*lip*lip-32*max(0.,1-fracture/.075);
        }
        if(body==Body::Mimas||body==Body::Callisto||body==Body::Rhea){
            double u=abs(n(1450)), rim=max(0.,1-abs(u-.55)/.09);
            h+=23*rim*rim-(body==Body::Mimas?240:140)*max(0.,u-.52);
        }
        double ridges=1-abs(n(1800));
        h+=(body==Body::Io?510:170)*n(7900)+(body==Body::Io?170:85)*ridges*ridges*ridges;
    }
    double gain=body==Body::Enceladus?1.45:1;
    h+=gain*(22*n(640)+6*n(205));
    if(fine)h+=gain*(1.45*n(64)+.34*n(20));
    return h;
 }
};
struct Page {
 static constexpr int N=512;
 Chart chart;
 unsigned hydroMask=0;
 float ox=0,oz=0;
 vector<float> nearGrid,farGrid;
 Page(const Source& src,Chart c,float datum,const Page* previous=nullptr):chart(c),nearGrid(N*N),farGrid(4*N*N){
    auto [lon0,lat0]=c.ll(0,0);
    hydroMask=src.hydro.coverage(c);
    if(!src.regional.empty()){
        auto [e,n]=src.origin.xy(lon0,lat0);
        ox=roundf(e);oz=roundf(n);
    }
    auto spec=findSite(src.body);
    bool synthetic=spec&&spec->material==6;
    Chart start=synthetic?Chart{spec->longitude,spec->latitude,c.r}:c;
    auto [sx,sz]=start.xy(lon0,lat0);
    float pad=synthetic?float(src.height(start.lon,start.lat,true)):0;
    // Reuse final samples only when both the tangent lattice and any
    // regional overlay agree. Apply overlays once, on newly exposed strips.
    // Titan's authored height field and methane plane are composited at
    // contact/render time. Both rolling grids contain body-fixed data only.
    if(src.body!=Body::Mercury && src.body!=Body::Titan &&
       (src.body!=Body::Venus || synthetic || !src.regional.empty()))previous=nullptr;
    auto finePrior=previous;
    if(previous && !src.regional.empty() &&
       (ox-previous->ox!=c.shiftX-previous->chart.shiftX ||
        oz-previous->oz!=c.shiftZ-previous->chart.shiftZ))finePrior=nullptr;
    planet::fillGridIndexed(N,8,c,finePrior?&finePrior->chart:nullptr,
        finePrior?std::span<const float>(finePrior->nearGrid):std::span<const float>{},nearGrid,
        [&](double lon,double lat,int x,int z){
            float h=float(src.height(lon,lat,true)-datum);
            return src.regional.empty()?h:src.regionalHeight(ox+x,oz+z,h+datum)-datum;
        });
    planet::fillGrid(2*N,64,c,previous?&previous->chart:nullptr,
        previous?std::span<const float>(previous->farGrid):std::span<const float>{},farGrid,
        [&](double lon,double lat){return float(src.height(lon,lat,false)-datum);});
    if(synthetic){
        for(int y=0;y<N;++y)for(int x=0;x<N;++x){
            auto &h=nearGrid[y*N+x];
            float t=clamp((hypotf(sx+(x-N/2)*8,sz+(y-N/2)*8)-16)/48,0.f,1.f);
            h=pad+(h-pad)*t*t*(3-2*t);
        }
    }
 }
 float sample(float x,float z)const{
    float u=clamp(x*.125f+256,0.f,510.999f),v=clamp(z*.125f+256,0.f,510.999f);
    auto p=&nearGrid[int(v)*N+int(u)];
    u-=int(u);v-=int(v);
    return (p[0]*(1-u)+p[1]*u)*(1-v)+(p[N]*(1-u)+p[N+1]*u)*v;
 }
};
}
