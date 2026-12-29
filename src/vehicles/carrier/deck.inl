// All contact geometry is relative to the vessel origin in local ENU metres.
struct Panel {
    V a,u,v,normal,rate,du,dv;
    double inv;
};
vector<Panel> panels;
vector<Rig::Pose> poses;
Session *host=nullptr;
bool isDeck() const {return rig&&!rig->deckFaces.empty();}
bool atHelm() const {
    return isDeck() && rig->view<rig->views.size() && rig->views[rig->view].name=="Helm";
}
enum class HandControl { None, Wheel, Power };
HandControl helmGrab=HandControl::None;
V grabPoint{},grabPivot{};
double handYaw=0,handPower=0,grabValue=0,hardwarePower=0,hardwareYaw=0;
bool holdYaw=false,holdPower=false;
#include "ship_helm.inl"
// Use the aim ray for pickup, then a wheel-plane angle or fore/aft hand travel.
// Retain commands on release until the corresponding physical axis moves.
void helmInput(V eye,V direction,bool valid,bool pressed){
    if(holdYaw && abs(u.yaw-hardwareYaw)>.035)holdYaw=false;
    if(holdPower && abs(u.throttle-hardwarePower)>.015)holdPower=false;
    if(!pressed || !valid)helmGrab=HandControl::None;
    auto plane=[&](V pivot,V &point){
        if(direction.x<.08)return false;
        double t=(pivot.x-eye.x)/direction.x;
        if(t<0 || t>1.75)return false;
        point=eye+direction*t-pivot;
        return true;
    };
    if(pressed && valid && !triggerHeld){
        V normal={cos(.66),-sin(.66),0},delta=navAt(.5,.5)-eye;
        double d=normal.dot(direction),t=d>.08?normal.dot(delta)/d:-1;
        if(t>0 && t<1.85){
            V touch=direction*t-delta;
            if(int key=bridgeHit(.5+touch.dot(V{-sin(.66),-cos(.66),0})/.552,.5-touch.z/.345)){
                bridgeKey(key);panelPulse=true;triggerHeld=true;return;
            }
        }
        for(auto &node:rig->nodes){
            if(node.name=="HelmWheel"){
                V p;
                if(!plane(node.pivot,p) || p.length()>.25 || p.length()<.055)continue;
                helmGrab=HandControl::Wheel;grabPivot=node.pivot;grabPoint=p;
                grabValue=orders.course?bridgeCommand(0).yaw:holdYaw?handYaw:u.yaw;
            }else if(node.name=="OrderLever"){
                double power=orders.speed?bridgeCommand(0).throttle:holdPower?handPower:u.throttle;
                double a=(power-.5)*56*rad;
                V delta=node.pivot+V{sin(a)*.141,0,cos(a)*.141}-eye;
                double t=delta.dot(direction);
                if(t<0 || t>1.75 || (delta-direction*t).length()>.105)continue;
                helmGrab=HandControl::Power;grabPoint=eye;grabValue=power;
            }else continue;
            panelPulse=true;
            break;
        }
    }
    if(helmGrab==HandControl::Wheel){
        V p;
        if(plane(grabPivot,p) && p.length()>.04){
            double angle=atan2(grabPoint.cross(p).x,grabPoint.dot(p));
            handYaw=clamp(grabValue-angle/(135*rad),-1.,1.);
            grabPoint=p;grabValue=handYaw;hardwareYaw=u.yaw;holdYaw=true;
        }
    }
    if(helmGrab==HandControl::Power){
        handPower=clamp(grabValue+(eye.x-grabPoint.x)/.24,0.,1.);
        hardwarePower=u.throttle;holdPower=true;
    }
    if(holdYaw)u.yaw=handYaw;
    if(holdPower)lever=u.throttle=handPower;
    triggerHeld=pressed;
}
V velocityAt(V arm) const {
    auto &b=vehicle.body;
    return b.velocity+b.omega(b.attitude,b.L).cross(arm);
}
void refreshDeck(double dt){
    if(!isDeck())return;
    poses.resize(rig->nodes.size());
    for(size_t i=0;i<poses.size();i++){
        auto &n=rig->nodes[i];
        auto parent=n.parent<0?Rig::Pose{}:poses.at(n.parent);
        auto &p=poses[i];
        p.q=parent.q*n.rotation;
        p.offset=parent.apply(n.pivot+n.shift)-p.q.rotate(n.pivot);
    }
    panels.resize(rig->deckFaces.size());
    for(size_t i=0;i<panels.size();i++){
        auto &f=rig->deckFaces[i];
        auto &p=poses[f.node];
        auto &t=panels[i];
        V local=p.apply(f.a);
        V rate=dt>0?(local-t.a)*(1/dt):V{};
        t.a=local;
        t.rate=rate;
        V u=p.q.rotate(f.b-f.a),v=p.q.rotate(f.c-f.a);
        t.du=dt>0?(u-t.u)*(1/dt):V{};
        t.dv=dt>0?(v-t.v)*(1/dt):V{};
        t.u=u;t.v=v;
        t.normal=t.u.cross(t.v).unit();
        if(t.normal.z<0)t.normal=t.normal*(-1);
        double det=t.u.cross(t.v).z;
        t.inv=abs(det)>1e-8?1/det:0;
    }
}
// Intersect a world vertical with the highest accessible layer below the probe.
// The height returned is relative to the probe, so hangar traffic ignores the deck overhead.
bool support(V arm,Ground &hit,double stepUp=.45,const Rig::Level *level=nullptr)const{
    auto q=vehicle.body.attitude;
    V local=q.inverse().rotate(arm),up=q.inverse().rotate(Z);
    double best=-1e9;
    for(auto &t:panels){
        if(level && !level->owns(rig->deckFaces.at(&t-panels.data()).node))continue;
        double slope=t.normal.dot(up);
        if(!t.inv||slope<.5)continue;
        double h=(t.a-local).dot(t.normal)/slope;
        if(h>stepUp||h<=best)continue;
        V d=local+up*h-t.a;
        double u=d.cross(t.v).z*t.inv,v=t.u.cross(d).z*t.inv;
        if(min({u,v,1-u-v})< -1e-7){
            // A finite footprint bridges the narrow expansion joints at lift sills.
            auto nearEdge=[](V p,V e){
                V r=p-e*clamp(p.dot(e)/max(1e-12,e.dot(e)),0.,1.);
                return r.dot(r)<.16*.16;
            };
            if(!nearEdge(d,t.u)&&!nearEdge(d,t.v)&&!nearEdge(d-t.u,t.v-t.u))continue;
        }
        best=h;
        hit={h,q.rotate(t.normal),Surface::Pavement,velocityAt(arm+Z*h)+q.rotate(t.rate+t.du*u+t.dv*v)};
    }
    return best> -1e9;
}
array<bool,256> deckHeld{};
bool fire=false;
void deckKeys(bool remote=false){
    if(!rig)return;
    auto pressed=[&](int key){
        bool down=input::focused&&(!remote||(GetAsyncKeyState(VK_CONTROL)&0x8000))&&(GetAsyncKeyState(key)&0x8000);
        bool edge=down&&!deckHeld[key];deckHeld[key]=down;
        return edge;
    };
    for(auto &[id,names]:rig->actuatorCommands){
        if(id!="J"&&id!="H"&&!(id.size()==2&&id[0]=='D'))continue;
        if(pressed(id.back()))for(auto &name:names)rig->toggle(name);
    }
    if(rig->launchCommand&&pressed(VK_OEM_5))fire=true;
    if(rig->landingLights.installed && !remote){
        using Lens=Rig::LandingLights;
        auto &mode=rig->landingLights.mode;
        bool mod=(GetAsyncKeyState(VK_CONTROL)&0x8000)&&(GetAsyncKeyState(VK_SHIFT)&0x8000);
        if(pressed('7')&&mod)mode=mode==Lens::Off?Lens::Normal:Lens::Off;
        if(pressed('8')&&mod)mode=mode==Lens::Cut?Lens::Normal:Lens::Cut;
        if(pressed('9')&&mod)mode=mode==Lens::WaveOff?Lens::Normal:Lens::WaveOff;
        if(pressed('0')&&mod)mode=Lens::Normal;
        for(int key:array<int,14>{'D','F','N','R','G','V','L','I','W','M',VK_OEM_4,VK_OEM_6,VK_OEM_COMMA,VK_OEM_PERIOD})
            if(pressed(key)&&mod)bridgeKey(key);
    }
}

