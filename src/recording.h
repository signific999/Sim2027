#pragma once
#include <commdlg.h>
#include <commctrl.h>
#include <fstream>
#include <compressapi.h>
#include <thread>
#include <condition_variable>
#include <deque>
#include <atomic>
#pragma comment(lib,"cabinet.lib")
#include <type_traits>
#pragma comment(lib,"comdlg32.lib")

namespace recording {
using namespace std;
inline void check(bool ok){
    if(!ok)throw runtime_error("Invalid or incompatible recording. Use the original scenario and vehicle definitions.");
}
// Numeric fields only. Never serialize object representations or pointers.
struct Archive {
    vector<char> data;
    size_t pos=0;
    bool reading=false;
    template<class T> void scalar(T &x){
        static_assert(is_arithmetic_v<T>);
        if(reading){
            check(pos+sizeof x<=data.size());
            if constexpr(is_same_v<T,bool>)check(static_cast<unsigned char>(data[pos])<=1);
            memcpy(&x,data.data()+pos,sizeof x);pos+=sizeof x;
            if constexpr(is_floating_point_v<T>)check(isfinite(x));
        }else{
            auto p=reinterpret_cast<const char*>(&x);
            data.insert(data.end(),p,p+sizeof x);
        }
    }
    void scalar(dyn::V &v){(*this)(v.x,v.y,v.z);}
    void scalar(dyn::Q &q){(*this)(q.w,q.v);}
    void scalar(string &s){
        unsigned n=unsigned(s.size());scalar(n);check(n<=4096);
        if(reading){check(pos+n<=data.size());s.assign(data.data()+pos,n);pos+=n;}
        else data.insert(data.end(),s.begin(),s.end());
    }
    template<class... T> void operator()(T&... fields){(scalar(fields),...);}
    void match(unsigned n){unsigned m=n;scalar(m);check(n==m);}
    template<class T> void list(vector<T>&v){
        unsigned n=unsigned(v.size());scalar(n);check(n<=65536);
        if(reading)v.resize(n);
    }
};
inline void state(Archive &a,fleet::Session &s){
    auto &v=s.vehicle;auto &b=v.body;auto &u=s.u;
    a(s.elapsed,s.lever,s.heading,s.flooding,s.immersion,s.windSurface,s.windTime,s.hangarOpening,
      b.mass,b.inertia,b.position,b.velocity,b.L,b.attitude,b.force,b.torque,
      v.hubForces,v.manualCar,v.groundClearance,v.liftDeficit,v.sweepDegrees,v.externalThrust,v.tailPressure,
      v.fuel,v.spool,v.rpm,v.shaft,v.thrust,v.ratio,v.gear,v.impactSpeed,v.impactPoint,
      u.throttle,u.brake,u.clutch,u.steer,u.roll,u.pitch,u.yaw,u.flaps,u.speedBrake,u.gear,u.leftToe,u.rightToe);
    if(a.reading){
        double norm=b.attitude.w*b.attitude.w+b.attitude.v.dot(b.attitude.v);
        check(abs(norm-1)<.01 && b.mass>0 && b.inertia.x>0 && b.inertia.y>0 && b.inertia.z>0);
    }
    a.list(v.wakes);
    for(auto &w:v.wakes)a(w.hub,w.axis,w.radius,w.pressure);
    a.match(unsigned(v.spec.wheels.size()));
    for(auto &w:v.spec.wheels){
        int surface=int(w.surface);a(surface);check(unsigned(surface)<=5);w.surface=dyn::Surface(surface);
        a(w.mount,w.rate,w.angle,w.load,w.compression,w.brake,w.motorTorque,w.alignment,w.slipSpeed,w.groundSpeed,
          w.longSlip,w.sideSlip,w.lateralN,w.longitudinalN,w.utilization,w.roadAngle,w.absPressure);
    }
    a.match(unsigned(v.spec.contacts.size()));
    for(auto &point:v.spec.contacts)a(point.mount,point.spring,point.damping,point.friction);
    auto &c=s.recovery;
    a(s.rail,s.wire,s.stroke,s.shooting,s.tracking,s.previousTip,s.wireCatch,s.hookLift,
      c.active,c.caught,c.speed,c.height,c.aim,c.axis,c.pitchBias,c.trimPitch,c.trimPower);
    if(s.model.raceta){
        int assist=int(s.assist);
        a(assist,s.damp,s.stickPitch,s.stickRoll,s.strafe,s.reverse,s.braking,s.lastThrottle,s.cruiseVelocity,
          s.rcsLoad,s.translationLoad,s.liftOutput,s.rescueTime,s.ascentPitch,s.touchdownSpeed,s.orbitCoast,
          s.recovering,s.altitudeTarget,s.pathSlope,s.hover,s.circularize,s.transfer,s.lift,s.yawInput,s.clearanceM,
          s.wash,s.transferFraction,s.transferSeconds,s.avTime);
        for(auto &jet:s.liftJets)a(jet);
        check(unsigned(assist)<=unsigned(fleet::Session::Assist::Path));
        s.assist=fleet::Session::Assist(assist);
    }
    a.match(s.rig?1:0);
    if(!s.rig)return;
    auto &r=*s.rig;
    a(r.steering,r.time,r.gLoad,r.submerged,r.deckDark,r.launchCommand,
      r.flcs.active,r.flcs.autoTrim,r.flcs.previousSpeed,r.flcs.curvatureG,r.flcs.loadBias,r.flcs.pitchStick);
    auto &car=r.car;
    a(r.parking,car.selectedGear,car.limited,car.running,car.cranking,car.starterEngaged,car.driveLimit,
      car.energy,car.batteryKW,car.lock,car.transmittedNm,car.combustionNm,car.pumpingLoss,car.locking,car.fuelCut,car.previousGear);
    bool cue=r.optic.cue.has_value();a(cue);
    if(cue){if(a.reading)r.optic.cue.emplace();a(*r.optic.cue);}
    else if(a.reading)r.optic.cue.reset();
    if(r.flcs.installed){
        a.list(s.falconRoute);
        for(auto &point:s.falconRoute)a(point.lon,point.lat,point.alt);
        a(s.steerpoint);
        check(s.steerpoint<max<size_t>(1,s.falconRoute.size()));
    }
    auto &f=r.flcs;
    a(f.demand,f.servo,f.trim,f.page[0],f.page[1],f.range,f.waypointBody,f.bearing,f.waypointIndex,
      f.brightness[0],f.brightness[1],r.propCommand,r.instrumentLight,r.car.column);
    auto &o=s.orders;
    a(o.course,o.speed,o.wipers,o.wet,o.heading,o.knots,o.baseThrottle,o.integral,o.manual,
      o.flagRange,o.range,o.light,o.dim,o.page,s.handYaw,s.handPower,s.holdYaw,s.holdPower);
    check(unsigned(o.range)<3 && unsigned(o.dim)<3 && unsigned(o.flagRange)<3);
    auto &h=r.heli;
    a(h.rpm,h.throttle,h.command,h.load,h.running,h.starter,h.holdingStart,h.engaged,h.locked,h.crank,h.tension,
      h.correction,h.trimCollective,h.pitchTrim,h.rollTrim,h.pedalTrim,h.stabilator.command,h.stabilator.angle);
    a.match(unsigned(h.shafts.size()));
    for(auto &x:h.shafts)a(x.torque,x.output);
    a.match(unsigned(h.hubs.size()));
    for(auto &x:h.hubs)a(x.coning,x.collective,x.lon,x.lat,x.turn,x.CT,x.bc,x.bs,x.reference,x.base,x.state,
        x.trim,x.rejected,x.load.force,x.load.moment,x.load.shaft);
    check(unsigned(f.page[0])<4 && unsigned(f.page[1])<4 && f.range>0);
    a.match(unsigned(r.engines.size()));
    for(auto &e:r.engines){
        a(e.enabled,e.pounds,e.burner,e.indicatedEgt,e.throttle,e.spool,e.flow,e.rpm,e.force,e.startSeconds);
        auto &p=e.prop;
        a(p.powerAxis,p.governorAxis,p.mixture,p.starter,p.mp);
        a.match(unsigned(p.disks.size()));
        for(auto &disk:p.disks)a(disk.lever,disk.pitch,disk.turn,disk.inflow);
    }
    a.match(unsigned(r.actuators.size()));
    for(auto &x:r.actuators)a(x.value,x.target);
    a.match(unsigned(r.sections.size()));
    for(auto &x:r.sections)a(x.active,x.current,x.velocity,x.input,x.value);
    // Rendering composes these local transforms down the authored hierarchy.
    a.match(unsigned(r.nodes.size()));
    for(auto &n:r.nodes){
        bool moved=n.rotation.w!=1 || n.rotation.v.dot(n.rotation.v)!=0 || n.shift.dot(n.shift)!=0 || n.uv.dot(n.uv)!=0;
        a(moved,n.hidden,n.scaled);
        if(moved)a(n.rotation,n.shift,n.uv);
        else if(a.reading){n.rotation={};n.shift=n.uv={};}
        if(n.scaled)for(int i=0;i<3;i++)a(n.stretch[i],n.stretchAxis[i]);
        else if(a.reading)fill_n(n.stretch,3,0.);
    }
    a.match(r.radar?1:0);
    if(r.radar){
        auto &d=*r.radar;
        int mode=d.mode,last=d.last;
        a(mode,last,d.elapsed,d.time,d.width,d.bars,d.bar,d.range,d.dir,d.az,d.elevation,d.center,d.lockElevation,
          d.automatic,d.northUp,d.repeat,d.boresight,d.hooked,d.locked,d.bug,d.course,d.bugSet,d.courseSet,d.revision);
        check(unsigned(mode)<=4 && unsigned(last)<=4 && unsigned(d.width)<4 && unsigned(d.bars)<4 && unsigned(d.range)<5);
        d.mode=fleet::Awg9::Mode(mode);d.last=fleet::Awg9::Mode(last);
        a.list(d.tracks);
        for(auto &x:d.tracks)a(x.id,x.offset,x.relativeVelocity,x.hit,x.closure);
    }
}
struct Sample {
    string id,type;
    int body=0,host=-1;
    bool parked=false;
    double lon=0,lat=0,alt=0,heading=0,speed=0;
    dyn::V velocity;
    int wire=-1;
    bool contact=false,approach=false;
    double lineup=0,glide=0,sink=0;
    Archive payload;
};
struct Shot {
    string mode="Normal";
    int source=-1,seat=-1;
    unsigned station=0;
    double azimuth=0,elevation=0,zoom=1,distance=1,adjust=0,light=0;
    Camera walker,fixed;
    void take(pilot::Scene &scene,double offset=0){
        mode=scene.mode;source=scene.viewed;seat=scene.occupied;
        azimuth=scene.azimuth;elevation=scene.elevation;zoom=scene.zoom;
        distance=scene.distanceScale;adjust=scene.seatAdjust;light=offset;
        walker=scene.walker;fixed=scene.fixed;
        auto driver=scene.driver();
        station=driver && driver->rig?unsigned(driver->rig->view):0;
    }
    void encode(Archive &a){
        a(mode,source,seat,station,azimuth,elevation,zoom,distance,adjust,light);
        for(auto p:{&walker,&fixed}){
            int body=int(p->planet);
            a(body,p->lon,p->lat,p->alt,p->yaw,p->pitch);
            check(unsigned(body)<worldCount);p->planet=Body(body);
        }
    }
    void show(pilot::Scene &scene)const{
        check(source>=-1 && source<int(scene.units.size()) && seat>=-1 && seat<int(scene.units.size()));
        scene.mode=mode;scene.viewed=source;scene.occupied=seat;
        scene.azimuth=azimuth;scene.elevation=elevation;scene.zoom=zoom;
        scene.distanceScale=distance;scene.seatAdjust=adjust;
        scene.walker=walker;scene.fixed=fixed;
        if(auto s=scene.driver();s && s->rig)s->rig->selectView(station);
    }
};
struct Frame {
    Shot original;
    double time=0,hour=0,water=0;
    int player=-1;
    vector<Sample> units;
    void capture(pilot::Scene &scene,double seconds,double utc,double waves){
        original.take(scene);
        time=seconds;hour=utc;water=waves;player=scene.occupied;
        units.clear();
        for(auto &unit:scene.units){
            auto &s=*unit.sim;auto &p=s.origin;auto &x=units.emplace_back();
            x.id=unit.id;x.type=s.type;x.body=int(p.planet);x.parked=unit.parked;
            x.lon=p.lon;x.lat=p.lat;x.alt=p.alt;
            auto f=s.vehicle.body.attitude.rotate({1,0,0});
            x.heading=atan2(f.x,f.y);x.velocity=s.vehicle.body.velocity;x.speed=x.velocity.length();x.wire=s.wire;
            if(s.host)for(int i=0;i<int(scene.units.size());++i)if(scene.units[i].sim.get()==s.host)x.host=i;
            for(auto &wheel:s.vehicle.spec.wheels)if(wheel.load>0)x.contact=true;
            if(s.host && s.recovery.axis.length()>.5){
                auto &ship=*s.host;auto q=ship.vehicle.body.attitude;
                auto arm=fleet::delta(ship.origin,s.origin);
                auto local=q.inverse().rotate(arm)-s.recovery.aim;
                auto lane=s.recovery.axis;
                x.approach=true;
                x.lineup=local.dot(dyn::Z.cross(lane));
                x.glide=local.z-s.recovery.height+local.dot(lane)*tan(s.recovery.glideDegrees*.017453292519943295);
                x.sink=q.inverse().rotate(ship.velocityAt(arm)-x.velocity).z;
            }
            state(x.payload,s);
        }
    }
    void encode(Archive &a){
        a(time,hour,water,player);original.encode(a);a.list(units);
        check(original.source>=-1 && original.source<int(units.size()) && original.seat==player && original.zoom>0 && original.distance>0);
        check(time>=0 && player>=-1 && player<int(units.size()));
        for(auto &x:units){
            a(x.id,x.type,x.body,x.host,x.parked,x.lon,x.lat,x.alt,x.heading,x.speed,x.velocity,x.wire,x.contact,x.approach,x.lineup,x.glide,x.sink);
            check(unsigned(x.body)<worldCount && x.host>=-1 && x.host<int(units.size()) && abs(x.lat)<=90.01 && abs(x.lon)<=360 && abs(x.alt)<1e13);
            unsigned n=unsigned(x.payload.data.size());a(n);
            if(a.reading){
                check(a.pos+n<=a.data.size());
                x.payload.data.assign(a.data.begin()+a.pos,a.data.begin()+a.pos+n);a.pos+=n;
            }else a.data.insert(a.data.end(),x.payload.data.begin(),x.payload.data.end());
        }
        check(!a.reading || a.pos==a.data.size());
    }
    // Use the launch catalog for both folder IDs and specific .veh variants.
    unique_ptr<pilot::Scene> display(){
        auto scene=make_unique<pilot::Scene>();
        auto installed=fleet::catalog();
        for(auto &x:units){
            if(!binary_search(installed.begin(),installed.end(),x.type))throw runtime_error("Missing vehicle "+x.type);
            auto sim=make_shared<fleet::Session>(fleet::load(filesystem::path("vehicles")/x.type),x.parked,"");
            sim->type=x.type;sim->origin.planet=Body(x.body);
            scene->units.push_back({x.id,sim,x.parked});
        }
        apply(*scene);
        return scene;
    }
    void apply(pilot::Scene &scene){
        check(units.size()==scene.units.size());
        for(size_t i=0;i<units.size();++i){
            auto &x=units[i];auto &u=scene.units[i];auto &s=*u.sim;
            check(x.id==u.id && x.type==s.type && x.body==int(s.origin.planet));
            s.origin.lon=x.lon;s.origin.lat=x.lat;s.origin.alt=x.alt;s.origin.hour=hour;
            u.parked=x.parked;
            auto &a=x.payload;a.pos=0;a.reading=true;state(a,s);check(a.pos==a.data.size());
            if(s.isDeck())s.refreshDeck(0);
            s.occupiedRails.clear();s.occupiedWires.clear();
            s.host=x.host<0?nullptr:scene.units[x.host].sim.get();
            if(s.host)check(s.host!=&s && s.host->isDeck());
        }
        for(auto &u:scene.units){
            auto &s=*u.sim;
            if(s.wire>=0){check(s.host && unsigned(s.wire)<s.host->rig->cables.size());s.host->occupiedWires[s.wire]=&s;}
            if(s.rail>=0){check(s.host && unsigned(s.rail)<s.host->rig->rails.size());s.host->occupiedRails[s.rail]=&s;}
        }
    }
};

// Independent frames permit bounded random reads in either direction.
inline unsigned checksum(const vector<char>& bytes){
    unsigned h=2166136261u;
    for(unsigned char c:bytes)h=(h^c)*16777619u;
    return h;
}
// Only the worker touches the output stream after the file header is written.
struct Writer {
    struct Job { double time; unsigned events; vector<char> bytes; };
    mutex lock;
    condition_variable ready;
    deque<Job> queue;
    size_t queued=0;
    atomic<uint64_t> written=0;
    atomic<bool> failed=false;
    bool stopping=false;
    thread worker;
    ofstream out;
    ~Writer(){finish();}
    bool saving()const{return worker.joinable();}
    void finish(){
        if(!saving())return;
        {lock_guard guard(lock);stopping=true;}
        ready.notify_one();worker.join();
        out.close();if(out.fail())failed=true;
        queue.clear();queued=0;
    }
    void start(const wchar_t *path){
        out.clear();out.open(path,ios::binary);
        if(!out.write("SIMREC04",8)){out.close();throw runtime_error("Cannot create recording");}
        stopping=false;failed=false;written=8;
        worker=thread([this]{
            COMPRESSOR_HANDLE codec=nullptr;
            CreateCompressor(COMPRESS_ALGORITHM_XPRESS,nullptr,&codec);
            try{
                vector<char> packed;
                for(;;){
                    Job job;
                    {
                        unique_lock guard(lock);
                        ready.wait(guard,[&]{return stopping || !queue.empty();});
                        if(queue.empty())break;
                        job=move(queue.front());queue.pop_front();queued-=job.bytes.size();
                    }
                    auto &raw=job.bytes;
                    unsigned bytes=unsigned(raw.size()),n=bytes;
                    packed.resize(bytes);
                    SIZE_T got=0;
                    if(codec && Compress(codec,raw.data(),bytes,packed.data(),bytes,&got) && got<bytes){
                        n=unsigned(got);packed.resize(n);raw.swap(packed);
                    }
                    unsigned sum=checksum(raw);
                    out.write(reinterpret_cast<char*>(&job.time),8);
                    out.write(reinterpret_cast<char*>(&job.events),4);
                    out.write(reinterpret_cast<char*>(&n),4);
                    out.write(reinterpret_cast<char*>(&bytes),4);
                    out.write(reinterpret_cast<char*>(&sum),4);
                    if(!out.write(raw.data(),n)){failed=true;break;}
                    written+=24+n;
                }
            }catch(...){failed=true;}
            if(codec)CloseCompressor(codec);
        });
    }
    void push(double time,unsigned events,vector<char> bytes){
        lock_guard guard(lock);
        if(failed || queued+bytes.size()>64*1024*1024)
            throw runtime_error("Recording stopped. Disk full or writer falling behind.");
        queued+=bytes.size();queue.push_back({time,events,move(bytes)});ready.notify_one();
    }
};
struct Tape {
    struct Entry {double time;streamoff offset;unsigned size,raw,sum,events;};
    vector<Entry> index;
    vector<pair<bool,int>> previous;
    vector<size_t> events;
    ifstream in;
    Writer writer;
    Frame frame;
    size_t current=0;
    double cursor=0,rate=0,markIn=0,markOut=0;
    bool loop=false;
    static constexpr unsigned limit=64*1024*1024;
    bool active()const{return in.is_open();}
    bool saving()const{return writer.saving();}
    void close(){
        writer.finish();in.close();in.clear();index.clear();previous.clear();events.clear();frame={};cursor=rate=markIn=markOut=0;current=0;loop=false;
    }
    void start(const wchar_t *path){
        close();writer.start(path);
    }
    void append(){
        Archive a;frame.encode(a);check(a.data.size()<=limit);
        unsigned flags=0;
        for(size_t i=0;i<frame.units.size();++i){
            auto &x=frame.units[i];
            if(i<previous.size()){
                auto [contact,wire]=previous[i];
                if(!contact && x.contact)flags|=1;
                if(wire!=x.wire)flags|=x.wire>=0?2:4;
            }else previous.emplace_back();
            previous[i]={x.contact,x.wire};
        }
        writer.push(frame.time,flags,move(a.data));
    }
    void seek(double t,bool force=false){
        cursor=clamp(t,0.,index.back().time);
        auto i=upper_bound(index.begin(),index.end(),cursor,[](double t,const Entry&e){return t<e.time;});
        size_t k=size_t(i-index.begin()-1);
        if(!force && k==current)return;
        auto &e=index[k];Archive a;a.reading=true;a.data.resize(e.size);
        in.seekg(e.offset);check(bool(in.read(a.data.data(),e.size)) && checksum(a.data)==e.sum);
        if(e.size!=e.raw){
            vector<char> raw(e.raw);
            DECOMPRESSOR_HANDLE codec=nullptr;
            check(CreateDecompressor(COMPRESS_ALGORITHM_XPRESS,nullptr,&codec));
            SIZE_T got=0;
            bool ok=Decompress(codec,a.data.data(),e.size,raw.data(),raw.size(),&got);
            CloseDecompressor(codec);check(ok && got==raw.size());
            a.data.swap(raw);
        }
        Frame next;next.encode(a);check(next.time==e.time);
        frame=move(next);current=k;
    }
    void open(const wchar_t *path){
        close();in.open(path,ios::binary|ios::ate);
        streamoff end=in.tellg();in.seekg(0);
        char magic[8];check(bool(in.read(magic,8)) && !memcmp(magic,"SIMREC04",8));
        streamoff p=8;
        while(p+24<=end){
            Entry e{};in.seekg(p);
            in.read(reinterpret_cast<char*>(&e.time),8);
            in.read(reinterpret_cast<char*>(&e.events),4);
            in.read(reinterpret_cast<char*>(&e.size),4);
            in.read(reinterpret_cast<char*>(&e.raw),4);
            in.read(reinterpret_cast<char*>(&e.sum),4);
            check(in.good() && isfinite(e.time) && (index.empty()?e.time==0:e.time>=index.back().time)
                && e.size && e.size<=e.raw && e.raw<=limit && index.size()<10000000);
            e.offset=p+24;p=e.offset+e.size;
            if(p>end)break; // interrupted final write
            if(e.events)events.push_back(index.size());
            index.push_back(e);
        }
        check(!index.empty());markOut=index.back().time;seek(0,true);
    }
    void tick(double dt){
        if(!active() || !rate || dt<=0)return;
        double next=cursor+dt*rate;
        if(loop && markOut>markIn){
            double span=markOut-markIn;
            if(next>=markOut || next<markIn)next=markIn+fmod(fmod(next-markIn,span)+span,span);
            seek(next);return;
        }
        seek(next);
        if(cursor==0 || cursor==index.back().time)rate=0;
    }
};
struct Panel : Tape {
    HWND window=nullptr,slider=nullptr,label=nullptr;
    HWND seconds=nullptr,loopButton=nullptr,detail=nullptr,landing=nullptr;
    bool stop=false,drag=false;
    map<double,Shot> cuts;
    int direction=0;
    void direct(pilot::Scene &scene,double &light){
        if(direction==1)frame.original.show(scene);
        if(direction==2){
            auto next=cuts.upper_bound(cursor);
            if(next==cuts.begin())return;
            auto &shot=prev(next)->second;
            shot.show(scene);scene.hours+=shot.light-light;light=shot.light;
        }
    }
    int first=0,second=1;
    void analysis(){
        if(frame.units.empty())return;
        first%=int(frame.units.size());second%=int(frame.units.size());
        auto &x=frame.units[first];auto &y=frame.units[second];
        char metrics[256]="";
        if(x.approach)sprintf_s(metrics,"Lineup %+.2f m port    glide %+.2f m high    sink %+.2f m/s    wire %d",
            x.lineup,x.glide,x.sink,x.wire+1);
        else if(x.wire>=0)sprintf_s(metrics,"Wire %d",x.wire+1);
        auto flags=index[current].events;
        if(flags)strcat_s(metrics,flags&2?"   Wire catch":flags&4?"   Release":"   Wheel contact");
        SetWindowTextA(landing,metrics);
        if(frame.units.size()==1){SetWindowTextA(detail,x.id.c_str());return;}
        if(x.body!=y.body){SetWindowTextA(detail,"Different bodies");return;}
        Camera a,b;
        a.planet=b.planet=Body(x.body);a.lon=x.lon;a.lat=x.lat;a.alt=x.alt;b.lon=y.lon;b.lat=y.lat;b.alt=y.alt;
        auto offset=fleet::delta(a,b);
        double closure=offset.length()>1e-6?offset.unit().dot(x.velocity-y.velocity):0;
        char line[256];
        sprintf_s(line,"%.20s to %.20s    %.1f m    closure %+.1f m/s    bearing %+.1f deg    height %+.1f m",
            x.id.c_str(),y.id.c_str(),offset.length(),closure,remainder(atan2(offset.x,offset.y)-x.heading,6.283185307179586)*57.29577951308232,y.alt-x.alt);
        SetWindowTextA(detail,line);
    }
    double resume=0;
    static LRESULT CALLBACK proc(HWND h,UINT m,WPARAM w,LPARAM l){
        auto self=reinterpret_cast<Panel*>(GetWindowLongPtr(h,GWLP_USERDATA));
        if(!self)return DefWindowProcW(h,m,w,l);
        if(m==WM_CLOSE){self->stop=true;return 0;}
        if(m==WM_COMMAND && HIWORD(w)==BN_CLICKED){self->command=LOWORD(w);return 0;}
        if(m==WM_HSCROLL && self->active()){
            if(!self->drag){self->resume=self->rate;self->drag=true;}
            self->rate=0;
            self->target=SendMessage(self->slider,TBM_GETPOS,0,0)*self->index.back().time/100000.;
            if(LOWORD(w)==TB_ENDTRACK){self->drag=false;self->rate=self->resume;}
            return 0;
        }
        return DefWindowProcW(h,m,w,l);
    }
    int command=0;
    double target=-1;
    bool choose(HWND owner,bool save,bool simulator=false,const wchar_t *startup=nullptr){
        wchar_t name[MAX_PATH]=L"";
        OPENFILENAMEW f{sizeof(f)};
        f.hwndOwner=owner;f.lpstrFile=name;f.nMaxFile=MAX_PATH;f.lpstrFilter=L"Session recording\0*.simrec\0\0";
        f.lpstrDefExt=L"simrec";f.Flags=OFN_NOCHANGEDIR|OFN_PATHMUSTEXIST|(save?OFN_OVERWRITEPROMPT:OFN_FILEMUSTEXIST);
        if(!startup && !(save?GetSaveFileNameW(&f):GetOpenFileNameW(&f)))return false;
        if(save)start(name);else open(startup?startup:name);
        create(owner,save,simulator);
        ShowWindow(window,SW_SHOWNOACTIVATE);return true;
    }
    void create(HWND owner,bool save,bool simulator){
        InitCommonControls();
        WNDCLASSW wc{};wc.hInstance=GetModuleHandle(nullptr);wc.lpfnWndProc=proc;
        wc.lpszClassName=L"SimRecordingPanel";wc.hCursor=LoadCursor(nullptr,IDC_ARROW);
        wc.hbrBackground=GetSysColorBrush(COLOR_BTNFACE);RegisterClassW(&wc);
        window=CreateWindowExW(WS_EX_TOOLWINDOW,wc.lpszClassName,save?L"Recording":L"Playback",
            WS_CAPTION|WS_SYSMENU|WS_POPUP,50,65,650,save?80:simulator?263:229,owner,nullptr,wc.hInstance,nullptr);
        check(window!=nullptr);SetWindowLongPtr(window,GWLP_USERDATA,LONG_PTR(this));
        auto child=[&](const wchar_t *cls,const wchar_t *text,int x,int y,int width,int id){
            auto c=CreateWindowW(cls,text,WS_VISIBLE|WS_CHILD,x,y,width,26,window,HMENU(INT_PTR(id)),wc.hInstance,nullptr);
            SendMessage(c,WM_SETFONT,WPARAM(GetStockObject(DEFAULT_GUI_FONT)),TRUE);return c;
        };
        label=child(L"STATIC",L"",12,12,530,0);
        child(L"BUTTON",save?L"Stop && save":L"Close",545,6,88,99);
        if(!save){
            slider=child(TRACKBAR_CLASSW,L"",6,36,627,0);
            SendMessage(slider,TBM_SETRANGEMAX,TRUE,100000);
            const wchar_t *buttons[]={L"Start",L"-8x",L"-4x",L"-2x",L"-1x",L"< Step",L"Pause",L"Step >",L"0.25x",L"Play",L"2x",L"4x",L"8x",L"End"};
            for(int i=0;i<14;i++)child(L"BUTTON",buttons[i],6+i*45,68,44,i+1);
            seconds=CreateWindowW(L"EDIT",L"0",WS_VISIBLE|WS_CHILD|WS_BORDER|ES_AUTOHSCROLL,8,103,73,23,
                window,nullptr,wc.hInstance,nullptr);
            child(L"BUTTON",L"Go (s)",83,101,55,15);
            child(L"BUTTON",L"Set In",147,101,56,16);
            child(L"BUTTON",L"Set Out",205,101,56,17);
            loopButton=child(L"BUTTON",L"Loop off",263,101,70,18);
            child(L"BUTTON",L"Next observer",352,101,96,19);
            child(L"BUTTON",L"Next target",450,101,88,20);
            child(L"BUTTON",L"Clear marks",542,101,89,21);
            detail=child(L"STATIC",L"",9,137,620,0);
            child(L"BUTTON",L"< Event",7,163,61,22);
            child(L"BUTTON",L"Event >",69,163,61,23);
            landing=child(L"STATIC",L"",139,169,492,0);
            first=frame.player<0?0:frame.player;
            second=first?0:1;
        }
        if(simulator && !save){
            child(L"BUTTON",L"Free view",7,195,83,24);
            child(L"BUTTON",L"Pilot view",92,195,82,25);
            child(L"BUTTON",L"Add cut",176,195,77,26);
            child(L"BUTTON",L"Play cuts",255,195,82,27);
            child(L"BUTTON",L"Clear cuts",339,195,82,28);
            child(L"STATIC",L"Ctrl+Shift+F3 hides/shows panel",430,201,202,0);
        }
    }
    void update(double dt,pilot::Scene *scene=nullptr,double light=0){
        if(command==99)stop=true;
        if(active() && !stop){
            if(target>=0){seek(target);target=-1;}
            else if(command){
                constexpr double rates[]={0,0,-8,-4,-2,-1,0,0,0,.25,1,2,4,8,0};
                if(command>=1 && command<=14)rate=rates[command];
                if(command==24)direction=0;
                if(command==25)direction=1;
                if(command==26 && scene){cuts[cursor].take(*scene,light);direction=0;}
                if(command==27 && !cuts.empty())direction=2;
                if(command==28){cuts.clear();direction=0;}
                if(command>=24 && command<=28){
                    auto title=string("Playback  /  ")+(direction==1?"Pilot":direction==2?"Cuts":"Free")+"  /  "+to_string(cuts.size())+" cuts";
                    SetWindowTextA(window,title.c_str());
                }
                if(command==22 || command==23){
                    rate=0;
                    auto it=command==22?lower_bound(events.begin(),events.end(),current):upper_bound(events.begin(),events.end(),current);
                    if(command==22 && it!=events.begin())seek(index[*prev(it)].time);
                    if(command==23 && it!=events.end())seek(index[*it].time);
                }
                if(command==15){
                    char input[40];GetWindowTextA(seconds,input,sizeof input);
                    char *end=nullptr;double t=strtod(input,&end);
                    if(end!=input && !*end && isfinite(t)){rate=0;seek(t);}
                }
                if(command==16 && cursor<markOut)markIn=cursor;
                if(command==17 && cursor>markIn)markOut=cursor;
                if(command==18)loop=!loop;
                if(command==19 || command==20){
                    int &selected=command==19?first:second;
                    int count=int(frame.units.size());
                    if(count>1){
                        selected=(selected+1)%count;
                        if(first==second){
                            if(count==2){if(command==19)second=1-first;else first=1-second;}
                            else selected=(selected+1)%count;
                        }
                    }
                }
                if(command==21){loop=false;markIn=0;markOut=index.back().time;}
                SetWindowTextA(loopButton,loop?"Loop on":"Loop off");
                if(command==1)seek(0);
                if(command==14)seek(index.back().time);
                if(command==6 || command==8)seek(index[clamp(int(current)+(command==6?-1:1),0,int(index.size())-1)].time);
            }else tick(dt);
            analysis();
            if(!drag)SendMessage(slider,TBM_SETPOS,TRUE,LPARAM(100000*cursor/max(1e-9,index.back().time)));
        }
        command=0;
        char text[160];
        if(active())sprintf_s(text,"%.3f / %.3f s     %+.2fx     Sample %zu / %zu     In %.2f     Out %.2f",cursor,index.back().time,rate,current+1,index.size(),markIn,markOut);
        else sprintf_s(text,"REC     %.2f s     %zu vehicles     %.1f MiB",frame.time,frame.units.size(),double(writer.written.load())/1048576);
        SetWindowTextA(label,text);
    }
    void finish(){
        cuts.clear();direction=0;
        if(window)DestroyWindow(window);
        window=slider=label=nullptr;stop=drag=false;command=0;target=-1;
        close();bool failed=writer.failed.exchange(false);
        if(failed)MessageBoxA(nullptr,"The recording could not be finalized.","Recording",MB_ICONWARNING);
    }
};
} // namespace recording
