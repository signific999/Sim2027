// Practice panels are virtual vertical squares in the local east/up plane.
// Only rounds collide with them. Flight and scoring never read render state.
struct PracticePanel {
    Camera center;
    double half, pulse=0;
};
struct PracticeRound {
    Camera at;
    V velocity, wind;
    int owner;
    bool tracer;
    bool cannon=false;
    double age=0;
    double remaining=1;
    int ignore=-1;
    bool scored=false,bounced=false;
    double transit=0;
    bool intercepted=false;
};
unsigned penetrations=0,ricochets=0,internalHits=0,exits=0;
vector<PracticePanel> panels;
vector<PracticeRound> rounds;
// Run after cargo has joined the scene, including single-vehicle launches.
void bindVehicleDamage(){
    map<filesystem::path,shared_ptr<const fleet::VehicleDamage::Positions>> geometry;
    for(auto &unit:units){
        auto &s=*unit.sim;
        if(s.rig&&s.damage.vertices)geometry.emplace(s.rig->folder,s.damage.vertices);
    }
    for(auto &unit:units){
        auto &s=*unit.sim;
        if(!s.rig)continue;
        auto &d=s.damage;
        d.bindExterior(*s.rig);
        if(d.components.empty())continue;
        auto &positions=geometry[s.rig->folder];
        d.enableMesh(*s.rig,positions);
        positions=d.vertices;
    }
}
double gunClock=0;

void practicePanel(const Element &item,Camera center){
    fleet::Attributes a{item.attrs};
    double north=a.num("north"),east=a.num("east","0"),size=a.num("size");
    if(!(north>0&&north<=20000&&abs(east)<=20000&&size>=1&&size<=200)||panels.size()>=32)
        throw runtime_error("Invalid practicePanel distance, size or count");
    center.translate(east,north);
    panels.push_back({center,size*.5});
}

bool moveRound(PracticeRound &r,World &w,double dt){
    r.age+=dt;
    if(r.age>=4||r.at.planet!=w.body)return true;
    // Illustrative training trajectory with gravity and a small wind response.
    r.velocity=r.velocity+(r.wind-r.velocity)*(.18*dt)-Z*(surfaceGravity(w.body)*dt);
    return traceRound(r,w,dt);
}

// The gun clock is the time from this tick's end to the current scene.
// Preserve it when splitting a tick at an entry, exit or bounce. A round
// gets at most one continuation, so recursion is bounded to three segments.
bool traceRound(PracticeRound &r,World &w,double dt){
    if(dt<1e-10)return false;
    if(r.transit>0){
        if(r.ignore<0||r.ignore>=int(units.size()))return true;
        auto &s=*units[r.ignore].sim;
        auto &d=s.damage;
        if(d.poses.empty()||d.bodyOnly)return true;
        auto &b=s.vehicle.body;
        auto inv=b.attitude.inverse();
        V start=inv.rotate(delta(s.origin,r.at)+b.velocity*(gunClock+dt));
        V travel=inv.rotate(r.velocity-b.velocity)*dt;
        double length=travel.length();
        if(length<1e-8)return true;
        double limit=min(1.,r.transit/length);
        double t=2;
        AirTarget::Mark out{};
        // Ignore coincident triangles at the entry face.
        bool leave=d.intersect(start,travel*limit,t,out,nullptr,.002/(length*limit));
        double fraction=limit*(leave?t:1.);
        V end=start+travel*fraction;
        if(!r.intercepted&&d.interceptInternal(start,end,r.cannon,r.remaining,d.surfaces.empty()?nullptr:&s.rig->damageSystems)){
            r.intercepted=true;
            ++internalHits;
        }
        V offset=r.velocity*(fraction*dt);
        r.at.translate(offset.x,offset.y);r.at.alt+=offset.z;
        r.transit=max(0.,r.transit-length*fraction);
        if(!leave)return r.transit<1e-7;
        ++exits;
        out.normal=out.normal*(-1.);
        out.cannon=r.cannon;out.exit=true;
        if(d.marks.size()<128)d.marks.push_back(out);
        auto normal=b.attitude.rotate(d.pose(out.node).normal(out.normal));
        effects.skinHit(r.at,normal,b.velocity,r.cannon,r.remaining*.6);
        r.transit=0;
        r.remaining*=r.intercepted?.42:.72;
        r.velocity=b.velocity+(r.velocity-b.velocity)*sqrt(r.intercepted?.42:.72);
        return traceRound(r,w,dt*(1-fraction));
    }
    V step=r.velocity*dt;
    double first=2;
    PracticePanel *hit=nullptr;
    if(abs(step.y)>1e-8)for(auto &p:panels){
        V off=delta(r.at,p.center);
        double t=off.y/step.y;
        if(t<0||t>1||t>=first)continue;
        V d=step*t-off;
        if(max(abs(d.x),abs(d.z))<=p.half){first=t;hit=&p;}
    }
    AirTarget::Mark mark{};
    int struck=-1;
    const fleet::VehicleDamage::SurfaceState *fragment=nullptr;
    auto testVehicle=[&](int index){
        if(index==r.owner||index==r.ignore)return;
        auto &s=*units[index].sim;
        if(s.damage.blocks.empty()||s.origin.planet!=r.at.planet)return;
        auto &b=s.vehicle.body;
        auto inv=b.attitude.inverse();
        V relative=delta(s.origin,r.at)+b.velocity*(gunClock+dt);
        if(s.damage.intersect(inv.rotate(relative),inv.rotate(step-b.velocity*dt),first,mark)){
            struck=index;fragment=nullptr;
        }
        for(auto &f:s.damage.surfaces)if(f.detached&&!f.retired){
            auto q=f.body.attitude.inverse();
            V from=delta(f.location,r.at)+f.body.velocity*(gunClock+dt);
            if(s.damage.intersect(q.rotate(from),q.rotate(step-f.body.velocity*dt),first,mark,&f))
                {fragment=&f;struck=index;}
        }
    };
    for(int index=0;index<int(units.size());++index)testVehicle(index);
    V facadeNormal{};
    bool roof=false;
    bool building=w.body==Body::Earth&&w.buildings&&w.buildings->intersect(
        r.at.lon,r.at.lat,r.at.alt,step,first,facadeNormal,roof);
    step=step*min(1.,first);
    Camera start=r.at;
    auto sample=[&](double t){
        Camera pos=start;
        pos.translate(step.x*t,step.y*t);
        pos.alt+=step.z*t;
        return pos;
    };
    auto surface=[&](const Camera &pos){
        auto column=w.water(pos.lon,pos.lat);
        // Include raised road decks approached from above, not bridge roofs
        // over a round travelling below the span.
        if(pos.alt<=column.level+200&&roads::region(pos.lon,pos.lat)){
            auto deck=roads::atlas(pos.lon,pos.lat).flyover(pos.lon,pos.lat,start.alt);
            if(deck.height>column.level&&deck.height<=start.alt+.01)
                return WaterColumn{deck.height,deck.height};
        }
        return column;
    };
    r.at=sample(1);
    auto column=surface(r.at);
    if(r.at.alt<=column.level){
        // Only refine the terminal segment. This also clips it to any nearer
        // aircraft or scoring panel before deciding which event to deliver.
        double lo=0,hi=1;
        for(int i=0;i<7;i++){
            double t=(lo+hi)*.5;
            Camera point=sample(t);
            auto hitColumn=surface(point);
            if(point.alt<=hitColumn.level){hi=t;r.at=point;column=hitColumn;}
            else lo=t;
        }
        r.at.alt=column.level;
        if(!effects.detail)return true;
        if(column.wet()){
            effects.surfaceHit(r.at,Z,Surface::Dirt,true,r.cannon,0,0,0,r.velocity);
            return true;
        }
        double lon=r.at.lon,lat=r.at.lat,inset=0;
        auto material=units[r.owner].sim->material(lon,lat,&inset);
        auto contact=w.contact(lon,lat);
        V normal{contact.normal.x,contact.normal.z,contact.normal.y};
        if(roads::region(lon,lat)){
            auto deck=roads::atlas(lon,lat).flyover(lon,lat,start.alt);
            if(deck.height&&abs(deck.height-column.level)<.01){
                normal=V{-deck.east,-deck.north,1}.unit();
                material=Surface::Pavement;
            }
        }
        auto &weather=w.roadWeather;
        double hour=hours+w.waterTime/3600.;
        auto coating=weather.roadContact(lon,lat,column.level,inset,
            weather.lineAt(hour,hour-w.roadWeatherStart,w.roadWeatherSeed),weather.winter(hour));
        effects.surfaceHit(r.at,normal,material,false,r.cannon,coating.snowCover,coating.wetness,w.looseSand(lon,lat));
        return true;
    }
    if(building){
        effects.buildingHit(r.at,facadeNormal,roof,r.cannon);
        return true;
    }
    if(fragment){
        auto &b=fragment->body;
        V n=units[struck].sim->damage.fragmentPose(*fragment,mark.node).normal(mark.normal);
        effects.skinHit(r.at,b.attitude.rotate(n),b.velocity,r.cannon);
        return true;
    }
    if(struck<0&&!hit)return false;
    if(!r.scored){
        ++units[r.owner].sim->rangeHits;
        r.scored=true;
    }
    if(struck>=0){
        auto &s=*units[struck].sim;
        auto &b=s.vehicle.body;
        auto pose=s.damage.pose(mark.node);
        V local=pose.apply(mark.point);
        V at=b.attitude.rotate(local);
        V normal=b.attitude.rotate(pose.normal(mark.normal));
        V skinVelocity=b.velocity+b.omega(b.attitude,b.L).cross(at);
        V incoming=r.velocity-skinVelocity;
        double scale=s.damage.bodyOnly?1.:s.damage.impactScale(incoming,normal);
        bool eligible=!s.damage.bodyOnly&&r.ignore<0&&scale>.06;
        double incidence=abs(incoming.dot(normal))/max(1.,incoming.length());
        bool bounce=eligible&&incidence<.2;
        bool enter=eligible&&!bounce&&scale>=(r.cannon?.16:.25);
        s.damage.strike(mark,r.cannon,scale*(bounce?.45:enter?.8:1.),
                        bounce||s.damage.surfaces.empty()?nullptr:&s.rig->damageSystems);
        effects.skinHit(r.at,normal,skinVelocity,r.cannon,scale);
        if(!bounce&&!enter)return true;
        r.ignore=struck;
        if(bounce){
            ++ricochets;
            r.bounced=true;
            r.remaining=.32;
            r.velocity=skinVelocity+(incoming-normal*(2*incoming.dot(normal)))*sqrt(r.remaining);
        }else{
            ++penetrations;
            r.remaining=.72;
            r.transit=(r.cannon?3.:1.8)*scale;
            r.velocity=skinVelocity+incoming*sqrt(r.remaining);
        }
        return traceRound(r,w,dt*(1-first));
    }else if(hit){
        hit->pulse=.24;
        effects.skinHit(r.at,step.y>0?Y*(-1.):Y,{},r.cannon);
    }
    return true;
}

void updateGuns(World &w,double dt,bool safety,bool trigger,bool cannon=false){
    auto s=driver();
    bool enabled=s&&s->rig&&!s->rig->guns.empty()&&w.body==Body::Earth;
    if(enabled){
        if(safety&&!s->safetyHeld)s->gunsArmed=!s->gunsArmed;
        s->safetyHeld=safety;
    }
    if(!enabled&&rounds.empty()&&panels.empty())return;
    constexpr double tick=1./120;
    gunClock+=dt;
    while(gunClock+1e-10>=tick){
        gunClock-=tick;
        for(auto &panel:panels)panel.pulse=max(0.,panel.pulse-tick);
        erase_if(rounds,[&](auto &r){return moveRound(r,w,tick);});
        if(!enabled)continue;
        auto &body=s->vehicle.body;
        for(size_t i=0;i<s->rig->guns.size();++i){
            auto &g=s->rig->guns[i];
            auto &state=s->guns[i];
            state.flash=max(0.,state.flash-tick);
            bool fire=s->gunsArmed&&state.fired<g.rounds&&
                      (g.rotary?(trigger||cannon):(g.cannon?cannon:trigger));
            if(g.rotary){
                // Integrate shaft travel at 120 Hz. Disengaging the feed
                // stops shots immediately while the rotor coasts down.
                double old=state.spin;
                state.spin=clamp(old+tick*(fire?5.:-3.),0.,1.);
                if(!fire){state.phase=0;continue;}
                state.phase+=(old+state.spin)*.5*g.rate*tick;
                if(state.phase<1-1e-9)continue;
                state.phase=max(0.,state.phase-1);
                if(rounds.size()>=2048)continue;
            }else{
                state.cooldown=max(-tick,state.cooldown-tick);
                if(!fire){
                    state.cooldown=max(0.,state.cooldown);
                    continue;
                }
                if(state.cooldown>1e-10||rounds.size()>=2048)continue;
                if(state.cooldown<=-tick+1e-10)state.cooldown=0;
                state.cooldown+=1/g.rate;
            }
            ++state.fired;
            ++s->roundsFired;
            s->vehicle.spec.dry-=g.mass;
            state.flash=g.rotary?.018:.042;
            V muzzle=body.attitude.rotate(g.muzzle)-body.velocity*gunClock;
            Camera at=s->origin;
            at.translate(muzzle.x,muzzle.y);
            at.alt+=muzzle.z;
            V velocity=body.velocity+body.attitude.rotate(g.direction)*g.speed;
            rounds.push_back({at,velocity,s->environment().wind,occupied,
                              g.tracer>0&&(state.fired-1)%g.tracer==0,g.cannon});
            if(g.rotary&&effects.detail){
                V pos=delta(effects.anchor,at);
                effects.lamps.push_back({pos,{3.6,1.45,.28},2.3});
                if(state.fired%3==1)
                    effects.spawn({Effects::Cloud,pos,body.velocity*.62,{.53,.52,.49},.13,1.15,.43,.52,0,3});
            }else if(effects.detail)effects.spawn({Effects::Cloud,delta(effects.anchor,at),body.velocity*.45,
                {.57,.55,.50},.065,.7,.32,.32,0,3});
        }
    }
}

void drawGuns(GPU &gpu,const Camera &camera){
    for(auto &p:panels){
        V center=delta(camera,p.center);
        if(center.length()>6000)continue;
        for(int i=0;i<5;i++){
            GPU::DrawPart part{};
            double half=p.half*(1-.2*i);
            part.origin=SceneryArea::pack(center);
            part.x=SceneryArea::pack(X*half,.35);
            part.y=SceneryArea::pack(Y*(.04+i*.04));
            part.z=SceneryArea::pack(Z*half);
            part.color=i%2?XMFLOAT4{.96f,.96f,.9f,1}:p.pulse>0?
                XMFLOAT4{.05f,1,.28f,1}:XMFLOAT4{1,.065f,.012f,1};
            gpu.parts.push_back(part);
        }
    }
    if(!effects.detail)return;
    auto glow=[&](V pos,V axis,double radius,V color){
        if(gpu.sprites.size()<effects.budget())
            gpu.sprites.push_back({SceneryArea::pack(pos,radius),SceneryArea::pack(axis,Effects::Glow),
                {float(color.x),float(color.y),float(color.z),1}});
    };
    for(auto &r:rounds)if((r.tracer||r.bounced)&&!r.transit){
        V p=delta(camera,r.at);
        glow(p,r.velocity*.003,clamp(p.length()*.0008,.035,.65)*(r.cannon?1.6:1.),
             r.bounced?V{3.2,1.9,.55}:r.cannon?V{5,2.8,.7}:V{4,1.1,.12});
    }
    auto s=driver();
    if(!s||!s->rig)return;
    auto &body=s->vehicle.body;
    for(size_t i=0;i<s->rig->guns.size();i++)if(s->guns[i].flash>0){
        auto &g=s->rig->guns[i];
        V p=delta(camera,s->origin)+body.attitude.rotate(g.muzzle);
        double pulse=g.rotary?.72+.12*(s->guns[i].fired%5):1.;
        V axis=body.attitude.rotate(g.direction)*((g.cannon?.42:.24)*pulse);
        glow(p+axis,axis,g.cannon?.21:.13,{5,1.7,.25});
        glow(p+axis*.55,axis*.55,.065,{6,5,2});
    }
}
