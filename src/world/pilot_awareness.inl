// Included in Scene. Bind once, then observe a common pre-advance snapshot.
bool precisionCourse=false;
CourseCard chaseCard;
bool competitionActive()const{return precisionCourse || chaseCard.pursuer>=0;}
string recordedStandings;
double courseTime=0;
double pilotVisibility=6000;
void resolvePilots(const Element &root,const Launch &config){
    auto flag=root.attr("precisionCourse","0");
    if(flag!="0" && flag!="1")throw runtime_error("Expected precisionCourse 0 or 1");
    precisionCourse=flag=="1";
    if(precisionCourse && (units.size()!=2 || occupied>=0))
        throw runtime_error("Precision course requires two aircraft and a spectator");
    pilotVisibility=min(6000.,1000.*config.weather.visibilityKm);
    set<string> airborne;
    for(auto &item:root.children)
        if(item.tag=="vehicle" && item.attr("state")=="airborne")airborne.insert(item.attr("id"));
    for(auto &unit:units){
        auto &pilot=unit.sim->expert;
        if(pilot && pilot->mind && pilot->mind->chase()){
            if(precisionCourse || units.size()!=2 || occupied>=0 || !pilot->route.empty())
                throw runtime_error("Pursuit needs two airborne pilots, a spectator and no route");
            if(pilot->mind->mission==fleet::PilotMind::Pursue)chaseCard.pursuer=int(&unit-units.data());
        }
        if(precisionCourse){
            if(!pilot || !pilot->mind || pilot->mind->mission!=fleet::PilotMind::Route ||
               pilot->route.empty() || pilot->land ||
               pilot->route.size()!=units.front().sim->expert->route.size())
                throw runtime_error("Precision course requires two routes with equal gate counts");
            pilot->judged=true;
        }
        if(!pilot || !pilot->mind || pilot->mind->subject.empty())continue;
        auto &id=pilot->mind->subject;
        auto other=find_if(units.begin(),units.end(),[&](auto &v){return v.id==id;});
        if(other==units.end() || other->sim==unit.sim || !other->sim->canHold() || !airborne.contains(id))
            throw runtime_error("Invalid airborne pilot subject for "+unit.id+": "+id);
        pilot->subjectIndex=int(other-units.begin());
        if(pilot->mind->chase()){
            auto &peer=other->sim->expert;
            if(!peer || !peer->mind || !peer->mind->chase() || peer->mind->mission==pilot->mind->mission)
                throw runtime_error("Pair one pursuer with one evader");
            chaseCard.range=delta(unit.sim->origin,other->sim->origin).length();
            pilot->judged=true;
        }
    }
}

void observePilots(World &world,double dt){
    constexpr double interval=.2;
    for(auto &unit:units){
        auto &s=*unit.sim;
        if(!s.expert || !s.expert->mind || !s.hold.enabled || unit.parked)continue;
        auto &p=*s.expert;
        p.sampleTime+=dt;
        if(p.sampleTime+1e-10<interval)continue;
        p.sampleTime=max(0.,p.sampleTime-interval);
        fleet::PilotMind::Observation observation;
        auto &body=s.vehicle.body;
        V forward=body.attitude.rotate(X);
        for(int i=0;i<int(units.size());++i){
            auto &other=*units[i].sim;
            if(&other==&s || units[i].parked || !other.canHold() || other.origin.planet!=s.origin.planet)continue;
            V offset=delta(s.origin,other.origin);
            double distance=offset.length();
            // Close traffic is sensed all around. Distant tracks require
            // a forward scan and sampled terrain line of sight.
            // Exercise transponders give both roles the same all-around coverage.
            bool inView=p.mind->chase()?distance<=6000:
                distance<=pilotVisibility && forward.dot(offset)>=-.5*distance;
            if(!inView && distance>120)continue;
            bool clear=true;
            for(int j=1;j<12 && clear;++j){
                double t=j/12.;
                Camera at=s.origin;
                at.translate(t*offset.x,t*offset.y);
                clear=s.origin.alt+t*offset.z>world.ground(at.lon,at.lat);
            }
            if(!clear)continue;
            V relative=other.vehicle.body.velocity-body.velocity;
            double seconds=clamp(-offset.dot(relative)/max(.01,relative.dot(relative)),0.,8.);
            double closest=(offset+relative*seconds).length();
            if(closest<observation.traffic){
                observation.traffic=closest;
                // Pass head-on traffic to the right. For parallel flight,
                // turn away from the neighbour on the nearer side.
                bool parallel=forward.dot(other.vehicle.body.attitude.rotate(X))>.5;
                p.breakDirection=parallel && offset.dot(body.attitude.rotate(Y))<0?-1.:1.;
            }
            if(!inView || i!=p.subjectIndex)continue;
            observation.visible=true;
            observation.offset=offset;
            p.subjectVelocity=other.vehicle.body.velocity;
            observation.velocity=relative;
            p.subjectAirspeed=(p.subjectVelocity-s.environment().wind).length();
        }
        double power=0;
        int count=0;
        for(auto &e:s.rig->engines)if(e.jet || !e.prop.disks.empty()){
            ++count;
            if(e.enabled)power+=e.jet?e.jetHealth:e.propHealth;
        }
        if(count)observation.power=power/count;
        p.mind->update(observation,interval);
        if(!p.mind->confidence){p.subjectVelocity={};p.subjectAirspeed=0;}
    }
}

CourseCard courseCard()const{
    if(chaseCard.pursuer>=0)return chaseCard;
    CourseCard card;
    card.elapsed=courseTime;
    card.count=unsigned(units.front().sim->expert->route.size());
    for(size_t i=0;i<2;++i)card.score[i]=units[i].sim->expert->score;
    return card;
}
string courseStatus() const {
    return courseCard().status(units[0].id,units[1].id);
}
