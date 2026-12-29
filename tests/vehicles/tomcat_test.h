#pragma once
#include "src/world/scene.h"
#include "tests/simulation/dynamics_test.h"
namespace pilot
{
inline int testTomcat()
{
    auto check = [](bool ok, const char *msg) {
        if (!ok)
            throw runtime_error(string("F14B: ") + msg);
    };
    Actor actor;
    actor.load("actors/Actor1.XML");
    World world;
    Launch cfg;
    cfg.location = placeIndex("runway");
    cfg.vehicle = "F14B";
    Scene scene;
    scene.init(cfg, world, actor);
    auto &s = *scene.driver();
    auto &r = *s.rig;
    auto &v = s.vehicle;
    auto span=[](const dyn::Vehicle &jet){
        double left=0,right=0;
        for(auto &c:jet.spec.contacts){
            left=max(left,c.mount.y);
            right=min(right,c.mount.y);
        }
        return left-right;
    };
    check(v.spec.contacts.size()==14 && span(v)>19,"airframe and tip contacts");
    fleet::checkAltimeterDrum(r, v, "Altimeter1000s");
    check(r.engines.size() == 2 && r.parent.size() == 4 && v.spec.wheels.size() == 4, "layout");
    for (double lever : {0., .5, 1., 0.})
    {
        dyn::Controls command{};
        command.throttle = lever;
        r.evaluate(command, v, s.origin, s.environment(), 0);
        cout << "Throttle " << lever << " -> " << r.engines[0].throttle << ", " << r.engines[1].throttle << endl;
        for (auto &engine : r.engines)
            check(abs(engine.throttle - lever) < 1e-6, "throttle section direction");
    }
    auto &w = v.spec.wheels;
    check(r.parent[2] == r.parent[3] && w[2].steers && w[3].steers && abs(w[2].mount.y - w[3].mount.y) > .4,
          "nose wheel spacing");
    auto axle = w[2].steeredMount(.6) - w[3].steeredMount(.6);
    check(abs(axle.x) > .2 && abs(axle.length() - (w[2].mount - w[3].mount).length()) < 1e-7, "steered axle");
    r.flapStep(true);
    check(abs(r.act("Flaps").target - .714286) < 1e-6, "declared flap steps");
    r.flapStep(false);
    check(r.views.size() == 4 && r.bodyCount == 4 && r.wheelMesh[0] == 4, "views and nozzle mesh");
    check(r.parking && r.amount("Flaps") == 1 && r.amount(r.gearName) == 0 && r.amount("Canopy") == 0,
          "takeoff profile");
    Camera cam;
    auto frame = [&](int key,bool cycle=false) {
        Actor::Keys keys{};
        keys[VK_SHIFT]=cycle;
        if (key)
            keys[key] = true;
        scene.update(actor.evaluate(keys, scene.mode, .02, false), .02, world, cam, false, 0, 0);
    };
    for (int i = 0; i < 4; i++)
    {
        frame(VK_F1,i>0);
        frame(0);
        check(r.view == i, "cycle operator positions");
    }
    check(r.seat.x < r.views[0].eye.x - 1 && r.vrSeat.x < r.views[0].vr.x - 1, "rear station");
    check(w[0].brake == 1 && w[1].brake == 1, "parking brake");
    input::value[input::ParkingBrake] = 1;
    frame(0);
    input::value[input::ParkingBrake] = 0;
    frame(0);
    check(!r.parking && w[0].brake == 0 && w[1].brake == 0, "brake release");
    Vehicle plane(s.model.spec);
    plane.body.position.z = 2.5;
    dyn::Controls u{};
    u.throttle = 1;
    dyn::Environment env{};
    bool flying = false;
    for (int i = 0; i < 240 * 40; i++)
    {
        u.pitch = plane.body.velocity.x > 90 ? .28 : 0;
        auto control = r.evaluate(u, plane, cam, env, dyn::step);
        plane.tick(control, env, [](dyn::V) { return dyn::Ground{}; });
        check(isfinite(plane.body.position.z) && plane.body.position.z > 1, "runway contact");
        if (plane.body.position.z > 8)
        {
            flying = true;
            break;
        }
    }
    cout << "Tomcat takeoff " << plane.body.position.x << " m, " << plane.body.velocity.x << " m/s" << endl;
    check(flying && r.engines[0].force > 0 && r.engines[1].force > 0, "takeoff");
    r.gear();
    r.act("Flaps").target = 0;
    plane.body.velocity = {360, 0, 0};
    for (int i = 0; i < 240 * 11; i++)
        r.evaluate(u, plane, cam, env, dyn::step);
    check(r.amount(r.gearName) == 1 && r.sweep > 47.9, "gear retraction and sweep");
    check(span(plane)>8 && span(plane)<12,"tips follow wing sweep");
    for (auto &section : r.sections)
        if (section.name == "Left Wing" || section.name == "Right Wing")
            check(abs(section.value) > 47 && section.visualScale == -1, "wing section");
    // Keep ground speed fixed. A tailwind should reduce automatic sweep.
    env.wind={60,0,0};
    for(int i=0;i<240*5;i++)r.evaluate(u,plane,cam,env,dyn::step);
    double mach=300/sqrt(401.87*env.atmosphere().temperature);
    check(abs(r.sweep-r.scheduledSweep(mach,0))<.01,"air-relative sweep in tailwind");
    env.wind={};
    r.gear();
    r.act("Flaps").target = 1;
    for (int i = 0; i < 240 * 11; i++)
        r.evaluate(u, plane, cam, env, dyn::step);
    check(r.amount(r.gearName) == 0 && r.sweep < .1, "gear extension and flap sweep interlock");
    check(abs(span(plane)-span(v))<.05,"tips return with wings");
    cfg.location = placeIndex("slc");
    Scene air;
    air.init(cfg, world, actor);
    auto &driver=*air.driver();
    auto &clean=*driver.rig;
    check(driver.vehicle.spec.polarFiles.size()==4, "airfoil file count");
    auto &panels=driver.vehicle.spec.panels;
    check(count_if(panels.begin(),panels.end(),[](auto &p){return bool(p.polar);})==9 &&
          panels[0].polar==panels[1].polar && panels[0].polar->size()==721, "shared 900 polar");
    auto lift=[&](double sweep,double flap){
        Vehicle trial(driver.vehicle.spec);
        trial.body.velocity={100,0,-10};
        trial.sweepDegrees=sweep;
        trial.applyForces(dyn::Controls{.flaps=flap},env);
        return trial.body.force.z;
    };
    check(lift(0,1)>lift(0,0) && lift(0,0)>lift(48,0), "sweep and high-lift forces");
    auto &flight=driver.vehicle;
    auto start=flight.body.position;
    auto vel=flight.body.velocity;
    for (int i=0;i<1200;i++)
    {
        auto ctl=clean.evaluate(driver.u,flight,driver.origin,driver.environment(),dyn::step);
        flight.tick(ctl,driver.environment(),[](dyn::V){return dyn::Ground{-10000};});
    }
    cout<<"Air start height change "<<flight.body.position.z-start.z<<" velocity error "
        <<(flight.body.velocity-vel).length()<<endl;
    check(abs(flight.body.position.z-start.z)<5 && (flight.body.velocity-vel).length()<3,"airborne trim");
    check(!clean.parking && clean.amount(clean.gearName) == 1 && clean.amount("Canopy") == 0 &&
              clean.amount("Ladder Door") == 0,
          "airborne profile");
    return 0;
}
} // namespace pilot
