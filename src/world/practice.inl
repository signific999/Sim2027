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
};
vector<PracticePanel> panels;
vector<PracticeRound> rounds;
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
    bool struck=false;
    if(drone.id>=0&&drone.id!=r.owner){
        auto &s=*units[drone.id].sim;
        auto &b=s.vehicle.body;
        auto inv=b.attitude.inverse();
        V relative=delta(s.origin,r.at)+b.velocity*(gunClock+dt);
        if(relative.length()<40)
            struck=drone.intersect(inv.rotate(relative),inv.rotate(step-b.velocity*dt),first,mark);
    }
    step=step*min(1.,first);
    r.at.translate(step.x,step.y);
    r.at.alt+=step.z;
    double ground=max(0.,w.ground(r.at.lon,r.at.lat));
    if(r.at.alt<=ground){
        r.at.alt=ground;
        effects.hit(r.at,{},r.cannon?.48:.22,false);
        return true;
    }
    if(struck)drone.strike(mark,r.cannon);
    else if(hit)hit->pulse=.24;
    else return false;
    ++units[r.owner].sim->rangeHits;
    effects.hit(r.at,{},r.cannon?.72:.32,true);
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
    for(auto &r:rounds)if(r.tracer){
        V p=delta(camera,r.at);
        glow(p,r.velocity*.003,clamp(p.length()*.0008,.035,.65)*(r.cannon?1.6:1.),
             r.cannon?V{5,2.8,.7}:V{4,1.1,.12});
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
