#pragma once
#include "src/world/world.h"
#include "src/xr/xr.h"
// These checks exercise the same frame construction as the runtime without an HMD.
int verifyTransforms(World &world)
{
    auto require = [](bool ok, const char *name) {
        if (!ok)
            throw runtime_error(name);
    };
    Camera c;
    c.lat = 89.99;
    c.lon = 0;
    c.yaw = 0;
    c.translate(0, 3000);
    require(c.lat < 89.99 && c.lat > 89.97 && abs(abs(c.lon) - 180) < 1e-8 && cos(c.yaw) < -.999, "north pole");
    c.lat = -89.99;
    c.lon = 0;
    c.yaw = 0;
    c.translate(0, -3000);
    require(c.lat > -89.99 && c.lat < -89.97 && abs(abs(c.lon) - 180) < 1e-8 && cos(c.yaw) < -.999, "south pole");
    c.lat = 0;
    c.lon = 179.999;
    c.yaw = 0;
    c.translate(400, 0);
    require(c.lon < -179.99 && abs(c.lat) < 1e-12, "eastward longitude wrap");
    c.translate(-400, 0);
    require(abs(c.lon - 179.999) < 1e-9, "round trip");
    c = Camera{};
    c.alt = 0;
    Frame f = c.frame(world, 1, 0, true);
    require(abs(f.geo.w - 2) < .001, "terrain clearance");
    require(f.sun.y > .9, "June daylight");
    c.hour += 12;
    require(c.frame(world, 1, 0).sun.y < 0, "night");
    for (auto b : f.bodies)
        require(abs(b.x * b.x + b.y * b.y + b.z * b.z - 1) < .0001 && b.w > 0, "celestial direction");
    for(int j=0;j<3;j++){
        auto at=[&](int n){auto v=f.solar[5*j+n];return dyn::V{v.x,v.y,v.z};};
        // East/up/north is left-handed.
        require(abs(at(1).cross(at(2)).dot(at(3))+1)<.0001,"planet basis");
    }
    require(f.solar[5].w>.0038 && f.solar[5].w<.0053,"lunar angular radius");
    XrView eye{XR_TYPE_VIEW};
    eye.pose.orientation.w = 1;
    eye.fov = {-.82f, .71f, .91f, -.76f};
    eye.pose.position.x = -.032f;
    auto left = XR::eyeFrame(f, eye);
    eye.pose.position.x = .032f;
    auto right = XR::eyeFrame(f, eye);
    require(abs(hypot(left.right.w - right.right.w, left.forward.w - right.forward.w) - .064) < 1e-6, "eye spacing");
    require(abs(left.frustum.x - tan(-.82f)) < 1e-6 && left.frustum.z < 0 && left.frustum.w > 0,
            "asymmetric projection");
    require(abs(left.forward.x - f.forward.x) < 1e-6 && abs(left.forward.z - f.forward.z) < 1e-6, "neutral head pose");
    eye.pose.orientation = {0, .70710678f, 0, .70710678f};
    auto turned = XR::eyeFrame(f, eye);
    require(abs(turned.forward.x + f.right.x) < 1e-5 && abs(turned.forward.z + f.right.z) < 1e-5, "head yaw");
    Camera mounted;
    mounted.mounted = true;
    auto xyz = [](XMFLOAT4 v) { return dyn::V{v.x, v.y, v.z}; };
    auto offset = [](Frame v) { return dyn::V{v.right.w, v.up.w, v.forward.w}; };
    XrPosef seat{{.5f, .5f, .5f, .5f}, {.2f, 1.25f, -.4f}};
    for (double bank : {-90., 0., 89.9, 90., 180.})
    {
        mounted.mount =
            dyn::Q::rotation(dyn::Z * .7) * dyn::Q::rotation(dyn::Y * (-.35)) * dyn::Q::rotation(dyn::X * (bank * rad));
        auto base = mounted.frame(world, 1, 0, true);
        // This seated orientation rotates the headset's right vector onto local +Y.
        eye.pose = seat;
        eye.pose.position.y -= .032f;
        auto l = XR::eyeFrame(base, eye, seat);
        eye.pose.position.y += .064f;
        auto r = XR::eyeFrame(base, eye, seat);
        require((xyz(l.right) - xyz(base.right)).length() < 1e-5 && (xyz(l.up) - xyz(base.up)).length() < 1e-5 &&
                    (xyz(l.forward) - xyz(base.forward)).length() < 1e-5,
                "banked cockpit recenter");
        require((offset(l) + offset(r)).length() < 1e-5 &&
                    (offset(r) - offset(l) - xyz(base.right) * .064).length() < 1e-5,
                "banked stereo baseline");
        eye.pose = {{0, .70710678f, 0, .70710678f}, {0, .15f, 0}};
        auto look = XR::eyeFrame(base, eye);
        require((xyz(look.forward) + xyz(base.right)).length() < 1e-5 &&
                    (offset(look) - xyz(base.up) * .15).length() < 1e-5,
                "cockpit-relative look and lean");
    }
    XR xr;
    xr.requestRecenter(true);
    require(xr.recenterPending, "recenter press");
    xr.recenterPending = false;
    xr.requestRecenter(true);
    require(!xr.recenterPending, "holding recenter must not freeze tracking");
    xr.requestRecenter(false);
    xr.requestRecenter(true);
    require(xr.recenterPending, "repeat recenter");
    auto airport = world.contact(-111.977, 40.788);
    require(airport.quality == Contact::Regional && airport.eastSpacing < 10 && airport.northSpacing < 11 &&
                airport.normal.y > .98,
            "airport contact");
    auto peak = world.contact(-111.677, 40.58);
    auto n = peak.normal;
    require(abs(n.x * n.x + n.y * n.y + n.z * n.z - 1) < 1e-5 && n.y > 0, "Wasatch normal");
    require(world.contact(0, 0).quality == Contact::Fallback, "missing detail");
    require(isfinite(world.contact(180, 90).normal.x), "polar contact");
    world.patch = Patch::load(43200, 21600);
    require(world.contact(0, 0).quality == Contact::Global, "resident detail");
    short raster[] = {1, 2, 3, 4};
    require(sample(raster, 2, 2, .5, .5) == 2.5 && sample(raster, 2, 2, 0, 0, true) == 1.5, "bilinear interpolation");
    return 0;
}

inline int verifySessions()
{
    {
        const auto defaults=surface_detail::load("build/absent-surface-profiles.txt");
        static_assert(size(bodyNames)==tuple_size_v<surface_detail::Profiles>);
        if (defaults[int(Body::Earth)].flora!=1 || defaults[int(Body::Moon)].material!=1 ||
            defaults[int(Body::Mars)].material!=2 || defaults[int(Body::Europa)].material!=4 ||
            defaults[int(Body::Jupiter)].material!=0)
            throw runtime_error("Missing-file surface defaults");
        istringstream fixture("# sparse override\n\n 2 5 3 0.75 1.25 -4 7 # alien crystal grove\n");
        const auto profiles=surface_detail::read(fixture);
        auto p=profiles[int(Body::Mars)];
        if (p.material!=5 || p.flora!=3 || p.size!=1.25f || p.abundance!=.75f ||
            p.windEast!=-4 || p.windNorth!=7 || profiles[int(Body::Moon)].material!=1)
            throw runtime_error("Sparse surface population override");
        for (auto invalid : {"2 5 3 1 1 0 0", "19 1 0 1 1 0 0", "5 1 0 1 1 0 0", "0 1 0 1 1 0 0",
                             "1 11 0 1 1 0 0", "1 1 4 1 1 0 0", "1 1 1 1 1 0 0", "7 4 3 1 1 0 0",
                             "1 1 0 -1 1 0 0", "1 1 0 1 0 0 0", "1 1 0 1 1 0 101", "1 1 0 1 nan 0 0",
                             "1 1 0 1 1", "1 1 0 1 1 0 0 extra"}) {
            istringstream bad(string("2 2 0 1 1 0 0\n# comment\n")+invalid);
            try { surface_detail::read(bad); }
            catch (const runtime_error &e) {
                if (string(e.what()).find("row 3")==string::npos) throw;
                continue;
            }
            throw runtime_error(string("Invalid surface population accepted: ")+invalid);
        }
    }
    {
        using Panel=launcher::Panel;
        auto dir=filesystem::path("build/graphics-check")/to_string(chrono::steady_clock::now().time_since_epoch().count());
        if(!filesystem::create_directories(dir))throw runtime_error("Graphics test folder");
        auto seed=dir/"initial-graphics.txt";
        ofstream(seed)<<"2\nEARTH1 3 1\n";
        for(bool vr:{false,true}){
            Launch c;
            Panel::initialGraphics(c,vr,dir,seed);
            auto expected=Panel::profilesGfx[vr?1:2];
            expected[17]=3;
            if(Panel::graphicsValues(c)!=expected)throw runtime_error("Installer graphics selection");
        }
        Launch saved;
        Panel::applyGraphics(saved,Panel::profilesGfx[0]);
        saved.saveDensity(dir);
        Launch restored;
        Panel::initialGraphics(restored,true,dir,seed);
        if(Panel::graphicsValues(restored)!=Panel::profilesGfx[0])throw runtime_error("Personal graphics override");
        ofstream(seed)<<"1\n";
        if(Panel::recommended(true,seed)!=Panel::profilesGfx[1])throw runtime_error("Legacy graphics seed");
        ofstream(seed)<<"2\nEARTH1 9 -1\n";
        if(Panel::recommended(true,seed)!=Panel::profilesGfx[2])throw runtime_error("Malformed graphics extension");
        filesystem::remove(dir/"scenery.txt");
        filesystem::remove(seed);
        filesystem::remove(dir);
    }
    Launch launch;
    const int winter[] = {19, 19, 11, 3, 19, 19, 19, 12, 12, 12, 12, 12, 12, 19, 19, 20};
    const int summer[] = {18, 18, 10, 3, 18, 18, 18, 12, 12, 12, 12, 12, 12, 18, 18, 19};
    static_assert(size(winter) == size(summer));
    for (int i = 0; i < int(size(places)); ++i)
    {
        launch.selectLocation(i);
        launch.start = {2026, 1, 0, 15, 12, 0, 0, 0};
        const auto &place=places[i];
        bool utah=place.body==Body::Earth && place.lat>37 && place.lat<42 && place.lon> -114.1 && place.lon< -109;
        bool centralEurope=string_view(place.zoneId)=="W. Europe Standard Time";
        int pacificNoon=string_view(places[i].id)=="midway" ? 23 : 22;
        if (launch.utc().wHour != (place.body!=Body::Earth ? 12 : i<size(winter) ? winter[i] : utah ? 19 : centralEurope ? 11 : pacificNoon))
            throw runtime_error(string("winter time zone mismatch at ")+place.id);
        launch.start.wMonth = 7;
        if (launch.utc().wHour != (place.body!=Body::Earth ? 12 : i<size(summer) ? summer[i] : utah ? 18 : centralEurope ? 10 : pacificNoon))
            throw runtime_error(string("summer time zone mismatch at ")+place.id);
    }
    char program[] = "sim", density[] = "--density", dense[] = "3";
    {
        Launch air;
        auto &w=air.weather;
        auto rh=[&](double alt,double cover){return w.relativeHumidity(alt,3000,5000,cover);};
        if(w.condensation!=1 || !(rh(4000,1)>rh(1000,1) && rh(1000,1)>rh(1000,0) &&
           rh(9000,1)<rh(1000,1)))throw runtime_error("Condensation humidity profile");
        w.presetAir(3);
        if(w.relativeHumidity(1500,3000,5000,0,10)<.98 || rh(1500,0)>.5)
            throw runtime_error("Condensation fog height");
        w.mode=2;
        if(rh(4000,0)!=rh(4000,1))throw runtime_error("Natural moisture depends on manual cover");
        char humidity[]="--humidity", dry[]="0", wet[]="1", control[]="--condensation";
        char force[]="force", off[]="off", automatic[]="auto", tooWet[]="1.01", invalid[]="always";
        char *dryRun[]={program,humidity,dry,control,force};
        air.arguments(5,dryRun);
        if(rh(4000,1)!=0 || w.condensation!=2)throw runtime_error("Force must preserve dry weather");
        char *wetRun[]={program,humidity,wet,control,off};
        air.arguments(5,wetRun);
        if(rh(9000,0)!=1 || w.condensation!=0)throw runtime_error("Condensation off");
        char *reset[]={program,control,automatic};
        air.arguments(3,reset);
        if(w.condensation!=1)throw runtime_error("Automatic condensation");
        char *badHumidity[]={program,humidity,tooWet}, *badMode[]={program,control,invalid};
        for(auto bad:{badHumidity,badMode}){
            try {air.arguments(3,bad);}
            catch(const runtime_error &){continue;}
            throw runtime_error("Invalid condensation option accepted");
        }
    }
    {
        Launch grove;
        char profile[]="--surface-profile", path[]="scenarios/CrystalGrove.txt";
        char detail[]="--surface-detail", level[]="2", entry[]="--entry", site[]="jezbed";
        char *args[]={program,entry,site,profile,path,detail,level,density,dense};
        grove.arguments(9,args);
        const auto populations=surface_detail::load(grove.surfaceProfile);
        auto p=populations[int(places[grove.location].body)];
        if (grove.location!=placeIndex(site) || grove.surfaceDetail!=2 ||
            grove.density!=array<int,3>{3,3,3} || p.flora!=3 || p.material!=5 ||
            p.abundance!=.85f || p.size!=1.15f || p.windEast!=-4 || p.windNorth!=7)
            throw runtime_error("Crystal Grove launch profile");
        char absent[]="build/absent-surface-profiles.txt";
        char *missing[]={program,profile,absent};
        try { grove.arguments(3,missing); return 1; }
        catch (const runtime_error &) {}
    }
    char surfaceFlag[]="--surface-detail", light[]="1";
    char *sceneryArgs[] = {program, density, dense, surfaceFlag, light};
    launch.arguments(5, sceneryArgs);
    if (launch.density != array<int, 3>{3, 3, 3} || launch.surfaceDetail!=1)
        return 1;
    char ao[] = "--ao", quality[] = "2", lighting[] = "--directional", off[] = "0";
    char normals[] = "--normals";
    char *effects[] = {program, ao, quality, lighting, off, normals, off};
    launch.arguments(7, effects);
    if (launch.ao != 2 || launch.directional || launch.normals != 0)
        return 1;
    char sea[]="--sea-state", detail[]="--water-detail", storm[]="4", foam[]="--whitecaps";
    char *waterArgs[]={program,sea,storm,detail,off,foam,off};
    launch.arguments(7,waterArgs);
    if (launch.seaState!=4 || launch.waterDetail!=0 || launch.whitecaps) return 1;
    dense[0] = '4';
    char *badSurface[] = {program,surfaceFlag,dense};
    try { launch.arguments(3,badSurface); return 1; }
    catch (const runtime_error &) {}
    try
    {
        launch.arguments(3, sceneryArgs);
        return 1;
    }
    catch (const runtime_error &)
    {
    }
    char app[] = "sim", entry[] = "--entry", alps[] = "alps", zone[] = "--zone", utc[] = "UTC";
    char *args[] = {app, zone, utc, entry, alps, zone, utc};
    launch.arguments(5, args);
    if (launch.zone != launch.zoneIndex("UTC"))
        return 1;
    launch.arguments(3, args + 2);
    if (launch.zone != launch.zoneIndex("W. Europe Standard Time"))
        return 1;
    launch.arguments(5, args + 2);
    if (launch.zone != launch.zoneIndex("UTC"))
        return 1;
    if (launch.start.wHour != 12 || launch.start.wMinute != 0)
        return 1;
    for (int i = 0; i < int(launch.zones.size()); ++i)
        if (launch.zones[i].name == "Mountain Standard Time")
        {
            launch.zone = i;
            launch.start = {2026, 1, 0, 15, 12, 0, 0, 0};
            if (launch.utc().wHour != 19)
                return 1;
            launch.start.wMonth = 7;
            if (launch.utc().wHour != 18)
                return 1;
            launch.start = {2026, 3, 0, 8, 2, 30, 0, 0};
            try
            {
                launch.utc();
                return 1;
            }
            catch (const runtime_error &)
            {
            }
        }
    launch.zone = 0;
    launch.today();
    input::bindings = input::defaults();
    input::xrValues[1] = .85f;
    input::sampleActions(false);
    if (input::value[input::Forward] < .75 || input::value[input::Backward] != 0)
        return 1;
    input::xrValues.fill(0);
    auto settings = filesystem::path("build/test-controls.txt");
    input::bindings[input::Throttle][1] = "xr4";
    input::save(input::bindings, settings);
    input::bindings = {};
    input::load(settings);
    if (input::bindings[input::Throttle][1] != "xr4" || input::bindings[input::Forward][0] != "k87")
        return 1;
    input::enumerate();
    for (auto &group : input::groups)
        cout << group.name << " : " << group.controls.size() << " available sources" << endl;
    for (auto &stick : input::sticks)
        cout << stick.axes.size() << " axes, " << stick.buttons.size() << " buttons, " << stick.hats.size() << " hats"
             << endl;
    input::Joystick test;
    test.prefix = "test/";
    test.live = true;
    test.state.lX = -10000;
    test.state.rgbButtons[1] = 128;
    test.state.rgdwPOV[0] = 9000;
    input::sticks.push_back(test);
    if (input::read("test/0-", true) != 1 || input::read("test/0+", true) != 0 ||
        input::read("test/" + to_string(DIJOFS_BUTTON(1)), true) != 1 ||
        input::read("test/" + to_string(DIJOFS_POV(0)) + "p1", true) != 1)
        return 1;
    input::sticks.pop_back();
    {
        using namespace input;
        const auto original = bindings;
        auto legacyFile = filesystem::path("build/test-legacy-controls.txt");
        ofstream(legacyFile) << R"(Sim2027-v1
"Vehicle / Rudder left" "joy{pedal}/0-" ""
"Vehicle / Rudder right" "joy{pedal}/0+" ""
"Aircraft / Rudder left" "k90" "k91"
"Aircraft / Rudder right" "k88" "k89"
"Vehicle / Pitch up" "joy{pedal}/4-" ""
"Vehicle / Pitch down" "joy{pedal}/4+" ""
"Vehicle / Steer left" "joy{pedal}/8-" ""
"Vehicle / Steer right" "joy{pedal}/8+" ""
"Vehicle / Steering" "joy{pedal}/8full" ""
"Vehicle / Throttle" "joy{pedal}/12reverse" ""
)";
        bindings = defaults();
        input::load(legacyFile);
        if (bindings[Rudder][0] != "joy{pedal}/0full" || bindings[RudderLeft][0] != "k90" ||
            bindings[RudderRight][1] != "k89" || bindings[Pitch][0] != "joy{pedal}/4reverse" ||
            !bindings[SteerLeft][0].empty() || !bindings[SteerRight][0].empty() || !bindings[Steering][1].empty())
            return 1;
        auto migrated = bindings;
        input::save(bindings, legacyFile);
        bindings = {};
        input::load(legacyFile);
        if (bindings != migrated) return 1;
        bindings = {};
        for (auto &pair : input::axes) bindings[pair.axis] = migrated[pair.axis];
        bindings[Throttle] = migrated[Throttle];
        bindings[Roll][0] = "xr0-";
        sticks.emplace_back();
        auto &device = sticks.back();
        device.prefix = "joy{pedal}/";
        device.live = true;
        device.state.lRx = 10000;
        for (int sign : {-1, 0, 1})
        {
            device.state.lX = device.state.lY = 10000 * sign;
            device.state.lZ = 5000 * sign;
            xrValues[0] = float(sign);
            mapActions(true);
            if (value[RudderRight]-value[RudderLeft] != sign || value[NoseUp]-value[NoseDown] != -sign ||
                value[RollRight]-value[RollLeft] != -sign || value[Throttle] != 0 ||
                value[SteerRight]-value[SteerLeft] != .5 * sign)
                return 1;
        }
        sticks.pop_back();
        xrValues.fill(0);
        bindings = original;
        value.fill(0);
    }
    for (Body b : {Body::Earth, Body::Moon, Body::Mars})
    {
        World world(b);
        for (int i = 0; i < int(size(places)); i++)
            if (places[i].body == b)
            {
                Camera c;
                c.enter(i, world, launch.epochHours());
                auto f = c.frame(world, 1, 0);
                if (!isfinite(f.sun.y) || abs(f.geo.w - places[i].clearance) > .01 || f.patch.z != int(b) + 1)
                    return 1;
                cout << places[i].name << " at " << c.alt << " m, sun elevation component " << f.sun.y << endl;
            }
    }
    return 0;
}
