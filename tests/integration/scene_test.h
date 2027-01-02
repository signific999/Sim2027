#pragma once
#include "src/world/scene.h"
namespace pilot
{
inline int testScene()
{
    auto check = [](bool ok, const char *what) {
        if (!ok)
            throw runtime_error(what);
    };
    Actor actor, second;
    actor.load("actors/Actor1.XML");
    second.load("actors/Actor2.XML");
    check(actor.mapped[0][0]=="k191" && actor.mapped[1][0]=="mod1:k191" &&
          actor.mapped[2][0]=="mod3:k81" && actor.mapped[3][0]=="mod3:k80","Actor1 mapped commands");
    check(second.mapped[1][0]=="mod1:k191" && second.mapped[2][0].empty(),"Actor2 separate shortcuts");
    array<double,input::Count> mapped{};
    mapped[input::RecordToggle]=mapped[input::AddWorldEntry]=1;
    Actions pulse;
    actor.mappedActions(pulse,mapped);
    check(pulse.has("ToggleRecording") && pulse.has("AddWorldEntry"),"Actor command first press");
    pulse={};actor.mappedActions(pulse,mapped);
    check(pulse.fired.empty(),"Held actor command repeated");
    actor.mappedActions(pulse,{});
    check(abs(actor.height - 5.33 * .3048) < 1e-6, "standing eye height");
    Actor::Keys keys{};
    keys[VK_TAB] = true;
    check(actor.evaluate(keys, "Normal", .02, false).has("EnterExitVehicle") &&
              !second.evaluate(keys, "Normal", .02, false).has("EnterExitVehicle"),
          "plain Tab belongs to Actor1");
    actor.evaluate({}, "Normal", .02, false);
    second.evaluate({}, "Normal", .02, false);
    keys[VK_SHIFT] = true;
    check(!actor.evaluate(keys, "Normal", .02, false).has("EnterExitVehicle") &&
              second.evaluate(keys, "Normal", .02, false).has("EnterExitVehicle") && second.boardingKey == "Shift+Tab",
          "shifted Tab belongs to Actor2");
    keys = {};
    keys[VK_ADD] = true;
    auto action = actor.evaluate(keys, "Follow", .02, false);
    check(action.has("ViewExternalCloser") && !action.has("ViewZoomIn"), "mode overrides Any");
    keys = {};
    keys[VK_F10] = true;
    check(actor.evaluate(keys, "Normal", .02, true).has("RecenterVRHMD") &&
              !second.evaluate(keys, "Normal", .02, true).has("RecenterVRHMD"),
          "profile override");
    keys = {};
    keys[VK_UP] = true;
    keys[VK_SHIFT] = true;
    check(second.evaluate(keys, "Normal", .02, false).has("ActorWalkForward"), "Actor2 shifted walking");
    keys = {};
    keys[VK_CONTROL] = keys['W'] = true;
    auto adjust = actor.evaluate(keys, "Normal", .05, true);
    check(adjust.consumed['W'] && adjust.adjustment.z < 0, "VR seat adjustment priority");
    keys = {};
    keys[VK_SHIFT] = keys[VK_CONTROL] = keys[VK_F6] = true;
    check(abs(actor.evaluate(keys, "Normal", .05, false).hours - .05) < .00001, "actor time rate");
    input::selectActor("Actor2.XML");
    auto profile = input::profile();
    input::selectActor("Actor1.XML");
    check(profile != input::profile(), "independent profiles");
    World w;
    Camera camera;
    Launch cfg;
    Scene scene;
    cfg.selectScenario("F14BRange.xml");
    scene.init(cfg,w,actor);
    {
        auto &seats=*scene.driver()->rig;
        check(seats.views.size()>1,"Seat cycle fixture");
        Actions next,previous;
        next.fired.insert("NextOperator");
        previous.fired.insert("PreviousOperator");
        scene.update(previous,.02,w,camera,false,0,0);
        check(seats.view==seats.views.size()-1,"Reverse seat wrap");
        scene.update(next,.02,w,camera,false,0,0);
        check(seats.view==0 && scene.mode=="Normal","Forward seat wrap");
    }
    cfg.selectScenario("SaltLake.xml");
    scene.init(cfg, w, actor);
    auto frame = [&](int key, double dt = .05) {
        keys = {};
        if (key)
            keys[key] = true;
        scene.update(actor.evaluate(keys, scene.mode, dt, false), dt, w, camera, false, 0, 0);
    };
    check(scene.driver()->type == "F15D", "scenario start");
    check(!scene.clearOfHulls(scene.driver()->origin) && scene.clearOfHulls(scene.door(*scene.driver(), 1)),
          "hull and boarding clearance");
    frame(VK_F1);
    check(scene.mode == "Normal", "cockpit mode");
    scene.update({},.02,w,camera,false,.08,.08);
    check(scene.azimuth>0&&scene.azimuth<.08&&scene.elevation<.28,"cockpit mouse reversal and acceleration");
    double first=scene.azimuth;
    scene.update({},.02,w,camera,false,0,0);
    check(scene.azimuth>first,"cockpit inertia");
    Actions forwardHat;forwardHat.hatY=1;
    scene.update(forwardHat,.02,w,camera,false,0,0);
    check(abs(scene.azimuth)>.001,"inertial recenter");
    for(int n=0;n<25;n++)frame(0);
    check(!scene.azimuth&&scene.elevation==.28,"cockpit center and stop");
    forwardHat.hatY=-1;
    scene.update(forwardHat,.04,w,camera,false,0,0);
    check(scene.elevation>.28,"hat down looks up");
    scene.centerLook();
    for (int view : {VK_F2, VK_F3})
    {
        frame(view);
        double start = scene.azimuth, height = scene.elevation;
        frame(VK_RIGHT);
        check(scene.azimuth < start, "orbit right arrow");
        frame(VK_LEFT);
        check(abs(scene.azimuth - start) < 1e-8, "orbit left arrow");
        keys = {};
        keys[256] = true;
        scene.update(actor.evaluate(keys, scene.mode, .02, false, -1, 0), .02, w, camera, false, 0, 0);
        check(scene.azimuth > start, "orbit left POV");
        scene.update(actor.evaluate(keys, scene.mode, .02, false, 1, 0), .02, w, camera, false, 0, 0);
        check(abs(scene.azimuth - start) < 1e-8, "orbit right POV");
        scene.update({}, .02, w, camera, false, .04, .04);
        check(scene.elevation > height && scene.azimuth > start, "orbit mouse drag");
    }
    frame(0);
    frame(VK_F3);
    check(scene.mode == "External", "external mode");
    double externalYaw=scene.azimuth;
    scene.azimuth=.75;scene.distanceScale=.71;
    frame(VK_F2);
    scene.azimuth=-.65;scene.distanceScale=.84;
    frame(VK_F4);
    check(scene.zoom==1 && scene.distanceScale==1,"first F4 from orbit uses normal optics");
    auto anchor=scene.fixed;
    frame(VK_F1);
    camera.alt+=10;
    frame(VK_F4);
    check(scene.fixed.alt==anchor.alt,"F1 preserves F4 location");
    scene.zoom=3;
    frame(VK_F3);
    check(scene.azimuth==.75&&scene.distanceScale==.71,"F3 recall");
    frame(VK_F2);
    check(scene.azimuth==-.65&&scene.distanceScale==.84,"F2 recall");
    frame(VK_F4);
    check(scene.zoom==3&&scene.fixed.alt==camera.alt&&scene.fixed.lon==camera.lon,"F2 replaces F4 location");
    frame(VK_F3);
    scene.azimuth=externalYaw;scene.distanceScale=1;
    input::wheel = -20;
    frame(0);
    check(scene.distanceScale > 8, "long external range");
    input::wheel = 60;
    frame(0);
    check(scene.distanceScale < .55, "closer external view");
    frame(VK_F4);
    check(scene.zoom == 256, "fixed camera magnification");
    frame(VK_F1);
    check(scene.zoom == 8, "normal magnification");
    input::wheel = -30;
    frame(0);
    check(scene.zoom < .5, "wide angle");
    input::wheel = 0;
    frame(VK_F3);
    frame(VK_TAB);
    check(!scene.driver(), "exit");
    frame(VK_F4);
    check(delta(scene.fixed,scene.walker).length()>1,"initial walking observer has clearance");
    frame(VK_F1);
    for(int key:{VK_F2,VK_F3}){
        frame(key);
        check(scene.mode==(key==VK_F2?"Follow":"External"),"walking external mode");
        double yaw=scene.azimuth;
        input::wheel=1;
        scene.update({},.02,w,camera,false,.08,.08);
        input::wheel=0;
        scene.positionOrbit(camera,w);
        check(scene.azimuth>yaw && scene.distanceScale<1 && delta(camera,scene.walker).length()>1,"walking pan and zoom");
        frame(VK_F4);
        check(scene.mode=="Fixed" && scene.fixed.alt==camera.alt,"walking fixed");
        frame(VK_F1);
        check(scene.mode=="Normal" && scene.viewed<0,"walking first person");
    }
    auto jet = scene.units.back().sim->origin;
    for (int i = 0; i < 135; i++)
        frame(VK_UP);
    check(delta(jet, scene.units.back().sim->origin).length() > 100, "unoccupied aircraft");
    check(abs(scene.walker.alt - w.ground(scene.walker.lon, scene.walker.lat) - actor.height) < .001,
          "walking terrain");
    cout << "Walked to " << scene.status(w) << endl;
    frame(VK_TAB);
    check(scene.driver() && scene.driver()->type == "Roadster", "board second vehicle");
    frame(VK_TAB);
    check(scene.driver(), "held key debounce");
    scene.driver()->vehicle.body.velocity = {18, 0, 0};
    frame(0);
    frame(VK_TAB);
    check(scene.driver(), "moving vehicle exit rejected");
    cfg.selectScenario("Walk.xml");
    scene.init(cfg, w, second);
    check(!scene.driver() && scene.units.size() == 3, "on foot start");
    cfg.selectScenario("Apron.xml");
    scene.init(cfg, w, actor);
    GPU draws;
    auto &area = scene.areas.at(0);
    auto checkBand = [&](double height, size_t shapes, size_t lamps) {
        auto observer = area.center;
        observer.alt += height;
        draws.parts.clear();
        draws.lights.clear();
        area.append(observer, draws, 1);
        check(draws.parts.size() == shapes && draws.lights.size() == lamps, "area LOD and lights");
    };
    checkBand(10, 5, 3);
    checkBand(850, 2, 1);
    checkBand(4500, 0, 0);
    cfg.selectScenario("LunarOrbit.xml");
    World moon(Body::Moon);
    scene.init(cfg, moon, actor);
    check(scene.driver()->vehicle.body.velocity.length() > 1600 && scene.driver()->origin.alt == 100000,
          "spaceborne start");
    return 0;
}
} // namespace pilot
