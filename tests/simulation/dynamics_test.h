#pragma once
#include "src/vehicles/drive.h"
namespace fleet
{
inline void checkAltimeterDrum(Rig rig, Vehicle vehicle, string_view section)
{
    for (auto &s : rig.sections)
        if (s.name == section)
        {
            auto &node = rig.nodes.at(s.nodes.at(0));
            for (int feet : {1250, 2250, 9250, 10250, 9250, 1250})
            {
                Environment env;
                env.altitude = feet * .3048;
                rig.evaluate({}, vehicle, Camera{}, env, 0);
                // The shader wraps V. Each digit occupies one tenth of the strip.
                double digit = 10 * (node.uv.y - floor(node.uv.y));
                if (!(abs(digit - (feet / 1000) % 10) < 1e-6))
                    throw runtime_error(string(section) + " drum at " + to_string(feet) + " ft");
            }
            return;
        }
    throw runtime_error("Missing drum " + string(section));
}
inline void testRoadWeather()
{
    SkyWeather::Ground g;
    g.wet=1;g.line=1800;g.cleared=1;
    auto grip=[&](double h,double inset=1,double lon=180,double elapsed=0){
        return g.roadContact(lon,40,h,inset,g.lineAt(0,elapsed,1),g.winter(0)).grip();
    };
    auto nearGrip=[](double a,double b){
        if(!(abs(a-b)<1e-6))throw runtime_error("Weather tire force or snow coverage mismatch");
    };
    nearGrip(grip(1900),1);
    g.mode=2;
    double wet=grip(1700),snow=grip(1900,0);
    nearGrip(wet,.70);nearGrip(snow,.35);
    nearGrip(grip(1900),wet);nearGrip(grip(1900,.3),.525);
    nearGrip(grip(1800,0),.525);
    g.rise=300;
    nearGrip(grip(1900,0,180,6),wet);
    g.radius=20;g.fade=10;g.lat=40;g.lon=-180;
    nearGrip(grip(1700),wet);nearGrip(grip(1700,1,150),1);
    g.mode=1;g.radius=0;
    nearGrip(g.roadContact(0,40,2020,0,5000,1).grip(),.525);
    auto aircraft=[](SkyWeather::Ground::Paving p){
        auto c=SkyWeather::Ground::airportContact(p);
        dyn::Spec spec;spec.kind=dyn::Kind::Wing;spec.wings=true;
        spec.wheels.emplace_back();
        Vehicle v(spec);v.body.position.z=.27;v.body.velocity={60,2,0};
        v.spec.wheels[0].brakeGripLimit=.7;
        v.spec.wheels[0].rate=52/.32;
        Controls u;u.gear=1;u.brake=1;
        Ground ground;ground.tireGrip=c.grip();
        ground.tireSurface={float(c.wetness),float(c.snowCover),float(c.ice),float(c.water)};
        v.tick(u,Environment{},[&](V){return ground;});
        return v.spec.wheels.front();
    };
    auto clean=aircraft({}),damp=aircraft({1}),water=aircraft({1,12});
    auto packed=aircraft({0,0,1}),cleared=aircraft({0,0,1,0,1}),icy=aircraft({0,0,0,1});
    if(!(clean.longitudinalN<damp.longitudinalN && damp.longitudinalN<water.longitudinalN &&
         water.longitudinalN<packed.longitudinalN && packed.longitudinalN<icy.longitudinalN &&
         cleared.longitudinalN<packed.longitudinalN && clean.lateralN<damp.lateralN &&
         damp.lateralN<water.lateralN && water.lateralN<icy.lateralN))
        throw runtime_error("Aircraft runway grip ordering");
    for(bool detailed:{false,true}){
        auto sample=[&](double factor){
            dyn::Spec spec;
            spec.road.enabled=detailed;
            spec.wheels.emplace_back();
            Vehicle v(spec);
            v.manualCar=true;
            v.body.position.z=.27;
            v.body.velocity={10,1,0};
            v.spec.wheels[0].rate=8/.32;
            Controls u;u.gear=1;u.brake=1;
            Ground ground;ground.tireGrip=factor;
            v.tick(u,Environment{},[&](V){return ground;});
            return v.spec.wheels.front();
        };
        auto dry=sample(1);
        if(!(dry.longitudinalN<0 && dry.lateralN<0))throw runtime_error("Missing wheel contact");
        for(double factor:{wet,snow}){
            auto wheel=sample(factor);
            nearGrip(wheel.longitudinalN/dry.longitudinalN,factor);
            nearGrip(wheel.lateralN/dry.lateralN,factor);
            nearGrip(wheel.load,dry.load);
        }
    }
}
inline int test()
{
    testRoadWeather();
    auto check = [](bool ok, string msg) {
        if (!ok)
            throw runtime_error(msg);
    };
    Rigid b;
    b.inertia = {1, 2, 3};
    b.L = {1, 2, 3};
    double energy = b.L.dot(b.omega(b.attitude, b.L));
    for (int i = 0; i < 2400; i++)
        b.integrate(step);
    check((b.L - V{1, 2, 3}).length() < 1e-12 && abs(b.L.dot(b.omega(b.attitude, b.L)) - energy) < .001,
          "free precession");
    check((b.omega(b.attitude, b.L) - V{1, 1, 1}).length() > .1, "changing angular velocity");
    Rigid a;
    a.position = {-10, 0, 0};
    a.velocity = {100, 0, 0};
    check(encounter(a, 1, b, 1, .2) && !encounter(a, 1, b, 1, .05), "swept contact");
    int contacts = 0;
    sense({{&a, 1}, {&b, 1}}, .2, [&](size_t i, size_t j) {
        if (i == 0 && j == 1)
            ++contacts;
    });
    check(contacts == 1, "pair callback");
    a.apply(Y * 10, X);
    a.integrate(.1);
    check(abs(a.L.z - 1) < 1e-8 && abs(a.velocity.y - 1) < 1e-8, "offset impulse");
    check(abs(air(Planet::Earth, 0).density - 1.225) < .001 && abs(air(Planet::Earth, 11000).pressure - 22632) < 1 &&
              air(Planet::Moon, 0).density == 0 && air(Planet::Mars, 0).pressure == 610,
          "atmosphere");
    auto flat = [](V) { return Ground{}; };
    for (string id : {"Roadster", "Trainer", "Jet", "Fanjet", "Helicopter", "Explorer"})
    {
        auto s = load(fs::path("vehicles") / id).spec;
        Vehicle v(s);
        Environment env;
        Controls u;
        u.throttle = .75;
        if (s.kind == Kind::Space)
        {
            env.planet = Planet::Moon;
            env.gravity = 0;
        }
        v.body.position.z = s.kind == Kind::Car ? .65 : 3000;
        if (s.kind == Kind::Wing)
            v.body.velocity.x = sqrt(2 * v.body.mass * env.gravity / (1.225 * s.area * .32));
        for (int j = 0; j < 2400; j++)
            v.tick(u, env, flat);
        cout << id << " speed " << v.body.velocity.length() << " altitude " << v.body.position.z << " fuel " << v.fuel
             << endl;
        check(isfinite(v.body.position.length()) && v.fuel < s.fuel && v.fuel >= 0, id + " integration");
        if (s.kind == Kind::Wing)
            check(v.body.position.z > 2800 && v.thrust > 0, id + " flight");
        if (s.kind == Kind::Rotor)
            check(v.body.position.z > 3000, "rotor lift");
        if (s.kind == Kind::Space)
        {
            check(v.body.velocity.x > 180, "vacuum acceleration");
            Vehicle coast(s);
            coast.body.position.z = 3000;
            Controls turn;
            turn.pitch = 1;
            coast.tick(turn, env, flat);
            check(coast.body.L.y < 0 && coast.thrust == 0 && coast.fuel < s.fuel, "attitude jets");
        }
        if (s.kind == Kind::Wing)
        {
            auto before = v.body.L;
            u.roll = .5;
            u.pitch = .5;
            u.yaw = .5;
            v.tick(u, env, flat);
            V moment = v.body.attitude.inverse().rotate(v.body.L - before);
            check(moment.x > 0 && moment.y < 0 && moment.z > 0, "control directions");
        }
        if (s.kind == Kind::Car)
        {
            auto turn = v;
            Controls steering;
            steering.steer = .2;
            for (int j = 0; j < 60; ++j)
                turn.tick(steering, env, flat);
            check(turn.body.attitude.rotate(X).y > 0, "steering");
            check(v.body.velocity.x > 10 && abs(v.body.position.z - .577) < .1, "traction");
            auto ice = [](V) { return Ground{0, Z, Surface::Ice}; };
            auto skid = v;
            u.throttle = 0;
            u.brake = 1;
            for (int j = 0; j < 720; j++)
            {
                v.tick(u, env, flat);
                skid.tick(u, env, ice);
            }
            check(skid.body.velocity.x > v.body.velocity.x + 8, "surface braking");
        }
        v.fuel = 0;
        check(v.power(u, air(env.planet, 0), step) == 0, "fuel cutoff");
    }
    return 0;
}
} // namespace fleet
namespace fleet
{
inline int testF15()
{
    auto require = [](bool pass, string name) {
        if (!pass)
            throw runtime_error("F15D: " + name);
    };
    fs::path path = "vehicles/F15D";
    auto model = load(path);
    Vehicle v(model.spec);
    require(bool(model.native), "native VEH loader");
    require(model.spec.polarFiles.size()==5 &&
            count_if(model.spec.panels.begin(),model.spec.panels.end(),
                     [](auto &p){return bool(p.polar);})==9, "Eagle surface tables");
    auto &rig = *model.native;
    checkAltimeterDrum(rig, v, "ALTDigit2");
    require(model.pcfs && rig.sections.size() == 105 && rig.groups.size() == 43 && rig.nodes.size() == 99,
            "rig counts");
    require(any_of(rig.groups.begin(),rig.groups.end(),[](auto &g){
        return g.name=="NoseWheelSteering" && g.source=="TaxiSteering";
    }),"separate taxi steering group");
    {
        Vehicle sample(model.spec);
        auto deficit=[&](double angle){
            sample.body.velocity={150*cos(angle*rad),0,-150*sin(angle*rad)};
            sample.body.force={};sample.body.torque={};
            sample.applyForces(Controls{},Environment{});
            return sample.liftDeficit;
        };
        require(model.options.dynamicAir && deficit(4)<.08 && deficit(28)>.18 &&
                deficit(4)<.08,"buffet onset and release");
    }
    auto value = [&](string name) {
        for (auto &s : rig.sections)
            if (s.name == name)
                return s.value;
        throw runtime_error(name);
    };
    Camera camera;
    Environment env;
    Controls u;
    u.roll = .25;
    u.pitch = .5;
    u.throttle = 1;
    u.yaw = .5;
    u.leftToe = .7;
    auto c = rig.evaluate(u, v, camera, env, 0);
    require(abs(value("StabilatorL") + 11.25) < .001 && abs(value("StabilatorR") + 33.75) < .001, "relative coupling");
    require(abs(c.roll - .25) < 1e-6 && abs(c.pitch - .5) < 1e-6 && abs(c.yaw - .5) < 1e-6, "airfoil response");
    // Half pedal at rest, linear TaxiSteering with a -65 degree section gain.
    require(abs(rig.steering / rad - 32.5) < .001 && v.spec.wheels[0].brake == .7 && v.spec.wheels[1].brake == 0,
            "steering and differential brakes");
    require(abs(rig.width[0] - .2286) < 1e-6 && abs(v.spec.wheels[2].radius - .2032) < 1e-6, "wheel dimensions");
    for (auto &e : rig.engines)
        e.spool = 1;
    rig.evaluate(u, v, camera, env, step);
    require(abs(v.externalThrust - 206308.52) < 1 &&
                abs(rig.engines[0].flow - (14690 * .3657 + 8500 * .9764) / 3600) < 1e-5,
            "thrust and fuel flow");
    env.altitude = 3048;
    v.body.velocity.x = 150;
    rig.evaluate(u, v, camera, env, 0);
    require(abs(value("Altd1000") - 3600) < .001 && value("ASI") > 100 && abs(value("AileronL")) < 8,
            "instruments and speed sensitivity");
    env.altitude = 21500;
    rig.evaluate(u, v, camera, env, step);
    require(v.externalThrust == 0, "flameout");
    for (int i = 0; i < 2; i++)
    {
        rig.gear();
        for (int j = 0; j < 1500; ++j)
            rig.animate(step);
        require(rig.act("Gear Struts").value == 1 - i && rig.act("Gear Doors Main").value == 0, "gear sequence");
    }
    // Reproduce a car brake sharing the right toe axis. Simulate the
    // device snapshot directly, without polling hardware in the test.
    {
        using namespace input;
        const auto saved = bindings;
        bindings = defaults();
        bindings[Brake][0] = "joy{test}/12+";
        bindings[RightToe][0] = "joy{test}/12full";
        bindings[LeftToe][0] = "joy{test}/16full";
        require(toeAxis(bindings[Brake][0]) && !toeAxis("joy{test}/120+") && !toeAxis("k32"), "pedal ownership");
        sticks.emplace_back();
        auto &pedals = sticks.back();
        pedals.prefix = "joy{test}/";
        pedals.live = true;
        pedals.state.lRx = pedals.state.lRy = -10000;
        Controls test{};
        auto checkBrakes = [&](double space, double left, double right) {
            test.leftToe = input::read(bindings[LeftToe][0], true);
            test.rightToe = input::read(bindings[RightToe][0], true);
            test.brake = space;
            rig.evaluate(test, v, camera, env, step);
            require(v.spec.wheels[0].brake == left && v.spec.wheels[1].brake == right, "brake release");
        };
        checkBrakes(1, 1, 1);
        checkBrakes(0, 0, 0);
        pedals.state.lRx = 10000;
        checkBrakes(0, 0, 1);
        require(input::read(bindings[Brake][0],true)==1,"car brake preserved");
        pedals.state.lRx = -10000;
        pedals.state.lRy = 0;
        checkBrakes(0, .5, 0);
        sticks.pop_back();
        bindings = saved;
    }
    {
        // A joystick shared between car steering and aircraft roll must not drive the Rudder group.
        World world;
        Camera entry;
        entry.enter(placeIndex("runway"), world, 0);
        Session flight("F15D", entry, world);
        auto saved = input::value;
        input::value.fill(0);
        input::value[input::RollRight] = input::value[input::SteerRight] = .8;
        flight.controls(step);
        auto stick = rig.evaluate(flight.u, flight.vehicle, entry, flight.environment(), 0);
        require(stick.roll > .79 && stick.yaw == 0 && stick.steer == 0 &&
                    value("RudderLeft") == 0 && value("RudderRight") == 0,
                "steering and roll isolated from rudders");
        input::value[input::RudderLeft] = .5;
        flight.controls(step);
        auto pedals = rig.evaluate(flight.u, flight.vehicle, entry, flight.environment(), 0);
        require(pedals.yaw == .5 && pedals.steer > 0 && value("RudderLeft") == 12.5 &&
                    value("RudderRight") == 12.5, "pedals independently drive both rudders and nose wheel");
        input::value = saved;
    }
    Vehicle plane(model.spec);
    auto sim=*load(path).native;
    env = {};
    u = {};
    u.throttle = 1;
    plane.body.position.z = 1.98;
    bool airborne = false;
    for (int j = 0; j < 240 * 24; ++j)
    {
        auto &b = plane.body;
        env.altitude = b.position.z;
        u.pitch = b.velocity.x > 90 ? .24 : 0;
        auto commands = sim.evaluate(u, plane, camera, env, step);
        plane.tick(commands, env, [](V) { return Ground{}; });
        require(isfinite(b.position.length()) && b.position.z > 1, "runway stability");
        if (b.position.z > 8)
        {
            airborne = true;
            cout << "Liftoff check at " << b.position.x << " m, " << b.velocity.length() << " m/s" << endl;
            break;
        }
    }
    require(airborne, "takeoff");
    World world;
    Camera entry;
    entry.enter(placeIndex("slc"),world,0);
    Session flight("F15D",entry,world,"",true);
    auto &aircraft=flight.vehicle;
    auto start=aircraft.body.position;
    for(int i=0;i<1200;i++)
    {
        auto air=flight.environment();
        auto cmd=flight.rig->evaluate(flight.u,aircraft,flight.origin,air,step);
        aircraft.tick(cmd,air,[](V){return Ground{-10000};});
    }
    cout<<"Eagle air start height change "<<aircraft.body.position.z-start.z<<endl;
    require(abs(aircraft.body.position.z-start.z)<5,"airborne trim");
    return 0;
}
} // namespace fleet
