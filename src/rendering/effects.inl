// Simulate once per scene update. Positions are metres in a moving ENU frame,
// independent of the vehicle that emitted the particle and of either VR eye.
struct Effects {
#include "src/vehicles/animation/treads.inl"
    enum Kind { Cloud=0,Fragment=1,Flame=2,Glow=3,Spray=4,Heat=5,Drop=10,Ripple=11,Scar=12,Column=13,Foam=14,SkinChip=15,Trail=16,Sheet=17 };
    struct Particle {
        Kind kind;
        V p,v,color;
        double radius,growth,alpha,life,gravity,drag,age=0;
        int emitter=-1;
        double height=0;
    };
    struct Source {
        V local;
        double fire=0,age=0,cooldown=0,wet=0;
        WindField::Flow flow;
    };
    struct Jet {V p,dir; double width,burn,power; bool rocket;};
    struct Light {V p,color;double radius;};
    int detail=2;
    unsigned seed=4567;
    Camera anchor;
    vector<Particle> pool;
    vector<Source> sources;
    vector<Jet> jets;
    vector<Light> lamps;
    double clock=0;
    // Inputs for independent impact events and powered projectiles are geodetic.
    // Submit after update and before draw, once per simulation step.
    void hit(const Camera &at,V velocity,double strength,bool hot){
        if(at.planet==anchor.planet)impact(delta(anchor,at),velocity,strength,hot);
    }
    void missile(const Camera &at,V velocity,V exhaustDir,double diameter,double power,double dt){
        if(at.planet!=anchor.planet)return;
        double gas=clamp(air(Planet(at.planet),at.alt).density/1.225,0.,1.);
        plume(delta(anchor,at),exhaustDir,velocity,diameter,power,power,true,dt,gas);
    }
    double random01(){
        seed=1664525u*seed+1013904223u;
        return double(seed>>8)/16777216.;
    }
    V jitter(){return V{random01()-.5,random01()-.5,random01()-.5}*2.;}
    size_t budget()const{return detail==0?0:detail==1?512:detail==2?1536:GPU::particleLimit;}
    int emitter=-1;
    double emitterSurface=0;
    void spawn(Particle p){
        p.emitter=emitter;
        p.height=emitter>=0?p.p.z-emitterSurface:0;
        if(pool.size()<budget())pool.push_back(p);
    }
    // Fractional emission avoids a frame-rate-dependent minimum of one puff.
    int count(double expected){
        return int(min(double(budget()-min(budget(),pool.size())),expected*(detail==1?.38:detail==2?.72:1.)+random01()));
    }
    void impact(V p,V velocity,double strength,bool hot=true){
        if(!detail)return;
        strength=clamp(strength,.1,3.);
        for(int i=count(30*strength);i>0;i--){
            V v=velocity*.15+(jitter()+Z)*((2+random01()*6)*strength);
            bool spark=hot&&i%2;
            spawn({spark?Glow:Fragment,p,v,spark?V{1,.32,.018}:V{.22,.17,.13},
                spark?.065:.035+.09*random01(),0,1,.38+random01(),1,.55});
        }
        for(int i=count(10*strength);i>0;i--)
            spawn({Cloud,p,(jitter()+Z)*strength,{.19,.155,.135},.34,1.6,.73,2+random01(),-.08,.7});
        if(hot)spawn({Glow,p,{}, {1,.41,.07},2.6*strength,1,2,.21,0,0});
    }
#include "impact.inl"
    // Entry point for structural damage, including local hit coordinates in metres.
    void damage(size_t id,const Session &s,V local,double severity,bool ignite){
        if(!detail||severity<=0)return;
        if(sources.size()<=id)sources.resize(id+1);
        auto &src=sources[id];
        auto &b=s.vehicle.body;
        V p=delta(anchor,s.origin)+b.attitude.rotate(local);
        impact(p,b.velocity,severity,ignite);
        if(ignite&&s.immersion<.25&&s.origin.planet==Body::Earth&&s.origin.alt<15000){
            src.local=local;src.age=0;src.fire=clamp(severity,.2,2.);
        }
    }
    // Shared by vehicle outlets and transient projectile emitters.
    void plume(V p,V dir,V velocity,double diameter,double power,double burn,bool rocket,double dt,double air){
        if(!detail||power<=0||diameter<=0||dir.length()<.001||jets.size()>=budget())return;
        double width=clamp(diameter,.025,12.);
        dir=dir.unit();
        jets.push_back({p,dir,width,burn,power,rocket});
        if(burn>.03)lamps.push_back({p+dir*width,V{1,.28,.07}*(burn*8*width),width*7});
        double rate=(rocket?60.:12.)*power*air;
        for(int k=count(dt*rate);k>0;k--){
            double age=dt*random01();
            V v=velocity*.45+dir*(rocket?38.:14.)+jitter()*width;
            spawn({Cloud,p+(v-velocity)*age+jitter()*(width*.14),v,
                rocket?V{.62,.62,.61}:V{.145,.14,.14},width*.42,rocket?2.1:1.35,
                rocket?.42:.125,rocket?3.2:1.65,-.02,2.8});
        }
    }
    #include "vapor.inl"
    #include "store_effects.inl"
    void emit(size_t id,Session &s,double dt,World &world){
        auto &src=sources[id];
        auto &v=s.vehicle;
        auto &b=v.body;
        V base=delta(anchor,s.origin),vel=b.velocity;
        auto point=[&](V p){return base+b.attitude.rotate(p);};
        double distance=base.length();
        double lod=clamp((6000-distance)/4800.,0.,1.);
        auto env=s.environment();
        double gas=clamp(env.atmosphere().density/1.225,0.,1.);
        src.cooldown=max(0.,src.cooldown-dt);
        if(v.impactSpeed>7&&src.cooldown==0&&!s.isDeck()&&s.immersion<.05){
            damage(id,s,v.impactPoint,min(2.,v.impactSpeed/15),v.impactSpeed>14&&v.fuel>0);
            src.cooldown=2;
        }
        if(src.fire){
            src.age+=dt;
            if(src.age>50||s.immersion>.25||gas<.025)src.fire=0;
            double strength=src.fire*clamp((50-src.age)/10.,0.,1.);
            int sites=1+(v.fuel>0?int(min(2.,src.age*.18*strength)):0);
            for(int k=0;k<sites&&strength>0;k++){
                // Spread inward along a damaged, fuel-bearing body.
                V local=src.local;
                if(k)local=local*(1-.32*k)+Z*(.3*k);
                V p=point(local);
                double size=strength*(k?.6:1.);
                lamps.push_back({p+Z*.45,V{1,.24,.035}*(size*(9+sin(clock*22)*2)),7*size});
                for(int i=count(dt*lod*(k?26:56));i>0;i--){
                    V offset=jitter()*(.38*size);
                    spawn({Flame,p+offset,vel*.88+jitter()+Z*2.8,{1,.85,.21},.58*size,.36,.88,.28+.52*random01(),-.32,1.5});
                }
                for(int i=count(dt*lod*16);i>0;i--)
                    spawn({Cloud,p+Z*size,vel*.66+Z*3+jitter(),{.043,.038,.033},size,1.35,.82,4+random01()*3,-.38,.68});
            }
        }
        if(!lod){src.wet=s.immersion;return;}
        if(s.model.raceta){
            for(double side:{-1.,1.}){
                if(v.spool>.01)plume(point({-13.93,side*5.65,.28}),b.attitude.rotate(X)*-1,vel,1.1,v.spool,v.spool,true,dt*lod,gas);
                for(int j=0;j<2;j++){
                    V jet=s.liftJets[(side<0?0:2)+j];
                    double level=clamp(4*jet.length()/s.model.spec.rating,0.,1.);
                    if(level>.01)plume(point({j?8.:-6.,side*3.,-1.7}),b.attitude.rotate(jet.unit())*(-1),vel,.6,level,level,true,dt*lod,gas);
                }
            }
            double intensity=s.wash*clamp(1-s.clearanceM/16.,0.,1.);
            treads.scour(id,s.origin,intensity);
            for(int j=count(dt*lod*intensity*320);j>0;--j){
                double angle=random01()*6.283185;
                V dir{cos(angle),sin(angle),0};
                V at=base-Z*(s.clearanceM+3.80)+dir*(3+random01()*5);
                V out=dir*(6+random01()*12)+Z*(.6+random01()*2);
                if(world.body==Body::Mercury||world.body==Body::Moon||world.body==Body::Europa||world.body==Body::Enceladus)spawn({Fragment,at,out,{.55,.53,.51},.028,.004,.9,2*out.z/surfaceGravity(world.body),1,0});
                else spawn({Cloud,at,out,world.body==Body::Mars?V{.6,.25,.12}:V{.46,.41,.32},.3,1.8,.28,1.3,.1,1.1});
            }
        }else if(s.rig){
            for(auto &e:s.rig->engines)if(e.jet&&e.rpm>0&&e.force>0)
                for(auto &n:e.outlets)
                    plume(point(n.position-n.axis*n.visualOffset),b.attitude.rotate(n.axis)*(-1),vel,n.diameter,
                          max(.05,e.spool),e.burner,false,dt*lod,gas);
        }else if(v.thrust>0){
            bool rocket=v.spec.engine==Engine::Rocket;
            if(rocket||v.spec.engine==Engine::Turbojet||v.spec.engine==Engine::Turbofan)
                for(auto &part:s.model.parts)if(part.name=="Nozzle")
                    plume(point(part.center-X*(part.size.x*.5)),b.attitude.rotate(X)*(-1),vel,part.size.y,
                          v.spool,rocket?v.spool:0,rocket,dt*lod,gas);
        }
        for(auto &w:v.spec.wheels)if(w.load>0&&w.radius>0&&w.groundSpeed>2){
            if(w.surface==Surface::Regolith){
                bool moon=world.body==Body::Mercury||world.body==Body::Moon||world.body==Body::Europa||world.body==Body::Enceladus;
                V at=point(w.steeredMount(w.roadAngle)+Z*w.compression)-Z*(w.radius-.045);
                double energy=clamp(.035*w.groundSpeed+.18*w.slipSpeed,0.,1.);
                for(int j=count(dt*lod*energy*90);j>0;j--){
                    double lift=.23+random01()*energy*1.55;
                    V direction=jitter()*.35-vel.unit()*(.4+energy);
                    direction.z=lift;
                    if(moon)spawn({Fragment,at,direction,{.44,.42,.4},.017,.004,.83,2*lift/surfaceGravity(world.body),1,0});
                    else spawn({Cloud,at,direction+env.wind*.36,{.57,.245,.113},.055,.42,.29,1.25,.11,.84});
                }
                continue;
            }
            double smoke=1;
            if(world.body==Body::Earth && w.surface==Surface::Pavement){
                double wet=w.tireSurface.liquid(), snow=w.tireSurface.snowCover;
                smoke=w.tireSurface.rubber();
                bool aircraft=v.spec.wings || v.spec.kind==dyn::Kind::Wing || v.spec.kind==dyn::Kind::Rotor;
                double fast=aircraft?clamp((w.groundSpeed-24)/48.,0.,1.):0;
                // Water displacement needs rolling contact, not tire slip. Keep
                // spray local and leave room in the shared pool for other effects.
                double water=wet*(1-snow);
                if((water>0 || snow>0) && distance<160 && pool.size()<budget()/2){
                    double speed=clamp((w.groundSpeed-2)/24.,0.,1.);
                    double load=clamp(w.load*v.spec.wheels.size()/(b.mass*9.81),0.,1.);
                    double amount=(water+snow)*sqrt(load)*speed*(1+.65*fast+.45*w.tireSurface.depth());
                    double sprayLod=clamp((160-distance)/110.,0.,1.);
                    V center=point(w.steeredMount(w.roadAngle)+Z*w.compression);
                    V at=center-Z*(w.radius-.055);
                    V side=Z.cross(vel).unit();
                    int n=count(dt*sprayLod*amount*118);
                    for(int j=0;j<n && pool.size()<budget()/2;++j){
                        bool winter=snow>0 && random01()*(water+snow)<snow;
                        bool slush=winter && random01()<wet;
                        bool drop=detail>1 && distance<38 && random01()<.18;
                        double fan=random01()*2-1;
                        double lift=(.9+random01()*2.2)*(.55+.65*speed)*(1+.55*fast);
                        V pos=at-vel*((j+.2+.6*random01())*dt/n)+side*(fan*.095);
                        V out=vel*(.22+.12*random01())+side*(fan*(.44+1.45*speed+fast))+Z*lift;
                        // Heavier droplets fall first. Fine mist is entrained
                        // by the wake for a fraction of a second.
                        if(winter){
                            if(slush || drop)spawn({Fragment,pos,out,{.57,.59,.6},.025+.02*random01(),0,.76,
                                                    .2+.17*random01(),1,1.6});
                            else spawn({Cloud,pos,out,{.82,.86,.91},.12,.84,.29,.4+.33*random01(),.24,2.6});
                        }else if(drop)spawn({Drop,pos,out,{.85,.91,.98},.007+.009*random01(),0,.68,
                                       .12+.14*random01(),1,1.6});
                        else spawn({Spray,pos,out,{.67,.73,.79},(.082+.035*random01())*(1+.55*fast),.56+.36*speed+.55*fast,
                                    (.115+.075*speed)*sqrt(water),.29+.25*random01(),.38,3.1});
                    }
                }
                if(smoke<=0)continue;
            }
            bool dirt=w.surface==Surface::Dirt||w.surface==Surface::Grass;
            double level=smoke*clamp((dirt?w.groundSpeed*.4:w.slipSpeed-2.)/9.,0.,1.);
            V p=point(w.steeredMount(w.roadAngle)+Z*w.compression)-Z*(w.radius-.09);
            for(int i=count(dt*lod*level*45);i>0;i--)
                spawn({Cloud,p-vel*(random01()*dt),vel*.1+jitter()*.7+Z*.85,
                    dirt?V{.45,.305,.17}:V{.55,.56,.58},.13,dirt?1.1:.72,dirt?.32:.45,1+random01(),-.04,1.35});
        }
        if(s.immersion>0&&s.immersion<.95&&!s.isDeck()){
            bool entry=src.wet==0;
            double level=clamp((vel.length()-1)/8.,0.,1.);
            V p=base;p.z+=world.water(s.origin.lon,s.origin.lat).level-s.origin.alt;
            for(int i=count(level*lod*((entry?55.:0.)+dt*65));i>0;i--){
                V spray=(jitter()+Z)*(entry?6.:2.6);
                spawn({Cloud,p+jitter()*.3,vel*.22+spray,{.74,.89,1},.14,.65,.64,1.12,1,.55});
            }
        }
        src.wet=s.immersion;
    }
    void update(vector<Unit> &units,World &w,const Camera &camera,double dt){
        lamps.clear();jets.clear();
        if(!detail){trails.clear();sheets.clear();pool.clear();sources.clear();return;}
        clock+=dt;
        V shift=pool.empty()&&trails.empty()?V{}:delta(camera,anchor);
        anchor=camera;
        advanceVapor(shift,dt);
        double g=surfaceGravity(camera.planet);
        auto wind=camera.planet==Body::Earth?sea::weather.velocity():EarthWind{};
        // One gust sample per active source. Keep height relative to the
        // launch surface so moving the camera does not change plume drag.
        sources.resize(units.size());
        auto ambient=camera.planet==Body::Earth ?
            windField.sample(wind,camera.lon,camera.lat,camera.alt,w.waterTime) : WindField::Flow{};
        for(size_t i=0;i<units.size();i++){
            auto &at=units[i].sim->origin;
            sources[i].flow=at.planet==Body::Earth ?
                windField.sample(wind,at.lon,at.lat,at.alt,w.waterTime) : WindField::Flow{};
        }
        for(auto &p:pool){
            p.age+=dt;
            // Anchored impacts store their normal or peak column displacement in v.
            if(p.kind==Ripple||p.kind==Scar||p.kind==Column||p.kind==Foam){p.p=p.p+shift;continue;}
            p.p=p.p+shift+p.v*dt;
            // Drag moves airborne smoke, dust, spray and flames toward ambient flow.
            V impulse=Z*(-g*p.gravity*dt);
            if(p.kind==Cloud || p.kind==Flame || p.kind==Heat || p.kind==Spray || p.kind==Drop){
                p.height+=p.v.z*dt;
                bool attached=size_t(p.emitter)<sources.size();
                auto &flow=attached?sources[p.emitter].flow:ambient;
                if(p.emitter==-1 && camera.planet==Body::Earth && (sea::weather.wind>0 || windField.count)){
                    // Independent impacts and missiles have no vehicle surface.
                    Camera at=camera;
                    at.translate(p.p.x,p.p.y);
                    p.height=camera.alt+p.p.z-w.ground(at.lon,at.lat);
                    p.emitter=-2;
                }
                auto v=flow.atHeight(p.height);
                impulse=impulse+V{v.east,v.north,v.up}*(p.drag*dt);
            }
            p.v=(p.v+impulse)*(1/(1+p.drag*dt));
        }
        erase_if(pool,[](auto &p){return p.age>=p.life;});
        for(size_t i=0;i<units.size();i++){
            auto &s=*units[i].sim;
            if(!units[i].parked)treads.deposit(i,s);
            emitter=int(i);
            emitterSurface=s.windSurface-camera.alt;
            emit(i,s,dt,w);
            if(!units[i].parked)emitVapor(i,s,delta(anchor,s.origin),dt);
            emitter=-1;
        }
        // Store smoke is submitted just after the vehicle update.
        for(auto &t:trails)if(t.kind!=VaporSource::StoreSmoke)t.live=t.seen;
    }
#include "effects_draw.inl"
};
