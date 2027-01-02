#pragma once
#include "pcfs.h"
#include "expert_pilot.h"
#include "src/world/planetary/lunar_site.h"
#include "src/world/planetary/meridian.h"
namespace fleet
{
struct Region
{
    double west, south, east, north;
    Surface surface;
};
inline vector<Region> surfaceMap()
{
    ifstream f("surfaces.csv");
    vector<Region> regions;
    string line;
    while (getline(f, line))
    {
        if (line.empty() || line[0] == '#')
            continue;
        replace(line.begin(), line.end(), ',', ' ');
        istringstream in(line);
        Region r;
        string material;
        if (!(in >> r.west >> r.south >> r.east >> r.north >> material))
            throw runtime_error("Invalid surface region");
        r.surface = map<string, Surface>{{"pavement", Surface::Pavement},
                                         {"grass", Surface::Grass},
                                         {"dirt", Surface::Dirt},
                                         {"ice", Surface::Ice},
                                         {"rock", Surface::Rock}}
                        .at(material);
        regions.push_back(r);
    }
    return regions;
}
// Local displacement from a to b. Use the same sphere as Camera::translate,
// retaining precision for metre-scale offsets across the longitude seam.
inline V delta(const Camera &a, const Camera &b)
{
    double dl = wrap(b.lon - a.lon) * rad, lat = a.lat * rad, other = b.lat * rad;
    double oneMinusCos = 2 * pow(sin(dl * .5), 2);
    double r = bodyRadius(a.planet) + b.alt;
    double east = cos(other) * sin(dl);
    double north = sin(other - lat) + cos(other) * sin(lat) * oneMinusCos;
    double drop = 2 * pow(sin((other - lat) * .5), 2) + cos(other) * cos(lat) * oneMinusCos;
    return {east * r, north * r, b.alt - a.alt - r * drop};
}
#include "damage.inl"
struct Session
{
    VehicleDamage damage;
#include "flight_hold.inl"
    optional<ExpertPilot> expert;
#include "expert_controls.inl"
    shared_ptr<Rig> rig;
    #include "store_flight.inl"
    struct GunState {int fired=0; double cooldown=0,flash=0,spin=0,phase=0;};
    array<GunState,16> guns{};
    bool gunsArmed=false, safetyHeld=false;
    int roundsFired=0,rangeHits=0;
    array<bool, input::Count> held{};
    double hangarOpening=0;
    string type;
    Model model;
    Vehicle vehicle;
    Camera origin;
    double zoom = 1;
    double elapsed = 0, lever = 0, heading = 0, orbit = 0, elevation = .28;
    Controls u;
    double flooding=0, immersion=0;
    struct CargoPanel {
        bool recoverable=false;
        string guidance;
        bool modular=false,detached=false,confirm=false,changing=false;
        double timer=0,progress=0,range=0,along=0,side=0,angle=0,height=0;
        string notice;
        Camera site;
        Q orientation;
        V originalTensor{};
        double originalMass=0;
        bool pickup=false,exchangeable=false;
        double duration=0;
        V startDelta{};
        Q startRotation{};
        bool hasPage()const{return installed||modular;}
        bool installed=false,loaded=false,secured=false,aboard=false,blocked=false,aligned=false;
        double doors=0,lift=0,locks=1,charge=0,forward=0,port=0,yaw=0,speed=0;
        string status;
        int request=0;
        double ramp=0,travel=0,target=0;
        bool stopped=false, coupled=false;
        int remote=0;
        V anchor{},baseInertia{};
        Q relative{};
        double baseMass=0,cg=0,holdTime=0;
        bool inhibit()const{return changing || (installed && !detached && (travel>0 || target>0 || remote!=0 || blocked));}
    } cargo;
    Session *platform=nullptr;
    double unscaledPeak=0,unscaledPower=0,unscaledSlip=0;
#include "src/vehicles/raceta/raceta.inl"
#include "src/world/planetary/expedition_drive.inl"
#include "src/simulation/marine/buoyancy.inl"
#include "src/vehicles/carrier/deck.inl"
#include "src/vehicles/carrier/deck_ops.inl"
#include "src/vehicles/carrier/recovery.inl"
    vector<Region> regions = surfaceMap();
    double windSurface=0,windTime=0;
    Environment environment(const World *weatherWorld=nullptr) const
    {
        double r = bodyRadius(origin.planet);
        double g = surfaceGravity(origin.planet);
        auto planet=origin.planet==Body::Venus?Planet::Venus:origin.planet==Body::Io?Planet::Io:origin.planet==Body::Mercury?Planet::Mercury:origin.planet==Body::Europa?Planet::Europa:origin.planet==Body::Enceladus?Planet::Enceladus:
            origin.planet==Body::Titan?Planet::Titan:outerWorld(origin.planet)?Planet::Airless:Planet(origin.planet);
        Environment env{planet, origin.alt, g * pow(r / (r + origin.alt), 2)};
        if(origin.planet==Body::Venus){
            // Slow near the local ground even on high plateaus. Above it
            // superrotation is westward in our east-positive coordinates.
            double west=venus::column(origin.alt).west;
            double shear=clamp((origin.alt-windSurface)/3000.,0.,1.);
            double flow=(min(.45,west)+max(0.,west-.45)*shear)*cos(origin.lat*rad);
            double gust=clamp(1-abs(origin.alt-59000)/14000.,0.,1.);
            double phase=windTime*.39+origin.lon*rad*13;
            env.wind={-flow*(1+.045*gust*sin(phase)),gust*2*sin(phase*.72),gust*.6*cos(phase*1.9)};
        }
        if(origin.planet==Body::Earth && (vehicle.spec.kind==Kind::Wing || vehicle.spec.kind==Kind::Rotor)){
            env.isaOffsetK=weatherTemperature.offsetK(origin.alt);
            if(weatherWorld && weatherWorld->roadWeather.track.model.mode){
                auto &track=weatherWorld->roadWeather.track;
                auto [shelter,exposure]=weatherWorld->thermalTerrain(origin.lon,origin.lat,track.utc);
                auto p=track.profile(origin.lon,origin.lat,track.elapsed,shelter,exposure);
                double h=clamp(origin.alt,-1000.,11000.);
                env.isaOffsetK=clamp(p.air(h)-(15.-h*.0065),-80.,80.);
            }
            auto flow=windField.sample(sea::weather.velocity(),origin.lon,origin.lat,origin.alt,windTime);
            auto wind=flow.atHeight(origin.alt-windSurface);
            env.wind={wind.east,wind.north,wind.up};
        }
        if(origin.planet==Body::Mars && vehicle.manualCar){
            auto wind=MarsWind::at(origin.lon,origin.lat,origin.hour+weatherClock/3600);
            env.wind={wind.east,wind.north,0};
        }
        return env;
    }
    // Re-evaluate from the authored values after the carrier changes world.
    void configureDrive(Body planet){
        auto &motor=rig->car;
        motor.peak=unscaledPeak;motor.powerKW=unscaledPower;
        motor.fullThrottleSlipAllowance=unscaledSlip;
        vehicle.spec.road=model.spec.road;
        if(auto &opt=model.options; rig->car.electric && (opt.referenceGravity>0 || opt.titanPower!=1 || opt.titanSlip>=0)){
            if(planet==Body::Titan){
                auto &car=rig->car;
                car.peak*=opt.titanPower;
                car.powerKW*=opt.titanPower;
                if(opt.titanSlip>=0)car.fullThrottleSlipAllowance=opt.titanSlip;
            }
            double stiffness=opt.referenceGravity>0?
                min(1.,opt.suspensionScale*surfaceGravity(planet)/opt.referenceGravity):1.;
            double damping=sqrt(stiffness); // Preserve the damping ratio.
            auto &road=vehicle.spec.road;
            road.frontSpring*=stiffness; road.rearSpring*=stiffness;
            road.frontBar*=stiffness; road.rearBar*=stiffness;
            road.frontDamper*=damping; road.rearDamper*=damping;
        }
    }
    // Static display model without loading a terrain world or starting physics.
    Session(Model display, bool parked, const string &profile)
        : rig(display.native), model(move(display)), vehicle(model.spec)
    {
        if (rig)
        {
            origin.alt = parked ? 0 : 1500;
            if (rig->car.active())
                vehicle.gear = rig->car.initial;
            rig->startup(parked, profile, &vehicle);
            rig->evaluate(u, vehicle, origin, environment(), 0);
        }
    }
    Session(string id, const Camera &entry, World &w,string profile="",bool inFlight=false,const string &livery={},bool roadDeck=false)
        : type(id), model(load(fs::path("vehicles") / id,livery)), vehicle(model.spec), origin(entry)
    {
        auto &b = vehicle.body;
        heading = origin.yaw;
        b.attitude = Q::rotation(Z * (.5 * pi - heading));
        double ground = w.startSurface(origin.lon,origin.lat,roadDeck);
        windSurface=ground;
        windTime=w.waterTime;
        if(model.raceta){
            rig=model.native;
            damage.bind(rig->damageProfile);
            cargo.modular=rig->mountPod.kg>0;
            cargo.originalMass=b.mass;cargo.originalTensor=b.inertia;
            readScreens();
            pressureMode=PressureMode::Auto;chamberLinked=true;
            cabin.on=rig->cruiserMotion.lightsOn;
            gearDown=!inFlight;
            mains=gearDown?1.:0.;noseFold=1-mains;
            if(!inFlight)origin.alt=ground+3.90;
            clearanceM=origin.alt-ground-3.90;
            chamber=cabinKpa=(!inFlight && breathableField())?outsidePressure():rig->cruiserMotion.cabin;
            mechanisms(0);
            return;
        }
        auto kind = model.spec.kind;
        auto env = environment(&w);
        double density = env.atmosphere().density;
        bool parked = !inFlight && (kind == Kind::Car || origin.alt - ground < 5 || (kind != Kind::Space && density < .1));
        if (parked)
        {
            double clearance = 0;
            for (auto &wheel : model.spec.wheels)
                clearance = max(clearance, wheel.radius - wheel.mount.z);
            if(model.native&&model.native->hasProps)clearance=model.native->groundPose(vehicle);
            origin.alt = ground + clearance;
            env=environment(&w);
            const auto &hull=model.spec.hull;
            auto column=w.water(origin.lon,origin.lat);
            if (column.wet() && hull.volume && ground<=column.level)
                origin.alt=ground-hull.bottom-hull.height*min(1.,b.mass/(densityOf(column)*hull.volume));
        }
        else if (kind == Kind::Wing && density>=.1)
        {
            double speed = sqrt(2 * b.mass * env.gravity / (density * model.spec.area * model.spec.aero.zeroLift));
            // Trim relative to the air, then carry the air mass in ground velocity.
            b.velocity = b.attitude.rotate(X * speed)+env.wind;
            const auto &a = model.spec.aero;
            double drag = b.mass * env.gravity * (a.drag + a.induced * a.zeroLift * a.zeroLift) / a.zeroLift;
            lever = vehicle.spool =
                clamp(drag / model.spec.rating *
                          (model.spec.engine == Engine::Piston || model.spec.engine == Engine::Turbine ? speed / .8
                           : model.spec.engine == Engine::Turbofan ? 1 / clamp(1 - .0008 * speed, .55, 1.)
                                                                   : 1.) /
                          max(.1, density / 1.225),
                      0., 1.);
        }
        else if (kind == Kind::Rotor)
        {
            double rho = max(.01, density);
            lever = vehicle.spool =
                clamp(pow(b.mass * env.gravity, 1.5) / sqrt(.5 * rho * pi * model.spec.span * model.spec.span) /
                          model.spec.aero.rotorEfficiency / model.spec.rating * 1.225 / rho,
                      0., 1.);
        }
        if (model.pcfs)
        {
            rig = model.native ? model.native : make_shared<Rig>(fs::path("vehicles") / id);
            if (rig->car.active())
            {
                vehicle.manualCar = true;
                unscaledPeak=rig->car.peak;unscaledPower=rig->car.powerKW;unscaledSlip=rig->car.fullThrottleSlipAllowance;
                configureDrive(origin.planet);
                vehicle.gear = rig->car.initial;
                if(!rig->hasJets)lever=0;
            }
            if(!rig->heli.hubs.empty()){vehicle.hubForces=true;
            rig->radarFeet=(origin.alt-ground)/.3048;
            lever=u.throttle=rig->trimHelicopter(vehicle,origin,env,parked);
            }
            damage.bind(rig->damageProfile);
            rig->startup(parked,profile,&vehicle);
            auto initial=profile.empty()?rig->airProfile:profile;
            if(!parked && !initial.empty() && rig->profiles.at(initial).hold)
                hold=*rig->profiles.at(initial).hold;
            if(parked && rig->heli.running && !rig->heli.shafts.empty()){
                // Initialize hot starts at the torque required by the unloaded disks.
                auto &h=rig->heli;
                auto probe=vehicle;
                rig->evaluate(u,probe,origin,env,0);
                for(int k=0;k<180;++k){
                    probe.body.force=probe.body.torque={};
                    h.tick(probe,env,rig->radarFeet*.3048,step);
                    h.rpm=h.target;
                }
                h.throttle=clamp((h.load+h.loss())/max(1.,h.available()),0.,1.);
                for(auto &hub:h.hubs)hub.turn=0;
            }
            if(!parked&&density>=.1&&rig->hasProps&&!rig->hasJets&&model.spec.wings)
                lever=rig->trimProps(vehicle,origin,env);
            if (!parked && density>=.1 && rig->hasJets && !vehicle.spec.panels.empty())
                lever=rig->trimPanels(vehicle,origin,env);
            else if (!parked && density>=.1 && model.spec.kind==Kind::Wing && (rig->hasJets||!model.native))
            {
                // Trim with the imported curves at the actual starting Mach and density.
                const auto &a = model.spec.aero;
                double target = b.mass * env.gravity * (a.drag + a.induced * a.zeroLift * a.zeroLift) / a.zeroLift;
                double low = 0, high = 1;
                for (int i = 0; i < 24; i++)
                {
                    lever = (low + high) * .5;
                    for (auto &e : rig->engines)
                        e.spool = e.throttle = lever;
                    rig->power(vehicle, env, 0);
                    if (vehicle.externalThrust < target)
                        low = lever;
                    else
                        high = lever;
                }
            }
            for (auto &e : rig->engines)
                e.spool = lever;
            u.throttle = lever;
            rig->evaluate(u, vehicle, origin, env, 0);
            if(!inFlight && hold.configured)initializeHold(false);
        }
    }
    Surface material(double lon, double lat,double *inset=nullptr,int *airport=nullptr,bool *runway=nullptr,int *thermalMaterial=nullptr) const
    {
        if (origin.planet != Body::Earth)
            return vehicle.manualCar ? Surface::Regolith : Surface::Rock;
        const auto &catalog=airfield::catalog();
        if(auto site=catalog.at(lon,lat);site && site->paved(lon,lat,runway,inset)){
            if(airport)*airport=int(site-catalog.sites.data())+1;
            return Surface::Pavement;
        }
        if(roads::region(lon,lat)){
            auto road=roads::atlas(lon,lat).material(lon,lat,false,inset,thermalMaterial);
            if(road==roads::Atlas::Material::Compacted)return Surface::Dirt;
            if(road==roads::Atlas::Material::Paved)return Surface::Pavement;
        }
        Surface s = Surface::Dirt;
        for (auto &r : regions)
            if (lon >= r.west && lon <= r.east && lat >= r.south && lat <= r.north)
                s = r.surface;
        return s;
    }
    // Rounded obstacle in the vehicle tangent frame. Match the crown height
    // in vsPart and allow the tire to roll onto the shoulder of a short rock.
    void rockContact(double x,double y,double base,double r,double aspect){
        auto &b=vehicle.body;
        V spin=b.omega(b.attitude,b.L);
        double width=.78*r,height=.93*r*aspect;
        auto probe=[&](V mount,double radius){
            V arm=b.attitude.rotate(mount);
            V gap{arm.x-x,arm.y-y,max(0.,arm.z-base)};
            double a=width+radius,c=height+radius;
            V gradient{gap.x/(a*a),gap.y/(a*a),gap.z/(c*c)};
            double rho=sqrt(gap.dot(gradient));
            if(rho>=1 || rho<1e-6)return;
            V n=gradient.unit();
            double depth=(1-rho)*rho/gradient.length();
            double closing=-(b.velocity+spin.cross(arm)).dot(n);
            // Effective mass at this contact includes pitch and roll.
            // Damping near critical limits rebound without suppressing free flight.
            V lever=arm.cross(n);
            double invMass=1/b.mass+lever.dot(b.omega(b.attitude,lever));
            double response=clamp(625*depth+42*closing,0.,130.);
            b.apply(n*(response/invMass),arm);
            if(closing>vehicle.impactSpeed){
                vehicle.impactSpeed=closing;
                vehicle.impactPoint=mount;
            }
        };
        for(auto &wheel:vehicle.spec.wheels)
            probe(wheel.steeredMount(wheel.roadAngle)+Z*wheel.compression,wheel.radius);
        for(auto &point:vehicle.spec.contacts)probe(point.mount,0);
    }
    void rockForces(const World &w){
        if(host || origin.planet==Body::Earth || !vehicle.manualCar)return;
        if((lunar::onSite(origin)||meridian::nearby(origin)) && !w.local.empty()){
            V p=meridian::nearby(origin)?meridian::point(origin):lunar::sitePoint(origin);
            auto &body=vehicle.body;
            V spin=body.omega(body.attitude,body.L);
            auto collideModule=[&](const lunar::Module &m){
                if(abs(p.x-m.x)>m.a+6 || abs(p.y-m.y)>m.b+6 || p.z>m.height+3)return;
                auto probe=[&](V mount,double r){
                    V arm=body.attitude.rotate(mount),d=p+arm-V{m.x,m.y,0};
                    if(d.z>m.height+r || d.z< -r)return;
                    double dx=abs(d.x)-m.a,dy=abs(d.y)-m.b;
                    // A restored vehicle deep inside a solid must not receive
                    // a spring impulse proportional to the entire building width.
                    if(max(dx,dy)>=r || max(dx,dy)<-1.5)return;
                    V n=dx>dy?X*copysign(1.,d.x):Y*copysign(1.,d.y);
                    double closing=-(body.velocity+spin.cross(arm)).dot(n);
                    V lever=arm.cross(n);
                    double inv=1/body.mass+lever.dot(body.omega(body.attitude,lever));
                    body.apply(n*(clamp(1500*(r-max(dx,dy))+60*closing,0.,240.)/inv),arm);
                };
                for(auto &wheel:vehicle.spec.wheels)probe(wheel.mount,wheel.radius);
                for(auto &contact:vehicle.spec.contacts)probe(contact.mount,.08);
            };
            if(origin.planet==Body::Mars){
                for(auto &m:meridian::structures)collideModule(m);
            }else{
                for(auto &m:lunar::modules)collideModule(m);
                for(int side:{-1,1})collideModule(lunar::door(side,hangarOpening));
            }
        }
        w.rocks(origin.lon,origin.lat,9,[&](double x,double y,double ground,double r,double,double aspect){
            if(r*aspect>=.32 && abs(origin.alt-ground)<=6)
                rockContact(x,y,ground-origin.alt,r,aspect);
        });
    }
    void roadsideForces(){
        if(host || origin.planet!=Body::Earth || !roads::region(origin.lon,origin.lat) ||
           vehicle.spec.wheels.empty() || origin.alt>3400)return;
        auto &body=vehicle.body;
        V spin=body.omega(body.attitude,body.L);
        // Rounded hub probes give a bounded, damped lateral reaction.
        // Only the nearest face per probe contributes at joints.
        for(auto &wheel:vehicle.spec.wheels){
            if(wheel.radius<=0)continue;
            V arm=body.attitude.rotate(wheel.mount);
            Camera at=origin;
            at.translate(arm.x,arm.y);
            auto hit=roads::atlas(at.lon,at.lat).barrier(at.lon,at.lat,origin.alt+arm.z,clamp(wheel.radius,.22,.55));
            if(hit.depth<=0)continue;
            V n{hit.x,hit.y,0};
            double closing=-(body.velocity+spin.cross(arm)).dot(n);
            double response=clamp(3500*hit.depth+85*closing,0.,900.);
            body.apply(n*(.5*body.mass*response),arm);
            vehicle.impactSpeed=max(vehicle.impactSpeed,closing);
            if(closing>0 && closing==vehicle.impactSpeed)vehicle.impactPoint=wheel.mount;
        }
    }
    // Cast down from above the contact compression zone. Never lift a
    // vehicle onto an overhead roof from underneath.
    static double roofAt(const World &w,const Camera &p,double top,double bottom,V &normal){
        if(p.planet!=Body::Earth||!w.buildings||top<=bottom)return bottom;
        double first=2;
        bool roof=false;
        if(w.buildings->intersect(p.lon,p.lat,top,{0,0,bottom-top},first,normal,roof)&&roof)
            return top+(bottom-top)*first;
        return bottom;
    }
    void advance(double dt, World &w)
    {
        if (rig) rig->car.turnSignals.advance(dt);
        bool buildings=origin.planet==Body::Earth&&bool(w.buildings);
        if (rig){
            V normal;
            double surface=roofAt(w,origin,origin.alt,w.ground(origin.lon,origin.lat),normal);
            rig->radarFeet=max(0.,origin.alt-surface)/.3048;
        }
        if(model.raceta){
            avTime+=dt;terrainTimer-=dt;
            updateSurvey(w);
            if(transfer){updateExterior(dt);return;}
            elapsed+=min(dt,.1);
            while(elapsed>=step){cruiserStep(w,step);elapsed-=step;}
            return;
        }
        vehicle.impactSpeed=0;
        const auto &weather=w.roadWeather;
        const bool roadVehicle=vehicle.manualCar || vehicle.spec.road.enabled;
        const bool weatherTires=origin.planet==Body::Earth && (roadVehicle || vehicle.spec.kind==Kind::Wing ||
            vehicle.spec.kind==Kind::Rotor || vehicle.spec.wings) &&
            (weather.airport.enabled || (weather.mode && (weather.wet || weather.snow)));
        const double hour=origin.hour+w.waterTime/3600.;
        const double line=weatherTires?weather.lineAt(hour,hour-w.roadWeatherStart,w.roadWeatherSeed):0;
        const double winter=weatherTires?weather.winter(hour):0;
        const bool titanWheels=origin.planet==Body::Titan && vehicle.manualCar;
        elapsed += min(dt, .1);
        auto &b = vehicle.body;
        while (elapsed >= step)
        {
            double r = bodyRadius(origin.planet);
            // All vehicles use the same simulation clock, including substeps.
            windTime=w.waterTime-elapsed+step;
            auto env = environment(&w);
            if(rig)rig->submerged=immersion;
            if(explorer())expeditionStep(step);
            if(rig && rig->flcs.active){
                // A level trajectory follows the moving tangent plane. FlightLab's
                // flat balance frame leaves this centripetal term at zero.
                auto vel=b.velocity;
                rig->flcs.curvatureG=(vel.x*vel.x+vel.y*vel.y)/((r+origin.alt)*env.gravity);
            }
            V arm=host?delta(host->origin,origin)+host->vehicle.body.velocity*(elapsed-step):V{};
            auto demand=(orders.course || orders.speed)?bridgeCommand(step):u;
            if(hold.enabled && expert)expertControls(demand,env,step);
            else if(hold.enabled)holdControls(demand,step);
            if(recovery.active && host)demand=flyRecovery(arm);
            if(rig && rig->damageSystems.active){
                // Use the last delivered engine command so shut-down engines cool.
                double load=0;
                for(auto &e:rig->engines)
                    if(e.enabled && (e.jet||!e.prop.disks.empty()) && (!e.metered||e.pounds>0))
                        load=max(load,e.throttle*(e.jet?e.jetHealth:e.propHealth));
                rig->stepDamageSystems(step,(b.velocity-env.wind).length(),load,vehicle.fuel);
            }
            if(damage.total())damage.tick(*this,demand,step);
            if(!damage.surfaces.empty())damage.stepSurfaces(*rig,vehicle,origin,w,env,step,model.spec);
            Controls commands = rig ? rig->evaluate(demand, vehicle, origin, env, step) : demand;
            applyWater(w,env.gravity,w.waterTime-elapsed+step);
            V before = b.velocity;
            deckForces(arm,commands);
            if(rig&&!rig->stores.empty())storeDrag(env);
            if(commands.gear>=.99){
                if(origin.planet==Body::Earth)roadsideForces();
                else rockForces(w);
            }
            vehicle.tick(commands, env, [&](V center) {
                Ground floor;
                if(platform && platform->cargo.ramp==1){
                    auto q=platform->vehicle.body.attitude;
                    V p=q.inverse().rotate(delta(platform->origin,origin)+center);
                    if(abs(p.x)<=1.65 && abs(p.y)<4.50){
                        double slope=abs(p.y)>3.3?copysign(.13/1.2,p.y):0.;
                        V normal=q.rotate(V{0,slope,1});
                        return Ground{center.z+(-3.77-p.z-.13/1.2*max(0.,abs(p.y)-3.30))/normal.z,normal.unit(),Surface::Pavement};
                    }
                }
                // A compressed strut or a low wing can pass the walking
                // step limit while the airframe is still above the deck.
                double reach=vehicle.spec.wings?clamp(-center.z,.45,1.5):.45;
                if(host&&host->support(arm+center,floor,reach)){
                    floor.height+=center.z;
                    return floor;
                }
                Camera at = origin;
                at.translate(center.x, center.y);
                auto roadContact=[&](double msl,V normal,double sand=0.,bool pavedSpan=false){
                    double inset=.6;
                    int airport=0;
                    bool runway=false;
                    int pavement=1;
                    auto surface=pavedSpan && !weatherTires?Surface::Pavement:material(at.lon,at.lat,&inset,&airport,&runway,&pavement);
                    if(pavedSpan)airport=0;
                    if(pavedSpan)surface=Surface::Pavement;
                    Ground g{msl-origin.alt,normal,surface,{},sand};
                    if(weatherTires && surface==Surface::Pavement && (roadVehicle || airport)){
                        if(pavedSpan)pavement=3;
                        else if(airport)pavement=runway?4:2;
                        auto terrain=weather.track.model.mode?w.thermalTerrain(at.lon,at.lat,weather.track.utc):pair<double,double>{.5,1.};
                        auto inherited=weather.roadContact(at.lon,at.lat,msl,inset,line,winter,pavement,terrain.first,terrain.second);
                        auto contact=weather.pavementContact(airport,runway,inherited);
                        g.tireGrip=contact.grip();
                        g.tireSurface={float(contact.wetness),float(contact.snowCover),float(contact.ice),float(contact.water)};
                    }
                    return g;
                };
                auto column=w.water(at.lon,at.lat);
                if(buildings){
                    V normal;
                    double point=origin.alt+center.z;
                    double lower=max(column.level,point-2.);
                    double roof=roofAt(w,at,min(origin.alt,point+.45),lower,normal);
                    if(roof>lower)return roadContact(roof,normal,0,true);
                }
                if (column.wet()){
                    // Wheels approaching a mapped span from above meet its deck.
                    // Water and the submerged bed remain intact below it.
                    if(origin.planet==Body::Earth && roads::region(at.lon,at.lat)){
                        auto deck=roads::atlas(at.lon,at.lat).flyover(at.lon,at.lat,origin.alt+center.z);
                        if(deck.height>column.level)
                            return roadContact(deck.height,V{-deck.east,-deck.north,1}.unit(),0,true);
                    }
                    return Ground{column.bed-origin.alt,Z,Surface::Dirt};
                }
                auto hit = w.contact(at.lon, at.lat,titanWheels);
                if(origin.planet==Body::Earth && roads::region(at.lon,at.lat)){
                    auto &atlas=roads::atlas(at.lon,at.lat);
                    auto deck=atlas.flyover(at.lon,at.lat,1e6);
                    if(deck.height && origin.alt+center.z>=deck.height-1.1)
                        return roadContact(deck.height,V{-deck.east,-deck.north,1}.unit());
                    if(deck.height &&
                       atlas.material(at.lon,at.lat,true)==roads::Atlas::Material::None)
                        return Ground{hit.height-origin.alt,{hit.normal.x,hit.normal.z,hit.normal.y},Surface::Dirt};
                    double cut=atlas.recess(at.lon,at.lat);
                    if(cut>0 && (origin.alt+center.z<hit.height-1.1 || !atlas.onDeck(at.lon,at.lat))){
                        auto lower=[&](double x,double y){return atlas.grade(x,y,hit.height)-atlas.recess(x,y);};
                        double x=at.lon,y=at.lat;
                        double sx=lower(x+.5/atlas.eastScale,y)-lower(x-.5/atlas.eastScale,y);
                        double sy=lower(x,y+.5/atlas.northScale)-lower(x,y-.5/atlas.northScale);
                        return Ground{lower(x,y)-origin.alt,V{-sx,-sy,1}.unit(),Surface::Dirt};
                    }
                }
                return roadContact(hit.height,{hit.normal.x,hit.normal.z,hit.normal.y},w.looseSand(at.lon,at.lat));
            });
            if (rig)
                rig->gLoad = ((b.velocity - before) * (1 / step) + Z * env.gravity).dot(b.attitude.rotate(Z)) / (rig->flcs.active ? env.gravity : 9.80665);
            // Recenter the tangent frame. Transport heading, velocity and angular momentum together.
            double old = origin.yaw;
            origin.translate(b.position.x, b.position.y);
            // Rotate the local vertical as well as the compass axes. The radial
            // displacement includes the curvature of a straight inertial trajectory.
            double distance = hypot(b.position.x, b.position.y);
            double radius = r + origin.alt + b.position.z;
            double arc = atan2(distance, radius);
            Q tilt = Q::rotation(V{b.position.y, -b.position.x, 0}.unit() * arc);
            Q transport = Q::rotation(Z * (old - origin.yaw)) * tilt;
            b.position.z += distance * distance / (hypot(radius, distance) + radius);
            b.attitude = transport * b.attitude;
            b.velocity = transport.rotate(b.velocity);
            b.L = transport.rotate(b.L);
            double previousAltitude=origin.alt;
            origin.alt += b.position.z;
            b.position = {};
            // Limit penetration after a hard impact or inverted landing.
            auto column=w.water(origin.lon,origin.lat);
            bool overWater=column.wet();
            if(origin.planet==Body::Earth && roads::region(origin.lon,origin.lat)){
                auto &atlas=roads::atlas(origin.lon,origin.lat);
                if(!overWater)column.bed=atlas.level(origin.lon,origin.lat,column.bed,origin.alt);
                else if(auto deck=atlas.flyover(origin.lon,origin.lat,origin.alt);deck.height>column.level){
                    column.bed=deck.height;
                    overWater=false;
                }
            }
            if(buildings){
                V normal;
                double base=overWater?column.level:column.bed;
                double roof=roofAt(w,origin,max(previousAltitude,origin.alt),base,normal);
                if(roof>base){
                    column.bed=roof;
                    overWater=false;
                }
            }
            // Reuse the collision query, including graded roads. A wet cell
            // uses the waterline, never the depth of the sea floor.
            windSurface=overWater?column.level:column.bed;
            // The penetration guard must follow the same bed as the tires.
            double support=titanWheels?w.localHeight(origin.lon,origin.lat,true):column.bed;
            double floor = support + (model.spec.hull.volume ? -model.spec.hull.bottom : .25);
            if (origin.alt < floor)
            {
                if(-b.velocity.z>vehicle.impactSpeed){
                    vehicle.impactSpeed=-b.velocity.z;
                    vehicle.impactPoint={};
                }
                origin.alt = floor;
                b.velocity.z = max(0., b.velocity.z);
            }
            elapsed -= step;
        }
    }
#include "src/input/car_controls.inl"
    // Legacy seat keys and named input may both produce the same pulse.
    // Collapse them before dispatch so a toggle never cancels itself.
    void radarControls(auto pressed,auto keyDown)
    {
        auto &radar=*rig->radar;
        array<bool,106> fired{};
        auto dispatch=[&](int code){
            if(!fired[code] && (code<100 || rig->headingScreen))
                radar.command(code);
            fired[code]=true;
        };
        int mod=int(keyDown(VK_SHIFT))+2*int(keyDown(VK_CONTROL));
        for(auto &key:radar.keys){
            bool down=keyDown(key.vk);
            if(down && !key.held && mod==key.mod && !keyDown(VK_MENU))
                dispatch(key.command);
            key.held=down;
        }
#define RADAR_ACTION(id, name, code) if(pressed(input::id))dispatch(code);
#include "src/input/radar_actions.inl"
#undef RADAR_ACTION
    }
    void controls(double dt)
    {
        deckKeys();
        if(host&&delta(host->origin,origin).length()<host->model.spec.bodyRadius+5)host->deckKeys(true);
        using namespace input;
        auto axis = [](Action plus, Action minus) { return double(value[plus] - value[minus]); };
        auto combine = [](double a, double b) { return clamp(a + b, -1., 1.); };
        auto pressed = [&](Action a) {
            bool down = value[a] > .5;
            bool edge = down && !held[a];
            held[a] = down;
            return edge;
        };
        bool drivetrain=rig&&rig->car.active();
        if (rig)
        {
            if(rig->flcs.installed)falconKeys(pressed);
            auto &lighting = rig->exteriorLights;
            if (!lighting.lights.empty())
            {
                if (pressed(AircraftMaster)) lighting.master = !lighting.master;
                if (pressed(AircraftBeam)) lighting.cycleBeam();
                if (pressed(AircraftPosition)) lighting.position = !lighting.position;
                if (pressed(AircraftAntiCollision)) lighting.antiCollision = !lighting.antiCollision;
                if (pressed(AircraftFormation)) lighting.formation = !lighting.formation;
                if (pressed(AircraftFlood)) lighting.flood = !lighting.flood;
                if (pressed(AircraftRefuel))
                {
                    lighting.refuel = !lighting.refuel;
                    for (int id : lighting.refuelActuators)
                        rig->actuators[id].command("ActuatorToggleTrigger");
                }
            }
            if(rig->radar)
                radarControls(pressed,[](int key){return input::focused && GetAsyncKeyState(key)<0;});
            accessoryControls(nullptr,{pressed(Auxiliary1),pressed(Auxiliary2)});
            if (drivetrain && !rig->car.fixtures.empty()) {
                using D=Automobile::Indicators::Direction;
                auto &signals=rig->car.turnSignals;
                if (pressed(CarSignalLeft)) signals.toggle(D::Left);
                if (pressed(CarSignalRight)) signals.toggle(D::Right);
                if (pressed(CarHazards)) signals.toggle(D::Off);
            }
            bool deckParking=host&&(!drivetrain||none_of(rig->car.commands.begin(),rig->car.commands.end(),
                [](auto &cmd){return cmd.fn=="ToggleControlGroup"&&cmd.target=="ParkBrake";}));
            if (pressed(ParkingBrake) && ((rig->hasParking && !drivetrain)||deckParking))
                rig->parking = !rig->parking;
            if (pressed(Gear) &&
                none_of(vehicle.spec.wheels.begin(), vehicle.spec.wheels.end(), [](auto &w) { return w.load > 0; }))
                rig->gear();
            if (pressed(Canopy)){
                if(rig->heli.beltClutch)rig->heli.toggleClutch();
                else rig->command("C", "Canopy");
            }
            if (pressed(Airbrake))
                rig->command("B", "Airbrake");
            if (pressed(FlapStep))
                rig->flapStep(value[Boost] > .5);
            if (pressed(Cockpit))
            {
                rig->cockpit = !rig->cockpit;
                orbit = 0;
                elevation = .28;
            }
        }
        bool car = model.spec.kind == Kind::Car && !drivetrain;
        if (car)
            lever = max(value[Forward], value[Throttle]);
        else
        {
            lever = clamp(lever + dt * .5 * axis(Rise, Fall), 0., 1.);
            bool helicopter = rig && !rig->heli.hubs.empty();
            auto channel = helicopter && (!bindings[Collective][0].empty() || !bindings[Collective][1].empty())
                               ? Collective : Throttle;
            if (!bindings[channel][0].empty() || !bindings[channel][1].empty())
                lever = value[channel];
            if (helicopter)
                rig->heli.updateStarter(lever);
        }
        u = {lever,
             max(value[Brake], value[Backward] * double(car)),
             value[Clutch],
             combine(axis(SteerLeft, SteerRight), axis(Left, Right)),
             combine(axis(RollRight, RollLeft), axis(Right, Left)),
             combine(axis(NoseUp, NoseDown), axis(Backward, Forward)),
             axis(RudderLeft, RudderRight)};
        if (rig)
        {
            if(rig->hasProps&&(!bindings[EngineLever][0].empty()||!bindings[EngineLever][1].empty()))rig->propCommand=value[EngineLever];
            if(rig->hasProps){
                auto bound=[](int action,double fallback){
                    auto &slots=bindings[action];
                    return any_of(slots.begin(),slots.end(),[](auto &s){return !s.empty();}) ?
                        clamp(value[action],0.,1.) : fallback;
                };
                rig->instrumentLight=float(bound(PropPanel,.42));
                if(rig->engines.size()==2)for(int i=0;i<2;i++){
                    auto &p=rig->engines[i].prop;
                    p.powerAxis=bound(PropLeftPower+i,-1);
                    p.governorAxis=bound(PropLeftRPM+i,-1);
                    p.mixture=bound(PropLeftMix+i,1);
                }
            }
            if(!rig->heli.hubs.empty())
                rig->heli.command=bindings[EngineLever][0].empty()&&bindings[EngineLever][1].empty()?1.:value[EngineLever];
            u.brake = aircraftBrake;
            u.leftToe = value[LeftToe];
            u.rightToe = value[RightToe];
            if(drivetrain){
                auto flight=u;double jetLever=lever;
                carControls(dt);
                if(rig->hasJets||model.spec.wings||!rig->heli.hubs.empty()){
                    u.rightToe=max(u.rightToe,u.throttle);
                    u.roll=flight.roll;u.pitch=flight.pitch;u.yaw=flight.yaw;
                    u.throttle=lever=jetLever;
                }
            }
        }
    }
#include "src/vehicles/instruments/falcon_display.inl"
#include "src/vehicles/instruments/tomcat_display.inl"
#include "src/vehicles/instruments/radar_display.inl"
    double pilotDrawTime=-1,headingSampleTime=-1,pilotHeadingRad=0,pilotPitch=0,pilotBank=0;
    V pilotVelocity{};
    void pilotDisplays(GPU &gpu){
        if(!instruments)instruments=make_unique<InstrumentList>();
        auto &d=*instruments;
        double now=rig->time;
        auto due=[&](double last,double period){return last<0 || now<last || now-last>=period;};
        auto *sensor=rig->radar?&*rig->radar:nullptr;
        if(sensor && !pictures)pictures=make_unique<RadarPictures>();
        bool changed=sensor && pictures->revision!=sensor->revision;
        bool detail=sensor && sensor->ddd.period && (changed || due(pictures->detail.sampled,sensor->ddd.period));
        bool tactical=sensor && (sensor->tid.period || sensor->repeat) &&
            (changed || due(pictures->tactical.sampled,sensor->tid.period?sensor->tid.period:rig->headingPeriod));
        bool nav=rig->headingScreen && (changed || due(headingSampleTime,rig->headingPeriod));
        bool attitude=rig->attitudeScreen && due(pilotDrawTime,rig->attitudePeriod);
        if(nav || attitude || detail || tactical){
            auto &b=vehicle.body;
            auto forward=b.attitude.rotate(X);
            if(sensor){
                pictures->revision=sensor->revision;
                if(detail)pictures->detail.sample(*sensor,now,atan2(forward.x,forward.y));
                if(tactical)pictures->tactical.sample(*sensor,now,atan2(forward.x,forward.y));
            }
            if(attitude){
                pilotPitch=asin(clamp(forward.z,-1.,1.));
                pilotBank=atan2(b.attitude.rotate(Y).z,b.attitude.rotate(Z).z);
                pilotDrawTime=now;
            }
            if(nav){
                pilotHeadingRad=atan2(forward.x,forward.y);
                pilotVelocity=b.velocity;
                headingSampleTime=now;
            }
            d.begin();
            d.words[0]={0,0,0,1.5f};
            if(rig->attitudeScreen)pilotAttitude(d,pilotPitch,pilotBank);
            if(rig->headingScreen){
                if(sensor && sensor->repeat)tacticalScope(d,pictures->tactical,0,rig->headingAspect);
                else pilotHeading(d,pilotHeadingRad,pilotVelocity,rig->headingAspect,sensor);
            }
            if(sensor && sensor->ddd.period)detailScope(d,pictures->detail,sensor->ddd.aspect);
            if(sensor && sensor->tid.period)tacticalScope(d,pictures->tactical,480,sensor->tid.aspect);
            d.finish();
        }
        gpu.bridgeScreen=d.words;
    }
    void rotorDisplays(GPU &gpu){
        if(rig && !rig->damageSystems.powered()){
            gpu.bridgeScreen.clear();
            return;
        }
        if(rig && (rig->attitudeScreen || rig->headingScreen ||
            (rig->radar && (rig->radar->ddd.period || rig->radar->tid.period)))){pilotDisplays(gpu);return;}
        if(rig && rig->flcs.installed){falconDisplays(gpu);return;}
        if(!rig || rig->heli.shafts.size()!=2)return;
        if(!instruments)instruments=make_unique<InstrumentList>();
        auto &d=*instruments;d.begin();d.words[0]={0,0,0,1.55f};
        auto &h=rig->heli;
        auto &b=vehicle.body;
        constexpr unsigned mint=0x61ffac,white=0xe7fff6,cyan=0x72e6ff,amber=0xffb547,grid=0x245646;
        auto text=[&](int x,int y,string s,unsigned color,int size=19,int align=1){d.text(x,y,s,color,size,align);};
        auto num=[](double x){return to_string(int(round(x)));};
        auto row=[&](int y,string label,double v,string unit){
            text(12,y,label,cyan,18,0);text(254,y,num(v),white,23,2);text(326,y,unit,mint,16,2);
        };
        for(int page=0;page<2;++page){
            d.panel=page;d.box(0,0,340,340,0x020b08);
            text(12,18,page?"ENG   /   POWER":"FLT   /   HOVER",mint,20,0);
            text(328,18,h.running?"RUN":h.starter?"START":"OFF",h.running?mint:amber,19,2);
            d.line(9,34,331,34,grid,2);
        }
        d.panel=0;
        V up=b.attitude.inverse().rotate(Z),front=b.attitude.rotate(X);
        double roll=atan2(-up.y,up.z),pitch=asin(clamp(up.x,-1.,1.));
        double hdg=fmod(360+atan2(front.x,front.y)/rad,360.);
        text(170,53,"HDG "+num(fmod(round(hdg),360.)),white,21);
        d.ring(170,142,72,grid,2);
        for(int i=-8;i<=8;++i){
            double y=(pitch/rad-10*i)*2.6;
            if(abs(y)>60)continue;
            double x=i?23:58,c=cos(roll),s=sin(roll);
            d.line(170-x*c-y*s,142-x*s+y*c,170+x*c-y*s,142+x*s+y*c,i?grid:mint,i?2:3);
        }
        d.line(136,142,160,142,amber,3);d.line(180,142,204,142,amber,3);d.ring(170,142,4,amber,2);
        text(47,114,"GS KT",cyan);text(47,145,num(hypot(b.velocity.x,b.velocity.y)*1.94384),white,26);
        text(290,114,"AGL FT",cyan);text(290,145,num(rig->radarFeet),white,24);
        row(242,"ALT MSL",origin.alt/.3048,"FT");row(276,"VERT SPD",b.velocity.z*196.85,"FPM");
        row(311,"COLLECTIVE",100*u.throttle,"%");
        d.panel=1;
        for(int i=0;i<2;i++){
            int x=86+168*i;
            auto &e=rig->engines[i];
            double kw=h.shafts[i].output*h.rpm*pi/30000;
            text(x,58,"ENG "+to_string(i+1)+"  KW",cyan);
            text(x,89,num(kw),white,27);
            d.box(x-68,109,136,8,grid);
            d.box(x-68,109,136*clamp(kw*1000/h.shafts[i].watts,0.,1.),8,mint);
            text(x,140,num(e.flow*3600)+" LB/H",mint,18);
        }
        d.line(9,162,331,162,grid,2);
        row(183,"MAIN ROTOR",h.rpm*h.hubs.front().ratio,"RPM");
        row(215,"TAIL ROTOR",h.rpm*h.hubs.back().ratio,"RPM");
        row(247,"SHAFT",h.rpm,"RPM");row(279,"FUEL",vehicle.fuel/.45359237,"LB");
        if(rig->parking)text(170,316,"PARK BRAKE",amber,20);
        else text(170,316,h.rpm<h.target*.95?"LOW ROTOR RPM":"GOVERNED SPEED",h.rpm<h.target*.95?amber:mint,20);
        d.finish();gpu.bridgeScreen=d.words;
    }
    void draw(Camera &camera, GPU &gpu, World &w, bool vr)
    {
        auto &b = vehicle.body;
        V f = b.attitude.rotate(X);
        if (hypot(f.x, f.y) > .05)
            heading = atan2(f.x, f.y);
        double distance = max(8., model.spec.bodyRadius * (rig ? 2. : 2.65)) * zoom;
        double bearing = heading + orbit;
        V offset{-sin(bearing) * distance, -cos(bearing) * distance, vr ? 1.5 : distance * elevation};
        camera = origin;
        camera.yaw = bearing;
        camera.pitch = -atan2(offset.z, distance);
        camera.translate(offset.x, offset.y);
        camera.alt = max(origin.alt + offset.z, w.surfaceAt(camera.lon,camera.lat,origin.alt+offset.z) + 2);
        offset.z = camera.alt - origin.alt;
        camera.pitch = -atan2(offset.z, distance);
        if (rig && rig->cockpit)
        {
            offset = b.attitude.rotate(vr ? rig->vrSeat : rig->seat);
            camera = origin;
            camera.translate(offset.x, offset.y);
            camera.alt += offset.z;
            camera.mount = b.attitude * Q::rotation(Z * (-orbit)) *
                           Q::rotation(Y * (vr ? 0 : -rig->pitch * rad + .28 - elevation));
            camera.mounted = true;
        }
        gpu.beginObjects();
        gpu.lights.clear();
        append(gpu, offset, vr);
        rotorDisplays(gpu);
        if (rig && camera.mounted)
            rig->cockpitViews(gpu, vehicle, offset, 0, vr, origin.alt, environment().wind);
        gpu.focusVehicle({float(-offset.x), float(-offset.z), float(-offset.y), float(model.spec.bodyRadius * 1.05)}, 0,
                         0, camera.mounted);
    }
    void append(GPU &gpu, V offset, bool vr, double magnification = 1)
    {
        auto &b = vehicle.body;
        if (rig)
        {
            unsigned modeled=0;
            if(!rig->cables.empty())for(auto &node:rig->nodes){
                if(node.name.size()!=9 || !node.name.starts_with("Pendant"))continue;
                int i=node.name.back()-'0';
                if(i<0 || i>3)continue;
                node.hidden=occupiedWires.count(i)!=0;
                modeled|=1u<<i;
            }
            rig->draw(gpu, vehicle, offset, vr, magnification);
            auto hull=model.spec.hull;
            V f=b.attitude.rotate(X);
            double speed=f.dot(b.velocity);
            if(hull.volume&&immersion>.05&&speed>.5&&gpu.wakeCount<4){
                auto k=2*gpu.wakeCount++;
                gpu.wakes[k]={float(-offset.x),float(-offset.y),float(f.x),float(f.y)};
                gpu.wakes[k+1]={float(hull.length),float(hull.beam),float(speed),float(immersion)};
            }
            auto pack=[](V v){return XMFLOAT4(float(v.x),float(v.z),float(v.y),0);};
            auto cable=[&](V a,V c,double radius){
                V span=b.attitude.rotate(c-a);
                V up=b.attitude.rotate(Z);
                gpu.parts.push_back({pack(b.attitude.rotate((a+c)*.5)-offset),pack(span*.5),
                    pack(up.cross(span).unit()*radius),pack(up*radius),{.08f,.07f,.06f,1}});
            };
            for(int i=0;i<int(rig->cables.size());i++){
                auto [a,c]=rig->cables[i];
                bool fitted=i<4 && (modeled&(1u<<i));
                double radius=fitted?.026:.04;
                if(auto it=occupiedWires.find(i);it!=occupiedWires.end()){
                    auto &jet=*it->second;
                    V tip=b.attitude.inverse().rotate(delta(origin,jet.origin)+jet.vehicle.body.attitude.rotate(jet.hookTip()));
                    if(jet.rig->hookHinge.node<0)tip.z=max(tip.z,min(a.z,c.z)-(fitted?.074:.5));
                    cable(a,tip,radius);cable(tip,c,radius);
                }else if(!fitted || rig->shipDetail.tier>1)cable(a,c,radius);
            }
            return;
        }
        auto pack = [](V v, float t = 0) { return XMFLOAT4(float(v.x), float(v.z), float(v.y), t); };
        auto box = [&](V center, Q q, V size, V color, bool tire = false) {
            gpu.parts.push_back({pack(center - offset, tire), pack(q.rotate(X) * (.5 * size.x)),
                                 pack(q.rotate(Y) * (.5 * size.y)), pack(q.rotate(Z) * (.5 * size.z)),
                                 XMFLOAT4(float(color.x), float(color.y), float(color.z), 1)});
        };
        struct Pose
        {
            V shift;
            Q rotation;
        };
        vector<Pose> poses;
        for (auto &p : model.parts)
        {
            Pose parent = p.parent < 0 ? Pose{{}, b.attitude} : poses.at(p.parent);
            double angle = p.channel == "shaft"      ? vehicle.shaft
                           : p.channel == "pitch"    ? u.pitch
                           : p.channel == "roll"     ? u.roll
                           : p.channel == "yaw"      ? u.yaw
                           : p.channel == "steer"    ? u.steer
                           : p.channel == "throttle" ? u.throttle
                                                     : 0;
            Q q = parent.rotation * Q::rotation(p.axis * (p.gain * angle));
            V shift = parent.shift + parent.rotation.rotate(p.pivot) - q.rotate(p.pivot);
            poses.push_back({shift, q});
            box(shift + q.rotate(p.center), q, p.size, p.color);
        }
        for (auto &wheel : vehicle.spec.wheels)
        {
            Q q = b.attitude * Q::rotation(Z * (wheel.steers ? .5 * u.steer : 0)) * Q::rotation(Y * wheel.angle);
            double d = 2 * wheel.radius;
            V center = b.attitude.rotate(wheel.mount + Z * wheel.compression);
            box(center, q, {d, .23, d}, {.028, .032, .04}, true);
            box(center, q, {.62 * d, .24, .095}, {.5, .55, .6});
        }
    }
};
} // namespace fleet
