// Transverse cradle. The frame is ship forward, port, up. A symmetric
// wheelbase permits nose-first and tail-first approaches from port.
struct ScoutPark {
    bool staging=false,trim=false;
    double goal=0,noticeTime=0;
    string notice;
} scoutPark;

static double scoutHeading(const Session::CargoPanel &c){return remainder(c.yaw,180.);}
static double scoutWidth(const Session::CargoPanel &c){
    double angle=scoutHeading(c)*rad;
    return abs(c.forward)+1.20*cos(angle)+2.30*abs(sin(angle));
}
static const char *scoutLimit(const Session::CargoPanel &c){
    if(c.travel!=11||c.target!=11)return "DEPLOY BAY FIRST";
    if(c.charge<=0)return "BATTERY EMPTY";
    if(c.port<-2.5)return "RETURN TO PORT SIDE";
    if(c.port>15)return "MOVE WITHIN 15 M";
    if(abs(c.forward)>2)return c.forward>0?"SHIFT TOWARD AFT":"SHIFT TOWARD BOW";
    if(abs(scoutHeading(c))>25)return "FACE ALONG RAMP";
    if(c.port<7 && scoutWidth(c)>1.57)return "PULL CLEAR OF RAMP";
    if(c.speed>.15)return "STOP THE ROVER";
    return nullptr;
}

template<class Clear>
bool scoutExit(const Session &s,World &w,Camera &outside,Clear clear)const{
    auto &h=*s.platform;
    auto q=h.vehicle.body.attitude;
    // Avoid the solid side pods even when the generic aircraft capsule
    // ends above the walker. Probe foot placement and a short walking step.
    auto valid=[&](Camera place){
        double floor=w.surfaceAt(place.lon,place.lat,place.alt-eyeHeight);
        for(V d:{V{},X*.32,X*(-.32),Y*.32,Y*(-.32)}){
            auto foot=place;
            foot.translate(d.x,d.y);
            double at=w.surfaceAt(foot.lon,foot.lat,floor);
            if(abs(at-floor)>.22 || !w.traversable(foot.lon,foot.lat)||w.water(foot.lon,foot.lat).wet())return false;
            foot.alt=at+eyeHeight;
            V p=q.inverse().rotate(delta(h.origin,foot));
            if(abs(p.x)<5 && abs(p.y)<4.55 && abs(p.z)<5)return false;
            if(!clear(foot))return false;
        }
        bool rock=false;
        w.rocks(place.lon,place.lat,3,[&](double x,double y,double,double r,double,double aspect){
            if(r*aspect>.18 && hypot(x,y)<r+.38)rock=true;
        });
        if(rock)return false;
        outside=place;outside.alt=floor+eyeHeight;
        return true;
    };
    auto &c=h.cargo;
    bool nearBay=abs(c.port)<7 && abs(c.forward)<3.2;
    if(!nearBay)for(double side:{1.,-1.})if(valid(door(s,side)))return true;
    if(nearBay){
        // Exit at a clear ramp shoulder rather than in a 45 cm gap.
        // Try the control-station side first. Keep the driver's heading.
        double end=c.port<0?-1.:1.;
        for(double side:{end,-end})for(double x:{2.16,-2.16,3.,-3.}){
            auto place=door(s,1);
            V d=q.rotate({x,side*5.35,-3.90+eyeHeight});
            place.lon=h.origin.lon;place.lat=h.origin.lat;place.alt=h.origin.alt+d.z;
            place.translate(d.x,d.y);
            if(valid(place))return true;
        }
    }
    return false;
}

bool scoutTraffic(const Session &h,const Session &s,int direction)const{
    auto &c=h.cargo;
    auto q=h.vehicle.body.attitude.inverse();
    auto conflict=[&](V p,double radius){
        if(abs(p.z+2.9)>2.5+radius)return false;
        // Reserve the full ramp and the rover's swept footprint, including
        // a conservative braking allowance in the direction of travel.
        if(abs(p.x)<1.88+radius && abs(p.y)<4.9+radius)return true;
        if(!direction)return false;
        if(abs(p.x)<1.88+radius && p.y>0 && p.y<max(11.,c.port+2.6)+radius)return true;
        double a=scoutHeading(c)*rad;
        V d=p-V{c.forward,c.port,0};
        double along=(d.y*cos(a)-d.x*sin(a))*direction;
        return abs(d.x*cos(a)+d.y*sin(a))<1.48+radius &&
               along>-2.64-radius && along<2.67+c.speed*c.speed+radius;
    };
    if(occupied<0 && conflict(q.rotate(delta(h.origin,walker)),0))return true;
    for(auto &u:units){
        auto *other=u.sim.get();
        if(other!=&h && other!=&s && other->origin.planet==h.origin.planet &&
           conflict(q.rotate(delta(h.origin,other->origin)),other->model.spec.bodyRadius))return true;
    }
    return false;
}

const char *scoutSurface(const Session &h,World &w,double extent)const{
    auto &c=h.cargo;
    auto q=h.vehicle.body.attitude;
    bool obstruction=false;
    w.rocks(h.origin.lon,h.origin.lat,extent+5,[&](double x,double y,double,double radius,double,double aspect){
        V p=q.inverse().rotate({x,y,0});
        if(radius*aspect>.14 && abs(p.x)<1.7+abs(c.forward)+radius && p.y>=-radius && p.y<=extent+radius)
            obstruction=true;
    });
    if(obstruction)return "ROCK IN PATH";
    for(double y=3;y<=extent;y+=.5){
        double width=1.2+(y>6?abs(c.forward):0.);
        for(double x:{-width,0.,width}){
            V off=q.rotate({x,y,-3.9});
            Camera p=h.origin;p.translate(off.x,off.y);
            if(!w.traversable(p.lon,p.lat)||w.water(p.lon,p.lat).wet())return "WATER IN PATH";
            if(abs(w.ground(p.lon,p.lat)-p.alt-off.z)>.34+max(0.,y-11)*.15)return "SLOPE TOO STEEP";
        }
    }
    return nullptr;
}

void scoutDrive(Session &h,Session &s,double dt,bool pause){
    auto &c=h.cargo;
    auto &p=scoutPark;
    int dir=(p.staging||p.trim)?1:c.remote;
    int orientation=abs(c.yaw)>90?-1:1;
    double heading=scoutHeading(c)*rad;
    double remaining=dir>0?p.goal-c.port:c.port;
    double speed=s.vehicle.body.velocity.dot(h.vehicle.body.attitude.rotate(Y))*dir;
    if(c.charge<=0||c.holdTime>55||abs(c.forward)>3||abs(heading)>50*rad||
       (dir<0&&c.port<7&&scoutWidth(c)>1.59)){
        c.stopped=pause=true;
        p.notice=c.charge<=0?"BATTERY EMPTY":"STOP AGAIN TO TAKE OVER";
        p.noticeTime=8;
    }
    if(!pause)c.holdTime+=dt;
    // Feedback curvature in metres, with yaw damping reversed when backing.
    // Convert to the Scout steering section's 30 deg lock, 1.2 exponent
    // and 25 mph speed fade. Never overwrite position or wheel rotation.
    auto &b=s.vehicle.body;
    double traction=clamp(surfaceGravity(s.origin.planet)/9.81,.12,1.);
    double slew=b.omega(b.attitude,b.L).dot(h.vehicle.body.attitude.rotate(Z));
    double prediction=(1-traction)*.62;
    double vx=b.velocity.dot(h.vehicle.body.attitude.rotate(X));
    double cross=c.forward+prediction*vx;
    double curvature=clamp(.59*cross-1.46*dir*(heading+prediction*slew),-.36,.36);
    if(p.staging){
        // Reserve steering travel to begin the return leg pointing at the ramp.
        double preAim=clamp(-.34*c.forward,-.58,.58);
        double toGo=remaining-(1.-traction)*.18;
        double reach=clamp(.32*toGo,.03,1.5);
        double error=heading+prediction*slew-preAim;
        if(abs(error)>reach)curvature=clamp(-2.*error,-.36,.36);
    }
    double angle=atan(1.55*curvature);
    bool turning=abs(angle)>.2||abs(heading)>.07||abs(c.forward)>.2;
    double pace=lerp(turning?.26:1.,1.25,traction);
    double demand=min(pace,sqrt(max(0.,lerp(.19,.68,traction)*(remaining-.025))));
    s.u={};s.vehicle.gear=dir*orientation;s.rig->car.running=true;
    s.rig->parking=pause||remaining<.05;
    s.u.steer=clamp(copysign(pow(abs(angle)/(30*rad),1./1.2),angle)*(1+abs(speed)*2.2369363/25),-1.,1.)*orientation;
    s.u.roll=-s.u.steer;
    s.u.rightToe=s.u.throttle=s.rig->parking?0.:clamp((demand-speed)*.8+.055,0.,.55);
    s.u.leftToe=s.u.brake=s.rig->parking?1.:clamp((speed-demand)*1.4,0.,1.);
    if(!pause&&remaining<.05&&c.speed<(p.staging?.17:.06)){
        s.u={};s.vehicle.gear=0;
        if(p.staging)p.staging=false;
        else c.remote=0;
    }
}


bool scoutBoarding(const Session &s,double &best)const{
    auto &h=*s.platform;
    auto &c=h.cargo;
    if(c.ramp!=1 || abs(c.port)>=7 || abs(c.forward)>3.2)return false;
    V p=h.vehicle.body.attitude.inverse().rotate(delta(h.origin,walker));
    if(abs(p.y)<4.5 || abs(p.z+2.1)>1.5)return false;
    double d=hypot(abs(p.x)-2.16,abs(p.y)-5.35);
    if(d>1.4||d>=best)return false;
    best=d;return true;
}
