using Lamp = fleet::Rig::AircraftLight;
using Bank = fleet::Rig::AircraftLighting;
auto target = gpu.make({D3D12_RESOURCE_DIMENSION_TEXTURE2D, 0, 1920, 1080, 1, 1, gpu.format,
                        {1, 0}, D3D12_TEXTURE_LAYOUT_UNKNOWN, D3D12_RESOURCE_FLAG_ALLOW_RENDER_TARGET},
                       D3D12_RESOURCE_STATE_COMMON);
filesystem::create_directories("build/fighter-lights");
for (string aircraft : {"F14B", "F15D", "F16"})
{
    Camera entry;
    entry.enter(placeIndex("runway"), world, 0);
    fleet::Session jet(aircraft, entry, world);
    auto &rig = *jet.rig;
    auto &bank = rig.exteriorLights;
    auto require = [&](bool pass, string message) {
        if (!pass) throw runtime_error(aircraft + " exterior lighting: " + message);
    };
    auto countLamps = [&](Lamp::Role role, double speed = 0.) {
        return count_if(bank.lights.begin(), bank.lights.end(), [&](const auto &f) {
            return f.role == role && rig.lightEnabled(f, speed, true);
        });
    };
    require(bank.gearActuator >= 0 && bank.hasTaxi, "missing ground lighting");
    for (const auto &f : bank.lights) {
        if (f.strip) require(!f.aperture && !f.lens, "strip converted to point");
        else {
            require(f.aperture>0 && f.circuit<0, "missing aircraft optics");
            if (f.lens) require(abs(f.lensU.length()*2-f.aperture)<1e-7 &&
                abs(f.lensV.length()*2-f.aperture)<1e-7 && abs(f.lensU.dot(f.lensN))<1e-7,
                "invalid diffuser basis");
        }
    }
    require(countLamps(Lamp::Formation)==0,"formation should start dark");
    bank.formation=true;
    require(countLamps(Lamp::Formation)==count_if(bank.lights.begin(),bank.lights.end(),
        [](const auto &f){return f.role==Lamp::Formation;}),"formation toggle");
    bank.formation=false;
    auto &gear = rig.actuators.at(bank.gearActuator);
    require(countLamps(Lamp::Taxi) == 1 && !countLamps(Lamp::Landing), "taxi interlock");
    require(countLamps(bank.hasLanding ? Lamp::Landing : Lamp::Taxi, 70) == 1, "automatic beam");
    bank.master = false;
    require(!countLamps(Lamp::Position) && !countLamps(Lamp::Taxi), "master");
    bank.master = true;
    double savedGear = gear.value;
    gear.value = (gear.shut + gear.open) / 2;
    require(!countLamps(Lamp::Taxi) && !countLamps(Lamp::Landing, 70), "gear in transit");
    gear.value = gear.open;
    require(!countLamps(Lamp::Taxi) && !countLamps(Lamp::Landing, 70), "gear up");
    if (rig.sweepRate > 0)
    {
        double savedSweep = rig.sweep;
        rig.sweep = 5;
        require(countLamps(Lamp::Position) == 3, "wingtip limit");
        rig.sweep = 5.01;
        require(countLamps(Lamp::Position) == 5, "glove transfer");
        rig.sweep = savedSweep;
    }
    gear.value = savedGear;
    for (auto &f : bank.lights) if (f.role == Lamp::Approach)
    {
        auto &value = rig.sections.at(f.section).value;
        auto saved = value;
        for (double angle : {.2, .35, .45})
        {
            value = angle;
            require(countLamps(Lamp::Approach) == 1, "approach index selection");
        }
        value = saved;
        break;
    }
    rig.cockpit = false;
    auto capture = [&](string view, double hour, double orbit, double elevation, double phase) {
        jet.origin.hour = hour;
        jet.orbit = orbit;
        jet.elevation = elevation;
        jet.zoom = .77;
        rig.time = phase;
        jet.draw(camera, gpu, world, false);
        require(!gpu.opticalSources.empty(), "missing independent glare");
        if (view=="front") {
            require(any_of(gpu.opticalSources.begin(),gpu.opticalSources.end(),[](const auto &s) {
                return s.color.z>0 && s.x.w>0 && s.color.w==6500;
            }), "no resolved lens handoff");
            require(any_of(bank.lights.begin(),bank.lights.end(),[](const auto &f){
                return f.coverSlot>=0;
            }), "missing mesh bindings");
        }
        for (const auto &f:bank.lights) if (f.coverSlot>=0) {
            int bit=2<<(6+2*f.coverSlot);
            bool enabled=rig.lightEnabled(f,0,true);
            bool matches=f.node>=0 ? ((rig.nodes.at(f.node).coverLevels & bit)!=0)==enabled :
                any_of(gpu.meshes.begin(),gpu.meshes.end(),[&](const auto &m){
                    if (((int(m.transform.y.w) & bit)!=0)!=enabled) return false;
                    return any_of(rig.batches.begin(),rig.batches.end(),[&](const auto &b){
                        return b.node==-1 && b.first==m.first && b.count==m.count;
                    });
                });
            require(!f.lens && matches,"cover pulse mismatch");
        }
        camera.viewZoom = 1.27;
        auto frame = camera.frame(world, 16.f/9, 2);
        gpu.render(target.Get(), frame);
        dump(gpu, target, "build/fighter-lights/" + aircraft + "-" + view + ".rgba");
        cout << aircraft << " " << view << " sun " << frame.sun.y << " sprites " << gpu.sprites.size()
             << " spots " << gpu.lights.size() << endl;
    };
    capture("day", 19, 2.23, .28, .04);
    capture("dusk", 11.8, -2.2, .23, .04);
    capture("taxi", 7, 2.23, .28, .04);
    capture("dim", 7, 2.23, .28, .5);
    require(!countLamps(Lamp::AntiCollision), "dark part of flash");
    bank.beam = bank.hasLanding ? Bank::LandingOnly : Bank::TaxiOnly;
    capture("front", 7, 3.11, .01, .04);
    require(countLamps(Lamp::AntiCollision) > 0, "lit part of flash");
    require(any_of(gpu.lights.begin(), gpu.lights.end(), [](const auto &l) {
        return l.positionRange.w > 40 && l.directionCone.y < -.01 && l.directionCone.y > -.55;
    }), "deployed beam does not aim down the runway");
    // Sight below the nose to inspect gear-mounted lenses without nose occlusion.
    capture("low", 7, 3.11, -.045, .04);
    bank.formation=true;
    capture("formation", 7, 2.23, .28, .04);
    bank.formation=false;
    capture("rear", 7, -.67, .36, .04);
    bank.refuel = true;
    if (!bank.refuelActuators.empty())
    {
        require(!countLamps(Lamp::Refuel), "probe stowed");
        for (int id : bank.refuelActuators)
        {
            auto &a = rig.actuators.at(id);
            a.command("ActuatorToggleTrigger");
            a.value = a.target;
        }
        rig.evaluate(jet.u, jet.vehicle, jet.origin, jet.environment(), 0);
        require(countLamps(Lamp::Refuel) == 1, "probe extended");
    }
    capture("refuel", 7, -2.02, .8, .04);
    // Wingtip lights follow local deformation, then extinguish independently.
    if(rig.damageProfile.surfaces.empty())continue; // older exterior-light fixtures
    rig.sweep=0;
    gear.value=gear.open;
    int wings=0;
    for(auto &part:rig.damageProfile.surfaces)if(part.cap>=0){
        ++wings;
        auto &wing=rig.nodes.at(part.node);
        auto lamp=find_if(bank.lights.begin(),bank.lights.end(),[&](auto &f){
            return f.role==Lamp::Position&&f.node==part.node&&rig.lightEnabled(f,0,true);
        });
        require(lamp!=bank.lights.end(),"missing wingtip binding");
        wing.flex={.15,-.15*wing.pivot.y};
        jet.draw(camera,gpu,world,false);
        auto point=lamp->at;
        point.z+=wing.flex.height(point.y);
        auto at=wing.pose.apply(point);
        require(any_of(gpu.opticalSources.begin(),gpu.opticalSources.end(),[&](const auto &s){
            return abs(s.origin.x-at.x)<.001&&abs(s.origin.y-at.z)<.001&&abs(s.origin.z-at.y)<.001;
        }),"wingtip glare displaced from flexed lens");
        wing.separated=true;
        require(!rig.lightEnabled(*lamp,0,true),"detached wingtip still powered");
        wing.separated=false;
        wing.flex={};
    }
    require(wings==2,"missing wingtip pair");
}
return 0;
