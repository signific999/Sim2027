#pragma once
namespace nav {
#include "giant_column.inl"
using dyn::V;
inline int primary(int i){return int(orbitRecords[i].primary);}
inline bool gas(int i){return outerWorld(Body(i))&&!localWorld(Body(i));}
inline double capture(int i){
    // Stay outside the main rings and above any atmospheric approach.
    return bodyRadius(Body(i))*(Body(i)==Body::Saturn?2.55:2.2);
}
inline double entryAltitude(Body b){
    return b==Body::Titan?450000:b==Body::Venus?250000:b==Body::Earth?180000:120000;
}
inline double entrySpeed(Body b){
    double r=bodyRadius(b);
    return sqrt(surfaceGravity(b)/(r+entryAltitude(b)))*r;
}
inline double leadAngle(Body b,double thrust){
    double v=entrySpeed(b);
    double burn=v*16+v*v/(1.2*thrust);
    if(b==Body::Titan)burn=max(burn,800000.);
    return burn/(bodyRadius(b)+entryAltitude(b));
}
inline double circular(int i){
    return sqrt(surfaceGravity(Body(i))/capture(i))*bodyRadius(Body(i));
}
struct System {
    V center[worldCount]{};
    solar::Basis axes[worldCount]{};
    // Generic parent-relative Horizons table, same hourly ICRF km and
    // km/s format and epoch as the existing Saturn resource files.
    static V satellite(int key,double tt){
        using State=OrbitAtlas::State;
        static thread_local vector<pair<int,vector<State>>> cache;
        for(auto &[id,states]:cache)if(id==key){
            double hour=clamp((tt-9131.5)*24,0.,double(states.size()-1));
            int j=min(int(hour),int(states.size())-2);
            double t=hour-j,s=1-t;
            auto &a=states[j],&b=states[j+1];
            return (a.p*(s*s*(1+2*t))+b.p*(t*t*(1+2*s))+
                (a.v*s-b.v*t)*(3600*s*t))*1000;
        }
        auto bytes=readFile("data/orbit/"+to_string(key)+".vec");
        if(bytes.size()<2*sizeof(State)||bytes.size()%sizeof(State))throw runtime_error("Invalid satellite track");
        vector<State> table(bytes.size()/sizeof(State));
        memcpy(table.data(),bytes.data(),bytes.size());
        cache.emplace_back(key,move(table));
        return satellite(key,tt);
    }
    explicit System(astro_time_t date){
        solar::System inner(date);
        auto moons=Astronomy_JupiterMoons(date);
        astro_state_vector_t jovian[]={moons.io,moons.europa,moons.ganymede,moons.callisto};
        for(int i=0;i<worldCount;++i){
            auto rec=orbitRecords[i];
            if(rec.astro==BODY_INVALID)continue;
            if(i<3){center[i]=inner.center[i];axes[i]=inner.axes[i];continue;}
            center[i]=solar::System::position(rec.astro,date);
            auto a=Astronomy_RotationAxis(rec.astro,&date);
            if(a.status!=ASTRO_SUCCESS)throw runtime_error("Missing planetary axis");
            V pole{a.north.x,a.north.y,a.north.z};
            V node=dyn::Z.cross(pole).unit();
            double w=remainder(a.spin,360.)*rad;
            V prime=node*cos(w)+pole.cross(node)*sin(w);
            axes[i]={prime,pole.cross(prime),pole};
        }
        for(int i=0;i<worldCount;++i){
            auto rec=orbitRecords[i];
            if(rec.astro!=BODY_INVALID)continue;
            int p=primary(i),k=rec.track;
            V pole=axes[p].z,offset;
            if(k>=100)offset=satellite(k,date.tt);
            else if(rec.primary==Body::Jupiter&&k>=0&&k<int(size(jovian))){
                auto v=jovian[k];
                if(v.status!=ASTRO_SUCCESS)throw runtime_error("Missing Jupiter satellite position");
                offset=V{v.x,v.y,v.z}*solar::au;
            }else if(rec.primary==Body::Saturn&&k>=0&&k<6){
                static thread_local OrbitAtlas tracks;
                tracks.loadTracks();
                offset=tracks.saturn(k,date.tt,pole)*1000;
            }else throw runtime_error(string("Missing orbit data for ")+bodyNames[i]);
            center[i]=center[p]+offset;
            V east=pole.cross(offset*-1).unit();
            axes[i]={east.cross(pole),east,pole};
        }
    }
};

// Accelerated transit geometry, in a frame moving with the departure body.
// A smooth lateral correction is fitted wherever a swept leg intersects
// another body's clearance sphere. Both ends stay fixed for capture.
struct Path {
    struct Bend {double u,width; V delta;};
    vector<Bend> bends;
    int a=0,b=0;
    V departure{};
    static double ease(double t){t=clamp(t,0.,1.);return t*t*(3-2*t);}
    V at(V path,double u)const{
        V dir=path.unit(),start=departure.unit();
        double distance=path.length(),r0=departure.length(),r1=capture(b);
        double angle=acos(clamp(start.dot(dir),-1.,1.));
        V tangent=dir-start*start.dot(dir);
        if(tangent.length()<1e-9)tangent=start.cross(abs(start.x)<.8?dyn::X:dyn::Y);
        tangent=tangent.unit();
        double theta=angle*ease(u/.22);
        V radial=start*cos(theta)+tangent*sin(theta);
        double k=lerp(log(r0/(distance-r0)),log((distance-r1)/r1),ease((u-.22)/.78));
        double d=distance/(1+exp(-k));
        double x=clamp((1-u)/.16,0.,1.);
        V arrival=dir.cross(start.cross(tangent));
        V p=radial*d-arrival*(r1*1.7*x*(1-x)*(1-x));
        for(auto &bend:bends){
            double z=(u-bend.u)/bend.width;
            if(abs(z)<1)p=p+bend.delta*((1-z*z)*(1-z*z));
        }
        return p;
    }
    bool prepare(int from,int to,V initial,const System &now,const System &end){
        a=from;b=to;departure=initial;bends.clear();
        V path=now.center[b]-now.center[a],drift=end.center[b]-end.center[a]-path;
        if(min(path.length(),(path+drift).length())<=initial.length()+capture(b))return false;
        constexpr int steps=512;
        for(int pass=0;pass<16;pass++){
            double worst=1,u=0;
            V correction{};
            V previous=initial;
            for(int k=1;k<=steps;k++){
                double t=double(k)/steps,f=(5+31*t)/36;
                V p=at(path+drift*f,t);
                for(int i=-1;i<worldCount;i++){
                    if(i==a||i==b)continue;
                    V c=(i<0?V{}:now.center[i])-now.center[a];
                    V dv=(i<0?V{}:end.center[i])-end.center[a]-c;
                    V start=previous-c-dv*(f-31./(36*steps));
                    V leg=p-c-dv*f-start;
                    double q=clamp(-start.dot(leg)/max(1.,leg.dot(leg)),0.,1.);
                    V miss=start+leg*q;
                    double radius=i<0?8.e8:bodyRadius(Body(i))*(Body(i)==Body::Saturn?2.4:1.10)+100000;
                    double ratio=miss.length()/radius;
                    if(ratio>=worst)continue;
                    worst=ratio;u=(k-1+q)/steps;
                    V normal=miss.length()>1?miss.unit():leg.cross(dyn::Z).unit();
                    correction=normal*(radius*(1.5-ratio));
                }
                previous=p;
            }
            if(worst>=1)return true;
            if(u<.001||u>.999)return false;
            bends.push_back({u,min({.13,u,1-u}),correction});
        }
        return false;
    }
};
}
