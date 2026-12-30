int rail=-1,wire=-1;
double stroke=0;
bool shooting=false,tracking=false;
V previousTip,wireCatch;
double hookLift=0;
V hookTip() const {
    return rig->hookHinge.tip(rig->tailHook,hookLift);
}
map<int,Session*> occupiedRails,occupiedWires;
void releaseRail(){
    if(rail<0)return;
    auto &cat=host->rig->rails.at(rail);
    if(auto a=host->rig->findAct(cat.shield))a->target=a->shut;
    host->occupiedRails.erase(rail);
    rail=-1; shooting=false;stroke=0;
}
void attach(Session *s){
    if(s==host)return;
    releaseRail();
    if(wire>=0)host->occupiedWires.erase(wire);
    wire=-1;tracking=false;hookLift=0;host=s;
}
void deckForces(V arm,Controls &commands){
    bool launch=fire;fire=false;
    if(!rig||!host)return;
    auto &ship=*host->rig;
    auto &b=vehicle.body;
    auto q=host->vehicle.body.attitude;
    auto local=[&](V p){return q.inverse().rotate(arm+b.attitude.rotate(p));};
    V deckV=host->velocityAt(arm);
    V relative=q.inverse().rotate(b.velocity-deckV);
    auto deployed=[&](const char *name){
        auto a=rig->findAct(name);
        return a&&a->value==a->open&&a->target==a->open;
    };
    if(!shooting){
        if(!deployed("LaunchHook")||commands.gear<.99)releaseRail();
        else if(rail<0&&wire<0&&rig->launchSpeed>0&&relative.length()<4 &&
                b.attitude.rotate(Z).dot(q.rotate(Z))>.98){
            for(int i=0;i<int(ship.rails.size());i++){
                auto &cat=ship.rails[i];
                V offset=local(rig->launchBar)-cat.start;
                if(host->occupiedRails.count(i)||offset.length()>2.5||abs(offset.z)>.6)continue;
                if(b.attitude.rotate(X).dot(q.rotate(Q::rotation(Z*cat.angle).rotate(X)))<.98)continue;
                rail=i;host->occupiedRails[i]=this;
                if(auto a=ship.findAct(cat.shield))a->target=a->open;
                break;
            }
        }
    }
    if(rail>=0){
        auto &cat=ship.rails[rail];
        shooting|=launch;
        if(shooting)rig->parking=false;
        V dir=Q::rotation(Z*cat.angle).rotate(X);
        double speed=shooting?min(rig->launchSpeed,rig->launchSpeed*rig->launchSpeed*stroke/(2*cat.length)):0;
        V correction=cat.start+dir*(.5*speed*stroke)-local(rig->launchBar);
        correction.z=0;
        // Take up slack at walking speed. A late hookup must not snap the
        // wheels from a forward roll into a several m/s reverse slide.
        V target=dir*speed+correction*min(3.,.8/max(.001,correction.length()));
        V change=target-V{relative.x,relative.y,0};
        double limit=(shooting?42.:12.)*step;
        b.velocity=b.velocity+q.rotate(change*min(1.,limit/max(1e-9,change.length())));
        if(shooting){
            stroke+=step;
            if(speed>=rig->launchSpeed)releaseRail();
        }
    }
    bool down=deployed("Hook")&&rig->tailHook.length()>0;
    auto &hinge=rig->hookHinge;
    const bool hinged=down && hinge.node>=0;
    auto atAngle=[&](double angle){return local(hinge.tip(rig->tailHook,angle));};
    double oldLift=hookLift,deckLimit=0;
    V deckNormal{},wireForce{};
    hookLift=0;
    if(hinged){
        // Unilateral contact with the local support plane. Rotate the entire
        // shank about body Y, preserving length as the aircraft settles.
        V freeTip=atAngle(0);
        Ground floor;
        if(host->support(q.rotate(freeTip),floor,(rig->tailHook-hinge.pivot).length()) && floor.height>0){
            V point=freeTip+q.inverse().rotate(Z*floor.height);
            deckNormal=q.inverse().rotate(floor.normal);
            double lo=0,hi=hinge.travel;
            for(int k=0;k<16;k++){
                double mid=(lo+hi)*.5;
                if((atAngle(mid)-point).dot(deckNormal)<0)lo=mid;else hi=mid;
            }
            deckLimit=hi;
        }
        hookLift=max(deckLimit,oldLift-step*hinge.hold/hinge.damping);
    }
    V tip=local(hookTip());
    if(down&&tracking&&wire<0&&relative.x>7&&rail<0&&b.attitude.rotate(Z).dot(q.rotate(Z))>0){
        // Sweep the tip across each finite cable in deck coordinates.
        V travel=tip-previousTip;
        for(int i=0;i<int(ship.cables.size());i++){
            if(host->occupiedWires.count(i))continue;
            auto [a,c]=ship.cables[i];
            V span=c-a;
            double det=travel.cross(span).z;
            if(abs(det)<1e-10)continue;
            double t=(a-previousTip).cross(span).z/det;
            double u=(a-previousTip).cross(travel).z/det;
            if(min(t,u)<0||max(t,u)>1)continue;
            // The authored cable anchors sit above the steel. A deployed
            // hook trails on the surface, even as the struts compress.
            V cross=a+span*u;
            Ground floor;
            if(!host->support(q.rotate(cross),floor))continue;
            cross=cross+q.inverse().rotate(Z*floor.height);
            if(abs(cross.z-a.z)>1. || (previousTip+travel*t-cross).z>.15 || local({}).z<cross.z)continue;
            wire=i;host->occupiedWires[i]=this;
            wireCatch=cross;
            break;
        }
    }
    previousTip=tip;tracking=down;
    if(wire>=0){
        auto [a,c]=ship.cables[wire];
        if(!hinged)a.z=c.z=wireCatch.z;
        V along=Z.cross(c-a).unit();
        if(along.x<0)along=along*(-1);
        double forward=relative.dot(along);
        if(!down||forward<1.){
            host->occupiedWires.erase(wire);wire=-1;
            if(down){
                b.velocity=b.velocity-q.rotate(along*max(0.,forward));
                rig->parking=true;u.throttle=lever=0;
            }
        }else{
            // Each leg pulls toward its own fairlead. Keep the original
            // arresting engine schedule and mass-normalized tension limit.
            double drive=b.force.dot(q.rotate(along))/b.mass;
            auto cableForce=[&](V eye){
                V pull=(a-eye).unit()+(c-eye).unit();
                double braking=-pull.dot(along);
                if(braking<=0)return V{};
                double remaining=max(.25,90.-(eye-wireCatch).dot(along));
                double demand=max(4.,forward*forward/(2*remaining))+drive;
                double tension=clamp(demand/max(.5,braking),0.,22.);
                return pull*(b.mass*tension);
            };
            if(hinged){
                // Overdamped hinge, backward Euler. Balance cable torque
                // against hold-down and damping within the mechanical stops.
                V pivot=local(hinge.pivot);
                V axis=q.inverse().rotate(b.attitude.rotate(Y));
                double lo=deckLimit,hi=hinge.travel;
                for(int k=0;k<18;k++){
                    double mid=(lo+hi)*.5;
                    V eye=atAngle(mid);
                    double moment=(eye-pivot).cross(cableForce(eye)).dot(axis);
                    double resistance=hinge.hold+hinge.damping*(mid-oldLift)/step;
                    if(moment>resistance)lo=mid;else hi=mid;
                }
                hookLift=(lo+hi)*.5;
                tip=atAngle(hookLift);
            }else tip.z=max(tip.z,wireCatch.z);
            // The external wrench at the moving eye equals the pivot force
            // plus the remaining hinge moment. Do not add either twice.
            wireForce=cableForce(tip);
            b.apply(q.rotate(wireForce),q.rotate(tip)-arm);
            // Let the heavily loaded nose axle caster during payout. Project
            // the contact velocity along the deck normal into the steering
            // plane, including the roll and yaw rates of both vehicles.
            if(commands.gear>=.99)for(auto &wheel:vehicle.spec.wheels)if(wheel.steers){
                V up=q.rotate(Z),axis=b.attitude.rotate(Z);
                V nose=b.attitude.rotate(wheel.mount-Y*wheel.axleOffset)-up*(wheel.radius-wheel.compression);
                V v=velocityAt(nose)-host->velocityAt(arm+nose);
                V roll=b.attitude.inverse().rotate(v-up*(v.dot(axis)/max(.5,up.dot(axis))));
                rig->steering=clamp(atan2(roll.y,max(1.,roll.x)),-.65,.65);
                commands.steer=2*rig->steering;
                break;
            }
        }
    }
    if(hinged){
        if(deckLimit>0 && hookLift<=deckLimit+1e-5){
            // Only the portion of hinge resistance not carried by the wire
            // loads the steel. Never pull the hook down onto the deck.
            V link=tip-local(hinge.pivot);
            V axis=q.inverse().rotate(b.attitude.rotate(Y));
            double leverArm=link.cross(deckNormal).dot(axis);
            double moment=hinge.hold+hinge.damping*(hookLift-oldLift)/step-link.cross(wireForce).dot(axis);
            if(leverArm>0 && moment>0)
                b.apply(q.rotate(deckNormal*(moment/leverArm)),q.rotate(tip)-arm);
        }
        auto &node=rig->nodes.at(hinge.node);
        node.rotation=Q::rotation(Y*hookLift)*node.rotation;
    }
}
