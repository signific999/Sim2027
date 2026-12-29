#pragma once
// Free-camera transfers. All positions are J2000 metres until the final
// projection into the current body's tangent frame.
struct SpaceFlight {
    using V=dyn::V;
    struct Resident {
        unique_ptr<World> world;
        Resource maps[8];
        GPU::GroundMip global,local;
    } resident[3];
    Body source{},destination{};
    double elapsed=0,zoom=1;
    V departure;
    dyn::Q shipStart;
    V shipTangent;
    XMFLOAT4 initial{};
    bool active=false;
    static constexpr double duration=36;
    void select(World &w,GPU &g,Body body){
        if(w.body==body)return;
        auto &old=resident[int(w.body)],&next=resident[int(body)];
        double clock=w.waterTime;
        int sea=w.seaState;
        old.world=make_unique<World>(move(w));
        for(int j=0;j<8;j++)old.maps[j]=move(g.textures[j]);
        old.global=move(g.globeTint);old.local=move(g.localTint);
        if(!next.world){
            w=World(body);
            w.init(g,body==Body::Earth?-111.977:w.siteLon(),body==Body::Earth?40.788:w.siteLat());
        }else{
            w=move(*next.world);next.world.reset();
            auto slot=g.srv->GetCPUDescriptorHandleForHeapStart();
            for(int j=0;j<8;j++){
                g.textures[j]=move(next.maps[j]);
                if(g.textures[j])g.dev->CreateShaderResourceView(g.textures[j].Get(),nullptr,slot);
                slot.ptr+=g.dev->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV);
            }
            g.globeTint=move(next.global);g.localTint=move(next.local);
        }
        w.waterTime=clock;w.seaState=sea;
        g.beginObjects();
    }
    void preload(World &w,GPU &gpu){
        Body home=w.body;
        for(Body b:{Body::Earth,Body::Moon,Body::Mars,home})select(w,gpu,b);
    }
    static XMVECTOR rotation(V right,V up,V back){
        auto row=[](V v){return XMVectorSet(float(v.x),float(v.y),float(v.z),0);};
        return XMQuaternionNormalize(XMQuaternionRotationMatrix(
            XMMATRIX(row(right),row(up),row(back),XMVectorSet(0,0,0,1))));
    }
    static solar::System systemAt(const Camera &c,double seconds){
        return solar::System(Astronomy_AddDays(Astronomy_MakeTime(2026,6,21,0,0,0),c.hour/24+seconds/86400));
    }
    void start(Camera &c,World &w,Body target,double seconds,bool vr){
        if(outerWorld(target)||outerWorld(w.body)||active || target==w.body || c.alt<100000)return;
        source=w.body;destination=target;
        auto sys=systemAt(c,seconds);
        auto basis=sys.axes[int(source)].horizon(c.lon,c.lat);
        auto f=c.frame(w,1.6f,float(seconds),vr);
        auto axis=[&](XMFLOAT4 v){return basis.global({v.x,v.y,v.z});};
        XMStoreFloat4(&initial,rotation(axis(f.right),axis(f.up),axis(f.forward)*-1));
        departure=basis.y*(bodyRadius(source)+c.alt);
        elapsed=0;active=true;zoom=c.viewZoom;
    }
    static double ease(double x){x=clamp(x,0.,1.);return x*x*(3-2*x);}
    void step(Camera &c,World &w,GPU &gpu,double seconds,double dt,bool vr,dyn::Q *ship=nullptr){
        if(ship && elapsed==0)shipStart=*ship;
        elapsed+=dt;
        // Give a mounted ship time to slew before starting the accelerated route.
        double t=ship?clamp((elapsed-5)/(duration-5),0.,1.):min(1.,elapsed/duration);
        auto sys=systemAt(c,seconds);
        int a=int(source),b=int(destination);
        V path=sys.center[b]-sys.center[a];
        double distance=path.length(),r0=departure.length(),r1=bodyRadius(destination)*2.2;
        V dir=path.unit(),start=departure.unit();
        // Swing around the departure globe before accelerating. Interpolate
        // log distance ratios so the last orbit gets as much time as the first.
        double swing=ease(t/.32);
        double angle=acos(clamp(start.dot(dir),-1.,1.));
        V tangent=dir-start*start.dot(dir);
        if(tangent.length()<1e-9)tangent=start.cross(abs(start.x)<.8?dyn::X:dyn::Y);
        V outward=start*cos(angle*swing)+tangent.unit()*sin(angle*swing);
        double k=lerp(log(r0/(distance-r0)),log((distance-r1)/r1),ease(t));
        double range=distance/(1+exp(-k));
        V eye=sys.center[a]+outward*range;
        V course{},port{};
        if(ship){
            // Stay in one inertial plane through the change of reference body.
            // Curve the final approach onto a horizontal tangent at capture.
            port=start.cross(tangent.unit()).unit();
            V arrival=dir.cross(port);
            auto route=[&](double u){
                double theta=angle*ease(u/.32);
                V radial=start*cos(theta)+tangent.unit()*sin(theta);
                double logRatio=lerp(log(r0/(distance-r0)),log((distance-r1)/r1),ease(u));
                double d=distance/(1+exp(-logRatio));
                double x=clamp((1-u)/.16,0.,1.);
                return radial*d-arrival*(r1*1.7*x*(1-x)*(1-x));
            };
            eye=sys.center[a]+route(t);
            course=(route(min(1.,t+.00001))-route(max(0.,t-.00001))).unit();
            if(t>=1)course=arrival;
        }
        int anchor=range<distance*.5?a:b;
        select(w,gpu,Body(anchor));
        V fixed=sys.axes[anchor].local(eye-sys.center[anchor]);
        c.planet=w.body;c.lon=atan2(fixed.y,fixed.x)/rad;
        c.lat=atan2(fixed.z,hypot(fixed.x,fixed.y))/rad;
        c.alt=fixed.length()-bodyRadius(w.body);
        c.viewZoom=lerp(zoom,1.,ease(t/.2));
        auto basis=sys.axes[anchor].horizon(c.lon,c.lat);
        if(ship){
            auto enu=[&](V v){auto local=basis.local(v);return V{local.x,local.z,local.y};};
            shipTangent=enu(course);
            V left=enu(port);
            double yaw=atan2(shipTangent.y,shipTangent.x);
            double pitch=asin(clamp(shipTangent.z,-1.,1.));
            auto level=dyn::Q::rotation(dyn::Z*yaw)*dyn::Q::rotation(dyn::Y*(-pitch));
            V l=level.inverse().rotate(left);
            auto target=level*dyn::Q::rotation(dyn::X*atan2(l.z,l.y));
            if(elapsed<5){
                auto delta=shipStart.inverse()*target;
                double turn=2*atan2(delta.v.length(),abs(delta.w))*ease(elapsed/5);
                *ship=shipStart*dyn::Q::rotation(delta.v.unit()*(delta.w<0?-turn:turn));
            }else *ship=target;
        }
        V back=(eye-sys.center[b]).unit();
        V right=sys.axes[b].z.cross(back).unit();
        auto q=XMQuaternionSlerp(XMLoadFloat4(&initial),rotation(right,back.cross(right),back),float(ease(t/.26)));
        if(vr && t>.85)q=XMQuaternionSlerp(q,rotation(basis.x,basis.y,basis.z*-1),float(ease((t-.85)/.15)));
        auto m=XMMatrixRotationQuaternion(q);
        auto axis=[&](int j,double sign){
            XMFLOAT3 v;XMStoreFloat3(&v,m.r[j]);
            auto local=basis.local(V{v.x,v.y,v.z}*sign);
            return XMFLOAT4(float(local.x),float(local.y),float(local.z),0);
        };
        c.flightAxes={axis(0,1),axis(1,1),axis(2,-1)};
        if(t==1){
            active=false;c.flightAxes={};
            c.yaw=0;c.pitch=vr?0:-90*rad;
            c.homeIndex=placeIndex(b==0?"runway":b==1?"copernicus":"jezero");
            c.startHour=c.hour;
        }
    }
};
