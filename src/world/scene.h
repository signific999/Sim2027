#pragma once
#include "src/vehicles/drive.h"
#include "src/world/planetary/lunar_hub.h"
namespace pilot
{
using namespace dyn;
using fleet::Session;

using fleet::delta;
inline double opticalZoom(double current, double steps, bool fixedView = false)
{
    // At the wide end the perspective approaches 180 degrees at float precision.
    return clamp(current * exp(steps * (fixedView ? 1.6 : 1.)), double(numeric_limits<float>::epsilon()),
                 fixedView ? 256. : 8.);
}
struct Unit
{
    string id;
    shared_ptr<Session> sim;
    bool parked;
};
// Group scenery by geographic anchor. Each distance band can substitute a
// simpler representation of the entire area or drop individual details.
struct SceneryArea
{
    Camera center;
    double range;
    struct Item
    {
        double nearDistance, farDistance;
        V offset;
        GPU::DrawPart shape{};
        GPU::Light lamp{};
        bool light;
        string texture;
        int width = 0, height = 0, levels = 1, slot = -1;
    };
    vector<Item> items;
    static XMFLOAT4 pack(V p, double w = 0)
    {
        return {float(p.x), float(p.z), float(p.y), float(w)};
    }
    SceneryArea(Camera anchor, const Element &area, map<string, int> &slots) : center(anchor)
    {
        range = fleet::Attributes{area.attrs}.num("range", "5000");
        if (range <= 0)
            throw runtime_error("Invalid scenery range");
        for (auto &e : area.children)
        {
            fleet::Attributes a{e.attrs};
            Item i{};
            i.offset = a.vec("offset", "0 0 0");
            i.nearDistance = a.num("near", "0");
            i.farDistance = a.num("far", to_string(range));
            if (i.nearDistance < 0 || i.farDistance <= i.nearDistance || i.farDistance > range)
                throw runtime_error("Invalid scenery LOD band");
            V c = a.vec("rgb");
            if (e.tag == "light")
            {
                i.light = true;
                auto type = e.attr("type");
                bool directional = type == "directional", spot = type == "spot";
                if (!spot && !directional && type != "point")
                    throw runtime_error("Unknown light");
                V axis = a.vec("direction", "0 0 -1");
                double cone = a.num("cone", "30");
                double reach = directional ? 0 : a.num("range", "100");
                if (axis.length() < 1e-6 || cone <= 0 || cone >= 90 || (!directional && reach <= 0))
                    throw runtime_error("Invalid light");
                i.lamp = {pack({}, reach),
                          pack(axis.unit(), spot ? cos(cone * rad) : -1),
                          {float(c.x), float(c.y), float(c.z), float(a.num("size", "0"))}};
            }
            else if (e.tag == "box")
            {
                V size = a.vec("size") * .5;
                if (min({size.x, size.y, size.z}) <= 0)
                    throw runtime_error("Invalid scenery dimensions");
                double t = a.num("heading", "0") * rad;
                i.shape.x = pack({cos(t) * size.x, -sin(t) * size.x, 0}, a.num("emission", "0"));
                i.shape.y = pack({sin(t) * size.y, cos(t) * size.y, 0}, a.num("ribs", "0"));
                i.shape.z = pack(Z * size.z, a.num("bump", "0"));
                double opacity = a.num("opacity", "1");
                if (opacity <= 0 || opacity > 1)
                    throw runtime_error("Invalid scenery opacity");
                i.shape.color = {float(c.x), float(c.y), float(c.z), float(opacity)};
                if (e.attrs.contains("texture"))
                {
                    fs::path path = e.attr("texture");
                    if (path.has_parent_path() || path.extension() != ".rgba")
                        throw runtime_error("Expected scenery RGBA filename");
                    i.texture = (fs::path("scenarios") / path).string();
                    i.slot = slots.emplace(i.texture, int(slots.size())).first->second;
                    auto dimension = [&](double n, int limit) {
                        if (n < 1 || n > limit || floor(n) != n)
                            throw runtime_error("Invalid scenery texture dimensions");
                        return int(n);
                    };
                    i.width = dimension(a.num("width"), 16384);
                    i.height = dimension(a.num("height"), 16384);
                    i.levels = dimension(a.num("levels", "1"), min(10, 1 + int(log2(max(i.width, i.height)))));
                    if (i.slot >= 8)
                        throw runtime_error("At most eight scenery textures per scenario");
                }
            }
            else
                throw runtime_error("Unknown area component " + e.tag);
            items.push_back(i);
        }
    }
    void append(const Camera &camera, GPU &gpu, double zoom) const
    {
        V origin = delta(camera, center);
        double d = origin.length() / zoom;
        if (d >= range)
            return;
        for (auto &i : items)
        {
            if (d < i.nearDistance || d >= i.farDistance)
                continue;
            if (i.light)
            {
                auto light = i.lamp;
                light.positionRange = pack(origin + i.offset, light.positionRange.w);
                gpu.lights.push_back(light);
            }
            else
            {
                auto part = i.shape;
                if (i.slot >= 0)
                    gpu.sceneryTexture(i.slot, i.texture, i.width, i.height, i.levels);
                part.origin = pack(origin + i.offset, -1 - i.slot);
                gpu.parts.push_back(part);
            }
        }
    }
};
#include "src/rendering/effects.inl"
struct Scene
{
    Effects effects;
#include "air_target.inl"
#include "src/rendering/vehicle_damage.inl"
#include "practice.inl"
#include "store_controls.inl"
#include "store_impacts.inl"
    lunar::Hub hub;
#include "src/world/planetary/expedition.inl"
#include "src/vehicles/carrier/ship_navigation.inl"
    vector<Unit> units;
#include "pilot_awareness.inl"
    vector<SceneryArea> areas;
    int occupied = -1, viewed = -1;
    Camera walker, fixed;
    string mode = "Normal", message, boardingKey;
    double eyeHeight = 1.625, seatHeight = .736, zoom = 1, hours = 0;
    bool startPaused = false;
    bool button = false, snapHeld = false;
    double seatAdjust = 0;
    double azimuth = 0, elevation = .28, distanceScale = 1;
    struct ViewState {
        // Leaving an orbit can create the fixed view before its first use.
        double yaw=0, height=.28, magnification=1, distance=1, eye=0;
        Camera anchor;
    };
    map<pair<int,string>,ViewState> savedViews;
    double yawRate=0,pitchRate=0;
#include "scene_walk.inl"
    bool lockHeld[3]{};
    void centerLook(){
        returningForward=false;
        azimuth=0;elevation=.28;
        yawRate=pitchRate=0;
    }
    // Integrate a first-order velocity response exactly, including mouse deltas.
    static double smoothLook(double delta,double &rate,double dt){
        if(dt<=0)return 0;
        constexpr double tau=.065;
        double target=delta/dt;
        double change=(target-rate)*(-expm1(-dt/tau));
        rate+=change;
        return delta-change*tau;
    }
    Session *driver() const
    {
        return occupied < 0 ? nullptr : units.at(occupied).sim.get();
    }
    Session *walkingOn=nullptr;
#include "scout_expedition.inl"
#include "cargo_modules.inl"
    Session *nearby(const Camera &c) const {
        Session *best=nullptr;
        double range=600;
        for(auto &unit:units)if(unit.sim->isDeck()){
            double d=delta(unit.sim->origin,c).length();
            if(d<range){best=unit.sim.get();range=d;}
        }
        return best;
    }
    void ground(World &w)
    {
        walker.clearance = eyeHeight;
        walkingOn=nullptr;
        if(!w.local.empty() && lunar::Hub::inside(walker,eyeHeight)){
            // Preserve the floor selected by the continuous stair ramp.
            walker.clearance=-10;
            return;
        }
        if(auto ship=nearby(walker)){
            Ground g;
            if(ship->support(delta(ship->origin,walker)-Z*eyeHeight,g,.65)){
                walkingOn=ship;walker.alt+=g.height;
                return;
            }
        }
        walker.alt = w.surfaceAt(walker.lon,walker.lat,walker.alt-eyeHeight) + eyeHeight;
        if(carrierIndex>=0){
            auto &s=*units[carrierIndex].sim;
            auto q=s.vehicle.body.attitude;
            V p=q.inverse().rotate(delta(s.origin,walker)-Z*eyeHeight);
            if(s.cargo.ramp==1&&abs(p.x)<1.65&&abs(p.y)<4.50)
                walker.alt+=(-3.77-.13/1.2*max(0.,abs(p.y)-3.30)-p.z)/q.rotate(Z).z;
        }
    }
    static Camera location(const Element &e, Camera base)
    {
        fleet::Attributes a{e.attrs};
        if (e.attrs.contains("lat") || e.attrs.contains("lon"))
        {
            if (e.attrs.contains("east") || e.attrs.contains("north"))
                throw runtime_error("Choose coordinates or offsets");
            base.lat = a.num("lat");
            base.lon = a.num("lon");
            if (abs(base.lat) > 90 || abs(base.lon) > 180)
                throw runtime_error("Invalid scenario coordinates");
        }
        else
        {
            base.alt = 0;
            base.translate(a.num("east", "0"), a.num("north", "0"));
        }
        if (e.attrs.contains("heading"))
            base.yaw = a.num("heading") * rad;
        base.pitch = 0;
        return base;
    }
    // Only the editor supplies unchanged, unstepped preview sessions. A live
    // simulation always constructs fresh sessions and owns their state.
    using PreviewUnits=map<string,shared_ptr<Session>>;
    void init(const Launch &config, World &w, const Actor &actor,const PreviewUnits *unchanged=nullptr)
    {
        *this = Scene{};
        effects.detail=config.effectDetail;
        effects.vaporWeather(config.weather,config.cloudBase,config.cloudTop,config.cloudCover);
        boardingKey = actor.boardingKey;
        eyeHeight = actor.height;
        seatHeight = actor.sitting;
        Camera anchor;
        anchor.enter(config.location, w, config.epochHours());
        walker = anchor;
        effects.anchor=anchor;
        hours = anchor.hour;
        if (config.scenario.empty())
        {
            if (config.vehicle.empty())
                return;
            auto sim = make_shared<Session>(config.vehicle, anchor, w,config.startupProfile,false,config.livery,
                                            places.at(config.location).roadDeck);
            units.push_back({config.vehicle, sim, false});
            occupied = viewed = 0;
            mode = "Follow";
            initCargo(w);
            bindVehicleDamage();
            return;
        }
        auto root = Element::read(resolve("scenarios", config.scenario));
        if (root.tag != "scenario" || placeIndex(root.attr("entry")) != config.location)
            throw runtime_error("Scenario entry mismatch");
        auto pauseFlag=root.attr("startPaused","0");
        if(pauseFlag!="0" && pauseFlag!="1")throw runtime_error("Expected startPaused 0 or 1");
        startPaused=pauseFlag=="1";
        map<string, int> slots;
        set<string> ids;
        set<tuple<string,string,string>> reserved;
        bool pilotFound = false;
        for (auto &e : root.children)
        {
            if(e.tag=="Water" || e.tag=="cloudLayer" || e.tag=="airRegion" || e.tag=="surfaceWeather" || e.tag=="dynamicWeather" || e.tag=="volumetrics")continue;
            if(e.tag=="parkedCargo")continue;
            if (e.tag == "pilot")
            {
                if (pilotFound)
                    throw runtime_error("Only one local pilot is supported");
                pilotFound = true;
                walker = location(e, anchor);
                ground(w);
                continue;
            }
            if (e.tag == "area")
            {
                Camera center = location(e, anchor);
                center.alt = w.ground(center.lon, center.lat);
                areas.emplace_back(center, e, slots);
                continue;
            }
            if (e.tag != "vehicle")
                throw runtime_error("Unknown scenario element " + e.tag);
            auto id = e.attr("id"), type = e.attr("type"), state = e.attr("state", "parked");
            if (id.empty() || !ids.insert(id).second)
                throw runtime_error("Missing or duplicate vehicle ID " + id);
            if (find(config.vehicles.begin(), config.vehicles.end(), type) == config.vehicles.end())
                throw runtime_error("Unknown vehicle " + type);
            bool aboard=state=="deck";
            bool floating=state=="floating";
            if(!aboard && (e.attrs.contains("level") || e.attrs.contains("station")))
                throw runtime_error("A level or station requires a deck start: "+id);
            if (!aboard && !floating && state != "parked" && state != "airborne" && state != "spaceborne")
                throw runtime_error("Invalid vehicle state " + state);
            Camera c = location(e, anchor);
            bool parked = state == "parked" || floating || aboard;
            auto deckFlag=e.attr("roadDeck","0");
            bool roadDeck=deckFlag=="1";
            if(deckFlag!="0" && (!roadDeck || state!="parked"))
                throw runtime_error("Expected roadDeck 0 or 1, enabled only for parked vehicles: "+id);
            double surface = w.startSurface(c.lon,c.lat,roadDeck);
            if(roadDeck && surface<=w.ground(c.lon,c.lat))
                throw runtime_error("No mapped road deck under "+id+". Check its position and regional scenery.");
            bool anchored=state=="parked" && (roadDeck || !w.water(c.lon,c.lat).wet());
            fleet::Attributes a{e.attrs};
            c.alt = parked ? surface : a.num("altitude");
            if (!parked && c.alt < surface + 5)
                throw runtime_error("Start altitude too low for " + id);
            if(unchanged && !aboard && all_of(e.children.begin(),e.children.end(),[](auto &item){return item.tag=="platform";})){
                auto cached=unchanged->find(id);
                if(cached!=unchanged->end()){
                    units.push_back({id,cached->second,anchored});
                    continue;
                }
            }
            auto sim = make_shared<Session>(type,c,w,e.attr("profile"),!parked,string{},roadDeck);
            bool hasControl=false;
            for(auto &control:e.children)if(control.tag=="autopilot"){
                if(hasControl || state!="airborne" || !sim->canHold() || !control.children.empty())
                    throw runtime_error("Expected one autopilot on an airborne aircraft: "+id);
                sim->hold.read(control.attrs,sim->hold.configured);
                hasControl=true;
            }
            for(auto &control:e.children)if(control.tag=="expertPilot"){
                auto kind=sim->vehicle.spec.kind;
                bool car=kind==Kind::Car && sim->vehicle.manualCar && sim->rig && sim->rig->car.extra.empty();
                if((state!="airborne" && state!="parked") || (!sim->canHold() && !car) ||
                   (car && !parked) || sim->hold.configured || !sim->rig ||
                   any_of(e.children.begin(),e.children.end(),
                       [](auto &item){return item.tag=="recovery" || item.tag=="airTarget";}))
                    throw runtime_error("Expert pilot requires sole control of a supported aircraft or car: "+id);
                sim->expert.emplace().plan(control,kind,parked,sim->origin,sim->hold);
                if(parked)sim->hold.enabled=false;
            }
            if (sim->rig)
                sim->rig->exteriorBump = float(a.num("bump", "0"));
            auto &body = sim->vehicle.body;
            set<string> accessories;
            for (auto &item:e.children) if (item.tag=="accessory") {
                auto name=item.attr("name");
                if (!sim->rig || !sim->rig->car.switches.count(name) || !accessories.insert(name).second)
                    throw runtime_error("Unknown or duplicate accessory on "+id+": "+name);
                sim->rig->car.switches.at(name)=true;
            }
            set<string> initialized;
            for(auto &item:e.children)if(item.tag=="platform"){
                auto level=sim->rig?sim->rig->level(item.attr("level")):nullptr;
                if(!level || level->actuator.empty() || !initialized.insert(level->id).second)
                    throw runtime_error("Invalid or duplicate moving level for "+id);
                auto act=sim->rig->findAct(level->actuator);
                auto stop=item.attr("position");
                if(!act || (stop!="upper" && stop!="lower"))
                    throw runtime_error("Choose upper or lower for "+level->name);
                act->value=act->target=stop=="upper"?act->shut:act->open;
            }
            if(!initialized.empty())sim->rig->evaluate(sim->u,sim->vehicle,sim->origin,sim->environment(),0);
            sim->refreshDeck(0);
            if(aboard){
                Session *ship=nullptr;
                for(auto &v:units)if(v.id==e.attr("host"))ship=v.sim.get();
                if(!ship||!ship->isDeck())throw runtime_error("Deck start needs a preceding host");
                sim->attach(ship);
                auto &b=ship->vehicle.body;
                V p{a.num("forward","0"),a.num("port","0"),a.num("height","30")};
                double angle=-a.num("heading","0")*rad;
                auto key=e.attr("level"),station=e.attr("station"),name=e.attr("catapult");
                auto level=ship->rig->level(key);
                if(!key.empty() && !level)throw runtime_error("Unknown deck level "+key+" for "+id);
                if(!station.empty()){
                    auto site=level?level->station(station):nullptr;
                    if(!site || !name.empty())throw runtime_error("Invalid station "+station+" for "+id);
                    if(!reserved.emplace(e.attr("host"),key,station).second)
                        throw runtime_error("Station already occupied: "+site->name);
                    p=site->point;
                    angle=-site->heading*rad;
                    name=site->catapult;
                }
                if(!name.empty()){
                    if(!reserved.emplace(e.attr("host"),"",name).second)
                        throw runtime_error("Catapult already occupied: "+name);
                    auto &cats=ship->rig->rails;
                    auto it=find_if(cats.begin(),cats.end(),[&](auto &r){return r.name==name;});
                    if(it==cats.end()||!sim->rig||!sim->rig->launchSpeed)throw runtime_error("Invalid launch station");
                    angle=it->angle;
                    p=it->start-Q::rotation(Z*angle).rotate(sim->rig->launchBar);
                }
                // A named level constrains the support search to the actual animated
                // triangles. Legacy height probes keep their original behaviour.
                if(level)p.z=level->high.z+1;
                V arm=b.attitude.rotate(p);
                Ground g;
                if(!ship->support(arm,g,level?1e6:.45,level))
                    throw runtime_error("No support for "+id+" on "+(level?level->name:"deck"));
                double clearance=0;
                for(auto &wheel:sim->vehicle.spec.wheels)clearance=max(clearance,wheel.radius-wheel.mount.z);
                sim->origin=ship->origin;
                sim->origin.translate(arm.x,arm.y);
                sim->origin.alt+=arm.z+g.height+clearance;
                body.attitude=b.attitude*Q::rotation(Z*angle);
                body.velocity=g.velocity;
                if(sim->rig)sim->rig->parking=true;
            }
            else if (floating)
            {
                if (!w.water(c.lon,c.lat).wet() || !sim->model.spec.hull.volume)
                    throw runtime_error("Floating start requires a buoyant hull on water");
                body.velocity=body.attitude.rotate(X*a.num("speed","0"));
                sim->u.throttle=sim->lever=a.num("throttle","0");
            }
            else if (!parked)
            {
                if (abs(sim->origin.alt - c.alt) > .01)
                    throw runtime_error("Vehicle cannot start in flight here: " + id);
                if (e.attrs.contains("speed") || state == "spaceborne"){
                    body.velocity = body.attitude.rotate(X * a.num("speed"));
                    if(state=="airborne" && sim->vehicle.spec.kind==Kind::Wing)
                        body.velocity=body.velocity+sim->environment().wind;
                }
                body.velocity.z = a.num("verticalSpeed", "0");
                if(sim->hold.configured){
                    if(state!="airborne")throw runtime_error("Flight profile requires airborne state: "+id);
                    sim->initializeHold(true);
                }
                body.attitude = body.attitude * Q::rotation(Y * (-rad * a.num("pitch", "0"))) *
                                Q::rotation(X * (rad * a.num("bank", "0")));
            }
            else
            {
                // Settle the suspension once. Parked units then stay anchored.
                for (int i = 0; i < 20; i++)
                    sim->advance(.05, w);
                body.velocity = body.L = {};
                if(sim->expert){
                    anchored=false;
                    sim->captureHold();
                    sim->expert->clearance=sim->origin.alt-surface;
                    sim->hold.enabled=true;
                }
            }
            for(auto &item:e.children)if(item.tag=="recovery"){
                if(state!="airborne" || sim->recovery.active)throw runtime_error("Expected one airborne recovery");
                Session *carrier=nullptr;
                for(auto &v:units)if(v.id==item.attr("host"))carrier=v.sim.get();
                fleet::Attributes approach{item.attrs};
                sim->startRecovery(carrier,approach.num("closingSpeed"),approach.num("crossingHeight"));
            }
            units.push_back({id,sim,anchored});
            for(auto &event:e.children)if(event.tag=="practicePanel")practicePanel(event,sim->origin);
            for(auto &event:e.children)if(event.tag=="airTarget"){
                if(state!="airborne")throw runtime_error("Practice target must start airborne");
                drone.init(event,int(units.size())-1,*sim);
                sim->hold.legacySteering=!sim->hold.configured;
            }
            // Legacy damageReceiver tags remain valid but do not gate contact.
            if(sim->rig)sim->damage.bindExterior(*sim->rig);
            for(auto &event:e.children){
                if(event.tag=="damageReceiver"&&sim->damage.components.empty())
                    throw runtime_error("Damage receiver needs exterior geometry");
                if(event.tag=="componentFailure"){
                    fleet::Attributes a{event.attrs};
                    auto id=a.get("component");
                    double value=a.num("level","1");
                    if(!a.fields.empty()||value<1||value>5||value!=floor(value))
                        throw runtime_error("Invalid componentFailure");
                    sim->damage.inject(id,int(value));
                }
            }
            for(auto &event:e.children)if(event.tag=="damage"){
                fleet::Attributes hit{event.attrs};
                effects.damage(units.size()-1,*sim,{hit.num("forward","0"),hit.num("port","0"),hit.num("up","0")},
                               hit.num("severity","1"),event.attr("fire")=="true");
            }
        }
        if (!pilotFound)
            throw runtime_error("Scenario needs a pilot");
        auto start = root.child("pilot").attr("vehicle");
        if (!start.empty())
        {
            for (int i = 0; i < int(units.size()); i++)
                if (units[i].id == start)
                    occupied = viewed = i;
            if (occupied < 0)
                throw runtime_error("Unknown pilot vehicle " + start);
            units[occupied].parked = false;
            mode = "Follow";
        }
        resolvePilots(root,config);
        initExchange(root,anchor,w,config);
        bindVehicleDamage();
    }
    bool stopped(const Session &s, World &w) const
    {
        if(s.model.raceta)return s.clearanceM<.15 && s.vehicle.body.velocity.length()<.5;
        if(s.isDeck())return true;
        V base=s.host?s.host->velocityAt(delta(s.host->origin,s.origin)):V{};
        return (s.vehicle.body.velocity-base).length() < .8 && (s.host||s.origin.alt - w.surfaceAt(s.origin.lon,s.origin.lat,s.origin.alt) < 3.5) &&
               any_of(
                   s.vehicle.spec.wheels.begin(), s.vehicle.spec.wheels.end(),
                   [](auto &wheel) { return wheel.load > 0; });
    }
    Camera door(const Session &s, double side) const
    {
        Camera c = s.origin;
        auto &b = s.vehicle.body;
        V point = b.attitude.rotate({s.rig ? s.rig->seat.x : 0, side * (s.rig ? 2.5 : 2.), 0});
        if(s.model.raceta)point=b.attitude.rotate({-18.5,side*.55,-2.8});
        c.alt+=point.z;
        c.translate(point.x, point.y);
        c.pitch = 0;
        V f = b.attitude.rotate(X);
        c.yaw = atan2(f.x, f.y);
        return c;
    }
    void toggleHold(){
        if(occupied<0)return;
        auto &s=*units.at(occupied).sim;
        if((!s.canHold() && !s.expert) || s.recovery.active){
            message="Drone hold unavailable";
            return;
        }
        auto &h=s.hold;
        bool active=h.enabled || h.legacySteering;
        h.legacySteering=false;
        h.enabled=!active;
        if(h.enabled){
            if(!h.headingHold && !h.altitudeHold)h.headingHold=h.altitudeHold=true;
            s.captureHold(true);
        }
        message=string(s.expert?"Expert pilot":"Drone hold")+(h.enabled?" engaged":" off");
    }
    int nearest(World &w, double &best) const
    {
        int candidate = -1;
        best = 3.5;
        for (int i = 0; i < int(units.size()); ++i)
        {
            auto &s = *units[i].sim;
            if(i==roverIndex && (s.platform->cargo.coupled||s.platform->cargo.remote))continue;
            if (s.isDeck())continue; // Stations are selected with U, never vehicle boarding.
            if (!units[i].parked && !stopped(s, w))
                continue;
            if(s.platform && scoutBoarding(s,best)){candidate=i;continue;}
            for (double side : {-1., 1.})
            {
                auto entry = door(s, side);
                V d = delta(walker, entry);
                double dist = hypot(d.x, d.y);
                if (dist < best && abs(d.z) < 3)
                {
                    candidate = i;
                    best = dist;
                }
            }
        }
        return candidate;
    }
    void setView(string next, const Camera &current, int source=-2)
    {
        savedViews[{viewed,mode}]={azimuth,elevation,zoom,distanceScale,seatAdjust,mode=="Fixed"?fixed:current};
        // Remember the last rendered orbit even when F1 intervenes before F4.
        if(mode=="Follow" || mode=="External")
            savedViews[{viewed,"Fixed"}].anchor=current;
        if(source!=-2)viewed=source;
        mode=next;
        walkingSpeed={};
        centerLook();
        zoom=distanceScale=1;
        seatAdjust=0;
        auto it=savedViews.find({viewed,next});
        if(it!=savedViews.end() && it->second.anchor.planet==current.planet){
            auto &v=it->second;
            azimuth=v.yaw;elevation=v.height;zoom=v.magnification;
            distanceScale=v.distance;seatAdjust=v.eye;
            if(next=="Fixed")fixed=v.anchor;
            return;
        }
        if (next == "Fixed")
        {
            fixed = current;
            if (viewed<0 || current.mounted || fixed.alt < .01)
            {
                fixed.translate(-25 * sin(current.yaw), -25 * cos(current.yaw));
                fixed.alt += 5;
            }
        }
        if (next == "External")
            azimuth = viewed<0 ? walker.yaw : units[viewed].sim->heading;
    }
    // A 2-D capsule around the hull keeps a walking pilot clear while
    // leaving space to approach the cockpit or walk under a high wing.
    bool clearOfHulls(const Camera &point) const
    {
        if(standby&&standby->cargo.site.planet==point.planet){
            auto &pod=standby->cargo;
            V p=pod.orientation.inverse().rotate(delta(pod.site,point));
            if(abs(p.x-.44)<7.6&&abs(p.y)<4.45&&p.z<0&&p.z>-5)return false;
        }
        for (auto &u : units)
        {
            auto &s = *u.sim;
            V d = delta(s.origin, point);
            if(s.platform){
                V p=s.vehicle.body.attitude.inverse().rotate(d);
                if(abs(p.x)<2.46&&abs(p.y)<1.37&&abs(p.z)<1.8)return false;
                continue;
            }
            if(s.cargo.detached){
                V p=s.cargo.orientation.inverse().rotate(delta(s.cargo.site,point));
                if(abs(p.x-.44)<7.6&&abs(p.y)<4.45&&p.z<0&&p.z>-5)return false;
            }else if(s.cargo.installed){
                V p=s.vehicle.body.attitude.inverse().rotate(d);
                if(abs(p.x)<4.2 && abs(p.y)<4.5 && p.z<0){
                    if(s.cargo.ramp==1&&abs(p.x)<1.4)continue;
                    return false;
                }
            }
            if (abs(d.z) > 3 || d.length() > s.model.spec.bodyRadius + 2)
                continue;
            V forward = s.vehicle.body.attitude.rotate(X);
            forward.z = 0;
            forward = forward.unit();
            bool car = s.model.spec.kind == Kind::Car;
            double tail = s.rig ? -7.2 : car ? -1.2 : -2.4;
            double nose = s.rig ? 10.5 : car ? 1.2 : 2.4;
            d.z = 0;
            if ((d - forward * clamp(d.dot(forward), tail, nose)).length() < (car ? 1.12 : 1.))
                return false;
        }
        return true;
    }
    bool stationHeld=false;
    int nearbyStation() const
    {
        if(occupied>=0 || !walkingOn || !walkingOn->rig)return -1;
        auto &s=*walkingOn;
        V p=shipLocal(s,walker);
        int chosen=-1;
        double best=2.15;
        for(int i=0;i<int(s.rig->views.size());++i){
            V d=s.rig->views[i].eye-p;
            if(abs(d.z)>.56)continue;
            d.z=0;
            double distance=d.length();
            if(distance>best || (abs(distance-best)<.001 && size_t(i)!=s.rig->view))continue;
            // Stop at the chair edge. A wall or console across the aisle
            // prevents taking the station through it.
            V step=d*max(0.,1.-.58/max(distance,.01));
            if((deckStep(s,p,step,eyeHeight)-step).length()>.003)continue;
            best=distance;
            chosen=i;
        }
        return chosen;
    }
    void interact(World &w, Camera &camera, bool station=false)
    {
        if (auto s = driver())
        {
            if(station!=s->isDeck()){
                if(s->isDeck())message="U to stand up";
                return;
            }
            if (!stopped(*s, w))
            {
                message = "Stop on the ground to exit";
                return;
            }
            if(s->model.raceta){message="Walk through the aft lock  B / P / C";return;}
            auto outside = s->isDeck()?s->origin:door(*s, 1);
            auto clearExit=[&](const Camera &c){
                if(!clearOfHulls(c) || lunar::blocked(c,hub.hangar) || meridian::solid(c))return false;
                if(!lunar::onSite(c))return true;
                auto p=lunar::sitePoint(c);
                return !(abs(p.x)<12.65 && abs(p.y)<12.65) && !(abs(p.x)<2.8 && abs(p.y+15)<3.5);
            };
            if(s->isDeck()){
                // Stay on this station's level. Test the aisle beyond the seat
                // cushion with the same swept footprint used during walking.
                auto q=s->vehicle.body.attitude;
                V seat=s->rig->seat;
                auto tryAisle=[&](V offset){
                    V p=seat+offset;
                    Ground g;
                    if(!s->support(q.rotate(p)-Z*eyeHeight,g,.55) || abs(g.height)>.55)return false;
                    p=p+q.inverse().rotate(Z*g.height);
                    V step=offset*max(0.,1.-.58/max(.01,offset.length()));
                    if((deckStep(*s,p-step,step,eyeHeight)-step).length()>.001)return false;
                    for(auto dir:{X,X*(-1.),Y,Y*(-1.)}){
                        Ground edge;
                        if(!s->support(q.rotate(p+dir*.23)-Z*eyeHeight,edge,.22) || abs(edge.height)>.22)return false;
                    }
                    auto v=q.rotate(p);
                    Camera c=s->origin;
                    c.alt+=v.z;c.translate(v.x,v.y);c.pitch=0;c.yaw=bearingOf(*s);
                    if(!clearExit(c))return false;
                    outside=c;
                    return true;
                };
                bool found=s->atHelm() && tryAisle(Y*2.);
                for(auto offset:{X*(-.96),Y*.87,Y*(-.87),X*.85,X*(-.68),Y*.59,Y*(-.59),V{}}){
                    if(found)break;
                    found=tryAisle(offset);
                }
                if(!found){message="No clear standing space at this station";return;}
            }else if(s->platform){
                if(!scoutExit(*s,w,outside,clearExit)){message="Exit blocked - drive clear of bay";return;}
            }else if (!clearExit(outside))
                outside = door(*s, -1);
            if (!clearExit(outside))
            {
                message = "Both exits blocked";
                return;
            }
            walker = outside;
            ground(w);
            if(!s->isDeck()){
                s->u = {};
                s->lever = 0;
                if(s->host){
                    s->u.brake=1;
                    if(s->rig)s->rig->parking=true;
                }else{
                    s->vehicle.body.velocity = s->vehicle.body.L = {};
                    units[occupied].parked = true;
                }
            }
            occupied = viewed = -1;
            camera = walker;
        }
        else if(station){
            int index=nearbyStation();
            if(index<0){message="Move closer to an operator station";return;}
            for(int i=0;i<int(units.size());++i)if(units[i].sim.get()==walkingOn){
                walkingOn->rig->selectView(index);
                occupied=viewed=i;
                units[i].parked=false;
                break;
            }
            if(occupied<0)return;
        }
        else
        {
            double d;
            int target = nearest(w, d);
            if (target < 0)
            {
                message = "Move closer to a parked vehicle";
                return;
            }
            if(units[target].sim->model.raceta){message="Walk onto the ramp  C outer / P pressure";return;}
            occupied = viewed = target;
            units[target].parked = false;
        }
        if(occupied>=0)walkingOn=nullptr;
        message.clear();
        walkingSpeed={};
        // Boarding is a change of location, not an F1 recall.
        mode="Normal";centerLook();seatAdjust=0;zoom=distanceScale=1;
    }
    bool normalWalking()const{
        return mode=="Normal"&&(occupied<0||(driver()->model.raceta&&driver()->walking));
    }
    void update(const Actions &a, double dt, World &w, Camera &camera, bool vr, double mouseX, double mouseY, bool review=false, bool inspecting=false)
    {
        using namespace input;
        dt = min(.1, dt);
        review=review || inspecting;
        if(!inspecting)hours += a.hours;
        bool down = value[EnterExit] > .5;
        if(!review){
            expedition.update(w,driver(),walker,dt,vr);
            hub.tick(dt,walker,occupied<0);
            if(w.body==Body::Moon && !w.local.empty()){
                bool obstructed=occupied<0 && lunar::onSite(walker) && lunar::nearDoor(lunar::sitePoint(walker),1.25);
                for(auto &unit:units){
                    auto &s=*unit.sim;
                    if(!lunar::onSite(s.origin))continue;
                    auto p=lunar::sitePoint(s.origin);
                    double margin=s.model.spec.bodyRadius+1.1;
                    if(abs(p.x+140.61)<margin && abs(p.y-95)<10+margin && p.z<10+margin)obstructed=true;
                }
                bool remote=(focused && (GetAsyncKeyState(VK_CONTROL)&0x8000) && (GetAsyncKeyState('H')&0x8000))
                           || (vr && !expedition.visible && xrValues[6]>.75 && xrValues[8]>.6);
                if(remote && !hub.remoteHeld && driver() && !driver()->model.raceta && lunar::onSite(driver()->origin) &&
                   lunar::nearDoor(lunar::sitePoint(driver()->origin),55))hub.opening=!hub.opening;
                hub.remoteHeld=remote;
                hub.driveDoor(dt,obstructed,occupied<0 && lunar::onSite(walker) && lunar::Hub::atShutter(lunar::sitePoint(walker),.78));
                for(auto &unit:units)unit.sim->hangarOpening=hub.hangar;
            }
            bool stand=focused && (GetAsyncKeyState('U')&0x8000) && !(GetAsyncKeyState(VK_CONTROL)&0x8000);
            bool onCarrier=driver()?driver()->isDeck():walkingOn!=nullptr;
            bool xrPress=vr && down && !button && !a.has("EnterExitVehicle");
            double range;
            if(onCarrier && ((stand && !stationHeld) || (xrPress && (driver() || nearest(w,range)<0))))
                interact(w,camera,true);
            else if ((a.has("EnterExitVehicle") || (down && !button)) &&
                !(occupied<0 && !w.local.empty() && hub.operate(walker)))
                interact(w, camera);
            stationHeld=stand;
        }else if(!inspecting && (a.has("EnterExitVehicle") || (down && !button))){
            if(occupied>=0){
                walker=camera;
                occupied=-1;
            }else if(!units.empty())occupied=viewed>=0?viewed:0;
            setView("Normal",camera,occupied);
        }
        button = down;
        if(!inspecting && a.has("NextOperator")!=a.has("PreviousOperator")){
            auto s=driver();
            if(s && s->rig && !s->rig->views.empty() && !s->walking){
                auto &rig=*s->rig;
                setView("Normal",camera,occupied);
                rig.selectView(rig.view+(a.has("PreviousOperator")?rig.views.size()-1:1));
                centerLook();walkingSpeed={};seatAdjust=0;zoom=1;
            }
        }
        if (a.has("ViewNormal"))
        {
            if(review && !inspecting && viewed>=0)occupied=viewed;
            bool inside=mode=="Normal" && viewed==occupied;
            setView("Normal",camera,occupied);
            if(!inspecting && (inside||a.fast)&&!(driver()&&driver()->model.raceta&&driver()->walking&&driver()->rig->seat.x<-11.25)){
                if(auto s=driver();s&&s->rig){
                    if(s->model.raceta)s->walking=false;
                    s->rig->selectView(a.fast?s->rig->view+1:0);
                }
                centerLook();walkingSpeed={};seatAdjust=0;zoom=1;
            }
        }
        if (a.has("CycleVisibleSource") && !units.empty())
        {
            setView("Follow", camera,(viewed + 1) % int(units.size()));
        }
        for (auto name : {"Follow", "External", "Fixed"})
            if (a.has(string("View") + name))
                setView(name, camera);
        bool orbit = mode == "Follow" || mode == "External";
        bool cockpit=mode=="Normal"&&occupied>=0;
        bool onFoot=normalWalking();
        if(onFoot)mouseX=-mouseX;
        else if(cockpit)mouseY=-mouseY;
        for(int j=0;j<3;j++){
            char k="BPC"[j];
            bool pressed=focused&&(GetAsyncKeyState(k)&0x8000)&&!(GetAsyncKeyState(VK_CONTROL)&0x8000);
            if(!review&&pressed&&!lockHeld[j]&&onFoot){
                int index=occupied>=0?occupied:aftShip(walker);
                if(index>=0){
                    auto &ship=*units[index].sim;
                    bool outside=occupied<0;
                    if(!outside||k!='B'){
                        bool blocked=outside&&k=='C'&&ship.outerWanted&&shipLocal(ship,walker).x>rampEnd;
                        if(blocked||!ship.lockAction(k))message="Interlock: check doors, threshold and pressure";
                        else message.clear();
                    }
                }
            }
            lockHeld[j]=pressed;
        }
        double horizontal = a.axis("ViewExternalAngleRight", "ViewExternalAngleLeft") + a.hatX;
        double turn = mouseX + dt * (value[YawRight] - value[YawLeft]) +
                      dt * (a.axis("ActorTurnRight", "ActorTurnLeft") + (orbit ? -horizontal : horizontal)) * 1.5;
        double tilt = (orbit ? mouseY : -mouseY) + dt * (value[PitchUp] - value[PitchDown]) +
                      dt * (a.axis("ActorLookUp", "ActorLookDown") +
                            a.axis("ViewExternalAngleUp", "ViewExternalAngleDown") + a.hatY);
        if(driver() && driver()->model.raceta && input::focused && (GetAsyncKeyState(VK_CONTROL)&0x8000)){
            turn=mouseX;tilt=-mouseY;
        }
        bool normal = mode == "Normal";
        if (normal && occupied >= 0)
            seatAdjust = clamp(seatAdjust + .25 * dt * a.axis("RaiseEye", "LowerEye"), -.4, .4);
        int wheelDirection = normal || mode == "Fixed" ? 1 : 0;
        zoom =
            opticalZoom(zoom, dt * a.axis("ViewZoomIn", "ViewZoomOut") + .13 * wheel * wheelDirection, mode == "Fixed");
        double dolly=a.axis("ViewExternalFarther","ViewExternalCloser");
        if(orbit&&input::focused&&!dolly)
            dolly=double(bool(GetAsyncKeyState(VK_OEM_MINUS)&0x8000))-double(bool(GetAsyncKeyState(VK_OEM_PLUS)&0x8000));
        double minimum=orbit?.45/orbitRange():.4;
        distanceScale = clamp(distanceScale * exp(dt * dolly -
                                                  .13 * wheel * (1 - wheelDirection)),
                              minimum, sqrt(double(numeric_limits<float>::max())) / 1024.);
        if (occupied < 0 && normal)
        {
            if(vr && walker.planet!=Body::Earth){
                // Leave custom horizontal stick actions alone.
                float stick=xrValues[2];
                if(abs(stick)<.28f)snapHeld=false;
                if(!snapHeld && abs(stick)>.78f){
                    bool assigned=false;
                    for(auto &row:bindings)for(auto &id:row)assigned|=id.starts_with("xr2");
                    if(!assigned)turn+=copysign(30*rad,stick);
                    snapHeld=true;
                }
            }
            steer(turn,tilt+2*mouseY-2*dt*a.hatY,dt,walker.yaw,walker.pitch,0,false);
            double pace=a.fast?5.:1.7;
            if(lunar::Hub::inside(walker,eyeHeight))pace=vr?1.15:1.55;
            if(!inspecting)groundTravel(travelStep(a,dt,pace),w);
        }
        else if(cockpit){
            steer(turn,tilt+2*mouseY-2*dt*a.hatY,dt,azimuth,elevation,.28,
                  a.hatY>.95&&abs(a.hatX)<.1);
            if(!inspecting && onFoot)cabinTravel(*driver(),travelStep(a,dt,a.fast?5.:1.7),dt,w);
        }
        else if(orbit){
            azimuth+=turn;
            elevation=clamp(elevation+tilt,-1.55,1.55);
        }
        if(!inspecting && viewed<0 && !normal)
            groundTravel(travelStep(a,dt,a.fast?5.:1.7),w);
        if(review){
            if(auto s=driver();s && s->rig){
                bool pressed=value[Cockpit]>.5;
                if(pressed && !s->held[Cockpit])setView(normal?"Follow":"Normal",camera,occupied);
                s->held[Cockpit]=pressed;
            }
            return;
        }
        if (auto s = driver())
        {
            if(s->model.raceta){
                bool before=s->walking;
                s->cruiserControls(dt,azimuth,elevation-.28+(before||vr?0:s->rig->pitch*rad),normal,seatAdjust,vr);
                if(before!=s->walking){
                    walkingSpeed={};
                    if(!vr)elevation+=(s->walking?1:-1)*s->rig->pitch*rad;
                    seatAdjust=0;
                }
            }
            else {
                s->controls(dt);
                if(vr && s->isDeck()){
                    auto rot=Q::rotation(Z*(-azimuth))*Q::rotation(Y*(.28-elevation));
                    auto eye=s->rig->vrSeat+Z*seatAdjust+rot.rotate(s->aimOffset);
                    auto aim=rot.rotate(s->aimDirection);
                    if(normal && focused && s->aimValid && !s->triggerHeld && xrValues[5]>.68f && s->rig->view<s->rig->views.size()){
                        auto &name=s->rig->views[s->rig->view].name;
                        if(name=="Air Boss" || name=="Flag Bridge"){
                            bool flag=name=="Flag Bridge";
                            V center={-34.83864+(flag?.86:.73),-35.38057+(flag?.28:3.45),40.492+(flag?-2.72+1.34:2.66+1.21)};
                            if(aim.x>.25){
                                V hit=eye+aim*((center.x-eye.x)/aim.x)-center;
                                if(!flag)hit=hit*(1./.68);
                                if(abs(hit.y)<.635 && hit.z<-.292 && hit.z>-.397){
                                    if(flag)s->bridgeKey('F');
                                    else if(hit.y>-.12)s->bridgeKey(hit.y>.31?'D':hit.y>.04?'L':'I');
                                }
                            }
                        }
                    }
                    s->helmInput(s->rig->vrSeat+Z*seatAdjust+rot.rotate(s->aimOffset),
                                 rot.rotate(s->aimDirection),normal && s->atHelm() && s->aimValid && focused,
                                 xrValues[5]>(s->triggerHeld?.30f:.68f));
                }
            }
            if (s->rig && s->rig->cockpit)
            {
                s->rig->cockpit = false;
                setView(normal ? "Follow" : "Normal", camera,occupied);
            }
        }
        for(auto &unit:units)if(unit.sim->isDeck()){
            auto &s=*unit.sim;
            s.origin.hour=hours;
            bool walking=occupied<0&&walkingOn==&s;
            auto &b=s.vehicle.body;
            V local=b.attitude.inverse().rotate(delta(s.origin,walker));
            if(walking)s.deckKeys();
            if(!unit.parked&&dt>0){
                s.advance(dt,w);
                s.refreshDeck(dt);
            }
            if(walking){
                V arm=b.attitude.rotate(local);
                walker.lon=s.origin.lon;walker.lat=s.origin.lat;
                walker.translate(arm.x,arm.y);walker.alt=s.origin.alt+arm.z;
                ground(w);
            }
        }
        if(!review){
            if(carrierIndex<0||!units[carrierIndex].sim->cargo.detached)scoutButtons(input::focused,vr);
            else scoutHint.clear();
            for(auto &unit:units)if(unit.sim->cargo.modular)moduleStep(*unit.sim,dt,w);
            prepareCargo(min(dt,.1),w);
        }
        if(!review && dt>0)observePilots(w,min(dt,.1));
        for(auto &unit:units)if(!unit.sim->isDeck()){
            auto &s=*unit.sim;
            if(s.platform&&s.platform->cargo.coupled)continue;
            s.origin.hour=hours;
            s.attach(nearby(s.origin));
            s.weatherClock=expedition.elapsed;
            if(s.explorer() && (s.weatherClock<=dt || int(2*s.weatherClock)!=int(2*(s.weatherClock-dt)))){
                Camera loc=s.origin;loc.hour+=s.weatherClock/3600;
                s.solarHeight=loc.frame(w,1,0).sun.y;
            }
            if(s.model.raceta&&s.flyingSite&&s.activeEntry==3){
                Camera pad=s.origin;pad.lon=s.siteLon;pad.lat=s.siteLat;
                pad.alt=w.ground(pad.lon,pad.lat);
                s.siteTraffic=false;
                for(auto &other:units)if(other.sim.get()!=&s&&other.sim->platform!=&s&&other.sim->origin.planet==pad.planet){
                    V v=delta(pad,other.sim->origin);
                    if(hypot(v.x,v.y)<30+other.sim->model.spec.bodyRadius&&abs(v.z)<250)s.siteTraffic=true;
                }
            }
            if(!unit.parked){
                bool target=drone.id>=0&&units[drone.id].sim.get()==&s;
                if(target && s.hold.legacySteering && !review)drone.fly(s,dt);
                s.advance(dt,w);
                if(!s.damage.poses.empty())s.damage.animate(*s.rig);
                if(!review&&transferReady()&&s.model.raceta&&s.flyingSite&&dt>0){
                    double extra=s.advanceEntry(w,dt);
                    hours+=extra/3600;
                    s.origin.hour=hours;
                }
            }
            else if(s.model.raceta)s.mechanisms(dt);
            else if(s.rig)s.rig->car.turnSignals.advance(dt);
        }
        if(competitionActive() && dt>0 && units.front().sim->expert->judged){
            // Both lanes get the same final update before adjudication.
            if(chaseCard.pursuer>=0){
                chaseCard.chaseStep(delta(units[0].sim->origin,units[1].sim->origin).length(),dt);
                courseTime=chaseCard.elapsed;
            }else courseTime=min(CourseCard::duration,courseTime+dt);
            if(courseCard().finished())for(auto &unit:units)unit.sim->expert->judged=false;
        }
        if(!review)followCargo();
        // Sample after all vehicles have advanced, independent of the viewed seat.
        for(auto &unit:units){
            auto &s=*unit.sim;
            if(unit.parked || !s.rig || !s.rig->radar)continue;
            auto &radar=*s.rig->radar;
            if(!s.rig->damageSystems.powered()){
                if(radar.mode!=fleet::Awg9::Standby)radar.command(2);
                s.rig->optic.cue.reset();
                continue;
            }
            auto &body=s.vehicle.body;
            radar.update(dt,body.attitude,body.velocity,[&](auto report){
                for(int id=0;id<int(units.size());++id){
                    auto &other=*units[id].sim;
                    if(&other==&s || units[id].parked || other.origin.planet!=s.origin.planet)continue;
                    auto kind=other.vehicle.spec.kind;
                    if(kind!=Kind::Wing && kind!=Kind::Rotor)continue;
                    V offset=delta(s.origin,other.origin);
                    report(id,offset,other.vehicle.body.velocity,[&](){
                        // Bounded terrain check only on beam visits. delta includes
                        // curvature, so recover altitude above the local sphere.
                        double radius=bodyRadius(s.origin.planet)+s.origin.alt;
                        double horizontal=hypot(offset.x,offset.y);
                        int samples=clamp(int(horizontal/2000),2,16);
                        for(int j=1;j<samples;++j){
                            double t=double(j)/samples;
                            Camera point=s.origin;
                            point.translate(t*offset.x,t*offset.y);
                            double altitude=hypot(radius+t*offset.z,t*horizontal)-radius+s.origin.alt;
                            if(altitude<=max(0.,w.ground(point.lon,point.lat)))return false;
                        }
                        return true;
                    });
                }
            });
            if(s.rig->optic.style==fleet::Rig::OpticalDisplay::Legacy||radar.airSearch){
                auto target=radar.find(radar.locked);
                if(target)s.rig->optic.cue=body.attitude.inverse().rotate(target->offset);
                else s.rig->optic.cue.reset();
            }
        }
        effects.update(units,w,camera,dt);
        if(!review)for(auto &unit:units){
            auto &s=*unit.sim;
            if(s.damage.total())damageSmoke(s,effects,dt);
            for(auto &f:s.damage.surfaces){
                if(f.rupture){wingRupture(s,f,effects);f.rupture=false;}
                if(!f.impact)continue;
                f.impact=false;
                if(f.building)effects.buildingHit(f.location,f.normal,f.roof,true);
                else effects.surfaceHit(f.location,f.normal,f.water?Surface::Dirt:s.material(f.location.lon,f.location.lat),
                                        f.water,true,0,0,0,f.body.velocity);
            }
        }
        if(!review&&dt>0)updateWeapons(w,dt);
    }
    const Camera &viewOrigin() const {
        return viewed<0 ? walker : units[viewed].sim->origin;
    }
    double orbitRange() const {
        if(viewed<0)return 4.;
        auto &s=*units.at(viewed).sim;
        return max(8.,s.model.spec.bodyRadius*(s.rig?2.:2.65));
    }
    double transferBearing=0;
    void positionOrbit(Camera &camera,World &w){
        const auto &target=viewOrigin();
        double heading=viewed<0 ? walker.yaw : units[viewed].sim->heading;
        double distance=orbitRange()*distanceScale;
        double bearing=azimuth+(mode=="Follow"?heading:0);
        double radius=bodyRadius(target.planet),r=radius+target.alt;
        // Keep the vehicle in a stable frame as the local vertical flips at
        // the anchor change. Use flight axes so this stays an exterior view.
        if(viewed>=0){
            auto &s=*units[viewed].sim;
            if(s.model.raceta&&s.transfer){
                double fade=clamp((s.transferFraction-.90)*10,0.,1.);
                fade=fade*fade*(3-2*fade);
                double relative=azimuth-(mode=="Follow"?0:transferBearing);
                Q bodyView=s.vehicle.body.attitude*Q::rotation(Z*(-relative))*Q::rotation(Y*elevation);
                Q horizon=Q::rotation(Z*(pi*.5-bearing))*Q::rotation(Y*elevation);
                auto diff=bodyView.inverse()*horizon;
                auto turn=2*atan2(diff.v.length(),abs(diff.w))*(diff.w<0?-fade:fade);
                Q look=bodyView*Q::rotation(diff.v.unit()*turn);
                V displacement=look.rotate(X)*(-distance);
                camera=target;camera.mounted=false;camera.orbitPitch=true;
                camera.translate(displacement.x,displacement.y);
                camera.alt+=displacement.z;
                auto axis=[&](V v){
                    V a=look.rotate(v);
                    return XMFLOAT4(float(a.x),float(a.z),float(a.y),0);
                };
                camera.flightAxes={axis(Y*-1),axis(Z),axis(X)};
                camera.yaw=bearing;camera.pitch=-elevation;
                return;
            }
            transferBearing=heading;
        }
        // Reproject the constrained angle so no below-ground travel is banked.
        for(int pass=0;pass<3;pass++){
            camera=target;
            camera.mounted=false;camera.orbitPitch=true;camera.clearance=.12;
            double range=distance*cos(elevation),radial=r+distance*sin(elevation);
            double arc=r*atan2(range,radial);
            camera.translate(-sin(bearing)*arc,-cos(bearing)*arc);
            camera.alt=hypot(radial,range)-radius;
            double floorAlt=w.surfaceAt(camera.lon,camera.lat,camera.alt)+camera.clearance;
            if(camera.alt>=floorAlt-1e-6){camera.alt=max(camera.alt,floorAlt);break;}
            camera.alt=floorAlt;
            double rise=(floorAlt-target.alt)*(2*radius+floorAlt+target.alt);
            elevation=asin(clamp((rise-distance*distance)/(2*r*distance),-1.,1.));
        }
        V ray=delta(camera,target);
        camera.yaw=atan2(ray.x,ray.y);
        camera.pitch=atan2(ray.z,hypot(ray.x,ray.y));
    }
    void draw(Camera &camera, GPU &gpu, World &w, bool vr)
    {
        gpu.beginObjects();
        if(mode=="Fixed"){
            camera=fixed;
            camera.mounted=false;
            V ray=delta(camera,viewOrigin());
            camera.yaw=atan2(ray.x,ray.y);
            camera.pitch=atan2(ray.z,hypot(ray.x,ray.y));
        }
        else if(viewed<0){
            if(mode=="Normal"){camera=walker;camera.orbitPitch=true;}
            else positionOrbit(camera,w);
        }
        else
        {
            auto &s = *units[viewed].sim;
            auto &body = s.vehicle.body;
            V front = body.attitude.rotate(X);
            if (hypot(front.x, front.y) > .05)
                s.heading = atan2(front.x, front.y);
            camera = s.origin;
            if (mode == "Normal")
            {
                V seat = s.rig ? (vr ? s.rig->vrSeat : s.rig->seat) : V{0, 0, seatHeight + 1.};
                int mast=viewed==occupied && s.model.options.mast?expedition.mast:0;
                if(mast)seat=mast==1?s.model.options.mastForward:s.model.options.mastAft;
                double stationYaw=0;
                if(s.isDeck() && s.rig->view<s.rig->views.size() && s.rig->views[s.rig->view].name=="Weather Lookout")
                    stationYaw=pi*.5;
                if(s.model.raceta && !s.walking && (s.rig->view==4||s.rig->view==5||s.rig->view==8||s.rig->view==9))
                    stationYaw=copysign(pi*.5,seat.y);
                V offset = body.attitude.rotate(seat + Z * (mast?0:seatAdjust));
                camera.translate(offset.x, offset.y);
                camera.alt += offset.z;
                camera.clearance = .25;
                double pitch = s.rig && !s.walking ? -s.rig->pitch * rad : 0;
                camera.mount =
                    body.attitude * Q::rotation(Z * ((mast==2?pi:stationYaw)-azimuth)) * Q::rotation(Y * ((vr?0.:(mast?.25:pitch)) + .28 - elevation));
                camera.mounted = true;
            }
            else
            {
                positionOrbit(camera,w);
            }
        }
        camera.hour = hours;
        gpu.binoculars=mode=="Normal" && driver() && driver()->isDeck() && input::focused &&
            (GetAsyncKeyState(VK_CONTROL)&GetAsyncKeyState(VK_SHIFT)&GetAsyncKeyState('B')&0x8000);
        camera.viewZoom = gpu.binoculars ? 3. : zoom;
        double magnification = gpu.binoculars ? 3. : vr ? 1. : max(1., zoom);
        gpu.lights.clear();
        if(standby && standby->cargo.site.planet==camera.planet){
            modulePose(*standby,camera,gpu,w);
            auto &pod=standby->rig->mountPod;
            if(pod.pose.offset.length()<1600*magnification)
                standby->rig->draw(gpu,standby->vehicle,pod.pose.offset*(-1),vr,magnification,false);
        }
        for (auto &area : areas)
            area.append(camera, gpu, magnification);
        // A single short-lived bend source for near-field brush. Use
        // actual hub loads and loaded wheels, including during replay.
        double nearestPlantSource=80.;
        gpu.plantSource={};
        if(occupied<0 && !walkingOn && walker.planet==camera.planet && gpu.surfaceDetail && gpu.density[2]){
            auto foot=delta(camera,walker)-Z*eyeHeight;
            if(foot.length()<nearestPlantSource){
                nearestPlantSource=foot.length();
                gpu.plantSource={float(foot.x),float(foot.z),float(foot.y),.61f};
            }
        }
        for (auto &unit : units)
        {
            auto &s = *unit.sim;
            V offset = delta(camera, s.origin) * -1.;
            if(gpu.surfaceDetail && gpu.density[2] && !unit.parked &&
               camera.planet==s.origin.planet && offset.length()<nearestPlantSource){
                auto &body=s.vehicle.body;
                V center=offset*(-1);
                double reach=0;
                if(s.rig && !s.rig->heli.hubs.empty()){
                    const auto &hub=s.rig->heli.hubs.front();
                    double load=hub.load.force.length()/max(1.,body.mass*9.81);
                    double wash=2.7*hub.R*sqrt(clamp(load,0.,1.));
                    if(wash>.5){
                        center=center+body.attitude.rotate(hub.mount);
                        reach=-wash;
                    }
                }
                if(!reach){
                    double speed=0;
                    for(auto &wheel:s.vehicle.spec.wheels)
                        if(wheel.load>0)speed=max(speed,abs(wheel.groundSpeed));
                    if(speed>.15)reach=clamp(s.vehicle.spec.bodyRadius,1.7,5.)*min(1.,speed/.9);
                }
                if(reach){
                    nearestPlantSource=offset.length();
                    gpu.plantSource={float(center.x),float(center.z),float(center.y),float(reach)};
                }
            }
            if(s.cargo.modular)modulePose(s,camera,gpu,w);
            if (offset.length() > (s.rig ? 15000. : 5000.) * magnification &&
                !(s.cargo.detached&&s.rig->mountPod.pose.offset.length()<1600*magnification))
                continue;
            size_t firstPart = gpu.parts.size(), firstMesh = gpu.meshes.size();
            // The port hatch is fully clear before the walker reaches its swing.
            if(s.rig && !s.rig->shipDetail.masks.empty()){
                if(s.rig->hangarGrid){
                    auto &a=s.orders;
                    double sweep=a.wipers?.5-.5*cos(s.rig->time*3.7):0;
                    for(auto &node:s.rig->nodes)if(node.name.starts_with("Wiper"))
                        node.rotation=Q::rotation(V{.833,0,-.553}*(-.66*sweep));
                }
                for(auto &node:s.rig->nodes)if(node.name.starts_with("AftHatch") || node.name=="GalleryPort" || node.name=="GalleryStarboard" || node.name=="HangarHatch" || node.name=="FlightHatch" || node.name=="FlagHatch"){
                    double open=0;
                    if(walkingOn==&s){
                        V d=shipLocal(s,walker)-node.pivot-Z*eyeHeight;
                        open=clamp((1.92-d.length())/.98,0.,1.);
                    }
                    node.shift=X*((node.name.starts_with("Gallery")?-1.045:-1.145)*open*open*(3-2*open));
                }else if(node.name.starts_with("DeckToken")){
                    // Same ship-relative projection as the deck and hangar displays.
                    node.shift=Z*(-.25);
                    int slot=node.name.back()-'0';
                    auto inv=s.vehicle.body.attitude.inverse();
                    for(auto &contact:units){
                        auto &target=*contact.sim;
                        if(&target==&s)continue;
                        V p=inv.rotate(delta(s.origin,target.origin));
                        if(p.x<=-190 || p.x>=160 || abs(p.y)>=42 || p.z<=7 || p.z>=35)continue;
                        if(slot--!=0)continue;
                        double dx=1.88*((23+(p.x+190)*1.69)/640-.5)-(p.z>21?0:4.84);
                        node.shift={1.174*p.y/200,-dx,0};
                        V nose=inv.rotate(target.vehicle.body.attitude.rotate(X));
                        node.rotation=Q::rotation(Z*(atan2(nose.y,nose.x)-90*rad));
                        break;
                    }
                }else if(node.name=="SignalLid"){
                    V d=walkingOn==&s?shipLocal(s,walker)-node.pivot:V{50,50,50};
                    double open=clamp((4.3-abs(d.x))/.98,0.,1.)*clamp((2.-abs(d.y))/.99,0.,1.)*clamp((2.8-abs(d.z-.4))/.75,0.,1.);
                    node.shift=Y*(-1.49*open);
                }else if(node.name=="IslandHatch"){
                    double open=0;
                    if(walkingOn==&s){
                        V d=shipLocal(s,walker)-node.pivot+X*.576-Z*eyeHeight;
                        open=clamp((3.05-d.length())/1.52,0.,1.);
                    }
                    node.rotation=Q::rotation(Z*(-102*rad*open*open*(3-2*open)));
                }
            }
            s.append(gpu, offset, vr, magnification);
            if(s.rig && s.rig->hangarGrid && s.rig->hangarGrid==gpu.hangarGrid){
                // Short-range, heading-up traffic repeater from actual scene units.
                auto &body=s.vehicle.body;
                auto f=body.attitude.rotate(X);
                auto &a=s.orders;
                auto local=body.attitude.inverse().rotate(offset);
                bool visible=(local-V{-40,-33,30}).length()<40;
                int count=0;
                if(visible)
                for(auto &other:units){
                    if(other.sim.get()==&s || count==16)continue;
                    V p=body.attitude.inverse().rotate(delta(s.origin,other.sim->origin));
                    if(hypot(p.x,p.y)>1852*a.radarNM())continue;
                    auto v=body.attitude.inverse().rotate(other.sim->vehicle.body.velocity-body.velocity);
                    gpu.shipPlot[++count]={float(-p.y),float(p.x),float(-v.y),float(v.x)};
                }
                gpu.shipPlot[0]={float(count),float(fmod(s.rig->time,6.)),float(atan2(f.x,f.y)),float(1852*a.radarNM())};
                gpu.shipPlot[17]={float(a.brightness()),float(a.light),float(a.wet),float(a.wipers)};
                gpu.shipPlot[18]={float(fmod(s.rig->time,128.)),float(visible),float(fmod(s.rig->time*3.7,2*pi)),0};
                if(visible && (gpu.navScreen.empty() || a.refresh<0 || s.rig->time>=a.refresh)){
                    navigationDisplay(w,gpu,s);
                    a.refresh=s.rig->time+.125;
                }
            }
            if(s.model.raceta && (viewed>=0 ? units[viewed].sim.get()==&s : offset.length()<45 && !gpu.cabin[0].w))
            {
                s.bridge(gpu,offset,camera.mounted && driver()==&s && mode=="Normal",w);
                for(size_t j=firstMesh;j<gpu.meshes.size();++j)gpu.meshes[j].transform.x.w=2;
            }
            if (viewed >= 0 && units[viewed].sim.get() == &s)
            {
                s.rotorDisplays(gpu);
                if (s.rig && camera.mounted){
                    s.rig->cockpitViews(gpu, s.vehicle, offset, firstMesh, vr, s.origin.alt, s.environment().wind);
                    if(viewed==occupied&&occupied==storeOwner&&storeMode&&!s.rig->stores.empty()){
                        int count=storeCount(s,storeMode);
                        bool lock=count&&storeTarget>=0&&storeTarget<int(units.size());
                        V cue{};
                        if(lock&&storeMode==1)
                            cue=s.vehicle.body.attitude.inverse().rotate(delta(s.origin,units[storeTarget].sim->origin));
                        else if(lock&&s.rig->optic.cue)cue=*s.rig->optic.cue;
                        else if(storeMode==2&&s.rig->radar){
                            auto &r=*s.rig->radar;
                            if(auto t=r.find(r.hooked))cue=s.vehicle.body.attitude.inverse().rotate(t->offset);
                        }
                        for(size_t j=firstMesh;j<gpu.meshes.size();j++)if(gpu.meshes[j].combiner){
                            auto &o=gpu.meshes[j].optics;
                            o[1].x=float(-cue.y/max(.001,cue.x));o[1].y=float(cue.z/max(.001,cue.x));
                            o[1].z=float(cue.x>0);
                            o[2]={s.gunsArmed?-2.f:-1.f,float(count),float(lock?storeMode:-storeMode),0};
                        }
                    }else if(!s.rig->guns.empty()&&s.rig->guns.front().rotary){
                        auto &state=s.guns[0];
                        int count=s.rig->guns.front().rounds-state.fired;
                        for(size_t j=firstMesh;j<gpu.meshes.size();j++)if(gpu.meshes[j].combiner)
                            gpu.meshes[j].optics[2]={s.gunsArmed?2.f:1.f,float(count),float(state.spin),0};
                    }
                }
                if(viewed==roverIndex&&occupied==viewed&&camera.mounted)
                    for(size_t j=firstMesh;j<gpu.meshes.size();++j)gpu.meshes[j].transform.x.w=1;
                gpu.focusVehicle(SceneryArea::pack(offset * (-1), s.model.spec.bodyRadius * 1.05), firstPart, firstMesh,
                                 camera.mounted);
            }
        }
        for(auto &unit:units){
            auto &s=*unit.sim;
            if(!s.damage.surfaces.empty())drawSeparated(s,gpu,camera);
            if(s.damage.total())damageDraw(s,gpu,camera);
        }
        for(auto &unit:units)if(!unit.sim->flights.empty())
            unit.sim->drawStores(camera,gpu,vr,magnification);
        drawGuns(gpu,camera);
        effects.draw(gpu,camera);
        if(viewed==occupied)expedition.draw(gpu,w,camera,driver(),vr);
        if(carrierIndex>=0&&!units[carrierIndex].sim->cargo.detached)scoutGuidance(gpu,camera,vr);
        // Blend distant panes first. Preserve author order for coincident layers.
        if (units.size() > 1)
        {
            auto glass = stable_partition(gpu.meshes.begin(), gpu.meshes.end(), [](const auto &d) { return !d.glass; });
            auto depth = [](const auto &m) {
                auto p = m.transform.origin;
                return p.x * p.x + p.y * p.y + p.z * p.z;
            };
            stable_sort(glass, gpu.meshes.end(), [&](const auto &a, const auto &b) { return depth(a) > depth(b); });
        }
    }
    string status(World &w) const
    {
        if(occupied<0&&!scoutHint.empty())return scoutHint;
        string text = message;
        if(occupied>=0){
            auto &h=units[occupied].sim->hold;
            if(h.enabled || h.legacySteering)text+=units[occupied].sim->expert?" | Expert pilot":" | Drone hold";
            if(!h.warning.empty())text+=" | "+h.warning;
        }
        if(occupied>=0&&w.body==Body::Earth){
            auto &s=*units[occupied].sim;
            if(s.rig&&!s.rig->guns.empty()){
                int primary=0,cannon=0;
                bool mixed=false;
                for(size_t i=0;i<s.rig->guns.size();i++){
                    auto &g=s.rig->guns[i];
                    mixed|=g.cannon;
                    (g.cannon?cannon:primary)+=g.rounds-s.guns[i].fired;
                }
                text+=s.gunsArmed?"  ARMED  ":"  SAFE  ";
                if(s.rig->guns.front().rotary)text+="M61A1  "+to_string(cannon);
                else{
                    text+=to_string(primary);
                    text+=mixed?" MG  "+to_string(cannon)+" cannon":" rounds";
                }
                if(!panels.empty()||units.size()>1)text+="  Hits "+to_string(s.rangeHits)+"/"+to_string(s.roundsFired);
            }
            text+=storeStatus(s);
            if(storeBursts[0]+storeBursts[1])
                text+=" | Missile hits "+to_string(storeHits[0]+storeHits[1])+
                    " / bursts "+to_string(storeBursts[0]+storeBursts[1]);
        }
        if (viewed != occupied)
            text = "Viewing " + units[viewed].id + "  F1 return";
        else if (occupied>=0 && driver()->isDeck() && text.empty())text="U to stand up";
        else if (occupied < 0)
        {
            int aft=aftShip(walker);
            if(aft>=0){
                auto &s=*units[aft].sim;
                return string(" | Raceta  ")+s.lockLabel()+"   C outer / P pressure";
            }
            double d;
            auto lock=hub.status(walker,boardingKey);
            if(!lock.empty())return " | "+lock;
            int i = nearest(w, d);
            if (i >= 0)
                text = (boardingKey.empty() ? "Near " : boardingKey + " to enter ") + units[i].id;
            int station=nearbyStation();
            if(station>=0){
                if(i>=0)text+="  /  ";
                else text.clear();
                text+="U to take "+walkingOn->rig->views[station].name;
            }
            if(text.empty())text="On foot";
        }
        if(viewed>=0 && recordedStandings.empty()){
            auto &s=*units.at(viewed).sim;
            if(s.expert && s.expert->mind && s.hold.enabled)
                text+=" | "+string(s.expert->mind->label());
        }
        if(!recordedStandings.empty())text+=recordedStandings;
        else if(competitionActive())text+=courseStatus();
        if (!text.empty())
            text = " | " + text;
        auto serviceStatus=[&](int id){
            auto &rig=units[id].sim->rig;
            if(!rig||!rig->damageSystems.active)return;
            auto &s=rig->damageSystems;
            auto pct=[](double x){return to_string(int(round(100*x)))+"%";};
            text+=" | LEAK "+to_string(int(round(s.leakRate*1000)))+" g/s HYD "+pct(s.pressure)
                +" BUS "+pct(s.voltage)+" HEAT +"+pct(s.temperature);
        };
        if(drone.id>=0){
            auto &condition=targetDamage();
            text+=" | Target "+to_string(condition.total())+" hits";
            serviceStatus(drone.id);
            if(condition.hits[fleet::VehicleDamage::Port])text+=" L wing";
            if(condition.hits[fleet::VehicleDamage::Starboard])text+=" R wing";
            if(condition.hits[fleet::VehicleDamage::Tail])text+=" tail";
            if(condition.components[condition.slotFor(condition.Center)].integrity<1)text+=" fuselage";
            for(auto &f:condition.surfaces)if(f.damage>0){
                text+=" | "+f.binding.id;
                text+=f.detached?" DETACHED":" "+to_string(int(round((1-f.damage)*100)))+"%";
            }
            if(condition.twin){
                for(int i=0;i<2;i++)if(condition.engineDamaged(i)){
                    text+=i?" R engine":" L engine";
                    text+=condition.sides[i].trouble>=1?" OUT":" damaged";
                }
            }else if(condition.trouble>=1)text+=" ENGINE OUT";
            else if(condition.engineDamaged()||condition.trouble>0)text+=" engine trouble";
        }
        if(penetrations||ricochets)
            text+=" | Pen "+to_string(penetrations)+" Exit "+to_string(exits)+
                  " Internal "+to_string(internalHits)+" Bounce "+to_string(ricochets);
        if(occupied>=0){
            serviceStatus(occupied);
            auto &d=units[occupied].sim->damage;
            for(auto &f:d.surfaces)if(f.damage>0)
                text+=" | "+f.binding.id+(f.detached?" DETACHED":string(f.binding.cap>=0?" integrity ":" travel ")+to_string(int(round((1-f.damage)*100)))+"%");
            if(d.total()){
                text+=" | DAMAGE";
                for(size_t i=0;i<d.components.size();i++){
                    auto &c=d.components[i];
                    if(c.integrity==1&&c.function==1)continue;
                    auto pct=[](double x){return to_string(int(round(100*x)))+"%";};
                    text+=" "+c.id+" "+pct(c.function);
                    if(i>=4)text+=" OIL "+pct(c.fluid)+" HEAT "+pct(c.heat);
                }
            }
        }
        return text;
    }
};
} // namespace pilot
