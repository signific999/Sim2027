#pragma once
// Rolling tangent pages. All samples use body-fixed coordinates. Mapping the
// source read-only lets Windows page in only the strips that a route touches.
namespace roaming {
constexpr double radians=.017453292519943295;
struct Chart {
 double lon,lat,r,shiftX=0,shiftZ=0;
 pair<double,double> ll(double x,double z) const{
    x+=shiftX;z+=shiftZ;
    double a=lat*radians,b=lon*radians;
    double u=r*cos(a)-z*sin(a),v=r*sin(a)+z*cos(a);
    return {remainder(b+atan2(x,u),2*3.141592653589793)/radians,atan2(v,hypot(u,x))/radians};
 }
 pair<float,float> xy(double longitude,double latitude) const{
    double a=lat*radians,b=latitude*radians,d=(longitude-lon)*radians;
    double k=sin(a)*sin(b)+cos(a)*cos(b)*cos(d);
    if(k<=0)return {1e9f,1e9f};
    return {float(r*cos(b)*sin(d)/k-shiftX),float(r*(cos(a)*sin(b)-sin(a)*cos(b)*cos(d))/k-shiftZ)};
 }
};
struct Source {
 Body body;
 Chart origin{};
 float datum=0;
    vector<short> regional;
    // Same texel centres, signed decode and feather as iceHeight in world.hlsl.
    float regionalHeight(float x,float z,float fallback)const{
        float extent=max(abs(x),abs(z));
        if(regional.empty()||extent<=1900||extent>=31500)return fallback;
        float u=x/32+1024,v=z/32+1024;
        auto p=&regional[int(v)*2048+int(u)];
        u-=int(u);v-=int(v);
        float measured=datum+((p[0]*(1-u)+p[1]*u)*(1-v)+(p[2048]*(1-u)+p[2049]*u)*v)*(8192.f/32767);
        auto fade=[](float t){t=clamp(t,0.f,1.f);return t*t*(3-2*t);};
        return fallback+(measured-fallback)*fade((extent-1900)/1700)*fade((31500-extent)/7000);
    }

 const unsigned char* file=nullptr;
 int width=0,offset=0;
 Source(const Source&)=delete;
 explicit Source(Body b):body(b){
    bool titan=b==Body::Titan;
    if(!titan&&b!=Body::Venus&&b!=Body::Mercury)return;
    bool venus=b==Body::Venus;
    width=venus?8192:23040; offset=venus?0:92981;
    if(titan){width=4096;offset=0;}
    auto f=CreateFileA(titan?"data/orbit/Titan.global":venus?"data/orbit/Venus.global":"data/orbit/MercuryDEM.tif",
        GENERIC_READ,FILE_SHARE_READ,nullptr,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,nullptr);
    if(f==INVALID_HANDLE_VALUE)throw runtime_error("Global elevation file unavailable");
    LARGE_INTEGER size{};
    GetFileSizeEx(f,&size);
    auto mapping=CreateFileMappingW(f,nullptr,PAGE_READONLY,0,0,nullptr);
    CloseHandle(f);
    if(mapping){
        file=(const unsigned char*)MapViewOfFile(mapping,FILE_MAP_READ,0,0,0);
        CloseHandle(mapping);
    }
    if(!file||size.QuadPart!=offset+1LL*width*width||(!titan&&!venus&&(file[0]!='I'||file[1]!='I'))){
        if(file)UnmapViewOfFile(file);
        throw runtime_error("Invalid global elevation raster");
    }
 }
 ~Source(){if(file)UnmapViewOfFile(file);}
 double survey(double lon,double lat) const{
    if(!file)return 0;
    double u=(lon+(body==Body::Mercury?0:180))*width/360.-.5;
    double v=clamp((90-lat)*width/360.-.5,0.,width*.5-1.);
    int i=(int(floor(u))+width*2)%width,j=int(v);
    u-=floor(u);v-=j;
    double total=0,weight=0;
    for(int y=0;y<2;++y)for(int x=0;x<2;++x){
        short h;
        memcpy(&h,file+offset+2*(min(j+y,width/2-1)*width+(i+x)%width),2);
        if(h<=-30000)continue;
        double w=(x?u:1-u)*(y?v:1-v);
        total+=h*w;weight+=w;
    }
    if(weight<1e-9)return 0;
    if(body==Body::Titan)return total/weight+360; // local reference near mean radius
    if(body==Body::Venus)return total/weight-800;
    // At a pole every meridian meets. The terminal MESSENGER row
    // varies by up to 484 m. Collapse it to its mean over the inner cap.
    double t=clamp((90-abs(lat))/.125,0.,1.);
    double pole=lat>0?-2266.1437065972223:136.68224826388888;
    return .5*(pole+(total/weight-pole)*t*t*(3-2*t))-300;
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
    double h=survey(lon,lat);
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
        return h+(fine?3.1*n(64)+.65*n(20):0);
    }
    if(!file){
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
    double gain=body==Body::Venus?.44:body==Body::Enceladus?1.45:1;
    h+=gain*(22*n(640)+6*n(205));
    if(fine)h+=gain*(1.45*n(64)+.34*n(20));
    return h;
 }
};
struct Page {
 static constexpr int N=512;
 Chart chart;
 float ox=0,oz=0;
 vector<float> nearGrid,farGrid;
 Page(const Source& src,Chart c,float datum):chart(c),nearGrid(N*N),farGrid(4*N*N){
    auto [lon0,lat0]=c.ll(0,0);
    if(!src.regional.empty()){
        auto [e,n]=src.origin.xy(lon0,lat0);
        ox=roundf(e);oz=roundf(n);
    }
    auto spec=findSite(src.body);
    bool synthetic=spec&&spec->material==6;
    Chart start=synthetic?Chart{spec->longitude,spec->latitude,c.r}:c;
    auto [sx,sz]=start.xy(lon0,lat0);
    float pad=synthetic?float(src.height(start.lon,start.lat,true)):0;
    for(int y=0;y<N;++y)for(int x=0;x<N;++x){
        auto sample=[&](int spacing){
            auto [lon,lat]=chart.ll((x-N/2)*spacing,(y-N/2)*spacing);
            return float(src.height(lon,lat,spacing==8)-datum);
        };
        float h=sample(8);
        if(!src.regional.empty())h=src.regionalHeight(ox+(x-N/2)*8,oz+(y-N/2)*8,h+datum)-datum;
        if(synthetic){
            float t=clamp((hypotf(sx+(x-N/2)*8,sz+(y-N/2)*8)-16)/48,0.f,1.f);
            h=pad+(h-pad)*t*t*(3-2*t);
        }
        nearGrid[y*N+x]=h;
    }
    for(int y=0;y<2*N;++y)for(int x=0;x<2*N;++x){
        auto [lon,lat]=chart.ll((x-N)*64,(y-N)*64);
        farGrid[y*2*N+x]=float(src.height(lon,lat,false)-datum);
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
