#pragma once
#include <xaudio2.h>
#include <deque>
#include <thread>
#include <mutex>
#include <atomic>
#pragma comment(lib,"xaudio2.lib")

namespace simsound {
using namespace std;
using namespace dyn;
namespace fs=std::filesystem;
constexpr int rate=48000, block=480;
inline double sat(double x){return clamp(x,0.,1.);}

struct Clip {
    vector<float> data;
    double hz=0;
    bool read(fs::path file){
        ifstream f(file,ios::binary|ios::ate);
        auto size=f.tellg();
        if(size<44||size>64000000)return false;
        vector<unsigned char> b(size_t(size),0);
        f.seekg(0);
        if(!f.read((char*)b.data(),size))return false;
        auto word=[&](size_t i){return unsigned(b[i])+256u*b[i+1];};
        unsigned ch=0,width=0;
        for(size_t i=12;i+8<=b.size();){
            unsigned n=word(i+4)+(word(i+6)<<16);
            auto id=string((char*)b.data()+i,4);
            i+=8;
            if(n>b.size()-i)return false;
            if(id=="fmt "&&n>=16){
                if(word(i)!=1)return false;
                ch=word(i+2);hz=word(i+4)+(word(i+6)<<16);
                unsigned bits=word(i+14);
                if(bits!=8&&bits!=16)return false;
                width=bits/8;
            }
            if(id=="data"&&ch&&ch<=2&&width&&hz>=4000&&hz<=192000){
                double sum=0;
                for(size_t k=i;k+ch*width<=i+n;){
                    double x=0;
                    for(unsigned j=0;j<ch;j++,k+=width)
                        x+=width==1?(int(b[k])-128)/128.:int16_t(word(k))/32768.;
                    data.push_back(float(x/ch));sum+=x/ch;
                }
                if(data.size()<128)return false;
                double mean=sum/data.size(),power=0;
                for(auto &x:data){x-=float(mean);power+=x*x;}
                double scale=min(6.,.18/sqrt(power/data.size()+1e-9));
                for(auto &x:data)x*=float(scale);
                // Crossfade the loop seam, leaving the attack intact.
                size_t fade=min(data.size()/8,size_t(hz*.012));
                for(size_t j=0;j<fade;j++){
                    auto &x=data[data.size()-fade+j];
                    x=lerp(x,data[j],float(j)/fade);
                }
                return true;
            }
            i+=n+(n&1);
        }
        return false;
    }
    double sample(double &cursor,double pitch)const{
        size_t i=size_t(cursor);
        double x=lerp(data[i],data[min(i+1,data.size()-1)],cursor-i);
        cursor+=hz/rate*clamp(pitch,.03,6.);
        if(cursor>=data.size())cursor-=data.size()-min(data.size()/8,size_t(hz*.012));
        return x;
    }
};

struct MotorState {double rpm=0,norm=0,power=0,burn=0;};
struct State {
    array<MotorState,4> motors{};
    size_t count=0;
    double spin=0,slide=0,skid=0,scrub=0,gravel=0;
    double airspeed=0,torque=0,overrun=0;
    bool fuelCut=false;
    double rpm=0,norm=0,power=0,burn=0,wind=0,roll=0,slip=0,compression=0,
           gear=0,water=0,wet=0,starter=0,blade=0,load=0,shift=0,gas=1;
    bool jet=false,rotor=false,marine=false,firing=true;
};
enum Source {Motor,Throttle,Burn,Wind,Rolling,Starter,FieldIdle,FieldDry,FieldBurn,R44Engine,V8Idle,V8Intake,V8Pull,V8Rev,V8C5};
struct Layer {
    int motor=-1;
    Clip clip;
    Source source=Motor;
    bool inside=false;
    double low=0,high=1,p0=1,p1=1,g0=0,g1=1;
};
struct V8Mix {
    double idle=1,resonance=1,combustion=1,intake=1,exhaust=1;
    void read(){
        ifstream file("sounds/Corvette/mix.txt");
        string name;double gain;
        while(file>>name>>gain){
            gain=clamp(gain,0.,2.);
            if(name=="idle")idle=gain;
            if(name=="resonance")resonance=gain;
            if(name=="combustion")combustion=gain;
            if(name=="intake")intake=gain;
            if(name=="exhaust")exhaust=gain;
        }
    }
};
struct Bank {
    V8Mix gains;
    Clip spinClip,slideClip;
    array<Clip,3> dieselBands;
    int dieselIdle=-1;
    void loadTires(){
        spinClip.read("sounds/Tires/spin.wav");
        slideClip.read("sounds/Tires/slide.wav");
    }
    vector<Layer> layers;
    bool wind=false,motor=false;
    bool sport=false,diesel=false,electric=false;
    bool roadSix()const{return sport||diesel;}
    bool field=false,r44=false,corvette=false,v8=false;
    int nextMotor=0;
    double exponent=.2,insulation=.5;
    double seal(double opening)const{
        return 1-pow(sat(opening),exponent);
    }
    void scan(const pilot::Element &node,fs::path dir,int motor=-1){
        if(node.tag=="XMLParasiteBody"&&node.attr("Name")=="Canopy"&&
           node.child("SuppressCockpitInsulation").text=="true")
            exponent=clamp(atof(node.child("InsulationSuppressExponent").text.c_str()),.01,5.);
        if(node.tag=="XMLOperatorPosition"&&!node.child("InsulationFactor").text.empty())
            insulation=sat(atof(node.child("InsulationFactor").text.c_str()));
        if(node.tag=="XMLMotor")motor=nextMotor++;
        auto name=node.child("SoundFile").text;
        if(!name.empty()){
            auto src=node.child("SoundSource").text;
            Layer l;l.motor=motor;
            l.source=node.tag=="WindSound"?Wind:src=="Throttle"?Throttle:src=="Afterburner"?Burn:
                src=="StarterSequence"||name=="starter_loop.wav"?Starter:src=="RPM"?Motor:Rolling;
            l.inside=name=="engine-int.wav";
            auto get=[&](string key,double fallback){
                auto v=node.child(key).text;
                return v.empty()?fallback:atof(v.c_str());
            };
            l.low=get("LowSpeed",0);l.high=get("HiSpeed",1);
            l.p0=get("LowFreq",1);l.p1=get("HiFreq",1);
            l.g0=get("LowVol",0);l.g1=get("HiVol",1);
            if(l.source==Wind||l.source==Rolling){
                l.low=get("LowVelocity",0);l.high=get("HighVelocity",800);
                l.p0=get("LowFrequency",.5);l.p1=get("HighFrequency",1.4);
                l.g0=get("LowVolume",0);l.g1=get("HighVolume",1);
            }
            if(l.clip.read(dir/name)){
                wind|=l.source==Wind;this->motor|=l.source==Motor;
                layers.push_back(move(l));
            }
        }
        for(auto &child:node.children)scan(child,dir,motor);
    }
    void load(string id){
        try{
            auto model=id.substr(0,id.find_first_of("/\\"));
            sport=!_stricmp(model.c_str(),"Bavaria");
            diesel=!_stricmp(model.c_str(),"ArmoredCar");
            if(!_stricmp(model.c_str(),"Corvette")){
                corvette=true;gains.read();
                for(auto src:{V8Idle,V8Intake,V8Pull}){
                    Layer l;l.source=src;l.g0=l.g1=1;
                    auto file=src==V8Idle?"idle.wav":src==V8Intake?"intake.wav":"pull.wav";
                    if(l.clip.read(fs::path("sounds/Corvette")/file))layers.push_back(move(l));
                }
                v8=layers.size()==3;
                if(!v8)layers.clear();
                else{
                    Layer l;l.source=V8Rev;l.g0=l.g1=1;
                    if(l.clip.read("sounds/Corvette/rev.wav"))layers.push_back(move(l));
                    Layer c;c.source=V8C5;c.g0=c.g1=1;
                    if(c.clip.read("sounds/Corvette/c5.wav"))layers.push_back(move(c));
                }
            }
            if(!_stricmp(model.c_str(),"R44")){
                r44=true;
                Layer l;l.source=R44Engine;l.g0=l.g1=1;
                if(l.clip.read("sounds/R44/piston.wav"))layers.push_back(move(l));
            }
            if(model=="F14B"||model=="F15D"||model=="F16"){
                vector<Layer> recordings;
                for(auto src:{FieldIdle,FieldDry,FieldBurn}){
                    Layer l;l.source=src;l.g0=l.g1=1;
                    auto name=src==FieldIdle?"idle.wav":src==FieldDry?"dry.wav":"burn.wav";
                    if(l.clip.read(fs::path("sounds/F110")/name))recordings.push_back(move(l));
                }
                if(recordings.size()==3){layers=move(recordings);field=true;}
            }
            auto p=fs::path("vehicles")/id;
            if(fs::is_directory(p)){
                auto files=fleet::definitions(p);
                if(files.empty())return;
                p=files.front();
            }
            auto xml=pilot::Element::read(p);
            for(auto &m:xml.child("Motors").child("Motors").children)
                if(m.attr("Type")=="ElectricMotor"){electric=true;diesel=false;}
            scan(xml,p.parent_path());
            if(diesel){
                // Reuse the original engine.wav decoded from the vehicle definition.
                for(size_t i=0;i<layers.size();++i)
                    if(layers[i].source==Motor){dieselIdle=int(i);break;}
                dieselBands[0].read("sounds/ArmoredCar/low.wav");
                dieselBands[1].read("sounds/ArmoredCar/mid.wav");
                dieselBands[2].read("sounds/ArmoredCar/high.wav");
            }
        }catch(const exception &e){cerr<<"Audio "<<id<<" "<<e.what()<<endl;}
    }
};
// Use the same normalized contact demand as the tire solver. A value
// of one is the traction limit. Do not gate burnouts on vehicle speed.
inline void tireContact(State &x,const Wheel &w,double staticLoad){
    if(w.load<=0||w.radius<=0)return;
    double longitudinal=abs(w.longSlip), lateral=abs(w.sideSlip);
    double raw=hypot(1.55*longitudinal,1.35*lateral);
    double demand=w.utilization>0?w.utilization:raw;
    if(demand<.35)return;
    double motion=sat(max(w.groundSpeed,abs(w.rate*w.radius))/2.);
    double load=sqrt(sat(w.load/max(1.,staticLoad)));
    double strength=load*motion;
    if(w.surface!=Surface::Pavement&&w.surface!=Surface::Rock){
        x.gravel=max(x.gravel,strength*sat(demand*.6)*(w.surface==Surface::Ice?.12:.85));
        return;
    }
    double scrub=sat((demand-.35)/.65);
    double limit=sat((demand-.60)/.42);
    double squeal=strength*limit*limit*(3-2*limit)*(.65+.35*sat(w.slipSpeed/5));
    x.scrub=max(x.scrub,strength*scrub);
    double along=squeal*1.55*longitudinal/max(1.e-8,raw);
    if(w.driven&&w.longSlip>0)x.spin=max(x.spin,along);
    else x.skid=max(x.skid,along);
    x.slide=max(x.slide,squeal*1.35*lateral/max(1.e-8,raw));
}
State capture(fleet::Session &s){
    State x;
    auto &v=s.vehicle;
    auto &b=v.body;
    auto env=s.environment();
    auto a=env.atmosphere();
    x.gas=sqrt(sat(a.density/1.225));
    x.airspeed=(b.velocity-env.wind).length()*x.gas;
    x.wind=sat(x.airspeed/220);
    x.rpm=abs(v.rpm);x.norm=sat(x.rpm/6000);x.power=sat(v.spool);
    x.jet=v.spec.engine==Engine::Turbojet||v.spec.engine==Engine::Turbofan;
    x.rotor=v.spec.kind==Kind::Rotor;
    x.shift=v.gear;
    if(s.rig){
        auto &r=*s.rig;
        x.gear=r.amount(r.gearName);
        x.jet=r.hasJets;
        if(!r.engines.empty()){
            auto &e=r.engines.front();
            x.rpm=abs(e.rpm);x.norm=sat(x.rpm/max(1.,e.maxRPM));
            x.power=sat(e.throttle);
            if(e.watts>0){
                x.marine=true;
                x.power=sat(e.spool);
                x.load=sat(e.force*max(1.,b.velocity.length())/e.watts);
            }
            for(auto &motor:r.engines){
                if(x.count<x.motors.size())x.motors[x.count++]={abs(motor.rpm),
                    sat(abs(motor.rpm)/max(1.,motor.maxRPM)),sat(motor.throttle),motor.burner};
                x.burn=max(x.burn,motor.burner);
                x.rpm=max(x.rpm,abs(motor.rpm));
            }
        }
        if(r.car.active()&&r.car.motor<r.engines.size()){
            auto &motor=r.engines[r.car.motor];
            x.rpm=abs(motor.rpm);
            x.power=sat(motor.controlled?motor.throttle:s.u.rightToe);
            x.firing=r.car.running;x.starter=r.car.starterEngaged;
            x.fuelCut=r.car.fuelCut;
            x.torque=sat(r.car.combustionNm/max(1.,r.car.peak));
            x.overrun=sat(-r.car.transmittedNm/max(1.,r.car.loss+r.car.pumpingNm));
        }
        if(!r.heli.hubs.empty()){
            auto &h=r.heli.hubs.front();
            x.count=0;x.rotor=true;x.starter=r.heli.starter;
            x.firing=r.heli.running;x.power=sat(r.heli.throttle);
            x.rpm=r.heli.rpm;x.norm=sat(x.rpm/max(1.,r.heli.target));
            x.blade=abs(x.rpm*h.ratio*h.blades/60);
            x.load=sat(h.load.force.length()/max(1.,b.mass*12));
        }
    }
    if(s.model.raceta){
        x.jet=true;
        x.power=max(s.wash,v.spool);
        x.norm=.14+.86*sqrt(x.power);
        x.rpm=x.norm*6000;
        x.burn=v.spool;
        x.count=0;
    }
    if(x.rotor&&!x.blade)x.blade=x.norm*14;
    for(auto &w:v.spec.wheels)if(w.load>0){
        x.roll=max(x.roll,sat(abs(w.groundSpeed)/45));
        if(v.manualCar||v.spec.kind==Kind::Car)tireContact(x,w,b.mass*9.81/v.spec.wheels.size());
        else x.slip=max(x.slip,sat((w.slipSpeed-1)/9));
        x.compression=max(x.compression,w.compression);
    }
    x.wet=sat(s.immersion);
    x.water=sat(x.wet*8)*sat(b.velocity.length()/15);
    return x;
}

struct Emission {
    double time,c;
    V pos,velocity,forward;
    State x;
};
struct Target {
    State x;
    shared_ptr<Bank> bank;
    double gain=0,pan=0,doppler=1,rear=.5,filter=.9;
    bool cabin=false;
    double seal=1;
    void insulate(const Bank &listener,double opening){
        seal=listener.seal(opening);
        // Keep a structure-borne path even at the Corvette's full insulation setting.
        gain*=1-listener.insulation*seal*(listener.corvette?.52:listener.sport?.49:listener.electric?.5:listener.diesel?.60:1.);
        double closedFilter=listener.diesel?lerp(.92,.13,listener.insulation):.13;
        filter=lerp(cabin?.92:filter,cabin?closedFilter:min(closedFilter,filter),seal);
    }
    unsigned boom=0;
};
struct Track {
    deque<Emission> history;
    unsigned booms=0;
    bool arrived=false;
    double lastShock=-100;
    Target hear(Emission e,V listener,V velocity,V right,bool cabin){
        if(history.empty()||e.time-history.back().time>=.009)history.push_back(e);
        while(history.front().time<e.time-48)history.pop_front();
        Target t;
        t.boom=booms;
        // Find newest wavefront to have reached the listener, including
        // overtaking shocks. Evaluate past source positions against today's ear.
        auto it=history.rbegin();
        if(!cabin){
            for(;it!=history.rend();++it){
                V d=it->pos-listener;
                double r=(e.time-it->time)*it->c;
                if(d.dot(d)<=r*r)break;
            }
            if(it==history.rend()){arrived=false;return t;}
        }
        auto &s=cabin?e:*it;
        V ray=s.pos-listener;
        double distance=ray.length();
        V dir=ray.unit();
        if(!arrived&&!cabin&&(velocity-s.velocity).length()>s.c*.5&&s.velocity.length()>s.c&&distance>15&&e.time-lastShock>2){
            t.boom=++booms;lastShock=e.time;
        }
        arrived=true;
        t.x=s.x;t.cabin=cabin;
        t.gain=cabin?.85:s.x.gas*pow(24/(24+distance),.72);
        t.pan=cabin?0:clamp(dir.dot(right),-1.,1.);
        t.rear=.5+.5*dir.dot(s.forward);
        t.filter=cabin?.18:.92/(1+distance/350);
        if(!cabin&&(velocity-s.velocity).length()>2)t.doppler=clamp((s.c+velocity.dot(dir))/max(1.,s.c+s.velocity.dot(dir)),.42,2.5);
        return t;
    }
};
struct Loop {double position=0,level=0,pitch=1;};
inline double v8Blend(double rpm,double start,double end){
    double u=sat((rpm-start)/(end-start));
    return u*u*(3-2*u);
}
struct Voice {
    shared_ptr<Bank> bank;
    vector<Loop> loops;
    double left=0,right=0,low=0,noise=0,bass=0,phase=0,blade=0,tire=0,
           hit=0,hydraulic=0,splash=0,ignite=0,shock=5,roar=0;
    double spinLevel=0,slideLevel=0,skidLevel=0,scrubLevel=0,grit=0;
    double spinPos=0,slidePos=0,slidePitch=1;
    double cutoff=.9,deep=0,rumble=0,crackle=0;
    double coast=0,fireLevel=1,boost=0,whistle=0,mechanical=0,engineLoad=0;
    array<double,4> dieselPos{};
    double cycle=0,rev=0,combustion=0,crank=0,whir=0,gas=0;
    State prev;
    unsigned serial=0,seed=917;
    bool first=true;
    void render(const Target &t,float *dst){
        auto &x=t.x;
        if(bank!=t.bank){auto rng=seed;*this=Voice{};seed=rng;bank=t.bank;loops.assign(bank->layers.size(),{});}
        if(first){prev=x;first=false;rev=x.rpm;gas=x.power;}
        if(!t.gain&&left+right<1e-6){prev=x;return;}
        if(serial!=t.boom){serial=t.boom;shock=0;}
        hit=max(hit,sat((x.compression-prev.compression-.004)*18));
        if(prev.shift!=x.shift)hit=max(hit,.35);
        if(abs(prev.gear-x.gear)>.0001)hydraulic=1;
        if(prev.burn<=0&&x.burn>0)ignite=1;
        splash=max(splash,sat((x.wet-prev.wet)*15));
        double running=sat(x.rpm/150),load=.36+.64*x.power;
        double stereoL=t.gain*sqrt(.5-.48*t.pan),stereoR=t.gain*sqrt(.5+.48*t.pan);
        float mono[block]{};
        double closed=t.cabin?t.seal:0;
        // Broad aft lobe, strongest slightly off the exhaust axis.
        double aft=t.rear*t.rear;
        double lobe=exp(-110*(t.rear-.91)*(t.rear-.91));
        double exhaust=lerp(.18+1.5*aft+.55*lobe,.28,closed);
        double drive=running*(.18+1.45*x.power+1.35*x.burn)*exhaust;
        // Preserve burner headroom while bringing up dry thrust aft.
        drive*=1+(1-closed)*(.95-.72*x.burn)*(.45*t.rear+.55*aft);
        for(size_t k=0;k<loops.size();k++){
            auto &l=bank->layers[k];auto &p=loops[k];
            if((bank->electric||bank->roadSix())&&(l.source==Motor||l.source==Throttle||l.source==Starter))continue;
            MotorState m{x.rpm,x.norm,x.power,x.burn};
            if(l.motor>=0&&size_t(l.motor)<x.count)m=x.motors[l.motor];
            double input=l.high>2?m.rpm:m.norm;
            double weight=sat(m.rpm/150)*(l.inside?lerp(.13,1.,closed):lerp(1.,.35,closed));
            double fieldPitch=1;
            switch(l.source){
                case V8Idle:case V8Rev:case V8Intake:case V8Pull:case V8C5:{
                    auto &gain=bank->gains;
                    double smooth=v8Blend(x.rpm,950,1400);
                    double speed=sat((x.rpm-900)/5100);
                    weight=x.firing?sat(x.rpm/500):0;
                    if(l.source==V8Idle){
                        fieldPitch=x.rpm/900;
                        weight*=gain.idle*(1-smooth)*.70*(.8+.35*t.rear);
                    }else if(l.source==V8Rev){
                        // A steady driving note behind the lower exhaust orders.
                        fieldPitch=x.rpm/1800;
                        weight*=gain.resonance*(.26+.45*smooth)*(1-.62*speed);
                    }else if(l.source==V8C5){
                        fieldPitch=x.rpm/3000;
                        weight*=(x.fuelCut?0.:1.)*gain.combustion*smooth*(.48+.37*speed);
                    }else if(l.source==V8Intake){
                        fieldPitch=x.rpm/1200;
                        weight*=(x.fuelCut?0.:1.)*gain.intake*(.13+.93*sat(x.power))*(.35+.65*smooth)*(1.17-.46*t.rear);
                    }else{
                        fieldPitch=x.rpm/2250;
                        weight*=gain.exhaust*sqrt(sat(x.torque))*(.24+1.19*speed)*lerp(.58+.75*t.rear,1.,closed);
                    }
                    // Recorded revs contain changing pitch and amplitude even at fixed playback speed.
                    // Keep their grain but let the crank-synchronous layers carry the sustained note.
                    weight*=1-.89*v8Blend(x.rpm,2450,4400);
                    break;
                }
                case R44Engine:
                    // The legacy governor uses 1632 shaft RPM. Match the
                    // recorded running speed there and follow live RPM.
                    fieldPitch=clamp(x.rpm/1632.,.28,1.35);
                    weight=x.firing?sat((x.rpm-650)/800)*(.24+.21*x.power+.12*x.load)
                        *lerp(.92+.20*t.rear,.86,closed):0;
                    break;
                case FieldIdle:case FieldDry:case FieldBurn:{
                    // One shared field bed. Individual engine loops retain RPM detail.
                    double speed=x.norm,burn=x.burn;
                    if(x.count){
                        speed=burn=0;
                        for(size_t j=0;j<x.count;j++){
                            speed+=x.motors[j].norm/x.count;
                            burn+=sat(x.motors[j].burn)/x.count;
                        }
                    }
                    double high=sat((speed-.27)/.65);
                    high=high*high*(3-2*high);
                    weight*=.37+1.15*aft+.32*lobe;
                    if(l.source==FieldIdle){
                        weight*=.52*sqrt(1-high);fieldPitch=.96+.23*speed;
                    }else if(l.source==FieldDry){
                        weight*=.93*sqrt(high*(1-sat(burn)));fieldPitch=.84+.16*speed;
                    }else weight*=1.25*sqrt(sat(burn));
                    break;
                }
                case Motor: weight*=x.jet?1.02-.71*t.rear:.36+.64*m.power;break;
                case Throttle:input=m.power;break;
                case Burn:input=m.burn;weight=lerp(.35+1.1*aft,.42,closed);break;
                case Starter:input=x.rpm;weight=x.starter;
                    if(x.jet)weight=m.rpm>0&&m.rpm<850?sat(1-m.rpm/850):0;
                    break;
                case Wind:input=x.airspeed/.3048;weight=sat(x.wind*3)*(t.cabin?.85:.33);break;
                case Rolling:input=x.airspeed/.3048;weight=1-x.gear;break;
            }
            if(bank->r44){
                if(l.source==Starter)continue; // replace slowed starter loop with continuous whir
                if(l.source==Motor)weight*=.46*sat((x.norm-.45)/.55);
            }
            if(bank->v8&&l.source==Motor)continue; // legacy duplicate loops are fallback only
            if(bank->field&&(l.source==Motor||l.source==Burn))
                weight*=lerp(l.source==Motor?.67:.48,1.,closed);
            double u=sat((input-l.low)/max(.00001,l.high-l.low));
            double g=weight*clamp(lerp(l.g0,l.g1,u),0.,1.);
            double pitch=lerp(l.p0,l.p1,u)*t.doppler*fieldPitch;
            if(l.motor>0)pitch*=1+.002*l.motor;
            if(g==0&&p.level<.0001){p.position=0;continue;}
            for(auto &sample:mono){
                p.level+=(g-p.level)*.0015;
                p.pitch+=(pitch-p.pitch)*.001;
                sample+=float(l.clip.sample(p.position,p.pitch)*p.level);
            }
        }
        prev=x;
        for(int i=0;i<block;i++){
            seed=1664525*seed+1013904223;
            double white=(seed>>8)/8388608.-1;
            noise+=.14*(white-noise);bass+=.023*(noise-bass);
            double step=t.doppler/rate;
            phase+=step*min(1700.,x.marine?x.norm*62:x.rpm*(x.jet?1.:x.rotor?3.:4.)/60);
            phase-=floor(phase);
            blade+=step*x.blade;blade-=floor(blade);
            tire+=step*(730+240*x.slip+120*noise);tire-=floor(tire);
            double motor=sin(2*pi*phase),pulse=pow(1-blade,6);
            double y=mono[i];
            if(x.jet){
                roar+=.002*(drive-roar);
                // Broad turbulent noise, with sub-bass removed and short
                // asymmetric pressure peaks at high thrust.
                rumble+=.026*t.doppler*(bass-rumble);
                deep+=.005*t.doppler*(rumble-deep);
                crackle*=.84;
                if(white>.986)crackle+=(white-.986)*37;
                y+=roar*(1.55*(rumble-deep)+.55*bass+(bank->field?.12:.22)*noise+
                    (.13*x.power+.3*x.burn)*(crackle-.0115))+.023*motor*running;
            }else{
                if(bank->r44||bank->v8||bank->roadSix()){
                    // A complete four-stroke cycle takes two crank revolutions.
                    // The R44 model reports shaft RPM, not Lycoming crank RPM.
                    rev+=(bank->r44?.0015:.00065)*(x.rpm-rev);
                    engineLoad+=.00055*(sat(x.torque)-engineLoad);
                    gas+=.001*(sat(x.power)-gas);
                    combustion+=.001*(double(x.firing&&x.rpm>0)-combustion);
                    double rpm=bank->r44?rev*2718./1632.:rev;
                    cycle+=step*rpm/120;
                    cycle-=floor(cycle);
                    double a=2*pi*cycle;
                    if(bank->r44){
                        crank+=.001*(x.starter-crank);
                        whir+=step*(155+390*sat(rev/400));whir-=floor(whir);
                        y+=crank*(.052*sin(2*pi*whir)+.018*sin(4*pi*whir)+.20*noise+.38*bass)
                            *(.82+.18*cos(6*a));
                        // Six exhaust events, rounded pressure rise, uneven cylinder levels.
                        double beat=6*a+.035*sin(a);
                        double firing=sin(beat)+.64*sin(2*beat-.4)+.41*sin(3*beat-.8)
                            +.26*sin(4*beat-1.2)+.17*sin(5*beat-1.6);
                        double strength=combustion*(.155+.095*gas+.036*x.load)*(1+.06*sin(2*a)+.07*bass);
                        y+=strength*((.93+.09*cos(3*a)+.065*sin(a)+.21*noise)*firing
                            +.31*sin(3*a)+.58*noise*(1+.6*sin(beat)));
                        // No hard edge at blade phase wrap, including during coast-down.
                        double wave=.5-.5*cos(2*pi*blade);
                        y+=sat((x.norm-.35)/.65)*(.13+.35*x.load)
                            *(wave*wave*wave-.3125)*(.5+noise);
                    }else if(bank->roadSix()){
                        // Six firing events per two revolutions. Keep valve, intake and
                        // exhaust orders on one shaft through shifts and fuel cut.
                        bool truck=bank->diesel;
                        double speed=sat(rev/(truck?2900.:6500.));
                        double fire=6*a;
                        double aftGain=lerp(.78+.43*t.rear,1.,closed);
                        fireLevel+=.0008*((x.fuelCut?0.:1.)-fireLevel);
                        coast+=.0006*(x.overrun-coast);
                        double effort=engineLoad*fireLevel;
                        double tone=sin(fire)+.38*sin(2*fire-.45)+.19*sin(3*fire-.8);
                        double exhaustNote=.43*sin(2*a+.2)+.25*sin(3*a)+tone;
                        double engine=0;
                        if(truck){
                            // A narrow injection pulse over broad exhaust and fan noise.
                            double pulse=pow(.5+.5*cos(fire),12)-.16118;
                            mechanical+=.32*(white-mechanical);
                            double knock=pulse*(.45*sin(11*fire)+.35*sin(17*fire+.4)+mechanical);
                            double target=effort*sat(speed*2);
                            boost+=(target-boost)*(target>boost?.00007:.000035);
                            whistle+=step*(410+1050*speed+610*boost);whistle-=floor(whistle);
                            engine=aftGain*(.135+.18*effort+.057*coast)*(exhaustNote+.64*sin(4*a)+.37*bass)
                                +fireLevel*(.27+.19*effort)*knock
                                +boost*(.026*sin(2*pi*whistle)+.19*(noise-bass))
                                +(.045+.17*speed)*noise;
                            if(bank->dieselIdle>=0){
                                // Preserve gearbox and mechanical texture without racing the idle loop.
                                double rpm=clamp(rev,450.,3050.);
                                double mid=v8Blend(rpm,950,1575),high=v8Blend(rpm,1725,2475);
                                double original=bank->layers[bank->dieselIdle].clip.sample(
                                    dieselPos[0],t.doppler*(1+.000245*(rpm-600)));
                                double recorded=original*(.94-.43*mid-.18*high);
                                // Align the stabilized orders to three firings per crank revolution.
                                double weights[]={sqrt(1-mid)*v8Blend(rpm,600,1030),
                                    sqrt(mid*(1-high)),sqrt(high)};
                                constexpr double centers[]={40,85.3,143};
                                double bed=0,present=0;
                                for(int j=0;j<3;++j){
                                    const auto &clip=bank->dieselBands[j];
                                    if(clip.data.empty()||weights[j]==0)continue;
                                    bed+=weights[j]*clip.sample(dieselPos[j+1],
                                        t.doppler*rpm/(20*centers[j]));
                                    present+=weights[j]*weights[j];
                                }
                                recorded+=bed*aftGain*(.63+.79*effort+.14*coast);
                                engine=recorded+engine*(.47-.26*present)
                                    +boost*(.094*(noise-bass)+.009*sin(2*pi*whistle))
                                    +.055*speed*noise;
                                // Restore the rise in acoustic power lost by normalizing each recording.
                                double rise=v8Blend(rpm,650,2900);
                                engine*=.95+rise*(.86+.46*effort)+.20*v8Blend(rpm,1800,2550);
                            }
                        }else{
                            double intake=(.04+.19*gas)*(.4+.6*speed)*(1.22-.55*t.rear);
                            engine=aftGain*(.117+.106*effort+.034*coast)*
                                (exhaustNote+.23*sin(4*a)+.32*bass)
                                +intake*(.51*sin(3*fire+.3)+.21*sin(5*fire)+.58*noise)
                                +fireLevel*(.035+.058*speed)*sin(2*fire+.7)
                                +(.019+.067*coast)*noise;
                        }
                        y+=engine*combustion*sat(rev/350);
                        crank+=.002*(double(x.starter)-crank);
                        whir+=step*((truck?83.:145.)+.32*rev);whir-=floor(whir);
                        y+=crank*(.068*sin(2*pi*whir)+.053*sin(6*pi*whir)+.15*noise);
                    }else{
                        auto &gain=bank->gains;
                        double speed=sat((rev-900)/5100);
                        // Crossfade between engine orders to keep exhaust energy
                        // in the bass range as the firing frequency climbs.
                        double low=v8Blend(rev,1450,2800);
                        double high=v8Blend(rev,3200,5100);
                        double body=(.77-.57*low)*sin(8*a)+(.42+.65*low-.72*high)*sin(4*a+.4)
                            +(.48+.58*high)*sin(2*a)+.17*sin(3*a+.25);
                        coast+=.0008*(x.overrun-coast);
                        fireLevel+=.001*((x.fuelCut?0.:1.)-fireLevel);
                        double steady=v8Blend(rev,2450,4400);
                        body-=steady*.15*sin(3*a+.25);
                        double resonance=(.151+.079*speed)*(body+.54*bass)*(1-.14*steady);
                        // Uniformly spaced firing, no simulated idle misfire above 1400 RPM.
                        double firing=(.063+.064*speed)*(1-.23*steady)*(.91*sin(8*a)+.52*sin(16*a-.4)
                            +.28*sin(24*a-.7)+.11*sin(32*a-.9));
                        y+=combustion*(gain.resonance*(resonance+coast*(.042*sin(12*a)+.019*sin(40*a)+.075*noise))
                            +gain.combustion*fireLevel*firing
                            +steady*(gain.exhaust*engineLoad*lerp(.74+.40*t.rear,1.,closed)*
                                  (.105*sin(4*a+.4)+.089*sin(8*a)+.12*bass)
                              +gain.intake*gas*(.066*sin(16*a-.4)+.105*(noise-bass))));
                    }
                }
                if(bank->electric){
                    rev+=.001*(x.rpm-rev);
                    whir+=step*rev/60;whir-=floor(whir);
                    gas+=.001*(x.torque-gas);
                    double shaft=2*pi*whir;
                    y+=sat(rev/500)*(.026+.05*gas)*(.7*sin(8*shaft)+.27*sin(16*shaft)+.28*noise);
                }else if(bank->v8){
                    if(x.starter)y+=.08*(sin(10*pi*phase)+noise);
                }else if(!bank->r44&&!bank->roadSix()&&(!x.rotor||x.firing))y+=running*load*(bank->motor?.052:.19)*(motor+.35*sin(4*pi*phase)+noise);
                if(x.marine)y+=running*(.3+x.load)*(bass+sat(x.wet*5)*x.power*noise*.55);
                if(x.rotor&&!bank->r44)y+=running*(.2+x.load)*(pulse-.143)*(.55+noise);
            }
            y+=noise*(bank->wind?.08:.38)*x.wind+x.roll*bass*.95;
            y+=x.slip*(.105*sin(2*pi*tire)+.25*noise);
            // Fast attack for tire chirps, longer release to bridge contact jitter.
            if(x.scrub+x.gravel+scrubLevel+grit+spinLevel+slideLevel+skidLevel>.00001){
                auto follow=[](double &level,double target){
                    level+=(target-level)*(target>level?.003:.00030);
                };
                follow(spinLevel,x.spin);follow(slideLevel,x.slide);follow(skidLevel,x.skid);
                follow(scrubLevel,x.scrub);follow(grit,x.gravel);
                double corner=max(slideLevel,skidLevel);
                double scrubNoise=noise-bass;
                double rubber=.23*scrubLevel*scrubNoise;
                if(spinLevel>.0001){
                    double pitch=(.84+.14*spinLevel+.05*x.roll)*t.doppler;
                    double sample=bank->spinClip.data.empty()?.19*sin(2*pi*tire):bank->spinClip.sample(spinPos,pitch);
                    rubber+=1.48*spinLevel*sample;
                }
                if(corner>.0001){
                    double target=.84+.16*x.roll+.20*slideLevel-.07*skidLevel;
                    slidePitch+=.001*(target-slidePitch);
                    double sample=bank->slideClip.data.empty()?.21*sin(2*pi*tire):bank->slideClip.sample(slidePos,slidePitch*t.doppler);
                    rubber+=1.48*corner*sample;
                }
                y+=rubber*(t.cabin?1.24:1.)+grit*(.45*noise+.09*white);
            }
            y+=hit*(2*bass+.4*noise)+hydraulic*(.19*noise+.036*sin(2*pi*tire));
            y+=x.water*(.35*noise+.065*white)+splash*(noise+2*bass)+ignite*2*bass;
            hit*=.99945;hydraulic*=.9997;splash*=.9998;ignite*=.99985;
            if(shock<1.5){
                for(double delay:{0.,.115})if(shock>=delay)
                    y+=4*exp(-7*(shock-delay))*(sin(2*pi*46*(shock-delay))*.55+bass);
                shock+=1./rate;
            }
            cutoff+=.002*(t.filter-cutoff);
            low+=cutoff*(y-low);
            left+=.002*(stereoL-left);right+=.002*(stereoR-right);
            dst[2*i]+=float(low*left);dst[2*i+1]+=float(low*right);
        }
    }
};

struct Mixer {
    vector<Voice> voices;
    void mix(const vector<Target>& targets,float *out,double volume){
        fill_n(out,block*2,0.f);
        auto n=voices.size();
        voices.resize(targets.size());
        for(size_t i=0;i<voices.size();i++){
            if(i>=n)voices[i].seed+=unsigned(i*7723);
            voices[i].render(targets[i],out);
        }
        for(int i=0;i<block*2;i++)out[i]=float(tanh(out[i]*volume));
    }
};
struct Output {
    atomic<bool> stop{false};
    atomic<int> status{0};
    mutex lock;
    vector<Target> targets;
    double airlock=0;
    thread worker;
    double volume=.65;
    ~Output(){stop=true;if(worker.joinable())worker.join();}
    void start(){
        worker=thread([this]{
            HRESULT hr=CoInitializeEx(nullptr,COINIT_MULTITHREADED);
            if(FAILED(hr)){status=-1;return;}
            run();
            CoUninitialize();
        });
    }
    void run(){
        Microsoft::WRL::ComPtr<IXAudio2> xa;
        IXAudio2MasteringVoice *master=nullptr;
        IXAudio2SourceVoice *voice=nullptr;
        WAVEFORMATEX fmt{WAVE_FORMAT_IEEE_FLOAT,2,rate,rate*8,8,32,0};
        if(FAILED(XAudio2Create(xa.GetAddressOf()))||FAILED(xa->CreateMasteringVoice(&master))||
           FAILED(xa->CreateSourceVoice(&voice,&fmt))||FAILED(voice->Start())){
            cerr<<"Sim2027 audio device unavailable"<<endl;status=-1;return;
        }
        Mixer mixer;
        float buffers[4][block*2]{};
        unsigned index=0;
        vector<Target> local;
        unsigned seed=23;
        double hiss=0,low=0,band=0,goal=0;
        while(!stop){
            XAUDIO2_VOICE_STATE state{};
            voice->GetState(&state,XAUDIO2_VOICE_NOSAMPLESPLAYED);
            if(state.BuffersQueued>=3){Sleep(2);continue;}
            {lock_guard guard(lock);local=targets;goal=airlock;}
            auto &buf=buffers[index++%4];
            mixer.mix(local,buf,volume);
            // Band-limited pressure equalization heard through the suit/intercom.
            if(goal>0 || hiss>1e-6)for(int j=0;j<block;j++){
                seed=1664525u*seed+1013904223u;
                double noise=double(seed)/2147483648.-1;
                low+=.055*(noise-low);band+=.45*(noise-band);
                hiss+=.002*(goal-hiss);
                float v=float((band-low)*hiss*volume*.28);
                for(int k=0;k<2;k++)buf[2*j+k]=clamp(buf[2*j+k]+v,-1.f,1.f);
            }
            XAUDIO2_BUFFER b{};b.AudioBytes=sizeof buf;b.pAudioData=(BYTE*)buf;
            if(FAILED(voice->SubmitSourceBuffer(&b))){status=-1;break;}
            status=1;
        }
        voice->DestroyVoice();master->DestroyVoice();
    }
};
struct System {
    Output output;
    map<string,shared_ptr<Bank>> banks;
    vector<Track> tracks;
    vector<weak_ptr<fleet::Session>> owners;
    Camera anchor,last;
    double now=0;
    System(bool enable){
        char setting[32]{};
        auto len=GetEnvironmentVariableA("SIM2027_VOLUME",setting,sizeof setting);
        if(len&&len<sizeof setting)output.volume=sat(atof(setting));
        if(enable&&output.volume>0)output.start();
    }
    void update(pilot::Scene &scene,const Camera &camera,double dt,bool active){
        if(!output.worker.joinable()||output.status<0)return;
        vector<Target> frame;
        if(active){
            if(!now||last.planet!=camera.planet||fleet::delta(anchor,camera).length()>50000){
                tracks.clear();anchor=last=camera;
            }
            dt=clamp(dt,.0001,.1);now+=dt;
            V velocity=fleet::delta(last,camera)*(1/dt);
            if(velocity.length()>1500)velocity={};
            last=camera;
            V right=camera.mounted?camera.mount.rotate(Y)*-1:V{cos(camera.yaw),-sin(camera.yaw),0};
            V listener=fleet::delta(anchor,camera);
            tracks.resize(scene.units.size());owners.resize(tracks.size());
            for(size_t i=0;i<tracks.size();i++){
                auto ptr=scene.units[i].sim;
                auto &s=*ptr;
                if(owners[i].lock()!=ptr){tracks[i]={};owners[i]=ptr;}
                auto &bank=banks[s.type];
                if(!bank){bank=make_shared<Bank>();bank->load(s.type);
                    if(s.vehicle.manualCar||s.vehicle.spec.kind==Kind::Car)bank->loadTires();
                }
                auto &body=s.vehicle.body;
                auto a=s.environment().atmosphere();
                double c=a.density>0?sqrt(1.4*a.pressure/a.density):340;
                Emission e{now,c,fleet::delta(anchor,s.origin),body.velocity,body.attitude.rotate(X),capture(s)};
                auto t=tracks[i].hear(e,listener,velocity,right,camera.mounted&&scene.viewed==int(i));
                if(bank->electric&&!t.cabin){
                    if(vacuumSurface(s.origin.planet))t.gain=0;
                    if(s.origin.planet==Body::Mars)t.gain*=.15;
                }
                t.bank=bank;frame.push_back(t);
            }
        }
        if(camera.mounted&&scene.viewed>=0&&size_t(scene.viewed)<frame.size()){
            auto &s=*scene.units[scene.viewed].sim;
            auto &listener=*frame[scene.viewed].bank;
            if(listener.r44||listener.electric||listener.corvette||listener.roadSix()){
                for(auto &t:frame)t.insulate(listener,0);
            }else if(s.rig&&s.rig->hasJets&&s.rig->findAct("Canopy")){
                for(auto &t:frame)t.insulate(listener,s.rig->amount("Canopy"));
            }
        }
        double air=0;
        if(active && scene.occupied>=0){
            auto &s=*scene.units[scene.occupied].sim;
            if(s.model.raceta && s.lockBusy())
                air=s.cycling?.95:(s.inner>0&&s.inner<1)||(s.rear>0&&s.rear<1)||(s.extension>0&&s.extension<1)?.24:0.;
        }
        if(active && scene.occupied<0 && lunar::Hub::nearHub(camera)){
            V p=lunar::local(camera);
            air=scene.hub.hiss*sat(1-hypot(p.x,p.y+15)/10.);
        }
        lock_guard guard(output.lock);output.targets.swap(frame);output.airlock=air;
    }
};

// Repeatable listening reel. Synthetic inputs exercise the same renderer as the game.
int preview(fs::path file,bool jetDemo=false,bool heliDemo=false){
    if(fs::exists(file))throw runtime_error("Preview file exists");
    ofstream wav(file,ios::binary);
    auto put=[&](uint32_t n,int bytes=4){wav.write((char*)&n,bytes);};
    const int frames=3000,bytes=frames*block*4;
    wav.write("RIFF",4);put(bytes+36);wav.write("WAVEfmt ",8);
    put(16);put(1,2);put(2,2);put(rate);put(rate*4);put(4,2);put(16,2);
    wav.write("data",4);put(bytes);
    for(string id:{"F15D","F15D","P51","R44","Corvette","Pontoon"}){
        auto bank=make_shared<Bank>();bank->load(heliDemo?"R44":jetDemo?"F14B":id);
        Mixer mixer;Track track;
        bool second=id=="F15D"&&wav.tellp()>44;
        bool pass=second&&!jetDemo&&!heliDemo;
        for(int i=0;i<500;i++){
            double time=i*.01,u=sat(time/3.5);
            Target t;t.gain=.85;
            auto &x=t.x;
            x.power=u;x.norm=.38+.62*u;x.rpm=x.norm*2800;
            if(id=="F15D"){
                x.jet=true;x.rpm=x.norm*6000;x.burn=sat((u-.83)*6);
                x.airspeed=130*u;x.wind=x.airspeed/220;
                t.cabin=true;t.filter=.18;
                if(pass){
                    x.norm=1;x.burn=1;x.power=1;x.rpm=6000;
                    t=track.hear({time,340,{510*(time-1.7),150,0},{510,0,0},X,x},{},{},X,false);
                }
            }else if(id=="R44"){
                x.rotor=true;x.blade=14*x.norm;x.load=u;
            }else if(id=="Corvette"){
                x.rpm=900+1400*fmod(time,2.5);x.shift=floor(time/2.5);
                x.roll=.6*u;x.slip=sat(1-abs(time-4)*3);
            }else if(id=="Pontoon"){
                x={};x.water=.6;x.wet=fmod(time,1.7)<.2?.5:.15;
            }
            if(jetDemo){
                x={};x.jet=true;x.power=.8;x.norm=.96;x.rpm=5600;
                t.gain=.85;t.filter=.9;
                if(id=="F15D"){
                    t.cabin=true;t.rear=0;
                    t.insulate(*bank,second?sat((time-1)/3):sat((4-time)/3));
                }else{
                    t.cabin=false;t.rear=id=="P51"?0:id=="R44"?.5:.91;
                    if(id=="Pontoon"){x.burn=1;x.power=1;}
                }
            }
            if(heliDemo){
                bool spool=id=="F15D",lift=id=="Corvette"||id=="Pontoon";
                t={};t.gain=.85;
                t.cabin=second||id=="R44"||id=="Pontoon";
                x.rotor=true;x.norm=spool?.54+.46*sat((time-.5)/3.8):1.;
                x.rpm=1632*x.norm;x.blade=x.rpm*.2359/30;
                x.power=lift?.9:spool?.28+.35*u:.48;
                x.load=lift?.92:spool?.16:.39;
                if(t.cabin)t.insulate(*bank,0);
            }
            t.bank=bank;
            float buf[block*2];mixer.mix({t},buf,.65);
            for(auto sample:buf)put(int16_t(sample*31000*sat(min(time,4.99-time)*6)),2);
        }
    }
    wav.close();return wav?0:1;
}

int roadPreview(fs::path file,bool demo=false,int solo=-1,string model="Corvette",bool hold=false){
    if(fs::exists(file))throw runtime_error("Preview file exists");
    auto bank=make_shared<Bank>();bank->load(model);
    if(model=="Corvette"&&!bank->v8)throw runtime_error("Missing Corvette samples");
    if(solo>=0){
        bank->gains={double(solo==0),double(solo==1),double(solo==2),double(solo==3),double(solo==4)};
    }
    ofstream wav(file,ios::binary);
    auto put=[&](uint32_t n,int bytes=4){wav.write((char*)&n,bytes);};
    constexpr int bytes=30*rate*4;
    wav.write("RIFF",4);put(bytes+36);wav.write("WAVEfmt ",8);
    put(16);put(1,2);put(2,2);put(rate);put(rate*4);put(4,2);put(16,2);
    wav.write("data",4);put(bytes);
    for(bool cabin:{false,true}){
        Mixer mix;
        for(int i=0;i<1500;i++){
            double s=i*.01;
            Target t;t.bank=bank;t.cabin=cabin;t.gain=.85;t.rear=cabin?.5:.92;
            if(cabin)t.insulate(*bank,0);
            auto &x=t.x;
            x.rpm=900;x.shift=1;
            if(s>=2&&s<5){
                double u=s-2;
                x.rpm+=3000*sat(u/.9)*sat((2.7-u)/1.8);x.power=u<.9?.68:0;
            }else if(s>=5){
                double u=s-5;
                x.shift=u<3?1:2;
                x.roll=.85*sat(u/6)*sat((12-u)/5);
                x.power=u<2.9||u>=3.2&&u<6?.95:u<3.2||u>=8?0:.17;
                x.rpm=u<3?900+1550*u:u<3.2?lerp(5550.,3200.,(u-3)/.2):
                    u<6?3200+760*(u-3.2):u<8?5328-290*(u-6):4748-1180*(u-8);
            }
            if(model!="Corvette"){
                bool heavy=model=="ArmoredCar";
                double idle=heavy?600.:750.,top=heavy?2750.:6100.;
                double u=s-2;
                x.starter=s<.55;x.firing=s>=.45;
                x.rpm=idle*sat(s/.85);
                x.power=0;x.roll=0;x.shift=0;
                if(u>=0){
                    x.shift=u<4?1:2;
                    x.roll=.35*sat(u/5);
                    x.power=u<4?.91:u<4.25?0:u<7?.78:u<9?.29:0;
                    x.rpm=lerp(idle,top,u<4?u/4:u<4.25?1-.4*(u-4)/.25:
                        u<7?.6+.24*(u-4.25)/2.75:u<9?.84:.84*sat((12.65-u)/3.65));
                    x.overrun=u>=9&&u<12?.8:0;x.fuelCut=x.overrun>0;
                }
            }
            if(hold){
                x={};x.rpm=5200;x.power=.55;x.shift=3;
            }
            if(demo){
                // First sweep through the handoff, then change load at fixed RPM.
                x={};x.rpm=900+1100*sat((s-2)/5);
                x.power=s<2?0:s<7?.24:s<10?.08:s<13?1:0;
            }
            x.torque=x.power*lerp(.68,1.,sat((x.rpm-900)/3000));
            if(solo>=0){x.shift=0;x.roll=0;}
            x.norm=x.rpm/(model=="ArmoredCar"?2900.:model=="Bavaria"?6500.:6000.);
            float buf[block*2];mix.mix({t},buf,.65);
            for(float y:buf)put(int16_t(y*31000*sat(min(s,14.99-s)*6)),2);
        }
    }
    wav.close();return wav?0:1;
}

int corvetteStems(fs::path dir){
    fs::create_directories(dir);
    int i=0;
    for(auto name:{"idle","resonance","combustion","intake","exhaust"}){
        if(roadPreview(dir/(string(name)+".wav"),false,i++))return 1;
    }
    return 0;
}

// Record live physics in fixed 10 ms blocks, including the entire starter interval.
int drivetrainPreview(fs::path file,bool helicopter){
    if(fs::exists(file))throw runtime_error("Preview file exists");
    World world;Camera entry;entry.enter(placeIndex("runway"),world,0);
    string id=helicopter?"R44":"Corvette";
    fleet::Session session(id,entry,world);
    auto &rig=*session.rig;
    auto bank=make_shared<Bank>();bank->load(session.type);
    if(helicopter)rig.heli.startKeyDown(true);
    else session.vehicle.gear=0;
    Mixer mix;
    vector<int16_t> samples;
    int blocks=helicopter?9000:1500;
    double highest=0;
    for(int i=0;i<blocks;i++){
        double time=i*.01;
        if(helicopter){
            rig.heli.updateStarter(0);
            if(rig.heli.running)rig.heli.startKeyDown(false);
        }else{
            rig.car.cranking=!rig.car.running;
            double want=900+4750*sat((time-2)/10);
            auto &motor=rig.engines.at(rig.car.motor);
            session.u.rightToe=time<12?sat((want-motor.rpm)/480):0;
            if(motor.controlled)motor.throttle=session.u.rightToe;
        }
        session.advance(.01,world);
        Target t;t.bank=bank;t.x=capture(session);t.gain=.85;t.rear=.9;
        t.cabin=helicopter;
        if(t.cabin)t.insulate(*bank,0);
        highest=max(highest,t.x.rpm);
        if(i%(helicopter?1000:200)==0)cout<<id<<" "<<time<<" s "<<t.x.rpm<<" RPM firing "<<t.x.firing<<" throttle "<<t.x.power<<endl;
        float b[block*2];mix.mix({t},b,.65);
        for(float y:b)samples.push_back(int16_t(y*31000*sat((blocks-1-i)/20.)));
    }
    if(highest<(helicopter?1400:4500))throw runtime_error("Incomplete run-up");
    ofstream wav(file,ios::binary);
    auto put=[&](uint32_t n,int bytes=4){wav.write((char*)&n,bytes);};
    auto bytes=uint32_t(samples.size()*2);
    wav.write("RIFF",4);put(bytes+36);wav.write("WAVEfmt ",8);
    put(16);put(1,2);put(2,2);put(rate);put(rate*4);put(4,2);put(16,2);
    wav.write("data",4);put(bytes);wav.write((char*)samples.data(),bytes);
    wav.close();return wav?0:1;
}

int test(bool device){
    auto check=[](bool ok,const char *msg){if(!ok)throw runtime_error(msg);};
    for(string id:{"F15D","F14B","F16","P51","R44","Bavaria","Corvette","ArmoredCar","Roadster","Pontoon","Raceta"}){
        auto bank=make_shared<Bank>();bank->load(id);
        if(id=="Raceta")check(bank->layers.size()==5,"Missing Raceta sound layer");
        Target t;t.bank=bank;t.gain=1;t.pan=.7;
        t.x.rpm=2200;t.x.norm=.8;t.x.power=.75;t.x.jet=id[0]=='F';
        t.x.rotor=id=="R44";t.x.blade=14;t.x.load=.8;
        if(id=="Pontoon"){t.x={};t.x.water=.8;}
        else if(id!="Roadster")check(bank->motor,"Missing motor WAV");
        Mixer m;double l=0,r=0;
        for(int j=0;j<100;j++){
            float out[block*2];m.mix({t},out,.65);
            for(int k=0;k<block;k++){l+=out[2*k]*out[2*k];r+=out[2*k+1]*out[2*k+1];}
        }
        cout<<id<<" layers "<<bank->layers.size()<<" RMS "<<sqrt(r/rate)<<endl;
        check(r>l*2&&l>.001&&r<rate*.5,"Invalid stereo signal");
    }
    auto energy=[](State x,bool cabin=false){
        auto bank=make_shared<Bank>();bank->load("F15D");
        Mixer m;double sum=0;
        Target t;t.bank=bank;t.gain=1;t.cabin=cabin;t.filter=cabin?.18:.9;
        float buf[block*2];m.mix({t},buf,.65);
        t.x=x;
        for(int j=0;j<25;j++){
            m.mix({t},buf,.65);
            for(float y:buf)sum+=y*y;
        }
        return sum;
    };
    check(energy({})==0,"Shutdown should be silent");
    for(auto member:{&State::compression,&State::roll,&State::slip,&State::gear,
                     &State::wet,&State::water,&State::shift}){
        State s;s.*member=.5;
        check(energy(s)>.01,"Missing contact or mechanical sound");
    }
    State jet;jet.jet=true;jet.rpm=10500;jet.power=1;jet.norm=1;
    auto dry=energy(jet);
    check(dry>0&&abs(dry-energy(jet,true))>1,"Cockpit mix");
    jet.burn=1;check(energy(jet)>dry,"Afterburner");
    jet.count=2;jet.motors[1]={10500,1,1,1};
    check(energy(jet)>0,"Right engine");
    cout<<"Shutdown, cockpit, burner and mechanical checks passed"<<endl;
    State ship;ship.marine=true;ship.rpm=120;ship.norm=.8;ship.power=.7;
    check(energy(ship)>0,"Marine shaft");
    if(fs::exists("sounds/R44/piston.wav")){
        auto heli=make_shared<Bank>();heli->load("R44");
        check(heli->r44&&heli->layers.front().source==R44Engine,"R44 engine sample");
        auto rms=[&](bool cabin,bool firing){
            Target t;t.bank=heli;t.gain=.85;t.cabin=cabin;
            if(cabin)t.insulate(*heli,0);
            t.x.rotor=true;t.x.rpm=1632;t.x.norm=1;t.x.power=.75;t.x.firing=firing;
            t.x.load=.6;t.x.blade=12.83;
            Mixer m;float b[block*2];double e=0;
            for(int i=0;i<100;i++){
                m.mix({t},b,.65);
                for(float y:b)e+=y*y;
            }
            return sqrt(e/(2*rate));
        };
        double outside=rms(false,true),inside=rms(true,true);
        cout<<"R44 cabin change "<<20*log10(inside/outside)<<" dB"<<endl;
        check(inside>0&&inside<outside*.6&&outside>rms(false,false),"R44 mix");
    }
    for(string model:{"Bavaria","ArmoredCar"}){
        auto bank=make_shared<Bank>();bank->load(model);
        check(bank->roadSix(),"Six-cylinder profile");
        if(bank->diesel){
            check(bank->dieselIdle>=0,"Original armored engine loop");
            for(auto &clip:bank->dieselBands)check(!clip.data.empty(),"Diesel RPM recording");
            double idleDb=0;
            for(double rpm:{600.,1050.,1300.,1700.,2100.,2600.,2850.}){
                Target t;t.bank=bank;t.gain=1;t.cabin=true;t.insulate(*bank,0);
                t.x.rpm=rpm;t.x.power=t.x.torque=rpm==600?0.:.65;
                Mixer m;double sum=0,squares=0;
                for(int n=0;n<90;++n){
                    double e=0;
                    for(int j=0;j<10;++j){
                        float b[block*2];m.mix({t},b,.65);
                        for(float y:b)e+=y*y;
                    }
                    if(n>=10){double db=10*log10(e/(20*block));sum+=db;squares+=db*db;}
                }
                double ripple=sqrt(max(0.,squares/80-pow(sum/80,2)));
                cout<<"Diesel "<<rpm<<" RPM, dBFS "<<sum/80<<", ripple SD "<<ripple<<" dB"<<endl;
                if(rpm==600)idleDb=sum/80;
                if(rpm==2850)check(sum/80>idleDb+5,"Diesel rev range too flat");
                check(sum/80>-50&&ripple<1.8,"Uneven diesel loop");
            }
        }
        auto energyAt=[&](bool cabin,double power,bool on){
            Target t;t.bank=bank;t.cabin=cabin;t.gain=1;
            if(cabin)t.insulate(*bank,0);
            t.x.rpm=1800;t.x.power=t.x.torque=power;t.x.firing=on;
            Mixer m;double energy=0;
            for(int j=0;j<80;j++){
                float b[block*2];m.mix({t},b,.65);
                for(float y:b)energy+=y*y;
            }
            return energy;
        };
        double full=energyAt(false,1,true),inside=energyAt(true,1,true);
        check(inside>0&&inside<.45*full&&full>1.4*energyAt(false,0,true)
            &&energyAt(false,0,false)==0,"Road engine load, shutdown and insulation");
    }
    if(fs::exists("sounds/Corvette/idle.wav")){
        auto bank=make_shared<Bank>();bank->load("Corvette");
        check(bank->v8,"Corvette bank");
        bank->gains={}; // isolate regression checks from local mix preferences
        auto level=[&](bool cabin,double power,bool firing,double rpm=3600){
            Target t;t.bank=bank;t.cabin=cabin;t.gain=1;
            if(cabin)t.insulate(*bank,0);
            t.x.rpm=rpm;t.x.power=power;t.x.torque=power;t.x.firing=firing;
            Mixer mix;double e=0;
            for(int j=0;j<100;j++){
                float out[block*2];mix.mix({t},out,.65);
                for(float y:out)e+=y*y;
            }
            return e;
        };
        double full=level(false,1,true),inside=level(true,1,true);
        check(full>level(false,0,true)*2&&inside>0&&inside<full*.4&&level(false,0,false)==0,"Corvette mix");
        check(level(false,1,true,2000)>1.6*level(false,.08,true,2000),"V8 load response");
        check(v8Blend(950,950,1400)==0&&v8Blend(1400,950,1400)==1,"V8 idle fade");
        // Reject audible beating between recorded layers on a steady cruise.
        Target cruise;cruise.bank=bank;cruise.gain=.85;cruise.cabin=true;cruise.insulate(*bank,0);
        cruise.x.rpm=5200;cruise.x.power=.55;cruise.x.torque=.55;
        Mixer steady;double sum=0,squares=0;
        for(int n=0;n<70;n++){
            double e=0;
            for(int i=0;i<10;i++){
                float out[block*2];steady.mix({cruise},out,.65);
                for(float y:out)e+=y*y;
            }
            if(n>=10){double db=10*log10(max(e,1.e-10));sum+=db;squares+=db*db;}
        }
        check(squares/60-pow(sum/60,2)<.36,"Steady V8 ripple");
        cout<<"Corvette cabin change "<<10*log10(inside/full)<<" dB"<<endl;
    }
    // Exercise the pilot mix after insulation, not just the source WAV bank.
    if(fs::exists("vehicles/F16/f-16.veh")){
        auto bank=make_shared<Bank>();bank->load("F16");
        auto cabinRms=[&](double opening,double power){
            Target t;t.bank=bank;t.gain=1;t.cabin=true;t.insulate(*bank,opening);
            t.x.jet=true;t.x.rpm=900+5100*power;t.x.norm=t.x.rpm/6000;
            t.x.power=power;t.x.burn=power==1?1:0;
            Mixer mixer;double sum=0;
            for(int j=0;j<60;j++){
                float buf[block*2];mixer.mix({t},buf,.65);
                if(j>=10)for(float x:buf)sum+=x*x;
            }
            return sqrt(sum/(100*block));
        };
        for(double power:{0.,.7,1.}){
            double shut=cabinRms(0,power),open=cabinRms(1,power);
            cout<<"F16 power "<<power<<" closed RMS "<<shut<<" open "<<open<<endl;
            check(shut>.0001 && shut>open*.05 && shut<open,"F16 canopy mix");
        }
    }
    Bank tomcat;tomcat.load("F14B");
    if(fs::exists("sounds/F110/idle.wav")){
        Bank eagle;eagle.load("F15D");
        Bank falcon;falcon.load("F16");
        check(falcon.field&&tomcat.field&&eagle.field,"Incomplete F110 bank");
    }
    check(tomcat.seal(1)==0&&tomcat.seal(0)==1&&abs(tomcat.seal(.1)-.369)<.001,"Canopy seal");
    Track path;
    Emission e{0,340,{340,0,0},{-85,0,0},X,{}};
    check(!path.hear(e,{},{},X,false).gain,"early arrival");
    e.time=1;e.pos.x=255;
    auto t=path.hear(e,{},{},X,false);
    check(t.gain>0&&abs(t.doppler-4./3)<.001,"delay or Doppler");
    Track pass;
    int arrival=-1;
    for(int i=0;i<500;i++){
        double time=i*.01;
        auto p=pass.hear({time,340,{510*(time-2),340,0},{510,0,0},X,{}},{},{},X,false);
        if(p.gain&&arrival<0)arrival=i;
    }
    cout<<"Mach 1.5 shock at "<<arrival*.01<<" s"<<endl;
    check(arrival>=274&&arrival<=276&&pass.booms==1,"shock timing");
    if(device){
        Output o;o.start();Sleep(500);
        check(o.status==1,"XAudio2 stream failed");
    }
    cout<<"Sound checks passed"<<endl;return 0;
}
}
