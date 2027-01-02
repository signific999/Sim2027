// Explicit gun controls remain independent. The primary trigger follows the sight.
// These transient guards are local to the physical input session.
unsigned directSelectHeld=0;
bool primaryInhibited=false,secondaryInhibited=false;
int storeOwner=-1,storeMode=0,storeTarget=-1;
bool selectHeld=false,releaseHeld=false;
int storeCount(const Session &s,int mode)const{
    return int(count_if(s.rig->stores.begin(),s.rig->stores.end(),[&](auto &p){
        return p.attached && p.radar==(mode==2);
    }));
}
static bool heatContact(const Session &other){
    return other.rig&&any_of(other.rig->engines.begin(),other.rig->engines.end(),
        [](auto &e){return e.enabled&&(e.jet||!e.prop.disks.empty())&&(!e.metered||e.pounds>0);});
}

// The launching aircraft owns the track even when the pilot changes
// seats, switches sights or launches another store. Loss is permanent.
void refreshStoreCourses(Session &host){
    for(auto &f:host.flights){
        if(!f.guided)continue;
        f.guided=false;
        if(unsigned(f.target)>=units.size()||units[f.target].parked)continue;
        auto &other=*units[f.target].sim;
        if(&other==&host||other.origin.planet!=f.at.planet)continue;
        V cue;
        if(host.rig->stores[f.station].radar){
            auto &r=host.rig->radar;
            if(!host.rig->damageSystems.powered()||!r||r->mode==fleet::Awg9::Standby||
                r->locked!=f.target)continue;
            auto track=r->find(f.target);
            if(!track)continue;
            cue=delta(f.at,host.origin)+track->offset;
        }else{
            if(!heatContact(other))continue;
            cue=delta(f.at,other.origin);
        }
        // End the practice pass once the contact is behind the store.
        if(cue.dot(f.attitude.rotate(X))<=0||cue.length()<1.)continue;
        f.course=cue.unit();
        f.guided=true;
    }
}

void updateWeapons(World &w,double dt){
    using namespace input;
    auto pressed=[](int action){return input::value[action]>.5;};
    auto *s=driver();
    if(storeOwner!=occupied){
        if(unsigned(storeOwner)<units.size())units[storeOwner].sim->seekerCue=0;
        storeOwner=occupied;storeMode=0;
    }
    bool select=pressed(StoreSelect),cycle=select&&!selectHeld;
    selectHeld=select;
    unsigned direct=(pressed(SelectGuns)?1u:0u)|(pressed(SelectInfrared)?2u:0u)|(pressed(SelectRadar)?4u:0u);
    unsigned requested=direct&~directSelectHeld;
    directSelectHeld=direct;
    int previous=storeMode;
    if(s&&s->rig&&!s->rig->stores.empty()&&w.body==Body::Earth){
        auto installed=[&](int mode){
            return !mode||any_of(s->rig->stores.begin(),s->rig->stores.end(),[&](auto &p){
                return p.radar==(mode==2);
            });
        };
        if(requested){
            // Simultaneous requests are ambiguous. Never switch to an absent family.
            for(int mode=0;mode<3;mode++)
                if(requested==(1u<<mode)&&installed(mode))storeMode=mode;
        }else if(cycle){
            do storeMode=(storeMode+1)%3;while(!installed(storeMode));
        }
    }else storeMode=0;

    // A held primary cannot turn a gun burst into a launch or vice versa.
    bool changed=previous!=storeMode;
    bool primary=pressed(PrimaryTrigger),secondary=pressed(SecondaryTrigger);
    bool wasArmed=s&&s->gunsArmed;
    bool maintained=input::assigned(ArmSwitch);
    if(maintained&&s&&s->rig&&!s->rig->guns.empty())s->gunsArmed=pressed(ArmSwitch);
    primaryInhibited=primary&&(primaryInhibited||changed||!wasArmed);
    secondaryInhibited=secondary&&(secondaryInhibited||!wasArmed);
    bool active=primary&&!primaryInhibited;
    bool both=pressed(AllGunsTrigger);
    updateGuns(w,dt,!maintained&&pressed(GunSafety),both||pressed(GunTrigger)||(active&&!storeMode),
               both||pressed(CannonTrigger)||(secondary&&!secondaryInhibited));
    bool release=pressed(StoreRelease)||(active&&storeMode);
    bool launch=release&&!releaseHeld&&!changed;
    releaseHeld=release;
    updateStores(w,dt,launch);
}

int storeControls(World &w,bool launch){
    storeTarget=-1;
    auto *s=driver();
    if(s)s->seekerCue=0;
    if(!s||!s->rig||s->rig->stores.empty()||w.body!=Body::Earth)return -1;
    auto &rig=*s->rig;
    if(!storeMode||!rig.damageSystems.powered()||!storeCount(*s,storeMode))return -1;
    if(storeMode==2){
        if(auto &r=rig.radar;r&&r->mode!=fleet::Awg9::Standby&&r->find(r->locked)){
            int id=r->locked;
            if(id>=0&&id<int(units.size())&&id!=occupied&&!units[id].parked&&
               units[id].sim->origin.planet==s->origin.planet)storeTarget=id;
        }
    }else{
        // Range indication only. Use an operating engine as a heat proxy.
        // Radar state is independent of this sight.
        double best=.99;
        auto forward=s->vehicle.body.attitude.rotate(X);
        for(int id=0;id<int(units.size());++id){
            auto &other=*units[id].sim;
            if(id==occupied||units[id].parked||!other.rig||other.origin.planet!=s->origin.planet)continue;
            auto kind=other.vehicle.spec.kind;
            if(kind!=Kind::Wing&&kind!=Kind::Rotor)continue;
            auto offset=delta(s->origin,other.origin);
            double distance=offset.length();
            if(distance<1||distance>5000)continue;
            double score=offset.dot(forward)/distance;
            if(score<=best||!heatContact(other))continue;
            best=score;
            storeTarget=id;
        }
    }
    s->seekerCue=(storeMode==1?1:3)+(storeTarget>=0);
    if(!launch||storeTarget<0||!s->gunsArmed||units[occupied].parked)return -1;
    for(int i=0;i<int(rig.stores.size());++i)
        if(rig.stores[i].attached&&rig.stores[i].radar==(storeMode==2))return i;
    return -1;
}
string storeStatus(const Session &s)const{
    if(!s.rig||s.rig->stores.empty())return {};
    string status="  ";
    int mode=storeOwner==occupied?storeMode:0;
    for(int i:{1,2}){
        auto &v=s.rig->stores;
        auto it=find_if(v.begin(),v.end(),[&](auto &p){return p.radar==(i==2);});
        if(it==v.end())continue;
        if(mode==i)status+="[";
        status+=it->label+" "+to_string(storeCount(s,i));
        status+=mode==i?"] ":" ";
    }
    for(auto &f:s.flights)if(f.target>=0)
        status+=s.rig->stores[f.station].name+(f.guided?" GUIDED ":" FREE ");
    if(auto &r=s.rig->radar;r&&r->airSearch){
        status+="RADAR "+string(r->label())+" "+to_string(r->tracks.size())+" tracks ";
        if(auto t=r->find(r->locked>=0?r->locked:r->hooked))
            status+="T"+to_string(t->id)+" "+to_string(int(round(t->offset.length())))+" m ";
    }
    if(!mode)return status+"GUN";
    if(!s.rig->damageSystems.powered())return status+"NO BUS";
    if(!storeCount(s,mode))return status+"EMPTY";
    if(storeTarget<0)return status+(mode==1?"IR SEARCH":"RADAR LOCK REQUIRED");
    return status+(mode==1?"IR LOCK":"RADAR LOCK");
}
