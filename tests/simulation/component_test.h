#pragma once
#include "src/vehicles/drive.h"
namespace fleet
{
inline int testProp(fs::path file){
    auto m=loadNative(file);
    auto &r=*m.native;
    Vehicle v(m.spec);
    Environment env;
    Controls u{};
    Camera origin{};
    if(!r.hasProps)throw runtime_error("No propeller");
    r.startup(true,"",&v);
    auto run=[&](double speed,double throttle,double lever,double altitude){
        env.altitude=altitude;
        v.body.velocity=X*speed;
        u.throttle=throttle;
        r.propCommand=lever;
        u.roll=u.pitch=u.yaw=.25;
        Controls result;
        for(int k=0;k<2400;k++){
            v.body.force=v.body.torque={};
            result=r.evaluate(u,v,origin,env,step);
        }
        for(auto &e:r.engines)for(auto &d:e.prop.disks)
            cout<<"speed "<<speed<<" throttle "<<throttle<<" lever "<<lever<<" rpm "<<e.rpm<<" blade "<<d.pitch
                <<" thrust "<<e.force<<" MP "<<e.prop.mp<<" fuel "<<v.fuel<<" controls "<<result.roll<<" "<<result.pitch<<" "<<result.yaw
                <<" torque "<<v.body.torque.x<<" gear "<<result.gear<<endl;
    };
    auto check=[](bool ok,const char *why){if(!ok)throw runtime_error(why);};
    auto &motor=*find_if(r.engines.begin(),r.engines.end(),[](auto &e){return !e.prop.disks.empty();});
    auto &disk=motor.prop.disks.front();
    auto xml=pilot::Element::read(file);
    for(auto &batch:r.batches)if(batch.mesh<r.bodyCount){
        auto &mesh=xml.child("MeshList").children.at(batch.mesh);
        check(abs(batch.range-.3048*legacy::attr(mesh,"ViewRange"))<.001,"mesh range in feet");
    }
    // Drive the nose and each wing into a flat runway. Check the restoring
    // moment with gear both up and down, and clearance in a normal stance.
    if(!m.spec.contacts.empty()){
        Vehicle parked(m.spec);
        parked.body.position.z=r.groundPose(parked);
        for(auto &c:m.spec.contacts)
            check(parked.body.position.z+parked.body.attitude.rotate(c.mount).z>0,"parked clearance");
        for(double gear:{0.,1.})for(V axis:{Y,X,X*(-1)}){
            Vehicle probe(m.spec);
            auto &body=probe.body;
            body.attitude=Q::rotation(axis*(axis.y?.12:.44));
            body.position.z=axis.y?1.93:2.36;
            body.L=axis*(axis.y?body.inertia.y:body.inertia.x)*.6;
            Controls cmd{};
            cmd.gear=gear;
            for(int i=0;i<36;i++)probe.tick(cmd,env,[](V){return Ground{};});
            check(probe.impactPoint.dot(axis.y?X:Y*(-axis.x))>2.5,"airframe contact location");
            check(body.L.dot(axis)<0,"airframe restoring moment");
        }
    }
    run(0,0,1,0);
    check(motor.rpm>0&&motor.rpm<motor.maxRPM,"idle");
    run(0,1,1,0);
    check(motor.force>0&&motor.rpm<1.15*motor.maxRPM,"static thrust");
    run(105,1,1,0);
    check(abs(motor.prop.mp-motor.prop.rated)<.1&&motor.force>0,"rated boost");
    run(105,.65,.5,0);
    check(abs(motor.rpm-lerp(disk.minRPM,motor.maxRPM,.5))<100,"governed cruise");
    run(105,1,1,10000);
    check(motor.prop.mp<motor.prop.rated,"boost lapse");
    run(105,0,1,0);
    check(motor.force<0,"windmill drag");
    check(v.fuel>0&&v.fuel<m.spec.fuel,"fuel consumption");
    check(v.body.force.x<0&&v.body.torque.length()>0,"hub forces");

    env.altitude=1500;
    v=Vehicle(m.spec);
    u={};
    r.startup(false,"",&v);
    double speed=sqrt(2*v.body.mass*env.gravity/(air(env.planet,env.altitude).density*m.spec.area*m.spec.aero.zeroLift));
    v.body.velocity=X*speed;
    u.throttle=r.trimProps(v,origin,env);
    for(int k=0;k<2400;k++){
        auto c=r.evaluate(u,v,origin,env,step);
        check(c.gear==0,"airborne gear");
        v.tick(c,env,[](V){return Ground{-1500};});
    }
    cout<<"trim throttle "<<u.throttle<<" speed "<<speed<<" -> "<<v.body.velocity.x<<" height change "<<v.body.position.z
        <<" bank sine "<<v.body.attitude.rotate(Y).z<<endl;
    check(abs(v.body.position.z)<5&&abs(v.body.velocity.x-speed)<3&&abs(v.body.attitude.rotate(Y).z)<.1,"level flight");
    v=Vehicle(m.spec);
    r=*loadNative(file).native;
    r.startup(true,"",&v);
    env.altitude=0;
    v.body.position.z=r.groundPose(v);
    u={};
    for(int k=0;k<10800;k++){
        u.throttle=clamp((k-720)/720.,0.,1.);
        auto &b=v.body;
        auto q=b.attitude;
        V rate=q.inverse().rotate(b.omega(q,b.L));
        double speed=b.velocity.length();
        double target=speed>65?.125:.04;
        u.pitch=clamp(2*(target-q.rotate(X).z)+.6*rate.y,-.7,.7);
        u.roll=clamp(-3*q.rotate(Y).z-.6*rate.x,-1.,1.);
        u.yaw=clamp(-2*q.rotate(X).y-1.2*rate.z,-1.,1.);
        auto c=r.evaluate(u,v,origin,env,step);
        check(c.gear==1&&v.body.position.z>0,"ground start");
        v.tick(c,env,[](V){return Ground{};});
        if(k%1200==1199)cout<<"runway "<<(k+1)/240<<"s speed "<<v.body.velocity.x<<" height "<<v.body.position.z<<" pitch sine "<<v.body.attitude.rotate(X).z<<" bank sine "<<v.body.attitude.rotate(Y).z<<" heading sine "<<q.rotate(X).y<<" lateral "<<b.velocity.y<<endl;
    }
    check(v.body.position.z>5,"takeoff");
    if(r.profiles.count("Engine Off")){
        auto cold=loadNative(file);
        auto &rig=*cold.native;
        Vehicle parked(cold.spec);
        rig.startup(true,"Engine Off",&parked);
        auto &e=rig.engines.at(0);
        auto tick=[&](int n){
            for(int i=0;i<n;++i){
                parked.body.force=parked.body.torque={};
                rig.evaluate({},parked,origin,Environment{},step);
            }
        };
        tick(240);
        check(!e.enabled && e.rpm==0 && e.prop.startKey=='S',"engine off profile");
        e.prop.starter=true;
        tick(1200);
        e.prop.starter=false;
        tick(480);
        cout<<"Starter released, RPM "<<e.rpm<<endl;
        check(e.enabled && e.rpm>e.prop.cutout && e.flow>0,"piston starter");
    }
    return 0;
}
inline void inspectVehicle(fs::path file, const Model &model)
{
    auto xml = pilot::Element::read(file);
    auto &r = *model.native;
    cout << xml.attr("Name") << " / " << xml.attr("Category", "Other") << " (launcher only)\n";
    for (auto &m : xml.child("MeshList").children)
        cout << "Mesh " << m.attr("Filename") << " scale " << m.attr("MeshScale", "1 (meters)") << "\n";
    cout << "Body span " << r.bodySpan << " m, bounds radius " << model.spec.bodyRadius << " m\n";
    cout << r.engines.size() << " motors, " << r.heli.hubs.size() << " rotor hubs, " << r.foilNames.size()
         << " airfoils, " << r.parent.size() << " wheels\n";
    auto drive = [](const WheelDrive &d) {
        cout << "Motor " << d.motor << "  " << (d.metered ? "finite" : "unmetered") << " fuel, " << d.gears.size() - 2
             << " gears, final drive " << d.finalDrive << ", wheels";
        for (auto &l : d.links)
            cout << " " << l.wheel << " x " << l.ratio;
        cout << endl;
    };
    if (r.car.active())
        drive(r.car);
    for (auto &d : r.car.extra)
        drive(d);
    for (size_t i = 0; i < r.engines.size(); i++)
        if (r.engines[i].jet)
            cout << "Jet " << i << "  " << r.engines[i].outlets.size() << " nozzles\n";
    for(size_t i=0;i<r.engines.size();i++)for(auto &d:r.engines[i].prop.disks)
        cout<<"Motor "<<i<<" -> airfoil "<<d.foil<<", ratio "<<d.ratio<<", diameter "<<2*d.radius
            <<" m, governor "<<d.minRPM<<" to "<<r.engines[d.governor].maxRPM<<" RPM\n";
    for (int i = 0; i < 6; i++)
        if (!r.car.mirror[i].empty())
            cout << "Mirror " << r.car.mirror[i] << " side " << r.car.side[i] << " zoom " << r.car.mirrorZoom[i]
                 << "\n";
    for (auto &[name, _] : r.profiles)
        cout << "Profile " << name << "\n";
    for (auto &g : r.groups)
        if (!g.units.empty())
            cout << g.name << " <- " << g.source << " (" << g.units << ")\n";
}
inline void testApproachInstruments(){
    for(auto file:{"vehicles/F14B/F14Bv6.veh","vehicles/F15D/f15c_all.veh","vehicles/F16/f-16.veh"}){
        if(!fs::exists(file))continue;
        auto model=loadNative(file);
        auto &rig=*model.native;
        auto check=[&](bool ok,string where){if(!ok)throw runtime_error(string(file)+" approach "+where);};
        check(rig.approach.has_value(),"receiver");
        auto &rx=*rig.approach;
        if(!fs::exists("airports/KSLC/Airport.xml"))continue;
        check(rx.strip && rx.reverse && abs(rx.course-355)<.2,"runway");
        Vehicle v(model.spec);
        Camera origin{};
        Environment env{};
        auto pose=[&](double right,double above){
            auto &strip=*rx.strip;
            double threshold=strip.length()-strip.ends.z;
            tie(origin.lon,origin.lat)=strip.point(-right,threshold+10000);
            env.altitude=origin.alt=strip.profile(0,threshold)+15+10000*tan(3*rad)+above;
            rig.evaluate({},v,origin,env,0);
        };
        pose(0,0);
        check(abs(rx.glide)<1e-5 && abs(rx.deviation)<1e-5 && abs(rx.distance-5.407)<.01,"on course");
        pose(300,100);
        int bound=0;
        for(auto &g:rig.groups)if(g.source.starts_with("Approach")||g.source=="OxygenLitres"){
            ++bound;
            check(!g.links.empty(),g.name+" links");
            for(auto &link:g.links){
                auto &section=rig.sections.at(link.section);
                check(!section.nodes.empty() && section.active,g.name+" mesh");
                double value=section.input;
                if(g.source=="ApproachDeviation")check(value< -1.6 && value> -1.8,"CDI");
                if(g.source=="ApproachGlide")check(value< -.5 && value> -.6,"glide");
                if(g.source=="ApproachCourse")check(value==355,"course");
                if(g.source=="ApproachRange")check(value>5 && value<6,"range");
                if(g.source=="ApproachFrequency")check(value==108.75 || value==133.5,"frequency");
                if(g.source=="ApproachBearing")check(value>353 && value<354,"bearing");
                if(g.source=="OxygenLitres")check(value==10,"oxygen");
            }
        }
        check(bound==4,"bound groups");
        rig.time=3600;
        pose(-300,-100);
        check(rx.deviation>0 && rx.glide>0,"reciprocal deflection");
        for(auto &s:rig.sections)if(s.name=="LiquidOxygen")check(s.input==9.5,"oxygen depletion");
        origin.planet=Body::Moon;
        rig.evaluate({},v,origin,env,0);
        check(rx.distance==0 && rx.glide==0 && rx.deviation==0,"signal loss");
        for(auto &s:rig.sections)if(s.name=="HSIRangeOff")
            check(!rig.nodes.at(s.nodes.at(0)).hidden,"range flag");
        cout<<file<<" approach instruments passed"<<endl;
    }
}
inline int testComponents()
{
    testApproachInstruments();
    auto check = [](bool ok, string msg) {
        if (!ok)
            throw runtime_error("Components: " + msg);
    };
    if (fs::exists("vehicles/F16/f-16.veh"))
    {
        auto model = loadNative("vehicles/F16/f-16.veh");
        Vehicle jet(model.spec);
        auto &rig = *model.native;
        Camera origin{};
        Environment env{};
        Controls pedals{};
        pedals.yaw=1;
        auto run = [&](double knots, double l, double r, double expectedL, double expectedR) {
            jet.body.velocity=X*(knots*1852/3600);
            pedals.leftToe=l;
            pedals.rightToe=r;
            Controls result{};
            for(int i=0;i<2/step;i++)
                result=rig.evaluate(pedals,jet,origin,env,step);
            check(abs(jet.spec.wheels.at(0).brake-expectedL)<1e-5 &&
                  abs(jet.spec.wheels.at(1).brake-expectedR)<1e-5,"toe brake balance");
            return result.steer*.5/rad;
        };
        check(abs(run(5,.5,.46,.5,.46)-55)<.1,"taxi steering");
        check(abs(run(80,.5,.46,.48,.48))<2,"rollout steering");
        run(80,.7,.5,.6352,.5648);
        run(45,.5,.46,.49,.47);
        pedals.yaw=-1;
        check(run(5,0,1,0,1)<-54,"opposite taxi steering");
        run(100,1,0,1,0);
    }
    // Glass at z=1 reflects an object at z=-3 to a virtual point at z=5.
    // Intersect each sightline with the glass and match its feed coordinate.
    for (float x : {-.032f, .032f, .15f})
    {
        GPU::Feed mirror{};
        mirror.right = {-1,0,0,0};
        mirror.up = {0,1,0,0};
        mirror.forward = {0,0,-1,1};
        mirror.frustum = {-.5f,.5f,-.2f,.2f};
        Frame eye{};
        eye.right.w = x;
        XMFLOAT4 p[4]{};
        mirror.reflectEye(eye, p);
        check(abs(mirror.right.w-x)<1e-5f && abs(mirror.forward.w-2)<1e-5f, "reflected eye");
        float glassX = x * .8f;
        float u = .5f + ((p[0].x*(glassX-x)+p[0].z)/p[2].z-p[3].x)*p[3].z;
        float objectU = (x/5-mirror.frustum.x)/(mirror.frustum.y-mirror.frustum.x);
        check(abs(u-objectU)<1e-5f && abs(p[3].x-x)<1e-5f, "stereo mirror depth and head motion");
    }
    World w;
    Camera c;
    c.enter(placeIndex("runway"), w, 0);
    Session s("Corvette", c, w);
    auto &r = *s.rig;
    auto &v = s.vehicle;
    check(abs(r.bodySpan - 2.4518 * 2.797 * .3048) < .002, "legacy scale");
    check(!r.car.metered && r.car.mirror[1] == "VetteInt_MirrorGlass" && r.car.mirror[0] == "LeftSideMirror",
          "equipment");
    input::bindings = {};
    input::value = {};
    array<bool, 256> keys{};
    auto run = [&](int n) {
        while (n--)
        {
            s.carControls(1. / 60, &keys);
            s.advance(1. / 60, w);
        }
    };
    keys['S'] = true;
    run(6);
    keys = {};
    run(60);
    cout << "Corvette idle " << v.rpm << " RPM, span " << r.bodySpan << " m" << endl;
    check(r.car.running && abs(v.rpm - 900) < 30 && v.fuel == 0, "unmetered cold start");
    keys['1'] = keys['A'] = true;
    run(100);
    check(v.gear == 1 && v.body.velocity.length() > 2, "drive");
    keys = {};
    keys[VK_OEM_PLUS] = true;
    run(5);
    check(r.car.pitch[1] > 0 && r.car.pitch[0] == 0, "mirror command arguments");
    for (double speed : {50., 100., 150.})
    {
        v.body.velocity = v.body.attitude.rotate(X * (speed * .44704));
        r.evaluate({}, v, c, s.environment(), 0);
        int active = 0;
        for (auto &section : r.sections)
            if (section.name.starts_with("MPH") && section.active)
            {
                active++;
                check(abs(section.value - (speed < 100 ? -1.5199 * speed : -.81 * speed - 71.5)) < .05,
                      "mph conversion");
            }
        check(active == 1, "range ownership");
    }
    for(auto entry:{"sandynorth","sandysouth","stacknorth","stacksouth","stackeast","stackwest","airportover","airportunder","i15orem","i15draper","i15south","i15provo","beltwest","belteast","beltreturn","sr92","afcanyon","alpineloop","centerstreet","university","slceast","riverbend","cottonwood","kalakaua","mauisouth","kuhio","molokaicoast","phmkroad","molokairoad","halawaroad","maunaloaroad","phnyroad","lanairoad","maneleroad","phliroad","hanaleiroad","poipuroad","waimearoad","kokeeroad","phkoroad","saddleroad","phtoroad","keabase","keagravel","keasummit","phnlroad","h1road","paliroad","nimitzroad","waikikiroad","phogroad","hanaroad","summitroad","kiheiroad","kslcroad","parleys","bigwood","littlewood","kpvuroad","canyon","deercreek","heberroad"}){
        int position=placeIndex(entry);
        if(places[position].lon< -150&&!roads::region(places[position].lon,places[position].lat))continue;
        c.enter(position,w,0);
        Session road("Corvette",c,w);
        for(int frame=0;frame<180;frame++){
            keys={};
            if(frame<6)keys['S']=true;
            if(frame>=66)keys['1']=keys['A']=true;
            road.carControls(1./60,&keys);
            road.advance(1./60,w);
            auto &at=road.origin;
            check(road.material(at.lon,at.lat)==(string_view(entry)=="keagravel"?dyn::Surface::Dirt:dyn::Surface::Pavement),"road tire surface at "+string(entry)+" frame "+to_string(frame));
            check(!w.water(at.lon,at.lat).wet(),"dry road");
        }
        check(road.vehicle.body.velocity.length()>2,"Corvette road launch");
    }
#include "ride_test.inl"
    // Compose an in-memory fixture from production XML. No generated vehicles on disk.
    using E = pilot::Element;
    auto change = [](E &element, string tag) -> E & {
        for (auto &child : element.children)
            if (child.tag == tag)
                return child;
        auto &newChild = element.children.emplace_back();
        newChild.tag = tag;
        return newChild;
    };
    fs::path path = "vehicles/Corvette/CorvetteC6.veh";
    E root = E::read(path), jet = E::read("vehicles/F15D/f15c_all.veh");
    root.attrs["Category"] = "Arbitrary label";
    change(change(root, "Aerodynamics"), "Airfoils") = jet.child("Aerodynamics").child("Airfoils");
    auto &motors = change(change(root, "Motors"), "Motors").children;
    motors.push_back(jet.child("Motors").child("Motors").children.front());
    auto &connections = change(change(motors[0], "Transmission"), "WheelLinks").children;
    E link;
    link.tag = "XMLWheelLink";
    link.attrs["WheelIndex"] = "2";
    connections.push_back(link);
    auto model = legacy::assemble(path, root);
    auto &rig = *model.native;
    Vehicle vehicle(model.spec);
    vehicle.manualCar = true;
    vehicle.gear = 1;
    rig.car.running = true;
    rig.engines[0].rpm = 1800;
    rig.engines[1].spool = 1;
    Controls controls;
    controls.throttle = 1;
    controls.rightToe = .4;
    vehicle.body.velocity = X * 100;
    auto env = s.environment();
    auto command = rig.evaluate(controls, vehicle, c, env, step);
    check(vehicle.spec.wheels[2].motorTorque > 0 && vehicle.spec.wheels[3].motorTorque == 0, "explicit wheel links");
    check(abs(rig.engines[0].throttle - .4) < .001 && rig.engines[1].throttle == 1, "independent controls");
    check(vehicle.body.force.x > 1000 && vehicle.body.torque.length() > 1, "nozzle force and moment");
    vehicle.tick(command, env, [](V) { return Ground{-1000, Z, Surface::Pavement}; });
    check(vehicle.body.velocity.z > 0 && vehicle.body.velocity.x > 100 && vehicle.spec.wheels[2].rate > 0,
          "simultaneous lift, thrust and shaft torque");
    cout << "Hybrid " << vehicle.externalThrust << " N, vertical velocity " << vehicle.body.velocity.z
         << ", driven wheel " << vehicle.spec.wheels[2].rate << " rad/s" << endl;
    auto second = motors[0];
    change(change(second, "Transmission"), "WheelLinks").children[0].attrs["WheelIndex"] = "3";
    motors.push_back(second);
    auto multi = legacy::assemble(path, root);
    check(multi.native->car.extra.size() == 1 && multi.native->car.extra[0].links[0].wheel == 3, "second shaft");
    s.rig = multi.native;
    keys = {};
    keys['S'] = true;
    keys['1'] = true;
    s.carControls(step, &keys);
    auto &other = s.rig->car.extra.front();
    check(s.rig->car.cranking && !other.cranking && other.selectedGear == 0, "independent starter and gear");
    for (auto &cmd : s.rig->car.commands)
        cmd.motor = int(other.motor);
    keys = {};
    s.carControls(step, &keys);
    keys['S'] = true;
    keys['1'] = true;
    s.carControls(step, &keys);
    check(!s.rig->car.cranking && other.cranking && other.selectedGear == 1, "motor command routing");
    change(change(motors[0], "Transmission"), "WheelLinks").children.clear();
    try
    {
        legacy::assemble(path, root);
    }
    catch (const runtime_error &e)
    {
        if (string(e.what()).find("WheelLinks") != string::npos)
            return 0;
        throw;
    }
    throw runtime_error("ambiguous wheel routing accepted");
}
} // namespace fleet
