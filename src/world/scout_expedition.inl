int carrierIndex=-1,roverIndex=-1;
#include "scout_buttons.inl"
#include "scout_parking.inl"
bool transferReady()const{
    for(auto &u:units)if(u.sim->cargo.detached||u.sim->cargo.changing)return false;
    return units.size()==1 || (units.size()==2 && carrierIndex>=0 && units[carrierIndex].sim->cargo.secured);
}
void initCargo(World &w){
    for(int i=0;i<int(units.size());++i){
        auto &h=*units[i].sim;
        if(!h.rig || h.rig->bay.mesh<0)continue;
        if(carrierIndex>=0)throw runtime_error("Only one transverse bay supported");
        auto s=make_shared<Session>(h.rig->bay.payload,h.origin,w);
        if(!s->rig || !s->rig->car.electric || s->vehicle.spec.wheels.size()!=6 ||
           s->vehicle.body.mass>3000 || !(s->rig->car.capacityKWh>0))
            throw runtime_error("Expected six-wheel electric payload up to 3000 kg");
        for(auto &wheel:s->vehicle.spec.wheels)
            if(abs(wheel.mount.x)+wheel.radius>2.35 || abs(wheel.mount.y)>1.1 ||
                abs(wheel.radius-wheel.mount.z-.72)>.02)throw runtime_error("Incompatible transverse cradle geometry");
        carrierIndex=i;roverIndex=int(units.size());
        s->platform=&h;s->rig->parking=true;
        units.push_back({units[i].id+"-Scout",s,true});
        auto &c=h.cargo;
        c.installed=c.coupled=true;
        c.baseMass=h.vehicle.body.mass;c.baseInertia=h.vehicle.body.inertia;
        c.anchor={0,0,-3.05};c.relative=Q::rotation(Z*(pi/2));
        followCargo();
        c.status="SECURED";
    }
}
void followCargo(){
    if(carrierIndex<0)return;
    auto &h=*units[carrierIndex].sim,&s=*units[roverIndex].sim;
    if(h.cargo.detached||!h.cargo.installed)return;
    auto &c=h.cargo;auto &a=h.vehicle.body,&b=s.vehicle.body;
    auto &bay=h.rig->bay;
    auto node=[&](int i)->auto&{return h.rig->nodes[bay.nodes[i]];};
    node(0).shift=Z*(-.57*c.lift);
    for(int i=1;i<=2;i++){
        double sign=i==1?1.:-1.;
        auto &r=node(i);
        r.rotation=Q::rotation(X*(-sign*(pi/2+atan(.13/1.2))*c.ramp));
        V d=V{0,sign*3.30,-3.20}-r.pivot;
        r.shift=node(0).shift+d-r.rotation.rotate(d);
        node(i+2).shift=X*(sign*1.82*c.doors);
        node(i+4).shift=node(0).shift+X*(sign*.38*(1-c.locks));
    }
    double z=-2.48-.57*c.lift;
    double m=c.coupled?b.mass:0;
    a.mass=c.baseMass+bay.netMass+m;
    c.cg=(m*z-bay.netMass*3)/a.mass;
    double arm=m*z*z+bay.netMass*9;
    a.inertia=c.baseInertia+V{arm,arm,0}+(c.coupled?V{b.inertia.y,b.inertia.x,b.inertia.z}:V{});
    if(c.coupled){
        if(s.origin.planet!=h.origin.planet)s.configureDrive(h.origin.planet);
        V d=a.attitude.rotate(V{0,0,z}+(c.anchor+Z*3.05)*(1-c.locks));
        s.origin=h.origin;s.origin.translate(d.x,d.y);s.origin.alt+=d.z;
        Q turn=Q::rotation(Z*copysign(pi/2,c.relative.rotate(X).y));
        Q offset=turn.inverse()*c.relative;
        b.attitude=a.attitude*turn*Q::rotation(offset.v*((offset.w<0?-2.:2.)*(1-c.locks)));
        b.position=b.L={};b.velocity=a.velocity;
        V forward=b.attitude.rotate(X);s.heading=atan2(forward.x,forward.y);
        for(auto &wheel:s.vehicle.spec.wheels){wheel.rate=wheel.load=0;if(c.locks==1)wheel.compression=0;}
    }
    V d=a.attitude.inverse().rotate(delta(h.origin,s.origin));
    V f=a.attitude.inverse().rotate(b.attitude.rotate(X));
    c.forward=d.x;c.port=d.y;c.yaw=atan2(-f.x,f.y)/rad;
    c.speed=(b.velocity-a.velocity).length();c.charge=s.rig->car.energy/s.rig->car.capacityKWh;
    c.aligned=abs(d.x)<.15 && abs(scoutHeading(c))<3;
    c.aboard=c.aligned && abs(d.y)<.18 && abs(d.z-z)<.28;
    c.recoverable=!c.coupled&&!c.remote&&!c.aboard&&!scoutLimit(c);
    c.loaded=c.coupled||c.aboard;c.secured=c.coupled && c.travel==0 && c.target==0;
}
void prepareCargo(double dt,World &w){
    if(carrierIndex<0)return;
    auto &h=*units[carrierIndex].sim,&s=*units[roverIndex].sim;
    if(h.cargo.detached||!h.cargo.installed)return;
    auto &c=h.cargo;auto &a=h.vehicle.body,&b=s.vehicle.body;
    int cmd=exchange(c.request,0);
    bool pilot=occupied==roverIndex;
    auto &p=scoutPark;
    if(cmd)p.noticeTime=0;
    p.noticeTime=max(0.,p.noticeTime-dt);
    auto reject=[&](const char *text){
        p.notice=c.guidance=c.status=text;
        p.noticeTime=5;
    };
    if(c.remote&&cmd>0&&cmd<=4){reject("BUSY - STOP FIRST");cmd=0;}
    bool blocked=scoutTraffic(h,s,(cmd==3||cmd==4||p.staging||p.trim)?1:c.remote);
    // A second stop cancels a halted remote run so a driver can take over.
    if(cmd==5&&c.stopped&&c.remote&&c.speed<.06){
        c.remote=0;s.u={};s.vehicle.gear=0;c.stopped=false;p.staging=p.trim=false;reject("MANUAL CONTROL");return;
    }
    if(cmd==1 && !c.remote){
        bool obstruction=false;
        w.rocks(h.origin.lon,h.origin.lat,12,[&](double x,double y,double,double radius,double,double aspect){
            V p=a.attitude.inverse().rotate({x,y,0});
            if(radius*aspect>.12 && abs(p.x)<1.8+radius && abs(p.y)<4.6+radius)obstruction=true;
        });
        if(obstruction){reject("BAY OBSTRUCTED");return;}
        if(!h.gearReady()||abs(h.clearanceM)>.15||a.velocity.length()>.15||h.transfer||h.lever||a.attitude.rotate(Z).z<.9998){
            reject("PARK LEVEL FIRST");return;
        }
        for(int j=-9;j<=9;++j)for(double x:{-1.55,0.,1.55}){
            Camera p=h.origin;V off=a.attitude.rotate({x,.5*j,-3.9});
            p.translate(off.x,off.y);
            if(w.water(p.lon,p.lat).wet()||abs(w.ground(p.lon,p.lat)-p.alt-off.z)>.09){
                reject("UNEVEN GROUND");return;
            }
        }
        c.target=11;c.stopped=false;
    }
    if(cmd==2 && !c.remote){
        if(blocked){reject("CLEAR BAY");return;}
        if(pilot||(!c.coupled&&(!c.aboard||c.speed>.1))){reject("ALIGN AND PARK");return;}
        if(!c.coupled){
            c.anchor=a.attitude.inverse().rotate(delta(h.origin,s.origin));c.relative=a.attitude.inverse()*b.attitude;
            c.coupled=true;units[roverIndex].parked=true;
        }
        c.target=0;c.stopped=false;
    }
    if((cmd==3||cmd==4)&&!c.remote){
        if(pilot){reject("EXIT ROVER FIRST");return;}
        if(cmd==4&&c.aboard){reject("ON DECK - SECURE");return;}
        if(auto reason=scoutLimit(c)){reject(reason);return;}
        if(cmd==3&&c.port>7.95){reject("ALREADY OUT");return;}
        if(blocked){reject("CLEAR THE RAMP");return;}
        // When there is too little room to steer straight into the bay,
        // first pull forward to set up a straight, controlled approach.
        bool stage=cmd==4&&!c.aligned&&c.port<12.35;
        bool trim=cmd==4&&c.aligned&&c.port<0;
        double goal=stage?12.5:trim?0.:8.;
        if(auto reason=scoutSurface(h,w,(cmd==3||stage?goal:c.port)+2.5)){
            reject(reason);return;
        }
        p.staging=stage;p.trim=trim;p.goal=goal;
        c.remote=cmd==3?1:-1;c.stopped=false;c.holdTime=0;
        units[roverIndex].parked=false;
    }
    if(cmd==5)c.stopped=true;
    if(cmd==6){c.stopped=false;c.holdTime=0;}
    c.blocked=blocked&&(c.travel!=c.target||c.remote);
    bool pause=c.stopped||c.blocked;
    // Manual driving stays within the bay guides. Leave steering unrestricted outside.
    if(pilot&&abs(c.port)<6.9&&abs(c.forward)<2.6){
        V travel=a.attitude.inverse().rotate(b.velocity);
        if(scoutWidth(c)>1.59 && (travel.x*c.forward>0 || travel.y*c.port<0)){
            s.u.rightToe=s.u.throttle=0;s.u.leftToe=s.u.brake=1;
        }
    }
    if(!pause)c.travel+=clamp(c.target-c.travel,-dt,dt);
    auto phase=[&](double start,double duration){
        double t=clamp((c.travel-start)/duration,0.,1.);return t*t*(3-2*t);
    };
    c.doors=phase(0,3);c.lift=phase(3,4);c.ramp=phase(7,2);c.locks=1-phase(9,2);
    if(c.travel==11&&c.target==11&&c.coupled){
        c.coupled=false;units[roverIndex].parked=false;s.u={};s.rig->parking=true;
    }
    if(c.remote)scoutDrive(h,s,dt,pause);
    else p.staging=p.trim=false;
    c.status=c.blocked?"CLEAR THE RAMP":c.stopped?"STOPPED - RESUME":c.remote>0?"ROLLING OUT":
        c.remote<0?(p.staging?"SETTING UP":"RECOVERING"):
        c.target!=c.travel?(c.target?"DEPLOYING":"SECURING"):c.travel==0?"SECURED":
        c.aboard?"ON DECK - SECURE":c.recoverable?"RECOVER READY":"DEPLOYED";
    c.guidance=c.status;
    if(!c.remote&&!c.stopped&&c.travel==11&&c.target==11&&!c.blocked){
        if(c.aboard)c.guidance=pilot?"PARKED - TAB TO EXIT":"ON DECK - SECURE";
        else if(c.recoverable)c.guidance=pilot?"READY - TAB TO EXIT":"PRESS IN TO RECOVER";
        else if(auto reason=scoutLimit(c))c.guidance=c.status=reason;
    }
    if(p.noticeTime>0&&!c.blocked)c.status=c.guidance=p.notice;
}
