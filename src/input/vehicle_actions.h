#pragma once
#include "controls.h"
#include "src/vehicles/drive.h"
#include "action_schema.h"

namespace input {
// Capabilities come from the assembled model. Paths only identify override scopes.
struct Context {
    array<string,4> scopes{};
    array<bool,Count> available{};
    array<int,Count> route{};
    array<string,Count> description{};
    Context(){
        available.fill(true);
        for(int i=0;i<Count;++i)route[i]=i;
    }
    bool supports(int i)const{return available.at(i);}
    string function(int i)const{
        if(!supports(i))return "Unavailable";
        if(!description[i].empty())return description[i];
        return actions[route[i]].name;
    }
};
inline Context describe(const string &id,const fleet::Model &m){
    Context c;
    auto r=m.native.get();
    bool rotor=m.spec.kind==dyn::Kind::Rotor,wing=m.spec.kind==dyn::Kind::Wing;
    bool aircraft=rotor||wing,space=m.spec.kind==dyn::Kind::Space;
    bool drive=r&&r->car.active();
    bool marine=!aircraft&&!space&&!drive&&(m.spec.hull.volume>0 || (r&&!r->deckFaces.empty()));
    bool car=!marine&&!aircraft&&!space;
    bool guns=r&&!r->guns.empty(),stores=r&&!r->stores.empty(),radar=r&&r->radar.has_value();
    bool cannon=false,machine=false,ir=false,sar=false;
    if(r){
        for(auto &g:r->guns){cannon|=g.cannon||g.rotary;machine|=!g.cannon||g.rotary;}
        for(auto &s:r->stores)(s.radar?sar:ir)=true;
    }
    string family=(*filesystem::path(id).begin()).string();
    c.scopes[1]=string("Category:")+(rotor?"Rotorcraft":wing?"Fixed wing":m.raceta||space?"Spacecraft":marine?"Marine":"Ground");
    c.scopes[2]="Family:"+family;
    auto file=filesystem::path(id);
    if(file.has_parent_path())c.scopes[3]="Variant:"+file.generic_string();
    else{
        auto files=fleet::definitions(filesystem::path("vehicles")/id);
        if(files.size()>1)c.scopes[3]="Variant:"+id+"/"+files.front().filename().string();
    }
    auto &on=c.available;
    auto range=[&](int first,int last,bool ok){for(int i=first;i<=last;++i)on[i]=ok;};
    range(ShipUp,ShipTerrain,m.raceta);
    range(ShipLights,ShipPreset,m.raceta);
    range(ShipExterior,ShipEntry,m.raceta);
    range(FalconLeft,FalconClear,r&&r->flcs.installed);
    range(PropLeftPower,PropPanel,r&&r->hasProps&&r->engines.size()>=2);
    range(AircraftMaster,AircraftRefuel,r&&!r->exteriorLights.lights.empty());
    range(CarSignalLeft,CarHazards,drive&&!r->car.fixtures.empty());
    range(Steering,SteerRight,car||marine);
    range(Roll,NoseDown,aircraft||space||m.raceta);
    range(LeftToe,RightToe,aircraft||car);
    on[WheelBrake]=aircraft;
    on[Collective]=rotor;
    on[EngineLever]=rotor||(r&&r->hasProps);
    on[ShiftUp]=on[ShiftDown]=on[Accelerator]=on[CarBrake]=on[Clutch]=drive;
    on[Gear]=aircraft&&!m.spec.wheels.empty();
    on[Canopy]=aircraft;
    on[FlapStep]=on[Airbrake]=wing;
    on[ParkingBrake]=drive||(r&&r->hasParking);
    on[GunSafety]=on[ArmSwitch]=on[AllGunsTrigger]=guns;
    on[GunTrigger]=machine;on[CannonTrigger]=cannon;
    on[SeatNext]=on[SeatPrevious]=r&&r->views.size()>1;
    on[SelectGuns]=guns;on[StoreSelect]=on[StoreRelease]=stores;
    on[SelectInfrared]=ir;on[SelectRadar]=sar;
    range(RadarMode,RadarBreak,radar);
    range(RadarHsd,RadarCourseDown,radar&&r->headingScreen);
    auto bind=[&](int source,int dest,string label=""){
        on[source]=dest>=0 && (dest==source||on[dest]);
        c.route[source]=on[source]?dest:-1;
        c.description[source]=label;
    };
    bind(PrimaryTrigger,guns?int(PrimaryTrigger):-1,stores?"Selected weapon":machine?"Machine guns":"Guns");
    bind(SecondaryTrigger,cannon?int(SecondaryTrigger):-1,"Cannon");
    bind(PrimaryX,car||marine?Steering:Roll,rotor?"Lateral cyclic":"");
    bind(PrimaryY,Pitch,rotor?"Longitudinal cyclic":"");
    bind(PowerLever,rotor?Collective:drive?Accelerator:Throttle);
    bind(ModeCycle,StoreSelect);
    bind(IncreaseSetting,drive?ShiftUp:RadarRangeUp);
    bind(DecreaseSetting,drive?ShiftDown:RadarRangeDown);
    bind(Auxiliary1,-1);bind(Auxiliary2,-1);
    static const map<string,int> sources={{"PrimaryTrigger",PrimaryTrigger},{"SecondaryTrigger",SecondaryTrigger},
        {"PrimaryX",PrimaryX},{"PrimaryY",PrimaryY},{"PowerLever",PowerLever},{"ModeCycle",ModeCycle},
        {"Increase",IncreaseSetting},{"Decrease",DecreaseSetting},{"Auxiliary1",Auxiliary1},{"Auxiliary2",Auxiliary2}};
    static const map<string,int> targets={{"None",-1},{"FireMachineGuns",GunTrigger},{"FireCannon",CannonTrigger},
        {"FireAllGuns",AllGunsTrigger},{"CycleWeapon",StoreSelect},{"ShiftUp",ShiftUp},{"ShiftDown",ShiftDown},
        {"ParkingBrake",ParkingBrake},{"Gear",Gear},{"Canopy",Canopy},{"Flaps",FlapStep},{"Airbrake",Airbrake},
        {"Stabilize",ShipLevel},{"AtmosphericAssist",ShipAtm},{"RateDamping",ShipSas},{"ReverseThrust",ShipReverse},
        {"RadarBoresight",RadarBoresight},{"RadarMode",RadarMode},{"Roll",Roll},{"Pitch",Pitch},{"Rudder",Rudder},
        {"Steering",Steering},{"Throttle",Throttle},{"Collective",Collective},{"Accelerator",Accelerator},{"EngineLever",EngineLever}};
    for(auto &[name,rule]:m.options.inputActions){
        int source=sources.at(name);
        auto &[fn,target]=rule;
        if(fn=="FireSelectedWeapon")bind(source,guns?source:-1,"Selected weapon");
        else if(!target.empty())bind(source,source,fn+" / "+target);
        else bind(source,targets.at(fn));
    }
    return c;
}
inline Context contextFor(const string &id){
    if(id.empty())return {};
    auto path=filesystem::path("vehicles")/id;
    if(filesystem::is_directory(path)){
        auto files=fleet::definitions(path);
        if(!files.empty())path=files.front();
    }
    if(path.extension()==".veh")
        return describe(id,fleet::legacy::assembleResolved(path,fleet::resolvedVehicle(path),{},true));
    return describe(id,fleet::load(path));
}

struct Profiles {
    Mapping global=defaults();
    Overrides layers;
    // Automatic rows last only for the current hardware inventory. An explicit
    // edit takes ownership of that row, including a deliberate clear.
    map<int,Slots> underlying;
    Mapping savedGlobal()const{
        auto saved=global;
        for(auto &[a,row]:underlying)saved[a]=row;
        return saved;
    }
    void clearDetected(){
        for(auto &[a,row]:underlying)global[a]=row;
        underlying.clear();
    }
    Mapping resolve(const Context &c,int level=3)const{
        Mapping result=global;
        for(int n=1;n<=level;++n){
            auto i=layers.find(c.scopes.at(n));
            if(i!=layers.end())for(auto &[a,row]:i->second)result.at(a)=row;
        }
        return result;
    }
    void set(const Context &c,int level,int action,const Slots &slots){
        if(!level){underlying.erase(action);global.at(action)=slots;}
        else if(!c.scopes.at(level).empty())layers[c.scopes[level]][action]=slots;
    }
    bool overridden(const Context &c,int level,int action)const{
        if(!level)return true;
        auto it=layers.find(c.scopes.at(level));
        return it!=layers.end()&&it->second.contains(action);
    }
    void inherit(const Context &c,int level,int action){
        if(level)layers[c.scopes.at(level)].erase(action);
    }
    void commit(const string &deviceData)const;
};
inline Profiles profiles;
inline void Profiles::commit(const string &deviceData)const{
    save(savedGlobal(),profile(),layers,deviceData);
    profiles=*this;
    bindings=global;
}
// A shared gun/release button in a v1 profile means primary trigger.
// Leave distinct buttons, other contexts and explicit new profiles alone.
inline void migrateTrigger(Mapping &m){
    for(auto &gun:m[GunTrigger]){
        if(gun.empty())continue;
        for(auto &release:m[StoreRelease])if(!gun.empty()&&release==gun){
            auto &slots=m[PrimaryTrigger];
            auto empty=find(slots.begin(),slots.begin()+2,"");
            if(empty==slots.begin()+2)continue;
            *empty=gun;
            gun.clear();release.clear();
        }
    }
}
inline void loadProfiles(const filesystem::path &path=profile()){
    profiles=Profiles{};
    bindings=defaults();
    load(path,&profiles.layers);
    ifstream file(path);
    string line;
    bool legacy=true;
    while(getline(file,line))if(line.starts_with(string("\"")+actions[PrimaryTrigger].name+"\""))legacy=false;
    if(legacy)migrateTrigger(bindings);
    profiles.global=bindings;
}

inline Mapping routed(const Context &c,const Mapping &operatorMap){
    auto result=operatorMap;
    // Never cycle a seat and release a store on the same button.
    for(int a:{SeatNext,SeatPrevious})for(auto &slot:result[a]){
        if(!c.supports(a) || (c.supports(StoreRelease) &&
           find(result[StoreRelease].begin(),result[StoreRelease].end(),slot)!=result[StoreRelease].end()))
            slot.clear();
    }
    // Unsupported chords cannot shadow a button used by the current vehicle.
    for(int i=0;i<Count;++i)if(!c.supports(i))
        for(auto &id:result[i])if(id.starts_with("mod"))id.clear();
    for(int i=PrimaryTrigger;i<=Auxiliary2;++i){
        if(!c.supports(i)){result[i]={};continue;}
        int dest=c.route[i];
        if(dest==i)continue;
        result[i]={};
        auto &row=result[dest];
        // Explicit analog assignments have priority over generic levers.
        if(centered(i)||i==PowerLever){
            if(row[0].empty()&&row[1].empty())row=operatorMap[i];
            continue;
        }
        for(auto &slot:operatorMap[i])if(!slot.empty()&&find(row.begin(),row.end(),slot)==row.end()){
            auto free=find(row.begin(),row.end(),"");
            if(free!=row.end())*free=slot;
        }
    }
    return result;
}
// Two full-range axes from different devices are an ordered pair. Decide
// once per inventory/profile change, never from momentary input or focus.
inline int preferredAxis(const Slots &row){
    auto axis=[](const string &key){
        return key.starts_with("joy") && (key.ends_with("full") || key.ends_with("reverse"));
    };
    if(!axis(row[0]) || !axis(row[1]) ||
       row[0].substr(0,row[0].find('/'))==row[1].substr(0,row[1].find('/')))return -1;
    for(auto &j:sticks)if(row[0].starts_with(j.prefix))return 0;
    return 1;
}
inline void selectConnectedAxes(Mapping &m){
    for(auto &row:m){
        int selected=preferredAxis(row);
        if(selected>=0)row[1-selected].clear();
    }
}
struct ActiveControls {
    const fleet::Session *owner=nullptr;
    string id;
    bool initialized=false;
    array<bool,Count> inhibited{};
    bool slashHeld=false;
    void sample(const fleet::Session *pilot,bool foreground,const array<bool,256> &consumed,string_view mode="Normal"){
        bool changed=!initialized || owner!=pilot || (pilot && pilot->type!=id);
        if(changed){
            initialized=true;owner=pilot;id=pilot?pilot->type:"";
            if(!id.empty()){
                auto c=describe(id,pilot->model);
                bindings=routed(c,profiles.resolve(c));
            }else bindings=profiles.global;
            selectConnectedAxes(bindings);
        }
        mapActions(foreground,&consumed,mode);
        // Releasing Shift before the slash must not turn a reverse cycle into a launch.
        bool slash=foreground && GetAsyncKeyState(VK_OEM_2)<0;
        if(slash && (slashHeld || GetAsyncKeyState(VK_CONTROL)<0 || GetAsyncKeyState(VK_MENU)<0)){
            for(int a:{SeatNext,SeatPrevious,StoreRelease})
                for(auto &key:bindings[a])if(baseBinding(key)=="k191")value[a]=0;
        }
        slashHeld=slash;
        for(int i=0;i<Count;++i){
            if(centered(i)||i==Throttle||i==EngineLever||i==Collective||i==Accelerator||i==Brake||
               i==WheelBrake||i==LeftToe||i==RightToe||i==Clutch||i==CarBrake)continue;
            if(changed || !foreground)inhibited[i]=true;
            if(foreground && value[i]<=.5)inhibited[i]=false;
            if(inhibited[i])value[i]=0;
        }
    }
};
}
