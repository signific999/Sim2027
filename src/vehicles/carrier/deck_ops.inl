int rail=-1,wire=-1;
double stroke=0;
bool shooting=false,tracking=false;
V previousTip,wireCatch;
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
    wire=-1;tracking=false;host=s;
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
    V tip=local(rig->tailHook);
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
        a.z=c.z=wireCatch.z;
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
            // Equal tension on both legs pulls an off-centre hook toward
            // the landing line. Apply the resultant at the trailing tip.
            tip.z=max(tip.z,wireCatch.z);
            V pull=(a-tip).unit()+(c-tip).unit();
            double payout=(tip-wireCatch).dot(along);
            // Target 90 m of runout. Account for the current engine force
            // and cap tension per unit aircraft mass on each leg.
            double remaining=max(.25,90.-payout);
            double demand=max(4.,forward*forward/(2*remaining))+b.force.dot(q.rotate(along))/b.mass;
            double tension=clamp(demand/max(.5,-pull.dot(along)),0.,22.);
            if(pull.dot(along)<0)
                b.apply(q.rotate(pull*(b.mass*tension)),q.rotate(tip)-arm);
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
}
