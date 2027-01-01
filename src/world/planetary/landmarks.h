#pragma once
#include "src/planetary/surface.h"

// Included after Body and the surface registry. Coordinates are degrees north
// and east on the simulator sphere. See manuals/user/PlanetaryLandmarks.md.
namespace geography {
struct Impact {
    double radius=0,rim=0,depth=0,peak=0,peakOffset=0,peakWidth=0;
};
struct Landmark {
    Body body;
    double lat,lon;
    string name;
    int gazetteerId=0;
    Impact impact{};
};
inline vector<Landmark> stock(){
    return {
    {Body::Mimas,-1.38,-111.76,"HERSCHEL",2478,{69500,1350,3650,2930,0,.24}},
    {Body::Tethys,32.82,-128.89,"ODYSSEUS",4406,{222500,880,1900,790,.18,.15}},
    {Body::Io,12.97,51.20,"LOKI PATERA",3459},
    {Body::Europa,9.70,87.30,"CONAMARA CHAOS",1282},
    {Body::Titan,7.00,161.00,"SELK",14334},
    {Body::Titan,72.90,117.75,"VID FLUMINA",15088},
    {Body::Titan,79.70,112.10,"LIGEIA MARE",14400},
    {Body::Ganymede,45.00,-127.00,"GALILEO REGIO",2076},
    {Body::Callisto,14.70,-56.00,"VALHALLA",6284},
    {Body::Enceladus,-86.91,129.46,"BAGHDAD SULCUS",14248},
    {Body::Dione,-23.97,-18.82,"DIDO",1531},
    {Body::Rhea,34.20,-151.70,"TIRAWA",6026},
    };
}
inline void extend(vector<Landmark> &records,const pilot::Element &xml){
    if(xml.tag!="Landmarks" || xml.attr("version")!="1" || xml.children.size()>256)
        throw runtime_error("Expected Landmarks version 1 with at most 256 entries");
    for(auto &e:xml.children){
        string name=e.attr("name"),body=e.attr("body");
        auto it=find(begin(bodyNames),end(bodyNames),body);
        if(it==end(bodyNames) || name.empty() || name.size()>48 || name.find_first_not_of(" ")==string::npos ||
           (e.tag!="Target" && e.tag!="Crater") || !e.children.empty())
            throw runtime_error("Invalid landmark "+body+" "+name);
        auto b=Body(it-begin(bodyNames));
        if(outerWorld(b)&&!localWorld(b))throw runtime_error("No surface for landmark "+name);
        auto number=[&](string key,double lo,double hi){
            string value=e.attr(key);
            char *endptr=nullptr;
            double x=strtod(value.c_str(),&endptr);
            if(value.empty() || *endptr || !(x>=lo && x<=hi))
                throw runtime_error("Invalid "+key+" for landmark "+name);
            return x;
        };
        Landmark p{b,number("lat",-90,90),number("lon",-180,180),name};
        int impacts=0;
        for(auto &other:records)if(other.body==b){
            if(!_stricmp(name.c_str(),other.name.c_str()))throw runtime_error("Duplicate landmark "+name);
            if(other.impact.radius>0)++impacts;
        }
        if(e.tag=="Crater"){
            auto site=findSite(b);
            if(!site || site->material!=6 || impacts>=8)
                throw runtime_error("Crater requires a synthetic moon with fewer than eight basins");
            p.impact={number("radiusM",100,bodyRadius(b)*.5),number("rimM",0,10000),
                      number("depthM",0,10000),number("peakM",0,10000),
                      number("peakOffset",0,1),number("peakWidth",.001,1)};
        }
        if(e.attrs.size()!=(e.tag=="Crater"?10:4))throw runtime_error("Unexpected landmark attributes in "+name);
        records.push_back(move(p));
    }
}
inline const vector<Landmark>& landmarks(){
    static const auto all=[]{
        auto result=stock();
        const filesystem::path file="PlanetaryContent/Landmarks.xml";
        if(filesystem::exists(file))extend(result,pilot::Element::read(file));
        return result;
    }();
    return all;
}

// Compile the body-fixed normal once. The same additive profile feeds
// streamed near and far height pages, including across the longitude seam.
struct Basin {
    double x,y,z,cutoff;
    Impact shape;
    explicit Basin(const Landmark &p):shape(p.impact){
        double a=p.lat*planet::radians,b=p.lon*planet::radians;
        x=cos(a)*cos(b);y=cos(a)*sin(b);z=sin(a);
        cutoff=cos(1.4*shape.radius/bodyRadius(p.body));
    }
    double height(double px,double py,double pz,double r)const{
        double cosine=(px*x+py*y+pz*z)/r;
        if(cosine<=cutoff)return 0;
        double u=cosine>=1.-1e-15?0.:acos(cosine)*r/shape.radius;
        auto curve=[](double t){t=clamp(t,0.,1.);return t*t*(3-2*t);};
        double rim=curve((u-.76)/.24)*curve((1.4-u)/.4);
        double floor=curve((1.-u)/.48);
        double peak=curve(1-abs(u-shape.peakOffset)/shape.peakWidth);
        return shape.rim*rim-shape.depth*floor+shape.peak*peak;
    }
};
}
