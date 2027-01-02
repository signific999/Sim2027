#pragma once
// Included after vehicles.h. Local axes are east/north/up in metres.
// Contacts contain sampled returns, never pointers into the mutable scene.
namespace fleet {
struct Awg9 {
    bool airSearch=false; // Shared cockpit option without dedicated Tomcat displays.
    enum Mode { Standby, PD, RWS, TWS, Pulse };
    Mode mode=Standby,last=RWS;
    static constexpr int widths[]={10,20,40,65}, rows[]={1,2,4,8}, ranges[]={25,50,100,200,400};
    static constexpr double step=.05;
    double reference=90,rate=80,notch=60,elapsed=0,time=0;
    int width=3,bars=2,bar=0,range=2,dir=1;
    double az=0,elevation=0,center=0,lockElevation=0;
    bool automatic=false,northUp=false,repeat=false,boresight=false;
    int hooked=-1,locked=-1;
    struct Return {
        int id;
        V offset,relativeVelocity;
        double hit,closure;
    };
    vector<Return> tracks;
    struct Key { int vk,mod,command; bool held=false; };
    vector<Key> keys;
    struct Screen {double period=0,aspect=1; int turns=0;double trim=0;};
    Screen ddd,tid;
    double bug=0,course=0;
    bool bugSet=false,courseSet=false;
    unsigned revision=0;
    const Return *find(int id) const {
        for(auto &t:tracks)if(t.id==id)return &t;
        return nullptr;
    }
    const char *label() const {
        if(locked>=0)return mode==Pulse?"P STT":"PD STT";
        if(mode==TWS)return automatic?"TWS AUTO":"TWS MAN";
        constexpr const char *names[]={"STBY","PD SRCH","RWS","TWS","P SRCH"};
        return names[mode];
    }
    int halfWidth() const {return widths[width];}
    double tilt() const {return locked>=0?lockElevation:elevation+(bar-(rows[bars]-1)*.5)*2.3;}
    void pattern(int index){
        width=index;
        if(mode==TWS)bars=width==2?1:2;
        bar=0;
        center=0;
        az=clamp(az,-double(halfWidth()),double(halfWidth()));
    }
    void command(int code){
        ++revision;
        switch(code){
        case 1:
            locked=-1;boresight=false;
            mode=Mode(int(mode)%4+1);
            pattern(mode==TWS?2:width);
            break;
        case 2:
            if(mode==Standby)mode=last;
            else{
                last=mode;mode=Standby;tracks.clear();locked=hooked=-1;
                boresight=false;elapsed=0;
            }
            break;
        case 3:pattern(mode==TWS?(width==2?1:2):(width+1)%4);break;
        case 4:
            if(mode==TWS)pattern(width==2?1:2);
            else {bars=(bars+1)%4;bar=0;}
            break;
        case 5:range=min(4,range+1);break;
        case 6:range=max(0,range-1);break;
        case 7:case 8:
            if(!tracks.empty() && locked<0){
                int n=int(tracks.size()),i=0;
                while(i<n && tracks[i].id!=hooked)++i;
                hooked=tracks[i==n?(code==7?0:n-1):(i+(code==7?1:n-1))%n].id;
            }
            break;
        case 9:locked=locked<0 && find(hooked)?hooked:-1;break;
        case 10:elevation=min(50.,elevation+1);break;
        case 11:elevation=max(-50.,elevation-1);break;
        case 12:northUp=!northUp;break;
        case 13:automatic=!automatic;break;
        case 14:
            if(locked>=0)locked=-1;
            else if(mode!=Standby)boresight=true;
            break;
        case 15:
            if(mode!=Standby && locked<0 && find(hooked)){
                boresight=false;
                locked=hooked;
            }
            break;
        case 16:locked=-1;boresight=false;break;
        case 101:repeat=!repeat;break;
        case 102:case 103:bugSet=true;bug=fmod(bug+(code==102?365:355),360.);break;
        case 104:case 105:courseSet=true;course=fmod(course+(code==104?365:355),360.);break;
        }
    }
    // enumerate(report) supplies only simulated aircraft, once per scan step.
    template<class Enumerate> void update(double dt,Q attitude, V velocity,Enumerate enumerate){
        if(mode==Standby || dt<=0)return;
        elapsed+=min(.25,dt);
        while(elapsed+1e-10>=step){
            elapsed-=step;time+=step;
            for(auto &t:tracks)t.offset=t.offset+t.relativeVelocity*step;
            auto local=attitude.inverse();
            double w=halfWidth();
            center=0;
            if(mode==TWS && automatic){
                if(auto t=find(hooked)){
                    V p=local.rotate(t->offset);
                    center=clamp(atan2(-p.y,p.x)/rad,w-65,65-w);
                }
            }
            az=clamp(az,center-w,center+w);
            double start=az,el=tilt();
            if(locked<0){
                az=clamp(az+dir*rate*step,center-w,center+w);
                if(abs(az-center)>=w-1e-8){dir=-dir;bar=(bar+1)%rows[bars];}
            }
            int nearest=-1;
            double best=5*1852.;
            enumerate([&](int id,V offset,V targetVelocity,auto... visible){
                if(locked>=0 && id!=locked)return;
                double distance=offset.length();
                if(distance<1 || distance>reference*1852*(locked>=0?1.2:mode==Pulse?.6:mode==TWS?.85:1.))return;
                V body=local.rotate(offset);
                double yaw=atan2(-body.y,body.x)/rad,pitch=atan2(body.z,hypot(body.x,body.y))/rad;
                if(abs(yaw)>65 || abs(pitch)>60)return;
                bool close=boresight && hypot(yaw,pitch)<=3 && distance<=5*1852;
                if(locked<0 && !close && (abs(pitch-el)>1.2 || yaw<min(start,az)-1.2 || yaw>max(start,az)+1.2))return;
                if(mode!=Pulse && offset.z<.05234*distance &&
                   abs(targetVelocity.dot(offset)/distance)<notch*1852/3600)return;
                if(!(visible() && ...))return;
                if(locked>=0){az=yaw;lockElevation=pitch;}
                auto it=find_if(tracks.begin(),tracks.end(),[&](auto &t){return t.id==id;});
                if(it==tracks.end()){
                    if(tracks.size()>=24)return;
                    tracks.emplace_back();
                    it=tracks.end()-1;
                }
                V relative=targetVelocity-velocity;
                *it={id,offset,relative,time,-relative.dot(offset)/distance};
                if(close && distance<=best){nearest=id;best=distance;}
            });
            if(nearest>=0)locked=hooked=nearest;
            boresight=false;
            if(auto t=find(locked);t && time-t->hit>2)locked=-1;
            double coast=max(4.,rows[bars]*(2*w/rate+step)+1);
            erase_if(tracks,[&](auto &t){return time-t.hit>coast;});
            if(!find(hooked))hooked=-1;
        }
    }
};
}
