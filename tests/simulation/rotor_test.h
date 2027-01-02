#pragma once
#include "src/vehicles/drive.h"
namespace fleet
{
inline int testApache(){
    auto check=[](bool ok,const char *name){if(!ok)throw runtime_error(string("AH64: ")+name);};
    World w;Camera entry;
    entry.enter(placeIndex("slc"),w,0);
    for(int j=-1;j<4;j++){
        Session f("AH64",entry,w);
        auto &h=f.rig->heli;
        cout<<"trim "<<f.lever<<" "<<h.pitchTrim<<" "<<h.rollTrim<<" "<<h.pedalTrim<<" power "<<h.throttle<<" seats "<<f.rig->views.size()<<endl;
        check(h.hubs.at(0).trackFlow==1 && h.hubs.at(1).trackFlow==1,"Apache main and tail inflow");
        check(h.shafts.size()==2 && h.hubs.size()==2 && f.rig->views.size()==2,"aircraft configuration");
        check(f.lever>.15 && f.lever<.9,"hover margin");
        double fuel=f.vehicle.fuel;
        if(j==0)f.u.roll=.15;
        if(j==1)f.u.pitch=.15;
        if(j==2)f.u.yaw=.15;
        if(j==3)f.u.yaw=-.15;
        for(int i=0;i<(j<0?600:12);++i)f.advance(1./60,w);
        auto &b=f.vehicle.body;
        auto rate=b.attitude.inverse().rotate(b.omega(b.attitude,b.L));
        cout<<"velocity "<<b.velocity.length()<<" rpm "<<h.rpm<<" rate "<<rate.x<<" "<<rate.y<<" "<<rate.z<<" rejection "<<h.hubs.at(0).rejected<<endl;
        if(j<0){
            check(b.velocity.length()<.1 && abs(h.rpm-h.target)<2,"hover drift");
            check(f.vehicle.fuel<fuel && f.rig->engines[0].flow>0 && f.rig->engines[1].flow>0,"fuel flow");
            check(abs(h.rpm*h.hubs[0].ratio-289)<1 && abs(h.rpm*h.hubs[1].ratio-1410)<1,"gear ratios");
            f.rig->engines[1].enabled=false;
            f.advance(1./60,w);
            check(h.shafts[0].output>0 && h.shafts[1].output==0 && f.rig->engines[1].flow==0,"shaft isolation");
            f.rig->engines[0].pounds=0;f.advance(1./60,w);
            check(!h.running && h.available()==0,"fuel starvation");
        }else check((j==0?rate.x:j==1?-rate.y:j==2?rate.z:-rate.z)>.001,"cyclic or pedal sign");
    }
    entry.enter(placeIndex("runway"),w,0);
    Session g("AH64",entry,w);
    auto &h=g.rig->heli;
    for(int i=0;i<180;i++)g.advance(1./60,w);
    check(!h.running && h.rpm==0 && g.vehicle.body.velocity.length()<.05,"parked state");
    h.startKeyDown(true);h.updateStarter(.5);
    check(!h.starter,"starter interlock");
    double start=g.origin.alt;
    cout<<"ground "<<g.vehicle.body.velocity.length()<<" up "<<g.vehicle.body.attitude.rotate(Z).z<<" wheels "<<g.vehicle.spec.wheels.size()<<endl;
    h.startKeyDown(true);h.updateStarter(0);
    for(int i=0;i<3300;i++){
        g.advance(1./60,w);
        if(i%300==299)cout<<"start "<<h.rpm<<" alt "<<g.origin.alt-start<<" up "<<g.vehicle.body.attitude.rotate(Z).z<<endl;
    }
    check(h.running && abs(h.rpm-h.target)<5 && g.origin.alt-start<.1,"ground run-up");
    check(g.rig->hasParking && g.rig->parking,"ground parking brake");
    g.rig->parking=false;
    h.startKeyDown(false);
    for(int i=0;i<390;i++){
        g.u.throttle=min(.65,i/300.);
        g.advance(1./60,w);
    }
    cout<<"liftoff "<<g.origin.alt-start<<" up "<<g.vehicle.body.attitude.rotate(Z).z<<endl;
    check(g.origin.alt-start>1 && g.vehicle.body.attitude.rotate(Z).z>.93,"liftoff");
    for(auto &hub:h.hubs)check(!hub.rejected,"rotor envelope");
    Session hot("AH64",entry,w,"Engines Running");
    check(hot.rig->heli.running && hot.rig->heli.rpm>5900,"hot start");
    for(int i=0;i<600;i++)hot.advance(1./60,w);
    cout<<"hot rpm "<<hot.rig->heli.rpm<<" velocity "<<hot.vehicle.body.velocity.length()<<endl;
    check(abs(hot.rig->heli.rpm-6000)<10 && hot.vehicle.body.velocity.length()<.1,"hot idle");
    return 0;
}
inline int testR44()
{
    auto check = [](bool ok, string msg) {
        if (!ok)
            throw runtime_error("R44: " + msg);
    };
    World w;
    Camera entry;
    entry.enter(placeIndex("slc"), w, 0);
    Session flight("R44", entry, w);
    auto &h = flight.rig->heli;
    cout << "trim " << flight.lever << " " << h.pitchTrim << " " << h.rollTrim << " " << h.pedalTrim << " engine "
         << h.throttle << endl;
    {
        Session pedals("R44", entry, w);
        auto &rig = *pedals.rig;
        auto forward = [&](const string &name) {
            for (auto &n : rig.nodes)
                if (n.name == name) return n.shift.x;
            throw runtime_error("Missing pedal node " + name);
        };
        for (double right : {-.5, 0., .5}) {
            auto input = pedals.u;
            input.yaw = -right - rig.heli.pedalTrim;
            rig.evaluate(input, pedals.vehicle, pedals.origin, pedals.environment(), 0);
            double travel = .15 * .3048 * right;
            check(abs(forward("panelRHpedal") - travel) < 1e-6 &&
                  abs(forward("panelLHpedal") + travel) < 1e-6, "visual pedal direction");
            check(abs(rig.heli.hubs.at(1).collective - (5 - 12 * right)) < 1e-6, "tail collective sign");
        }
    }
    auto probe = [&](int i, double height, double speed, double rpm, double lon, double lat) {
        auto b = h.hubs.at(i);
        b.CT = b.bc = b.bs = b.state = 0;
        b.trim = true;
        b.collective = i ? 5 : 10;
        b.lon = lon;
        b.lat = lat;
        for (int n = 0; n < 1200; n++)
            b.update(step, 1.225, height, rpm / 9.5492966, {speed, 0, 0}, {});
        auto l = b.load;
        cout << "probe " << l.force.x << " " << l.force.y << " " << l.force.z << " " << l.moment.x << " " << l.moment.y
             << " " << l.shaft << endl;
        return l;
    };
    auto closeEnough = [&](double a, double b) {
        check(abs(a - b) < .1, "legacy load " + to_string(a) + " vs " + to_string(b));
    };
    auto hover = probe(0, 100, 0, 385, 0, 0);
    closeEnough(-hover.force.z, 15207.350);
    closeEnough(hover.shaft, 6118.152);
    closeEnough(-probe(0, 3, 0, 385, 0, 0).force.z, 17468.399);
    closeEnough(-probe(0, 100, 25, 385, 0, 0).force.z, 24847.999);
    closeEnough(probe(0, 100, 0, 385, 2, 0).moment.y, 1417.199);
    closeEnough(probe(0, 100, 0, 385, 0, 2).moment.x, -1417.199);
    closeEnough(-probe(0, 100, 0, 346.5, 0, 0).force.z, 12317.954);
    closeEnough(-probe(1, 100, 0, 2080, 0, 0).force.z, 533.689);
    auto rotor = h.hubs.front();
    rotor.CT = rotor.bc = rotor.bs = rotor.state = 0;
    rotor.trim = true;
    rotor.lon = rotor.lat = 0;
    for (int n = 1; n <= 1200; n++)
    {
        rotor.collective = n <= 720 ? 10 : 12;
        auto l = rotor.update(step, 1.225, 100, 385 / 9.5492966, {}, {});
        // PCFS DLL, 10 to 12 degree step after 3 s, sampled at 240 Hz.
        if (n == 1)
            closeEnough(-l.force.z, 5408.926);
        if (n == 721)
        {
            closeEnough(-l.force.z, 27657.882);
            closeEnough(l.shaft, 8619.821);
        }
        if (n == 744)
            closeEnough(-l.force.z, 24490.141);
        if (n == 780)
            closeEnough(-l.force.z, 23334.125);
        if (n == 1200)
            closeEnough(-l.force.z, 23142.193);
    }
    check(rotor.update(step, 1.225, 100, 0, {}, {}).force.length() == 0, "stopped rotor");
    check(rotor.update(step, 0, 100, 40, {}, {}).shaft == 0, "vacuum");
    auto start = flight.origin.alt;
    for (int i = 0; i < 600; i++)
        flight.advance(1. / 60, w);
    check(flight.vehicle.body.velocity.length() < .05 && abs(flight.origin.alt - start) < .1 &&
              abs(h.rpm - h.target) < 1,
          "airborne trim");
    for (int j = 0; j < 3; j++)
    {
        Session pulse("R44", entry, w);
        if (j == 0)
            pulse.u.roll = .15;
        if (j == 1)
            pulse.u.pitch = .15;
        if (j == 2)
            pulse.u.yaw = .15;
        for (int i = 0; i < 12; i++)
            pulse.advance(1. / 60, w);
        auto &b = pulse.vehicle.body;
        auto rate = b.attitude.inverse().rotate(b.omega(b.attitude, b.L));
        cout << "rate " << rate.x << " " << rate.y << " " << rate.z << endl;
        check((j == 0 ? rate.x : j == 1 ? -rate.y : rate.z) > .001, "cyclic or pedal response");
    }
    entry.enter(placeIndex("runway"), w, 0);
    Session ground("R44", entry, w);
    for (int i = 0; i < 120; i++)
        ground.advance(1. / 60, w);
    check(ground.vehicle.body.velocity.length() < .05 && ground.vehicle.body.attitude.rotate(Z).z > .99,
          "skid settling");
    auto &cold = ground.rig->heli;
    auto gauge=[&](const string &name)->const auto &{
        for(auto &section:ground.rig->sections)
            if(section.name==name)return section;
        throw runtime_error("Missing R44 gauge "+name);
    };
    auto panel=[&](const char *phase){
        auto &engine=gauge("EngineRPMPct");
        auto &rotor=gauge("RotorRPMPct");
        auto &mp=gauge("ManifoldPressure");
        for(auto needle:{&engine,&rotor,&mp}){
            check(needle->nodes.size()==1,"tachometer or manifold mesh missing");
            auto &node=ground.rig->nodes.at(needle->nodes.front());
            double angle=2*atan2(node.rotation.v.dot(node.axis[needle->axis]),node.rotation.w)*180/pi;
            check(!node.hidden && abs(angle+needle->value)<.01,"cockpit needle rotation");
        }
        cout<<phase<<" E "<<engine.input<<" R "<<rotor.input<<" MAP "<<mp.input
            <<" angles "<<engine.value<<" "<<rotor.value<<" "<<mp.value<<endl;
        check(mp.input<=ground.environment().atmosphere().pressure/3386.389+.01,"ambient limit");
        return mp.input;
    };
    check(abs(panel("parked")-ground.environment().atmosphere().pressure/3386.389)<.01,"static MAP");
    check(!cold.running && cold.rpm == 0 && cold.startKey == 'S', "cold start");
    input::bindings[input::Throttle] = {"test", ""};
    input::value[input::Throttle] = 1;
    cold.startKeyDown(true);
    ground.controls(1./60);
    check(ground.u.throttle == 1 && cold.holdingStart && !cold.starter, "high throttle fallback");
    ground.advance(1./60, w);
    check(cold.rpm == 0, "collective interlock");
    input::bindings[input::Collective] = {"test", ""};
    input::value[input::Collective] = 0;
    input::bindings[input::EngineLever] = {};
    ground.controls(1./60);
    check(ground.u.throttle == 0 && cold.starter, "separate collective");
    ground.advance(.1,w);
    check(cold.engineSpeed() > 0 && cold.rpm==0 && !cold.running, "cranking");
    cold.startKeyDown(false);
    check(!cold.starter && !cold.running, "starter release");
    cold.startKeyDown(true);
    ground.controls(1./60);
    start = ground.origin.alt;
    for (int i=0; i<7200; ++i) {
        ground.advance(1./60,w);
        if(i==360){
            cout<<"idle crank "<<cold.engineSpeed()<<" shaft "<<cold.rpm<<endl;
            check(cold.running && abs(cold.engineSpeed()-cold.idle)<2 && cold.rpm==0 &&
                  cold.hubs.front().turn==0 && cold.hubs.back().turn==0,"idle with stationary rotors");
            check(panel("idle")<13 && gauge("EngineRPMPct").value < -10 &&
                  gauge("RotorRPMPct").value==0,"independent tach needles");
            cold.toggleClutch();
        }
        if (cold.running && cold.holdingStart) {
            cout << "starter cutout at " << i/60. << " seconds" << endl;
            cold.startKeyDown(false);
            cold.startKeyDown(true);
            check(!cold.holdingStart && !cold.starter, "restore cyclic after starter release");
        }
        check(ground.origin.alt < start+.1, "uncommanded liftoff");
    }
    double groundMP=panel("governed");
    check(abs(gauge("EngineRPMPct").input-1)<.01 && abs(gauge("RotorRPMPct").input-1)<.01 &&
          gauge("EngineRPMPct").value < -65 && gauge("RotorRPMPct").value>65,"governed needles");
    cout << "ground RPM " << cold.rpm << " pitch " << cold.hubs.front().collective << endl;
    check(cold.running && abs(cold.rpm-cold.target)<5 && abs(cold.hubs.front().collective-4.4)<.001, "run-up");
    // Exercise the same powered R44 on a two-triangle roof above the ramp.
    float roof=float(w.ground(ground.origin.lon,ground.origin.lat)+24);
    float lon=float(ground.origin.lon),lat=float(ground.origin.lat);
    vector<XMFLOAT4> pad={{lon,lat,roof,13},{0,0,-14,-14},{14,-14,14,14},
                         {lon,lat,roof,13},{0,0,-14,-14},{14,14,-14,14}};
    w.buildings=make_shared<BuildingIndex>(pad);
    double ramp=ground.origin.alt;
    ground.advance(1./60,w);
    check(abs(ground.origin.alt-ramp)<.05,"overhead roof pulled skids up");
    double parked=ramp-w.ground(ground.origin.lon,ground.origin.lat);
    ground.origin.alt=roof+parked+.12;
    ground.vehicle.body.velocity.z=-.35;
    for(int i=0;i<180;i++)ground.advance(1./60,w);
    check(abs(ground.origin.alt-roof-parked)<.08&&ground.vehicle.body.velocity.length()<.1,
          "rooftop skid settling");
    check(abs(ground.rig->radarFeet*.3048-parked)<.1,"roof radar height");
    cout<<"R44 settled "<<ground.origin.alt-roof<<" m above roof"<<endl;
    start = ground.origin.alt;
    for (int i = 0; i < 360; i++)
    {
        ground.u.throttle = clamp(i / 400., 0., .42);
        ground.advance(1. / 60, w);
    }
    check(ground.origin.alt > start + 2 && ground.vehicle.body.attitude.rotate(Z).z > .95, "vertical takeoff");
    check(panel("liftoff")>groundMP+1,"MAP rises under load");
    auto &power = ground.rig->heli;
    check(power.rpm < power.target && power.rpm > power.target * .95, "governor droop");
    for (auto &b : power.hubs)
        check(!b.rejected, "rotor envelope");
    auto governed = h.rpm;
    h.command = .25;
    for (int i = 0; i < 60; i++)
        flight.advance(1. / 60, w);
    check(h.rpm < governed - 5, "manual throttle");
    cout << "R44 lift-off " << ground.origin.alt - start << " m above roof, " << power.rpm << " rpm" << endl;
    ground.origin.translate(30,0);
    ground.advance(1./60,w);
    check(ground.rig->radarFeet*.3048>24,"roof extended beyond edge");
    return 0;
}
} // namespace fleet
