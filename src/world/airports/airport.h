#pragma once
#include "src/core/xml_element.h"
#include "taxiway.h"

// A metre frame per strip. GPU rows contain the same axis, elevation
// controls and binary anchor residuals as the wheel queries.
namespace airfield {
struct Strip {
    string name;
    struct Guidance {
        int side=0;
        bool vasi=false;
        double slope=3;
        string approach;
    } guidance[2];
    int markings=0,endMarkings=0;
    bool lights=true;
    XMFLOAT4 anchor, axis, limits, heights, ends, paint, options;
    double length() const {return limits.x;}
    pair<double,double> local(double lon,double lat) const {
        double e=(lon-anchor.x)*axis.x-anchor.z, n=(lat-anchor.y)*axis.y-anchor.w;
        return {e*axis.w-n*axis.z,e*axis.z+n*axis.w};
    }
    pair<double,double> point(double x,double s) const {
        return {anchor.x+(anchor.z+axis.w*x+axis.z*s)/axis.x,
                anchor.y+(anchor.w-axis.z*x+axis.w*s)/axis.y};
    }
    double profile(double x,double s) const {
        double t=clamp(s/length(),0.,1.)*4;
        int i=min(3,int(t));
        t-=i;
        double h[]={heights.x, heights.x, heights.y, heights.z, heights.w, ends.x, ends.x};
        double a=h[i+1], b=h[i+2], m=.5*(b-h[i]), n=.5*(h[i+3]-a);
        double u=min(abs(x),double(limits.y));
        return a+(b-a)*t*t*(3-2*t)+t*(1-t)*((1-t)*m-t*n)
            -limits.w*(u*u/limits.y+2*max(0.,abs(x)-u));
    }
    double edge(double x,double s) const {
        return max(abs(x)-limits.y-limits.z,max(-s-options.z,s-length()-options.w));
    }
    explicit Strip(const pilot::Element &xml) {
        auto setting=xml.attr("Lights","on");
        if(setting!="on" && setting!="off")throw runtime_error("Invalid runway Lights (expected on or off)");
        lights=setting=="on";
        auto number=[](const pilot::Element &node,string key,double fallback=0.) {
            string v=node.attr(key);
            if(v.empty()) return fallback;
            size_t used;
            double d=stod(v,&used);
            if(used!=v.size() || !isfinite(d)) throw runtime_error("Invalid runway "+key);
            return d;
        };
        auto code=[](string id) {
            if(id.size()>=2 && id.size()<=3 && id.find_first_not_of("0123456789",0)>=2) {
                int n=stoi(id.substr(0,2));
                size_t k=id.size()==2?0:string(" LRC").find(id[2]);
                if(n>=1 && n<=36 && k<=3)return float(n+100*k);
            }
            throw runtime_error("Invalid runway end "+id);
        };
        auto &a=xml.child("Start"), &b=xml.child("End"), &p=xml.child("Profile");
        for(int i=0;i<2;i++){
            auto &node=i?b:a;
            auto &g=guidance[i];
            g.vasi=!node.attr("VASI").empty();
            auto side=node.attr(g.vasi?"VASI":"PAPI");
            g.side=side=="left"?-1:side=="right"?1:0;
            g.slope=number(node,"Slope",3);
            g.approach=node.attr("Approach");
            if((!side.empty() && !g.side) || g.slope<1 || g.slope>10 ||
               (!g.approach.empty() && g.approach!="ALSF2" && g.approach!="MALSR" &&
                g.approach!="MALSF" && g.approach!="ODALS"))
                throw runtime_error("Invalid runway guidance");
        }
        auto style=[](const string &value){
            if(value=="basic")return 2;
            if(value=="nonprecision")return 1;
            if(value=="precision")return 0;
            throw runtime_error("Unknown runway markings "+value);
        };
        markings=style(xml.attr("Markings","precision"));
        endMarkings=style(xml.attr("EndMarkings",xml.attr("Markings","precision")));
        name=xml.attr("Start")+"/"+xml.attr("End");
        for(auto node:{&a,&b})
            for(auto key:{"Lon","Lat","Elevation"})
                if(node->attr(key).empty())throw runtime_error("Missing runway coordinate in "+name);
        double lon=number(a,"Lon"),lat=number(a,"Lat"),lon2=number(b,"Lon"),lat2=number(b,"Lat");
        double angle=(lat+lat2)*.5*rad, q=sqrt(1-.00669437999*pow(sin(angle),2));
        double east=rad*6378137*cos(angle)/q, north=rad*6335439.327/(q*q*q);
        double dx=(lon2-lon)*east,dy=(lat2-lat)*north,len=hypot(dx,dy);
        double w=number(xml,"Width")*.5, shoulder=number(xml,"Shoulder"), crown=number(xml,"Crown");
        double start=number(a,"Displaced"),end=number(b,"Displaced");
        if(abs(lon)>180 || abs(lon2)>180 || abs(lat)>=90 || abs(lat2)>=90 ||
           len<100 || len>10000 || w<3 || w>100 || shoulder<0 || shoulder>60 ||
           abs(crown)>.05 || start<0 || end<0 || start+end>=len)
            throw runtime_error("Invalid runway geometry "+name);
        anchor={float(lon),float(lat),float((lon-float(lon))*east),float((lat-float(lat))*north)};
        axis={float(east),float(north),float(dx/len),float(dy/len)};
        limits={float(len),float(w),float(shoulder),float(crown)};
        double h0=number(a,"Elevation"),h1=number(b,"Elevation");
        heights={float(h0),float(number(p,"Quarter",lerp(h0,h1,.25))),
                 float(number(p,"Mid",lerp(h0,h1,.5))),float(number(p,"ThreeQuarter",lerp(h0,h1,.75)))};
        if(xml.attr("Material")!="Concrete" && xml.attr("Material")!="Asphalt")
            throw runtime_error("Unknown runway material "+name);
        ends={float(h1),float(start),float(end),xml.attr("Material")=="Concrete"?1.f:0.f};
        paint={code(xml.attr("Start")),code(xml.attr("End")),float(number(xml,"Wear")),float(number(xml,"Rubber"))};
        double before=number(a,"Pad"),after=number(b,"Pad");
        if(before<0 || after<0 || before>1000 || after>1000) throw runtime_error("Invalid blast pad "+name);
        options={float(number(xml,"Seed")),xml.attr("Closed")=="true"?1.f:0.f,float(before),float(after)};
    }
};
#include "airport_catalog.inl"
