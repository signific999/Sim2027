#include "cargo_exchange.inl"
// Only one pod can occupy the ventral mount.
void moduleStep(Session &h,double dt,World &w){
    auto &c=h.cargo;
    auto &b=h.vehicle.body;
    if(!c.modular)return;
    if(c.request==8){
        c.request=0;
        if(standby && c.exchangeable && c.detached && !c.changing && !h.walking)
            selectPod(h);
    }
    auto report=[&](string note){c.notice=note;c.timer=5;h.announce(note);};
    c.timer=max(0.,c.timer-dt);
    if(!c.timer){c.confirm=false;c.notice.clear();}
    V d{};
    if(c.detached){
        d=c.orientation.inverse().rotate(delta(c.site,h.origin));
        V forward=b.attitude.inverse().rotate(c.orientation.rotate(X));
        V local=b.attitude.inverse().rotate(delta(h.origin,c.site));
        c.along=local.x;c.side=local.y;c.angle=atan2(forward.y,forward.x)/rad;
        c.range=hypot(d.x,d.y);c.height=h.origin.alt-c.site.alt;
    }
    if(c.changing){
        c.request=0;
        c.progress=min(1.,c.progress+dt/c.duration);
        auto smooth=[](double t){t=clamp(t,0.,1.);return t*t*(3-2*t);};
        if(c.pickup){
            double u=smooth(c.progress/.49),v=smooth((c.progress-.49)/.39);
            V r=c.startDelta*(1-u);r.z=c.startDelta.z*(1-v);
            h.origin=c.site;h.origin.translate(r.x,r.y);h.origin.alt+=r.z;
            auto q=c.startRotation;
            double k=(q.w<0?-1:1)*(1-u);
            b.attitude=c.orientation*Q{abs(q.w)*(1-u)+u,q.v*k};
            V f=b.attitude.rotate(X);h.heading=h.origin.yaw=atan2(f.x,f.y);
            h.clearanceM=h.origin.alt-w.ground(h.origin.lon,h.origin.lat)-3.90;
        }
        if(c.progress<1)return;
        c.changing=false;c.detached=!c.pickup;c.confirm=false;
        if(c.detached){
            double m=h.rig->mountPod.kg;
            b.mass=c.originalMass-m;
            // Uniform container envelope, inertia about the ship reference.
            V loss=V{10.,22.,23.}*m;
            b.inertia=c.originalTensor-loss;
            c.cg=m*2.1/b.mass;
            report("POD RELEASED / LIFT VERTICALLY");
        }else{
            b.mass=c.originalMass;b.inertia=c.originalTensor;c.cg=0;
            report("POD CONNECTED");
        }
        h.rig->mountPod.detached=c.detached;
        if(!c.detached&&c.installed)followCargo();
        return;
    }
    if(c.request!=7){
        if(c.detached)c.request=0;
        return;
    }
    c.request=0;
    if(c.installed&&!c.secured){report("SECURE SCOUT FIRST");return;}
    if(!h.gearReady()||h.transfer||h.flyingSite||h.walking){report("GEAR DOWN / MANUAL FLIGHT");return;}
    if(b.velocity.length()>(c.detached?1.:.12)||b.attitude.rotate(Z).z<(c.detached?.995:.99995)){
        report("LEVEL AND SLOW DOWN");return;
    }
    if(c.detached){
        if(c.range>12||abs(c.angle)>25||c.height>24||c.height<-.10||
           (c.height<4&&(c.range>.28||abs(c.angle)>2))){
            report("HOVER 4-24 M / WITHIN 12 M / 25 DEG");return;
        }
    }else{
        if(standby&&c.exchangeable&&delta(standby->cargo.site,h.origin).length()<20){
            report("MOVE CLEAR OF PARKED POD");return;
        }
        if(abs(h.clearanceM)>.05||h.lever){report("PARK / THRUST OFF");return;}
        for(double x:{-5.8,5.8})for(double y:{-3.25,3.25}){
            Camera foot=h.origin;auto off=b.attitude.rotate({x,y,-3.90});
            foot.translate(off.x,off.y);
            if(w.water(foot.lon,foot.lat).wet()||!w.traversable(foot.lon,foot.lat)||
               abs(w.ground(foot.lon,foot.lat)-foot.alt-off.z)>.28){report("UNEVEN POD SITE");return;}
        }
    }
    if(!c.confirm){c.confirm=true;report(c.detached?"CONFIRM AUTO PICKUP":"CONFIRM POD RELEASE");return;}
    c.confirm=false;c.changing=true;c.pickup=c.detached;c.progress=0;
    c.duration=c.pickup?max(6.,max(c.range,c.height)*1.6):2.5;
    if(!c.pickup){c.site=h.origin;c.orientation=b.attitude;}
    else{
        c.startDelta={delta(c.site,h.origin).x,delta(c.site,h.origin).y,c.height};
        c.startRotation=c.orientation.inverse()*b.attitude;
    }
    b.velocity=b.L={};h.lever=0;h.clearAxes();h.disarm();
    h.assist=Session::Assist::Normal;
}
void modulePose(Session &h,const Camera &camera,GPU &gpu,World &w){
    auto &c=h.cargo;auto &mount=h.rig->mountPod;
    mount.detached=c.detached;
    if(!c.detached&&!c.changing)return;
    mount.pose={delta(camera,c.site),c.orientation};
    if(mount.pose.offset.length()>400)return;
    double stroke=c.changing?(c.pickup?clamp((1-c.progress)/.12,0.,1.):c.progress):1.;
    auto pack=[](V v){return XMFLOAT4(float(v.x),float(v.z),float(v.y),0);};
    for(double x:{-5.8,5.8})for(double y:{-3.25,3.25}){
        auto off=c.orientation.rotate({x,y,-3.35});
        Camera at=c.site;at.translate(off.x,off.y);
        double l=(at.alt+off.z-w.ground(at.lon,at.lat))*stroke;
        auto box=[&](double depth,double r,double z,XMFLOAT4 color){
            gpu.parts.push_back({pack(mount.pose.offset+off-Z*depth),pack(c.orientation.rotate(X*r)),pack(c.orientation.rotate(Y*r)),pack(Z*z),color});
        };
        if(l>.02){box(l*.5,.092,l*.5,{.32f,.35f,.36f,1});box(l-.035,.29,.035,{.09f,.10f,.12f,1});}
    }
}
