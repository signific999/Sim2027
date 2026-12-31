#pragma once
#include "src/vehicles/drive.h"
namespace fleet
{
inline int testBavaria(bool panelOnly=false)
{
    auto check = [](bool ok, string what) {
        if (!ok)
            throw runtime_error("Bavaria: " + what);
    };
    World world;
    Camera entry;
    entry.enter(placeIndex("runway"), world, 0);
    Session s("Bavaria", entry, world);
    auto &v = s.vehicle;
    auto &car = s.rig->car;
    check(v.manualCar && v.gear == 0 && v.rpm == 0 && v.spec.wheels.size() == 4, "cold neutral");
    check(car.gears == vector<double>{-5.95, 0, 4.9, 3.5, 2.3, 1.7, 1} && car.finalDrive == 2.5, "gear ratios");
    check(car.mirrorCenter[0].y > .8 && car.mirrorCenter[1].z > .5 && car.screen == "NavCenter" &&
              s.rig->images.size() >= 2,
          "displays");
    input::bindings = {};
    input::value = {};
    array<bool, 256> keys{};
    if(panelOnly){
#include "bavaria_panel.inl"
    }
    if (std::filesystem::exists("vehicles/ArmoredCar/ArmoredCar.veh"))
    {
        Session truck("ArmoredCar", entry, world);
        auto &engine = truck.rig->car;
        auto crank = [&](bool pressed, int frames) {
            keys['S'] = pressed;
            for (int i = 0; i < frames; ++i)
            {
                truck.carControls(1. / 60, &keys);
                truck.advance(1. / 60, world);
            }
        };
        check(truck.rig->parking && engine.dashboardStatus(true) == "Hold S to start  PARK (P to release)",
              "ArmoredCar parked startup hints");
        crank(true, 1);
        check(engine.starterEngaged && !engine.running, "ArmoredCar below light-off");
        crank(false, 90);
        check(!engine.starterEngaged && !engine.running && truck.vehicle.rpm < 1, "early release");
        crank(true, 3);
        cout << "ArmoredCar 50 ms tap " << truck.vehicle.rpm << " RPM" << endl;
        check(engine.running && truck.vehicle.rpm < engine.cutout, "ignition before starter cutout");
        crank(false, 60);
        cout << "ArmoredCar idle " << truck.vehicle.rpm << " RPM" << endl;
        check(!engine.starterEngaged && engine.running && abs(truck.vehicle.rpm - engine.idle) < 10,
              "ArmoredCar sustains idle after key release");
        auto needle = [&](const string &name) {
            for (auto &section : truck.rig->sections)
                if (section.name == name && !section.nodes.empty())
                    return 2 * acos(clamp(truck.rig->nodes.at(section.nodes.front()).rotation.w, -1., 1.)) / rad;
            throw runtime_error("Missing gauge " + name);
        };
        check(abs(needle("Tachometer") - engine.idle * 263. / 3000) < .1, "ArmoredCar tachometer at idle");
        check(abs(needle("Fuelneedle") - 112) < .1, "ArmoredCar full fuel");
        keys['P'] = keys['1'] = true;
        crank(false, 1);
        keys = {};
        check(!truck.rig->parking && truck.vehicle.gear == 1 && engine.dashboardStatus(false) == "Running",
              "ArmoredCar parking release and first gear");
        keys['A'] = true;
        crank(false, 120);
        keys = {};
        check(truck.vehicle.body.velocity.length() > 1, "ArmoredCar drive away");
        check(needle("Speedometer") > 1 && needle("Tachometer") > 40, "ArmoredCar moving gauges");
    }
    {
        Session rover("ArmoredCar/ArmoredCarEV.veh",entry,world);
        auto &ev=rover.rig->car;
        check(ev.electric&&!ev.running,"cold electric variant");
        keys={};keys['S']=keys['1']=keys['P']=true;
        for(int i=0;i<180;i++){
            rover.carControls(1./60,&keys);rover.advance(1./60,world);
            keys={};keys['A']=true;
        }
        check(ev.running&&ev.energy<ev.capacityKWh&&rover.vehicle.body.velocity.length()>2,"EV launch");
        keys={};
    }
    {
        World titan;
        Camera dunes;
        dunes.enter(placeIndex("titandunes"),titan,0);
        Session rover("Kestrel",dunes,titan);
        auto &ev=rover.rig->car;
        auto &vehicle=rover.vehicle;
        auto &road=vehicle.spec.road;
        check(road.enabled && abs(road.frontSpring-.64)<1e-6 && abs(road.rearSpring-.64)<1e-6,"Titan springs");
        auto settledSag=[](Session &session){
            auto probe=session.vehicle;
            auto env=session.environment();
            env.gravity=surfaceGravity(session.origin.planet);
            probe.body.position={};
            for(auto &wheel:probe.spec.wheels)
                probe.body.position.z=max(probe.body.position.z,wheel.radius-wheel.mount.z);
            for(int i=0;i<15/step;++i)
                probe.tick({},env,[](V){return Ground{};});
            double sag=0;
            for(auto &wheel:probe.spec.wheels)sag+=wheel.compression;
            return sag/probe.spec.wheels.size();
        };
        World ice;
        Camera jets;
        jets.enter(placeIndex("enceladusjets"),ice,0);
        Session icy("Kestrel",jets,ice);
        auto &soft=icy.vehicle.spec.road;
        check(soft.frontSpring<.06 && soft.rearSpring<.06 && icy.rig->car.peak==2100,"Enceladus setup");
        double titanSag=settledSag(rover),iceSag=settledSag(icy);
        cout<<"Kestrel sag (m) Titan "<<titanSag<<" Enceladus "<<iceSag<<endl;
        check(titanSag>.001 && titanSag<.22 && abs(iceSag-titanSag)<.001,"Low gravity ride height");
        ev.running=true;
        // At 40% slip, light throttle should cut drive but full throttle should sustain spin.
        for(auto &wheel:vehicle.spec.wheels){
            wheel.groundSpeed=5;
            wheel.rate=7/wheel.radius;
        }
        Controls pedal{};
        pedal.brake=0;
        pedal.throttle=.4;
        ev.tick(vehicle,pedal,step,vehicle.rpm,vehicle.fuel,1);
        check(ev.transmittedNm==0,"Titan light throttle traction control");
        pedal.throttle=1;
        ev.tick(vehicle,pedal,step,vehicle.rpm,vehicle.fuel,1);
        check(ev.transmittedNm>2100,"Titan wheelspin torque");
    }
    auto run = [&](int frames) {
        for (int i = 0; i < frames; i++)
        {
            s.carControls(1. / 60, &keys);
            s.advance(1. / 60, world);
        }
    };
    auto speed = [&] { return v.body.attitude.inverse().rotate(v.body.velocity).x; };
    run(120);
    check(v.rpm == 0 && abs(speed()) < .05, "cold drift");
    keys['S'] = true;
    run(10);
    check(car.running && !car.starterEngaged, "starter disengages while held");
    keys['S'] = false;
    run(60);
    cout << "Idle " << v.rpm << " speed " << speed() << endl;
    check(car.running && abs(v.rpm - car.idle) < 100 && v.gear == 0, "starter");
    keys[VK_SHIFT] = keys[VK_OEM_MINUS] = keys['U'] = true;
    run(10);
    check(car.column > 0 && car.brightness < 1, "column and dimmer");
    keys = {};
    keys['1'] = true;
    run(1);
    keys['1'] = false;
    keys['A'] = true;
    run(180);
    cout << "First " << speed() << " rpm " << v.rpm << endl;
    check(v.gear == 1 && speed() > 4 && v.body.attitude.rotate(Z).z > .98, "first gear");
    for (auto &w : v.spec.wheels)
        check((w.motorTorque != 0) == w.driven && w.driven == (w.mount.x < 0), "rear drive");
    input::value[input::ShiftUp] = 1;
    run(15);
    check(v.gear == 2, "shift once while held");
    input::value[input::ShiftUp] = 0;
    keys['A'] = false;
    input::Joystick wheel;
    wheel.prefix = "joytest/";
    wheel.live = true;
    wheel.state.lX = 10000;
    wheel.state.rgbButtons[5] = 128;
    input::sticks.push_back(wheel);
    input::bindings[input::Steering][0] = "joytest/0full";
    input::mapActions(true);
    run(2);
    check(v.gear == 1 && s.rig->steering < 0, "downshift and steer right");
    input::sticks.back().state.lX = -10000;
    input::mapActions(true);
    run(2);
    check(s.rig->steering > 0, "steer left");
    input::sticks.back().state.rgbButtons[5] = 0;
    input::sticks.back().state.rgbButtons[4] = 128;
    input::sticks.back().state.lX = 0;
    input::mapActions(true);
    run(3);
    check(v.gear == 2 && abs(s.rig->steering) < .001, "B4 and centered steering");
    input::sticks.clear();
    input::value = {};
    keys[VK_SPACE] = true;
    run(240);
    keys[VK_SPACE] = false;
    cout << "Braked " << speed() << endl;
    check(abs(speed()) < .15, "brakes");
    for (int i = 1; i <= 5; i++)
    {
        keys['0' + i] = true;
        run(1);
        check(v.gear == i, "direct gear");
        keys['0' + i] = false;
        run(1);
    }
    keys['R'] = true;
    run(1);
    keys['R'] = false;
    keys['A'] = true;
    run(120);
    cout << "Reverse " << speed() << endl;
    check(v.gear == -1 && speed() < -2, "reverse drive");
    keys = {};
    keys['0'] = true;
    keys[VK_OEM_6] = true;
    run(5);
    check(v.gear == 0 && car.yaw[1] > 0 && car.yaw[0] == 0, "neutral and rear mirror");
    keys[VK_CONTROL] = keys[VK_SHIFT] = true;
    run(5);
    check(car.pitch[0] > 0 && car.pitch[1] == 0, "side mirror");
    input::bindings[input::Accelerator][0] = "pedal";
    input::bindings[input::CarBrake][0] = "pedal2";
    input::value[input::Accelerator] = .3;
    input::value[input::CarBrake] = .7;
    keys = {};
    run(1);
    auto pedal = s.rig->evaluate(s.u, v, s.origin, s.environment(), 0);
    check(abs(pedal.throttle - .3) < .001 && abs(pedal.brake - .7) < .001, "separate pedals");
    return 0;
}
} // namespace fleet
