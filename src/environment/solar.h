#pragma once
// J2000 coordinates in metres. Planet-fixed axes use east-positive longitude.
namespace solar {
using dyn::V;
constexpr double au=149597870700.;
struct Basis {
    V x,y,z;
    V local(V a) const {return {x.dot(a),y.dot(a),z.dot(a)};}
    V global(V a) const {return x*a.x+y*a.y+z*a.z;}
    Basis horizon(double lon,double lat) const {
        double l=lon*rad,b=lat*rad;
        V e=y*cos(l)-x*sin(l),m=x*cos(l)+y*sin(l);
        return {e,m*cos(b)+z*sin(b),z*cos(b)-m*sin(b)};
    }
};
struct System {
    V center[3];
    Basis axes[3];
    astro_time_t date;
    static V position(astro_body_t id,astro_time_t date){
        auto p=Astronomy_HelioVector(id,date);
        if(p.status!=ASTRO_SUCCESS)throw runtime_error("Unavailable planetary position");
        return V{p.x,p.y,p.z}*au;
    }
    explicit System(astro_time_t t):date(t){
        auto r=Astronomy_Rotation_HOR_EQJ(&date,Astronomy_MakeObserver(0,0,0));
        auto row=[&](int i){return V{r.rot[i][0],r.rot[i][1],r.rot[i][2]};};
        // Astronomy Engine horizontal coordinates are north, west, up.
        axes[0]={row(2),row(1)*-1,row(0)};
        center[0]=position(BODY_EARTH,date);
        for(int j:{1,2}){
            auto id=j==1?BODY_MOON:BODY_MARS;
            center[j]=position(id,date);
            auto a=Astronomy_RotationAxis(id,&date);
            double ra=a.ra*15*rad,w=remainder(a.spin,360.)*rad;
            V pole{a.north.x,a.north.y,a.north.z},node{-sin(ra),cos(ra),0};
            V prime=node*cos(w)+pole.cross(node)*sin(w);
            axes[j]={prime,pole.cross(prime),pole};
        }
    }
    void fill(Frame &frame,Body home,double lon,double lat,double alt) const {
        int current=int(home);
        auto basis=axes[current].horizon(lon,lat);
        V eye=center[current]+basis.y*(bodyRadius(home)+alt);
        auto pack=[&](V p,double w=0){
            auto v=basis.local(p);return XMFLOAT4(float(v.x),float(v.y),float(v.z),float(w));
        };
        frame.sun=pack(eye.unit()*-1,atan2(basis.y.y,basis.y.x));
        for(int j=0;j<3;j++){
            auto out=frame.solar+5*j;
            V delta=center[j]-eye;
            out[0]=pack(delta.unit(),bodyRadius(Body(j))/max(1.,delta.length()));
            out[1]=pack(axes[j].x);
            out[2]=pack(axes[j].y);
            out[3]=pack(axes[j].z);
            out[4]=pack(center[j].unit()*-1,delta.length()/au);
        }
        frame.solar[15]=pack(dyn::X,au/eye.length());
        frame.solar[16]=pack(dyn::Y,date.tt/365.25);
        frame.solar[17]=pack(dyn::Z);
        int i=0;
        for(auto id:{BODY_MERCURY,BODY_VENUS,BODY_JUPITER,BODY_SATURN,BODY_URANUS,BODY_NEPTUNE})
        {
            V delta=position(id,date)-eye;
            frame.bodies[i++]=pack(delta.unit(),delta.length()/au);
        }
        // Preserve the complete apparent direction/distance table for consumers
        // outside the sky pass. The two textured companions are drawn separately.
        for(int j=0;j<3;j++)if(j!=current){
            auto dir=frame.solar[5*j];
            dir.w=frame.solar[5*j+4].w;
            frame.bodies[i++]=dir;
        }
    }
};
inline void maps(GPU &gpu){
    gpu.loadStars();
    if(gpu.textures[26])return;
    for(int i=0;i<3;i++){
        // Read only the small mip tail of each existing surface map.
        ifstream f(i==0?"data/earth.rgba":i==1?"data/moon/globe.rgba":"data/mars/globe.rgba",ios::binary);
        if(!f){
            unsigned fallback=i==1?0xff999999:0xff496baf;
            gpu.texture(23+i,1,1,&fallback,4,true,1);
            continue;
        }
        int w=i?16384:10800,h=w/2;
        size_t offset=0;
        for(int m=0;m<2;m++){offset+=size_t(w)*h*4;w/=2;h/=2;}
        f.seekg(0,ios::end);
        if(f.tellg()<=streamoff(offset))throw runtime_error("Missing orbital mip levels");
        vector<char> bytes(size_t(f.tellg())-offset);
        f.seekg(offset);
        f.read(bytes.data(),bytes.size());
        gpu.texture(23+i,w,h,bytes.data(),bytes.size(),true,8);
    }
    if(filesystem::exists("data/night-roads.r8")){
        auto map=readFile("data/night-roads.r8");
        gpu.texture(27,8192,8192,map.data(),map.size(),false,11,true);
    }else{
        char black=0;
        gpu.texture(27,1,1,&black,1,false,1,true);
    }
    if(filesystem::exists("data/night.r8")){
        auto map=readFile("data/night.r8");
        gpu.texture(26,8192,4096,map.data(),map.size(),false,12,true);
    }else{
        char black=0;
        gpu.texture(26,1,1,&black,1,false,1,true);
    }
}
}
