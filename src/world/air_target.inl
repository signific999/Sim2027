// Range navigation only. Damage and collision state live on each vehicle.
struct AirTarget {
    using Mark=fleet::VehicleDamage::Mark;
    int id=-1;
    double speed=0,height=0,power=0,pitchBias=0;
    V course;
    double trimPitch=0;
    void init(const Element &item,int index,Session &s){
        auto &b=s.vehicle.body;
        speed=b.velocity.length();height=s.origin.alt;power=s.lever;
        course=b.attitude.rotate(X);course.z=0;course=course.unit();
        if(id>=0||!s.rig||s.vehicle.spec.kind!=Kind::Wing||s.origin.planet!=Body::Earth||speed<=0)
            throw runtime_error("Invalid aerial practice target");
        if(!item.attrs.empty()){
            auto profile=fleet::legacy::damageProfile(item,*s.rig,true);
            if(profile.ids.size()==s.rig->damageProfile.ids.size())
                profile.ids=s.rig->damageProfile.ids;
            profile.surfaces=s.rig->damageProfile.surfaces;
            s.damage.bind(profile);
        }
        if(s.damage.bodyOnly)throw runtime_error("Air target requires flight damage components");
        if(s.damage.jet)trimPitch=b.attitude.rotate(X).z;
        s.damage.enableMesh(*s.rig);
        id=index;
    }
    void fly(Session &s,double dt){
        auto &v=s.vehicle;
        auto &b=v.body;
        auto q=b.attitude;
        V rate=q.inverse().rotate(b.omega(q,b.L));
        double turn=b.velocity.dot(Z.cross(course));
        double bank=clamp(.08*turn,-.24,.24);
        double climb=clamp(.3*(height-s.origin.alt),-4.,4.)-b.velocity.z;
        double error=trimPitch+clamp(.02*climb,-.12,.12)-q.rotate(X).z;
        pitchBias=clamp(pitchBias+dt*error,-.45,.45);
        s.u.roll=clamp(3*(bank-q.rotate(Y).z)-rate.x,-1.,1.);
        s.u.pitch=clamp(3*error+.45*rate.y+pitchBias,-1.,1.);
        s.u.throttle=s.lever=clamp(power+.04*(speed-b.velocity.dot(course)),0.,1.);
    }
} drone;
fleet::VehicleDamage &targetDamage()const{return units.at(drone.id).sim->damage;}
