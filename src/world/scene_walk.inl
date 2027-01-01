// Shared first-person steering and travel in the cabin and on the ground.
bool returningForward=false;
V walkingSpeed{};
void steer(double turn,double tilt,double dt,double &yaw,double &pitch,double neutral,bool center){
    if(center)returningForward=true;
    else if(abs(turn)+abs(tilt)>1e-8)returningForward=false;
    if(returningForward){
        // Critically damped shortest turn, retaining the incoming angular velocity.
        auto settle=[dt](double error,double &rate){
            double slope=rate+16*error,decay=exp(-16*dt);
            rate=(rate-16*dt*slope)*decay;
            return (error+dt*slope)*decay;
        };
        yaw=settle(remainder(yaw,2*pi),yawRate);
        pitch=neutral+settle(pitch-neutral,pitchRate);
        if(abs(yaw)+abs(pitch-neutral)+abs(yawRate)+abs(pitchRate)<.0005){
            yaw=0;pitch=neutral;yawRate=pitchRate=0;returningForward=false;
        }
    }else{
        yaw+=smoothLook(turn,yawRate,dt);
        double next=pitch+smoothLook(tilt,pitchRate,dt);
        pitch=neutral+clamp(next-neutral,-1.5,1.5);
        if(abs(next-pitch)>1e-8)pitchRate=0;
    }
}
V travelStep(const Actions &a,double dt,double pace){
    using namespace input;
    double forward=clamp(a.axis("ActorWalkForward","ActorWalkBackward")+value[Forward]-value[Backward],-1.,1.);
    double right=value[Right]-value[Left];
    V target=V{forward,-right,0}*(pace/max(1.,hypot(forward,right)));
    constexpr double tau=.11;
    V change=(target-walkingSpeed)*(-expm1(-dt/tau));
    walkingSpeed=walkingSpeed+change;
    if(walkingSpeed.length()<.0001)walkingSpeed={};
    return target*dt-change*tau;
}
static constexpr double rampEnd=-18.82;
static double bearingOf(const Session &s){
    V f=s.vehicle.body.attitude.rotate(X);
    return atan2(f.x,f.y);
}
static V shipLocal(const Session &s,const Camera &c){
    return s.vehicle.body.attitude.inverse().rotate(delta(s.origin,c));
}
int aftShip(const Camera &c)const{
    for(int i=0;i<int(units.size());i++){
        auto &s=*units[i].sim;
        if(!s.model.raceta)continue;
        auto p=shipLocal(s,c);
        if(p.x<-12.5&&p.x>-23&&abs(p.y)<3&&abs(p.z+2.3)<2)return i;
    }
    return -1;
}
void enterRamp(int index,V local){
    auto &s=*units[index].sim;
    occupied=viewed=index;units[index].parked=false;
    s.walking=true;s.rig->seat=s.rig->vrSeat=local;
    azimuth=remainder(walker.yaw-bearingOf(s),2*pi);
    elevation=.28+walker.pitch;seatAdjust=0;walkingOn=nullptr;message.clear();
}
void leaveRamp(Session &s,V p,World &w){
    walker=s.origin;
    auto v=s.vehicle.body.attitude.rotate(p);
    walker.translate(v.x,v.y);
    walker.yaw=bearingOf(s)+azimuth;
    walker.pitch=elevation-.28;walker.mounted=false;
    s.walking=false;s.clearAxes();s.lever=0;
    units[occupied].parked=true;occupied=viewed=-1;
    ground(w);
}
// Resolve a walking step in the vessel frame. Grounding against a world
// vertical on a rolling deck can leave the next step inside a padded rail.
static V deckStep(const Session &s,V start,V travel,double eye){
    constexpr double skin=.001;
    V size{.21,.21,eye*.5-.08};
    V pos=start-Z*(eye*.5);
    auto &walls=s.rig->walkBarriers;
    // Clear the shallowest face first, including both faces at a corner.
    // Never change floors to escape a horizontal obstruction.
    for(int pass=0;pass<8;pass++){
        double best=1e9;
        V push{};
        for(auto &b:walls){
            V p=b.local(pos),r=b.half+size;
            if(abs(p.z)>=r.z || abs(p.x)>=r.x || abs(p.y)>=r.y)continue;
            double x=r.x-abs(p.x),y=r.y-abs(p.y);
            if(min(x,y)>=best)continue;
            best=min(x,y);
            push=x<y?b.along*copysign(x+skin,p.x):b.across*copysign(y+skin,p.y);
        }
        if(best==1e9)break;
        pos=pos+push;
    }
    // Sweep to first contact, then keep the tangent component of the
    // remaining step. Two horizontal contacts suffice for a corner.
    for(int pass=0;pass<2;pass++){
        double first=1;
        V normal{};
        for(auto &b:walls){
            V p=b.local(pos),r=b.half+size;
            double enter=-1e9,leave=first;
            V axis{};
            auto slab=[&](double x,double dx,double extent,V n){
                if(abs(dx)<1e-10)return abs(x)<extent;
                double a=(-extent-x)/dx,c=(extent-x)/dx;
                if(min(a,c)>enter){enter=min(a,c);axis=n;}
                leave=min(leave,max(a,c));
                return enter<leave;
            };
            if(!slab(p.x,travel.dot(b.along),r.x,b.along) || !slab(p.y,travel.dot(b.across),r.y,b.across) ||
               !slab(p.z,travel.z,r.z,Z) || enter<0)continue;
            first=enter;normal=axis;
        }
        if(first==1){pos=pos+travel;break;}
        double speed=travel.dot(normal);
        double t=max(0.,first-skin/abs(speed));
        pos=pos+travel*t;
        if(normal.z)break;
        travel=(travel-normal*speed)*(1-t);
    }
    return pos+Z*(eye*.5)-start;
}
void groundTravel(V travel,World &w){
    Camera candidate=walker;
    double east=sin(walker.yaw)*travel.x-cos(walker.yaw)*travel.y;
    double north=cos(walker.yaw)*travel.x+sin(walker.yaw)*travel.y;
    bool onSoil=(walker.planet==Body::Moon || walker.planet==Body::Mars) &&
                (east || north) && !walkingOn && !lunar::Hub::inside(walker,eyeHeight);
    if(onSoil)w.boulderStep(walker.lon,walker.lat,walker.alt-eyeHeight,east,north);
    candidate.translate(east,north);
    if(!w.traversable(candidate.lon,candidate.lat))return;
    if((travel.x||travel.y) && walkingOn && !walkingOn->rig->walkBarriers.empty()){
        auto &s=*walkingOn;
        V from=shipLocal(s,walker),to=shipLocal(s,candidate);
        V step=deckStep(s,from,to-from,eyeHeight);
        V move=s.vehicle.body.attitude.rotate(step);
        candidate=walker;
        candidate.translate(move.x,move.y);
        candidate.alt+=move.z;
        if(!w.traversable(candidate.lon,candidate.lat))return;
    }
    int i=aftShip(candidate);
    if(i>=0){
        auto &s=*units[i].sim;
        auto p=shipLocal(s,candidate),old=shipLocal(s,walker);
        if(s.rampReady()&&p.x>rampEnd&&abs(p.y)<1.22){
            if(old.x<=rampEnd&&abs(p.y)<.74){walker=candidate;enterRamp(i,p);return;}
            return;
        }
        if(p.x>-15.9&&abs(p.y)<1.4)return;
    }
    if((travel.x||travel.y)&&clearOfHulls(candidate)&&(w.local.empty()||hub.walk(walker,candidate,eyeHeight))){
        if(effects.detail && onSoil && abs(walker.alt-eyeHeight-w.ground(walker.lon,walker.lat))<.12)
            effects.treads.walk(walker,candidate);
        walker=candidate;message.clear();
    }
    ground(w);
}
void cabinTravel(Session &s,V travel,double dt,World &w){
    static constexpr short deck[114][33]={
#include "src/vehicles/raceta/raceta_floor.inl"
    };
    auto old=s.rig->seat;
    V p=old+Q::rotation(Z*(-azimuth)).rotate(travel);
    // Door planes and floor breakpoints measured in the imported body frame.
    if(s.inner<1||!s.innerWanted){
        if(old.x>-11.45)p.x=max(-11.22,p.x);
        else p.x=min(-11.68,p.x);
    }
    if(!s.rampReady())p.x=max(p.x,-12.36);
    // Slide along the jamb instead of snapping sideways on a diagonal approach.
    if(p.x<-10.6&&abs(p.y)>.73){
        if(old.x>=-10.6)p.x=-10.6;
        else if(abs(old.y)>.73)p.y=copysign(min(abs(old.y),abs(p.y)),old.y);
        else p.y=clamp(p.y,-.73,.73);
    }
    if(p.x<=rampEnd&&s.rampReady()){leaveRamp(s,p,w);return;}
    double floorZ;
    if(p.x< -11.25){
        if(p.x>=-11.45)floorZ=-1.59+.35*(p.x+11.25);
        else if(p.x>=-12.75)floorZ=-1.66+.077*(p.x+11.45);
        else if(p.x>=-15.75)floorZ=-1.76+.31*(p.x+12.75);
        else floorZ=-2.69+.34*(p.x+15.75);
        if(p.x<-18.25){
            auto c=s.origin;
            auto offset=s.vehicle.body.attitude.rotate(p);
            c.translate(offset.x,offset.y);
            double end=w.surfaceAt(c.lon,c.lat,c.alt)-s.origin.alt;
            floorZ=lerp(floorZ,end,clamp((-18.25-p.x)/(-18.25-rampEnd),0.,1.));
        }
    }else{
        p.x=min(p.x,16.1);p.y=clamp(p.y,-4.,4.);
        auto sample=[](V v){return deck[45+int(round(4*v.x))][16+int(round(4*v.y))];};
        auto allowed=[&](V v){
            if(sample(v)<-165)return false;
            for(auto &station:s.rig->views){
                auto dist=[&](V a){return hypot(a.x-station.eye.x,a.y-station.eye.y);};
                if(dist(v)<.36&&dist(v)<dist(old))return false;
            }
            return true;
        };
        if(!allowed(p)){
            V slide={p.x,old.y,old.z};
            if(allowed(slide))p=slide;
            else {p.x=old.x;if(!allowed(p))return;}
        }
        floorZ=sample(p)*.01;
    }
    double height=floorZ+eyeHeight;
    p.z=lerp(old.z,height,1-exp(-dt*(p.x<-10?30:15)));
    if(p.x<-18.25)p.z=lerp(p.z,height,clamp((-18.25-p.x)/.57,0.,1.));
    s.rig->seat=s.rig->vrSeat=p;
}
