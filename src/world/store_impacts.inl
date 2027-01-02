// Transient audio events, separate from the physics and particle budgets.
struct StoreSound { unsigned serial; Camera at; int kind; bool radar; double age; };
vector<StoreSound> storeSounds;
unsigned storeSerial=0,storeHits[2]{},storeBursts[2]{};
void storeSound(const Camera &at,int kind,bool radar){
    if(storeSounds.size()>=32)storeSounds.erase(storeSounds.begin());
    storeSounds.push_back({++storeSerial,at,kind,radar,0});
}

// Normalized game damage. One scored event, with local surface damage and
// shared component effects. Never generate extra rounds for cosmetic sparks.
void storeDamage(Session &s,V point,const AirTarget::Mark *skin,double strength){
    using D=fleet::VehicleDamage;
    auto &d=s.damage;
    auto *systems=d.surfaces.empty()?nullptr:&s.rig->damageSystems;
    V normal=point.length()>.001?point.unit():Z;
    if(skin)d.strike(*skin,true,3*strength,systems);
    else d.record(D::Center,0,{-1,point,normal},true,false,strength);
    if(d.bodyOnly)return;
    auto zone=point.y>0?D::Port:D::Starboard;
    for(int slot:{d.slotFor(D::Center),d.slotFor(zone)}){
        d.components[slot].impair(.48*strength);
        D::serviceHit(systems,slot,.55*strength);
    }
    for(auto &part:d.surfaces)if(!part.detached){
        auto &binding=part.binding;
        auto center=d.pose(binding.node).apply(binding.center);
        double influence=max(0.,1.-(center-point).length()/12.);
        part.damage=min(1.,part.damage+strength*influence);
    }
    auto &b=s.vehicle.body;
    V push=b.attitude.rotate(normal)*(-strength*2.);
    b.velocity=b.velocity+push;
    b.L=b.L+b.attitude.rotate(point).cross(push*b.mass);
}

bool storeContact(World &w,Session &host,Session::StoreFlight &f,const Camera &start,
                  V travel,double tick,double lag){
    bool radar=host.rig->stores[f.station].radar;
    double first=1.000001;
    AirTarget::Mark skin{};
    Session *hit=nullptr;
    bool direct=false;
    for(auto &unit:units){
        auto &s=*unit.sim;
        auto &d=s.damage;
        if(&s==&host||d.blocks.empty()||s.origin.planet!=start.planet)continue;
        auto &b=s.vehicle.body;
        V from=delta(s.origin,start)+b.velocity*(lag+tick),step=travel-b.velocity*tick;
        if(from.length()>d.bound+step.length())continue;
        auto inv=b.attitude.inverse();
        if(d.intersect(inv.rotate(from),inv.rotate(step),first,skin)){
            direct=true;hit=&s;
        }
        // A practice aircraft also has a coarse collision volume so a
        // near pass through gaps between the animated meshes still counts.
        if(d.surfaces.empty()||hit==&s)continue;
        double t=clamp(-from.dot(step)/max(1e-12,step.dot(step)),0.,1.);
        if(t<first&&(from+step*t).length()<=min(5.,s.vehicle.spec.span*.3)){
            direct=false;hit=&s;first=t;
        }
    }
    V facade{};
    bool roof=false;
    bool building=w.body==Body::Earth&&w.buildings&&w.buildings->intersect(
        start.lon,start.lat,start.alt,travel,first,facade,roof);
    auto column=w.water(f.at.lon,f.at.lat);
    bool ground=false;
    if(f.at.alt<=column.level){
        double t=travel.z<0?clamp((column.level-start.alt)/travel.z,0.,1.):1.;
        if(t<first){first=t;ground=true;building=false;}
    }
    if(first>1.)return false;
    Camera at=start;
    at.translate(travel.x*first,travel.y*first);
    at.alt+=travel.z*first;
    bool water=ground&&column.wet();
    if(ground)at.alt=column.level;
    if(ground||building)hit=nullptr;
    ++storeBursts[radar];
    if(hit)++storeHits[radar];
    double remaining=lag+(1-first)*tick;
    for(auto &unit:units){
        auto &s=*unit.sim;
        if(s.damage.blocks.empty()||s.origin.planet!=at.planet)continue;
        auto &body=s.vehicle.body;
        V point=delta(s.origin,at)+body.velocity*remaining;
        double strength=&s==hit?1.:max(0.,1.-point.length()/12.);
        if(strength>0)storeDamage(s,body.attitude.inverse().rotate(point),
            &s==hit&&direct?&skin:nullptr,strength);
    }
    storeSound(at,water?2:1,radar);
    effects.storeBurst(at,hit?hit->vehicle.body.velocity:V{},radar,water);
    if(building)effects.buildingHit(at,facade,roof,true);
    if(ground)effects.surfaceHit(at,Z,water?Surface::Dirt:host.material(at.lon,at.lat),
                                  water,true,0,0,0,f.velocity);
    return true;
}

void updateStores(World &w,double dt,bool launch){
    erase_if(storeSounds,[&](auto &event){event.age+=dt;return event.age>6;});
    for(size_t id=0;id<units.size();++id){
        auto &s=*units[id].sim;
        if(s.flights.empty())continue;
        refreshStoreCourses(s);
        s.advanceStores(w,dt,[&](auto &f,const Camera &start,V travel,double tick,double lag){
            return storeContact(w,s,f,start,travel,tick,lag);
        });
        for(auto &f:s.flights)if(f.age>=.2&&f.age<3.)
            effects.storeTrail(f.at,f.velocity,f.attitude.rotate(X),dt,
                               s.rig->stores[f.station].radar,(id<<8)+f.station+1);
    }
    int station=storeControls(w,launch);
    auto *s=driver();
    if(station>=0&&s->releaseStore(station,storeTarget)){
        auto &f=s->flights.back();
        storeSound(f.at,0,s->rig->stores[station].radar);
        effects.storeLaunch(f.at,f.velocity);
        if(!storeCount(*s,storeMode))s->seekerCue=0;
    }
}
