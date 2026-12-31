#pragma once
// Free-camera transfers. All positions are J2000 metres until the final
// projection into the current body's tangent frame.
struct SpaceFlight {
    using V=dyn::V;
    struct Resident {
        unique_ptr<World> world;
        Resource maps[8];
        GPU::GroundMip global,local;
    } resident[worldCount];
    Body source{},destination{};
    double elapsed=0,zoom=1;
    V departure;
    nav::Path planned;
    bool targeted=false,siteKnown=false;
    double siteLon=0,siteLat=0,lead=0;
    dyn::Q shipStart;
    V shipTangent;
    XMFLOAT4 initial{};
    bool active=false;
    static constexpr double duration=36;
    struct Arrival {
        unique_ptr<World> world;
        unique_ptr<GPU> staging;
    };
    future<Arrival> arrival;
    future<void> retiring;
    bool prefetched=false,readyAtSwitch=false;
    double waitMs=0;
    static void initialize(World& w,GPU& g,int siteIndex){
        auto site=findSite(w.body,siteIndex);
        if(site)w.init(g,site->longitude,site->latitude,true);
        else if(outerWorld(w.body) || (w.body==Body::Earth && planet::earth::shared))w.init(g,0,0);
        else if(w.body==Body::Earth)w.init(g);
        else w.init(g,w.siteLon(),w.siteLat());
    }
    void prepareDestination(GPU& g){
        // One destination, never an inventory of visited bodies. Leave the
        // existing inner-system cache and Classic transfer path alone.
        if(!planet::earth::shared || (!outerWorld(source) && !outerWorld(destination)))return;
        g.measureEarth();
        // Low and Balanced both returned under 2 GiB in the journey replay.
        // Leave at least 3 GiB free locally and 4 GiB of physical RAM for Earth.
        MEMORYSTATUSEX ram{sizeof(ram)};
        if(arrival.valid() || !GlobalMemoryStatusEx(&ram) ||
           !planet::earth::canStageDestination(destination==Body::Earth,outerWorld(destination),
               g.imageryQuality,g.earthBudget-g.earthUsage,ram.ullAvailPhys/1048576.))return;
        int site=siteKnown?siteNumber(destination,siteLat):0;
        arrival=async(launch::async,[device=g.dev,factory=g.factory,roads=g.roadDetail,
                       runway=g.runwayDetail,image=g.imageryQuality,weather=g.weather,
                       wx=g.weatherLon,wy=g.weatherLat,body=destination,site,known=siteKnown,lon=siteLon,lat=siteLat]{
            Arrival a{make_unique<World>(body),make_unique<GPU>()};
            auto &s=*a.staging;
            s.openEarthWorker(device);
            s.factory=factory;
            s.roadDetail=roads;s.runwayDetail=runway;s.imageryQuality=image;
            s.weather=weather;s.weatherLon=wx;s.weatherLat=wy;
            initialize(*a.world,s,site);
            // A named landing can be far from the atlas origin. Load its
            // residual tiles and local grid while the atlas is still private.
            if(known && a.world->native && a.world->native->surface)
                a.world->native->stream(s,lon,lat);
            return a;
        });
        prefetched=true;
    }
    void stream(Camera& c,World& w,GPU& g){
        // No surface mesh is drawn during high-altitude atlas transfers.
        // Do not rebuild a contact grid for every passing orbital subpoint.
        if(w.native && c.alt>=90000 && planet::earth::shared){
            // Above the mesh, start the landing grid without waiting for it.
            if(!active && c.alt<=500000)w.native->stream(g,c.lon,c.lat,false,true);
            return;
        }
        w.stream(g,c.lon,c.lat,c.alt,false,c.viewZoom);
    }
    void select(World &w,GPU &g,Body body){
        if(w.body==body)return;
        // Atlas texture slots overlap the inner system. Rebind them on
        // crossing and retire the previous atlas instead of caching every DEM.
        if(outerWorld(body)||outerWorld(w.body)){
            // Preloaded inner worlds own both GPU maps and CPU tint mip chains.
            // Drop them before allocating the destination, including on return.
            for(auto &cached:resident)cached=Resident{};
            g.globeTint={};g.localTint={};
            double clock=w.waterTime;
            int sea=w.seaState;
            if(body==destination && arrival.valid()){
                auto start=chrono::steady_clock::now();
                readyAtSwitch=arrival.wait_for(chrono::seconds(0))==future_status::ready;
                auto ready=arrival.get();
                waitMs=chrono::duration<double,milli>(chrono::steady_clock::now()-start).count();
                if(ready.world->body!=body)throw runtime_error("Mismatched staged destination");
                auto &s=*ready.staging;
                swap(w,*ready.world);
                g.publishEarth(s);
                if(outerWorld(body))g.releaseEarthLayers(&s);
                g.measureEarth();
                g.islandSkip=s.islandSkip;g.utahSkip=s.utahSkip;
                g.atlasMaps=s.atlasMaps;g.ridgeValid=false;g.terrainQueued=s.terrainQueued;
                swap(g.terrainStaging,s.terrainStaging);
                g.poolMask=s.poolMask;
                copy_n(s.poolCeiling,4,g.poolCeiling);
                // The previous frame and private upload queue have fenced.
                // Retire swapped resources without touching the live world.
                retiring=async(launch::async,[old=move(ready)]() mutable {old=Arrival{};});
            }else{
                w=World(body);
                initialize(w,g,siteKnown&&body==destination?siteNumber(body,siteLat):0);
            }
            w.waterTime=clock;w.seaState=sea;
            g.beginObjects();
            return;
        }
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
        if(outerWorld(home)||planet::earth::shared)return;
        for(Body b:{Body::Earth,Body::Moon,Body::Mars,home})select(w,gpu,b);
    }
    static XMVECTOR rotation(V right,V up,V back){
        auto row=[](V v){return XMVectorSet(float(v.x),float(v.y),float(v.z),0);};
        return XMQuaternionNormalize(XMQuaternionRotationMatrix(
            XMMATRIX(row(right),row(up),row(back),XMVectorSet(0,0,0,1))));
    }
    static nav::System systemAt(const Camera &c,double seconds){
        return nav::System(Astronomy_AddDays(Astronomy_MakeTime(2026,6,21,0,0,0),c.hour/24+seconds/86400));
    }
    void start(Camera &c,World &w,Body target,double seconds,bool vr,double thrust=0,double lon=0,double lat=0,bool surfaceDestination=false){
        if(int(target)<0||int(target)>=worldCount||active || target==w.body || c.alt<100000)return;
        source=w.body;destination=target;
        targeted=thrust>0&&!nav::gas(int(target));
        siteKnown=targeted || (surfaceDestination && !nav::gas(int(target)));
        if(siteKnown){siteLon=lon;siteLat=lat;}
        if(targeted)lead=nav::leadAngle(target,thrust);
        auto sys=systemAt(c,seconds);
        if((sys.center[int(target)]-sys.center[int(source)]).length()
            <=bodyRadius(source)+c.alt+nav::capture(int(target)))return;
        auto basis=sys.axes[int(source)].horizon(c.lon,c.lat);
        auto f=c.frame(w,1.6f,float(seconds),vr);
        auto axis=[&](XMFLOAT4 v){return basis.global({v.x,v.y,v.z});};
        XMStoreFloat4(&initial,rotation(axis(f.right),axis(f.up),axis(f.forward)*-1));
        departure=basis.y*(bodyRadius(source)+c.alt);
        if(!planned.prepare(int(source),int(destination),departure,sys,systemAt(c,seconds+duration)))return;
        prefetched=readyAtSwitch=false;waitMs=0;
        elapsed=0;active=true;zoom=c.viewZoom;
    }
    static double ease(double x){x=clamp(x,0.,1.);return x*x*(3-2*x);}
    void step(Camera &c,World &w,GPU &gpu,double seconds,double dt,bool vr,dyn::Q *ship=nullptr){
        if(elapsed==0)prepareDestination(gpu);
        if(ship && elapsed==0)shipStart=*ship;
        elapsed+=dt;
        // Give a mounted ship time to slew before starting the accelerated route.
        double t=ship?clamp((elapsed-5)/(duration-5),0.,1.):min(1.,elapsed/duration);
        auto sys=systemAt(c,seconds);
        int a=int(source),b=int(destination);
        V path=sys.center[b]-sys.center[a];
        double distance=path.length(),r0=departure.length(),r1=nav::capture(b);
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
            // Finish the compressed route on a great circle through the
            // rotating site, far enough uprange for a main-engine turn and burn.
            auto site=sys.axes[b].horizon(siteLon,siteLat);
            V entry=site.y*cos(lead)-site.x*sin(lead);
            V along=site.x*cos(lead)+site.y*sin(lead);
            double cruiseEnd=targeted?.76:1.;
            auto route=[&](double u){
                if(u<=cruiseEnd)return planned.at(path,u/cruiseEnd);
                double x=(u-cruiseEnd)/(1-cruiseEnd),s=ease(x);
                V start=dir*-1;
                V final=entry*cos(.28*(1-x))-along*sin(.28*(1-x));
                double arc=acos(clamp(start.dot(final),-1.,1.));
                V normal=final-start*start.dot(final);
                if(normal.length()<1e-10)normal=port;
                V radial=start*cos(arc*s)+normal.unit()*sin(arc*s);
                return path+radial*lerp(r1,bodyRadius(destination)+nav::entryAltitude(destination),s);
            };
            eye=sys.center[a]+route(t);
            course=(route(min(1.,t+.00001))-route(max(0.,t-.00001))).unit();
            if(t>=1)course=targeted?along:arrival;
            if(targeted&&t>=cruiseEnd){
                V normal=(eye-sys.center[b]).unit().cross(course);
                if(normal.length()>1e-8)port=normal.unit();
            }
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
            for(int i=0;i<int(places.size());++i)if(places[i].body==destination){
                c.homeIndex=i;
                if(!outerWorld(destination)||orbitEntry(places[i]))break;
            }
            c.startHour=c.hour;
        }
    }
};
