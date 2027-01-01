#pragma once
// Resume is a live simulation checkpoint. Share the numeric vehicle codec with
// recordings, but keep the file format, launch data and continuation state separate.
namespace resume {
using recording::Archive;
inline void require(bool ok){
    if(!ok)throw runtime_error("Incompatible or damaged session. Check the original scenario and vehicles.");
}
inline filesystem::path path(){return input::profile().parent_path()/L"LastSession.simstate";}
constexpr unsigned version=9, limit=128*1024*1024;
inline Archive read(const filesystem::path &file,unsigned &format){
    ifstream in(file,ios::binary|ios::ate);
    auto length=in.tellg();
    require(length>12 && length<=limit+12);
    in.seekg(0);
    unsigned header[3]{};
    in.read(reinterpret_cast<char*>(header),sizeof header);
    require(header[0]==0x37325353 && header[1]>=1 && header[1]<=version);
    format=header[1];
    Archive a;
    a.reading=true;
    a.data.resize(size_t(length)-sizeof header);
    in.read(a.data.data(),a.data.size());
    require(in.good() && recording::checksum(a.data)==header[2]);
    return a;
}
inline Archive read(const filesystem::path &file){
    unsigned format;
    return read(file,format);
}
inline void commit(const filesystem::path &file,const Archive &a){
    require(!a.data.empty() && a.data.size()<=limit);
    filesystem::create_directories(file.parent_path());
    auto tmp=file;
    tmp+=L"."+to_wstring(GetCurrentProcessId())+L".tmp";
    try{
        ofstream out(tmp,ios::binary|ios::trunc);
        out.exceptions(ios::failbit|ios::badbit);
        unsigned header[]={0x37325353,version,recording::checksum(a.data)};
        out.write(reinterpret_cast<const char*>(header),sizeof header);
        out.write(a.data.data(),a.data.size());
        out.close();
        if(!MoveFileExW(tmp.c_str(),file.c_str(),MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH))
            throw system_error(GetLastError(),system_category(),"Replacing previous session");
    }catch(...){error_code ec;filesystem::remove(tmp,ec);throw;}
}
inline void body(Archive &a,Body &b){
    int id=int(b);a(id);require(unsigned(id)<worldCount);b=Body(id);
}
inline void cameraState(Archive &a,Camera &c){
    body(a,c.planet);
    a(c.clearance,c.viewZoom,c.mounted,c.orbitPitch,c.mount,c.lon,c.lat,c.alt,c.yaw,c.pitch,c.speed,
      c.hour,c.startHour,c.homeIndex,c.approaching,c.landingTime,c.landingStart,c.startPitch);
    for(auto &v:c.flightAxes)a(v.x,v.y,v.z,v.w);
    require(c.viewZoom>0 && unsigned(c.homeIndex)<size(places));
}
inline void launch(Archive &a,Launch &c,unsigned format=version){
    string entry=places[c.location].id;
    string zone=c.zone?c.zones.at(c.zone).name:narrow(c.zones.front().info.TimeZoneKeyName);
    if(zone.empty())zone="local";
    auto &d=c.start;
    a(entry,zone,d.wYear,d.wMonth,d.wDay,d.wHour,d.wMinute,d.wSecond,d.wMilliseconds,
      c.actor,c.vehicle,c.startupProfile,c.livery,c.scenario,c.space,c.orbitName,c.iceSurface,c.venusView,c.venusDay,
      c.seaState,c.whitecaps,c.cloudPreset,c.cloudBase,c.cloudTop,c.cloudCover,c.cloudDensity,c.cloudEast,c.cloudNorth);
    auto &w=c.weather;
    editorLaunch::weather(a,w,format);
    if(format>=3)editorLaunch::preview(a,c);
    else if(a.reading)c.editor={};
    if(format>=4 && entry==editorLaunch::temporaryId){
        auto point=editorLaunch::temporary;
        editorLaunch::pointData(a,point);
        if(format>=9)a(point.roadDeck);
        else if(a.reading)point.roadDeck=false;
        if(a.reading)editorLaunch::installPoint(move(point));
    }
    if(a.reading){
        c.location=placeIndex(entry);
        require(unsigned(c.location)<size(places) && unsigned(c.seaState)<=4);
        c.zone=c.zoneIndex(zone);
        c.validate();w.validate();w.validateAir();
        if(!c.vehicle.empty())require(find(c.vehicles.begin(),c.vehicles.end(),c.vehicle)!=c.vehicles.end());
    }
}
inline void cruiser(Archive &a,fleet::Session &s){
    for(auto &key:s.cruiserHeld)a(key);
    auto &sv=s.svs;
    a(sv.mode,sv.previous,sv.level,sv.gain,sv.next,sv.conflict,sv.warnings,sv.hazard,sv.accel,sv.planet);
    require(unsigned(sv.mode)<4 && unsigned(sv.previous)<4);
    auto &x=s.ext;
    a(x.tab,x.scene,x.aim,x.active,x.master,x.search,x.tracking,x.brightness,x.tilt,x.pan,x.dip,x.heat,
      x.jets[0],x.jets[1],x.jets[2],x.head,x.overrides,x.mask);
    cameraState(a,x.target);
    require(unsigned(x.scene)<size(x.scenes) && unsigned(x.aim)<size(x.aims));
    a(s.trendHead,s.trendSize,s.trendTime,s.trendBody,s.trendDestination,s.trendTransit);
    require(s.trendHead<s.trend.size() && s.trendSize<=s.trend.size());
    for(auto &p:s.trend)a(p.speed,p.vertical,p.clearance,p.load,p.lift,p.altitude,p.range,p.closure,p.drift);
    auto &l=s.cabin;
    int pressure=int(s.pressureMode);
    a(s.throttleReady,s.toesReady,s.orbitQueued,s.noticeUntil,s.notice,s.targetAttitude,s.walking,
      s.pages[0],s.pages[1],s.focusPanel,s.lastSeat,s.hudMode,s.targetBody,s.displayGain,s.boostDisplay,
      s.armedBody,s.requestedBody,s.mapMode,s.departureBody,s.arrivalInclination,s.routeBends,s.dayCapture,
      s.armedUntil,s.rangeRate,s.previousRange,s.previousTime,s.previousTarget,s.previousTransit,
      s.innerWanted,s.outerWanted,s.cycling,s.toCabin,s.inner,s.rear,s.extension,s.chamber,s.cycleStart,s.cycleTime,
      l.on,l.preset,l.gain,s.gearDown,s.bays,s.mains,s.noseFold,pressure,s.cabinKpa,s.cabinRate,s.chamberLinked,
      s.siteBody,s.siteIndex,s.siteMode,s.activeEntry,s.siteLon,s.siteLat,s.standOff,s.scanAt,s.flyingSite,
      s.siteClear,s.diverted,s.commandedSink,s.commandedGround,s.landingShift,s.siteTraffic,s.expedite,
      s.acceleratedSeconds,s.climbQ,s.climbPeakQ,s.climbLimit);
    require(unsigned(pressure)<=2 && unsigned(l.preset)<5 && unsigned(s.targetBody)<worldCount);
    s.pressureMode=decltype(s.pressureMode)(pressure);
    for(int j=0;j<4;j++)a(l.level[j],l.actual[j]);
    for(auto &layout:s.layout){
        int value=int(layout);a(value);require(unsigned(value)<3);layout=fleet::Session::Layout(value);
    }
}
inline void unitState(Archive &a,fleet::Session &s){
    cameraState(a,s.origin);
    recording::state(a,s);
    a(s.zoom,s.orbit,s.elevation,s.trailMode,s.packC,s.cabinKW,s.solarHeight,s.weatherClock,
      s.hardwarePower,s.hardwareYaw,s.fire,s.pilotDrawTime,s.headingSampleTime,s.pilotHeadingRad,
      s.pilotPitch,s.pilotBank,s.pilotVelocity);
    // Keep the original input prefix byte-compatible with versions 1-4.
    for(int i=0;i<input::GunSafety;++i)a(s.held[i]);
    if(s.model.raceta)cruiser(a,s);
    if(!s.rig)return;
    auto &r=*s.rig;
    auto &l=r.exteriorLights;
    int beam=int(l.beam);
    a(r.view,r.radarFeet,r.sweep,r.sweepRate,l.master,l.position,l.antiCollision,l.formation,l.flood,l.refuel,beam);
    require(unsigned(beam)<4 && r.view<max<size_t>(1,r.views.size()));
    l.beam=decltype(l.beam)(beam);
    a(r.seat,r.vrSeat);
    if(a.reading && !r.views.empty())r.pitch=r.views[r.view].pitch;
    for(auto &h:r.heli.hubs)a(h.flapRate,h.flapAccel,h.flapReady);
    a.match(unsigned(r.heli.stabilizers.size()));
    for(auto &tail:r.heli.stabilizers)a(tail.force);
    auto &lens=r.landingLights;
    int mode=int(lens.mode);
    a(r.optic.spanFt,r.optic.rangeYd,mode,lens.stabilized);
    require(unsigned(mode)<=4);
    lens.mode=decltype(lens.mode)(mode);
    if(s.isDeck()){
        if(a.reading || s.panels.empty())s.refreshDeck(0);
        a.match(unsigned(s.panels.size()));
        for(auto &p:s.panels)a(p.rate,p.du,p.dv);
    }
    for(auto &w:s.vehicle.spec.wheels)a(w.rearRatio,w.coordinated,w.parallel);
    for(auto &key:s.deckHeld)a(key);
    if(r.radar){
        a.match(unsigned(r.radar->keys.size()));
        for(auto &key:r.radar->keys)a(key.held);
    }
    a.match(unsigned(r.car.commands.size()));
    for(auto &cmd:r.car.commands)a(cmd.held);
    auto &car=r.car;
    auto &signal=car.turnSignals;
    int dir=int(signal.direction);
    a(dir,signal.hazards,signal.phase,car.brightness,car.cameraYaw,car.cameraPitch,car.zoom);
    require(unsigned(dir)<3);
    signal.direction=decltype(signal.direction)(dir);
    for(int j=0;j<6;j++)a(car.yaw[j],car.pitch[j],car.mirrorZoom[j]);
    a.match(unsigned(r.car.switches.size()));
    for(auto &[key,on]:r.car.switches){
        string name=key;a(name,on);require(name==key);
    }
    auto &lamps=r.cruiserLamps;
    a(lamps.clock,lamps.steer,lamps.tilt,lamps.search,lamps.status);
    for(auto &v:lamps.gain)a(v);
}
inline void effectsState(Archive &a,pilot::Effects &fx){
    a(fx.seed,fx.clock,fx.emitter,fx.emitterSurface);
    cameraState(a,fx.anchor);
    a.list(fx.pool);
    require(fx.pool.size()<=GPU::particleLimit);
    for(auto &p:fx.pool){
        int kind=int(p.kind);
        a(kind,p.p,p.v,p.color,p.radius,p.growth,p.alpha,p.life,p.gravity,p.drag,p.age,p.emitter,p.height);
        require(unsigned(kind)<=5);
        p.kind=decltype(p.kind)(kind);
    }
    a.list(fx.sources);
    for(auto &s:fx.sources){
        auto &m=s.flow.mean,&v=s.flow.variation;
        a(s.local,s.fire,s.age,s.cooldown,s.wet,m.east,m.north,m.up,v.east,v.north,v.up,s.flow.uniform);
    }
    a.list(fx.jets);
    for(auto &j:fx.jets)a(j.p,j.dir,j.width,j.burn,j.power,j.rocket);
    a.list(fx.lamps);
    for(auto &l:fx.lamps)a(l.p,l.color,l.radius);
    auto &t=fx.treads;
    cameraState(a,t.origin);
    a(t.cursor);a.list(t.marks);
    require(t.marks.size()<=16384 && t.cursor<max<size_t>(1,t.marks.size()));
    for(auto &m:t.marks)a(m.x,m.y,m.dx,m.dy);
    unsigned count=unsigned(t.previous.size());a(count);require(count<=65536);
    if(a.reading){
        t.dirty=true;t.previous.clear();
        for(unsigned i=0;i<count;i++){
            size_t id=0,wheel=0;dyn::V v;
            a(id,wheel,v);t.previous.emplace(make_pair(id,wheel),v);
        }
    }else for(auto &[k,v]:t.previous){
        auto key=k;a(key.first,key.second,v);
    }
}
inline void sceneState(Archive &a,pilot::Scene &s,unsigned format=version){
    effectsState(a,s.effects);
    a(s.button,s.snapHeld,s.stationHeld);
    for(auto &key:s.lockHeld)a(key);
    a(s.occupied,s.viewed,s.mode,s.message,s.eyeHeight,s.seatHeight,s.zoom,s.hours,s.seatAdjust,
      s.azimuth,s.elevation,s.distanceScale,s.yawRate,s.pitchRate,s.returningForward,s.walkingSpeed,s.transferBearing);
    cameraState(a,s.walker);cameraState(a,s.fixed);
    auto &h=s.hub;
    a(h.outer,h.inner,h.pressure,h.request,h.hangar,h.shutter,h.opening,h.moving,h.openTime,h.hiss);
    auto &e=s.expedition;
    a(e.visible,e.started,e.zoom,e.target,e.marked,e.distance,e.used,e.startEnergy,e.hold,e.noticeTime,e.elapsed,e.notice,e.mast);
    cameraState(a,e.home);cameraState(a,e.mark);cameraState(a,e.last);
    a.list(e.path);for(auto &p:e.path)cameraState(a,p);
    unsigned units=unsigned(s.units.size());a(units);
    // Earlier practice flights had no trailing target. Keep their original roster.
    if(a.reading&&format<6&&s.drone.id>=0&&s.drone.id==int(s.units.size())-1&&units==unsigned(s.drone.id)){
        s.units.pop_back();s.drone={};
    }
    require(units==s.units.size());
    auto valid=[&](int i){return i>=-1 && i<int(s.units.size());};
    require(valid(s.occupied)&&valid(s.viewed));
    int deck=-1;
    if(!a.reading && s.walkingOn)
        for(int i=0;i<int(s.units.size());i++)if(s.units[i].sim.get()==s.walkingOn)deck=i;
    a(deck);
    require(valid(deck) && (deck<0 || s.units[deck].sim->isDeck()));
    if(a.reading)s.walkingOn=deck<0?nullptr:s.units[deck].sim.get();
    unsigned n=unsigned(s.savedViews.size());a(n);require(n<=65536);
    auto view=[&](auto key,auto &v){
        a(key.first,key.second,v.yaw,v.height,v.magnification,v.distance,v.eye);
        cameraState(a,v.anchor);
        if(a.reading)s.savedViews.emplace(key,v);
    };
    if(a.reading){
        s.savedViews.clear();
        for(unsigned j=0;j<n;j++){pilot::Scene::ViewState v;view(pair<int,string>{},v);}
    }else for(auto &[k,v]:s.savedViews)view(k,v);
    for(auto &u:s.units){
        auto &sim=*u.sim;
        string id=u.id,type=sim.type;
        int host=-1;
        if(!a.reading && sim.host){
            for(int i=0;i<int(s.units.size());i++)if(s.units[i].sim.get()==sim.host)host=i;
            require(host>=0);
        }
        a(id,type,u.parked,host);
        require(id==u.id && type==sim.type && valid(host));
        unitState(a,sim);
        if(a.reading){
            sim.host=host<0?nullptr:s.units[host].sim.get();
            require(!sim.host || (sim.host!=&sim && sim.host->isDeck()));
            sim.occupiedRails.clear();sim.occupiedWires.clear();
            require(sim.rail>=-1 && sim.wire>=-1);
        }
    }
    if(a.reading)for(auto &u:s.units){
        auto &v=*u.sim;
        if(v.wire>=0)require(v.host && unsigned(v.wire)<v.host->rig->cables.size() && v.host->occupiedWires.emplace(v.wire,&v).second);
        if(v.rail>=0)require(v.host && unsigned(v.rail)<v.host->rig->rails.size() && v.host->occupiedRails.emplace(v.rail,&v).second);
    }
}

inline void journey(Archive &a,SpaceFlight &f){
    body(a,f.source);body(a,f.destination);
    auto &p=f.planned;auto &q=f.initial;
    a(f.active,f.elapsed,f.zoom,f.departure,f.targeted,f.siteKnown,f.siteLon,f.siteLat,f.lead,
      f.shipStart,f.shipTangent,q.x,q.y,q.z,q.w,p.a,p.b,p.departure);
    require(unsigned(p.a)<worldCount && unsigned(p.b)<worldCount);
    a.list(p.bends);for(auto &b:p.bends)a(b.u,b.width,b.delta);
}
inline void atlasState(Archive &a,OrbitAtlas &m,GPU &gpu){
    int id=m.id,site=m.site;
    bool surface=m.surface;
    a(id,site,surface);
    require(id>=-1 && id<int(size(m.targets)));
    if(id<0)return;
    if(a.reading){
        if(m.id!=id)m.select(gpu,id);
        if(surface && (!m.surface || m.site!=site)){m.site=site;m.land(gpu);}
        if(!surface && m.surface)m.select(gpu,id);
    }
    a(m.longitude,m.latitude,m.distance,m.phase,m.offsetDays,m.from,m.elapsed,m.oldLon,m.oldLat,m.oldRange,
      m.pan,m.oldPan,m.seekDay,m.east,m.north,m.heading,m.tilt,m.lift,m.infrared,m.venusView,m.vx,m.vz,m.vy,
      m.speed,m.descent,m.descending,m.descentStart,m.descentTime,m.descentPitch);
    require(m.from>=-1 && m.from<int(size(m.targets)));
}
inline void snapshot(Archive &a,World &world,GPU &gpu,Camera &eye,pilot::Scene &scene,SpaceFlight &flight,
                     OrbitAtlas &atlas,sea::Controls &water,double &seconds,pilot::Actor &actor,unsigned format=version){
    for(auto &key:actor.previous)a(key);
    Body current=world.body;
    body(a,current);
    journey(a,flight);
    if(a.reading)flight.select(world,gpu,current);
    a(seconds,world.waterTime,world.seaState);
    require(seconds>=0 && unsigned(world.seaState)<=4);
    if(a.reading){gpu.waterTime=world.waterTime;gpu.seaState=world.seaState;}
    auto &b=water.base;auto &sw=sea::swell;
    a(water.preset,water.bodyId,water.amount,water.previous,b.count,b.east,b.north,b.wind,
      sw.from,sw.period,sw.spread,sw.lon,sw.lat,sw.moderateHeight);
    require(b.count>=0 && b.count<=15 && floor(b.count)==b.count);
    for(auto &r:b.rules)a(r.id,r.state,r.scale,r.weight,r.lon,r.lat,r.radius,r.blend);
    cameraState(a,eye);
    if(a.reading)water.update(world,eye,false,0,gpu);
    atlasState(a,atlas,gpu);
    a.match(world.native?1:0);
    if(world.native)atlasState(a,*world.native,gpu);
    sceneState(a,scene,format);
    if(format>=5){
        for(auto &u:scene.units){
            auto &s=*u.sim;
            unsigned n=s.rig?unsigned(s.rig->guns.size()):0;
            unsigned stored=n;a(stored);
            if(format<8&&stored==0)continue; // Legacy aircraft without native gun state.
            require(stored==n);
            if(!n)continue;
            a(s.gunsArmed,s.safetyHeld,s.rangeHits);
            if(a.reading){s.roundsFired=0;s.vehicle.spec.dry=s.model.spec.dry;}
            for(unsigned i=0;i<n;i++){
                auto &state=s.guns[i];
                auto &g=s.rig->guns[i];
                a(state.fired,state.cooldown,state.flash);
                if(format>=8&&g.rotary){
                    a(state.spin,state.phase);
                    require(state.spin>=0&&state.spin<=1&&state.phase>=0&&state.phase<1);
                }
                require(state.fired>=0&&state.fired<=g.rounds&&state.cooldown>=-1./120&&
                        state.cooldown<=1/g.rate&&state.flash>=0&&state.flash<=.042);
                if(a.reading){
                    s.roundsFired+=state.fired;
                    s.vehicle.spec.dry-=state.fired*g.mass;
                }
            }
            require(s.rangeHits>=0&&s.rangeHits<=s.roundsFired);
        }
        a(scene.gunClock);
        require(abs(scene.gunClock)<.009);
        a.match(unsigned(scene.panels.size()));
        for(auto &p:scene.panels)a(p.pulse);
        unsigned count=unsigned(scene.rounds.size());
        a(count);require(count<=2048);
        if(a.reading)scene.rounds.resize(count);
        for(auto &r:scene.rounds){
            // Only live Earth rounds. Camera optics, view axes and landing
            // transitions play no part in their next physics tick.
            if(a.reading)r.at.planet=Body::Earth;
            unsigned char flags=(r.tracer?1:0)|(r.cannon?2:0);
            a(r.at.lon,r.at.lat,r.at.alt,r.velocity,r.wind,r.owner,flags,r.age);
            require(flags<=(format>=7?3:1));
            r.tracer=(flags&1)!=0;r.cannon=(flags&2)!=0;
            require(abs(r.at.lat)<=90&&abs(r.at.lon)<=360);
            require(unsigned(r.owner)<scene.units.size()&&r.age>=0&&r.age<4);
        }
    }
    if(format>=6){
        auto &d=scene.drone;
        a.match(unsigned(d.id+1));
        if(d.id>=0){
            require(scene.occupied!=d.id);
            a(d.trouble,d.pitchBias,d.smokeClock);
            require(d.trouble>=0&&d.trouble<=1&&abs(d.pitchBias)<=.45&&d.smokeClock>=0&&d.smokeClock<.1);
            for(auto &count:d.hits){a(count);require(count>=0&&count<=1600000);}
            auto mark=[&](auto &m){
                a(m.node,m.point,m.normal);
                require(m.node>=-1&&m.node<int(d.poses.size())&&m.point.length()<100&&abs(m.normal.length()-1)<.001);
            };
            if(format>=7){
                for(int i=0;i<d.Count;i++){
                    a(d.cannonHits[i]);require(d.cannonHits[i]>=0&&d.cannonHits[i]<=d.hits[i]);
                }
                a.match(unsigned(d.twin));
                if(d.twin){
                    for(int i=0;i<2;i++){
                        auto &n=d.sides[i];
                        a(n.hits,n.cannonHits,n.trouble);
                        require(n.hits>=0&&n.hits<=d.hits[d.Motor]&&n.cannonHits>=0&&n.cannonHits<=n.hits&&
                                n.trouble>=0&&n.trouble<=1);
                        if(n.hits)mark(d.engineLeaks[i]);
                    }
                    require(d.sides[0].hits+d.sides[1].hits==d.hits[d.Motor]);
                }
            }
            if(d.total())mark(d.leak);
            a.list(d.marks);
            require(d.marks.size()==min(128,d.total()));
            for(auto &m:d.marks)mark(m);
            if(a.reading)d.animate(*scene.units[d.id].sim->rig);
        }
    }
    if(a.reading)require(a.pos==a.data.size());
}
} // namespace resume
