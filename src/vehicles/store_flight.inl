// Session owns the flight even if the pilot switches vehicles. The station
// retains its immutable mesh, so no vehicle loads occur during release.
struct StoreFlight {
    int station;
    Camera at;
    Q attitude;
    V velocity,wind;
    double age=0;
    int target=-1;
    bool guided=false;
    V course{}; // World-space direction from the current game contact.
};
vector<StoreFlight> flights;
double storeClock=0;
int seekerCue=0; // Cockpit only, refreshed with sight selection each update.

void storeDrag(const Environment &env){
    auto &b=vehicle.body;
    V flow=env.wind-b.velocity;
    V drag=flow*(.5*env.atmosphere().density*flow.length());
    for(auto &s:rig->stores)if(s.attached)
        b.apply(drag*s.dragArea,b.attitude.rotate(s.position));
}

bool releaseStore(int index,int target=-1){
    if(!rig||unsigned(index)>=rig->stores.size())return false;
    auto &s=rig->stores[index];
    if(!s.attached||!rig->damageSystems.powered()||!gunsArmed)return false;
    auto &b=vehicle.body;
    V p=s.position,arm=b.attitude.rotate(p);
    V omega=b.omega(b.attitude,b.L);
    Camera at=origin;
    at.translate(arm.x,arm.y);
    at.alt+=arm.z;
    Q mounted=b.attitude*s.orientation;
    flights.push_back({index,at,mounted,b.velocity+omega.cross(arm)-b.attitude.rotate(Z)*3,environment().wind,0,target,target>=0,mounted.rotate(X)});
    // Initial dry mass and inertia include the installed inventory.
    s.attached=false;
    vehicle.spec.dry-=s.mass;
    vehicle.massMoment=vehicle.massMoment-p*s.mass;
    b.mass-=s.mass;
    V tensor{p.y*p.y+p.z*p.z,p.x*p.x+p.z*p.z,p.x*p.x+p.y*p.y};
    b.inertia=b.inertia-tensor*s.mass;
    V rate=b.attitude.inverse().rotate(omega);
    b.L=b.attitude.rotate({rate.x*b.inertia.x,rate.y*b.inertia.y,rate.z*b.inertia.z});
    return true;
}

template<class Contact>
void advanceStores(World &w,double dt,Contact contact){
    constexpr double tick=1./120;
    storeClock+=dt;
    while(storeClock+1e-10>=tick){
        storeClock-=tick;
        erase_if(flights,[&](StoreFlight &f){
            auto &s=rig->stores[f.station];
            // Arcade steering shared by both sights. Ease toward the cue
            // without changing speed. A lost cue leaves the existing flight
            // integrator and last motor orientation intact.
            if(f.guided&&f.age>=.2){
                V forward=f.attitude.rotate(X);
                V axis=forward.cross(f.course);
                auto turn=Q::rotation(axis*(2.*tick));
                f.attitude=turn*f.attitude;
                f.velocity=turn.rotate(f.velocity);
            }
            V relative=f.velocity-f.wind;
            double rho=air(Planet(f.at.planet),f.at.alt).density;
            V acceleration=relative*(-.5*rho*relative.length()*s.dragArea/s.mass)-Z*surfaceGravity(f.at.planet);
            if(f.age>=.2 && f.age<3.)acceleration=acceleration+f.attitude.rotate(X)*65.;
            f.velocity=f.velocity+acceleration*tick;
            V travel=f.velocity*tick;
            Camera start=f.at;
            f.at.translate(travel.x,travel.y);
            f.at.alt+=travel.z;
            f.age+=tick;
            return contact(f,start,travel,tick,storeClock)||f.age>=30;
        });
    }
    if(flights.empty())storeClock=0;
}

// Standalone session tests have no scene to receive impact events.
void advanceStores(World &w,double dt){
    advanceStores(w,dt,[&](auto &f,const Camera &,V,double,double){
        return f.at.alt<=w.water(f.at.lon,f.at.lat).level;
    });
}

void drawStores(const Camera &camera,GPU &gpu,bool vr,double magnification){
    Vehicle pose(Spec{});
    for(auto &f:flights){
        if(camera.planet!=f.at.planet)continue;
        pose.body.attitude=f.attitude;
        pose.body.velocity=f.velocity;
        rig->stores[f.station].model->draw(gpu,pose,delta(camera,f.at)*(-1.),vr,magnification,false);
    }
}
