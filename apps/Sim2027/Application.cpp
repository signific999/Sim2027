#include "Application.h"
#include <future>
#include "tests/performance/Capture.h"
#include "src/core/diagnostics/session_log.h"
#include "tests/simulation/dynamics_test.h"
#include "launcher.h"
#include "src/input/controller_catalog.h"
#include "tests/integration/scene_test.h"
#include "tests/vehicles/tomcat_test.h"
#include "tests/vehicles/fighter_interiors.h"
#include "tests/simulation/rotor_test.h"
#include "tests/vehicles/bavaria_test.h"
#include "tests/simulation/component_test.h"
#include "tests/integration/verify.h"
#include "src/world/world.h"
#include "src/world/planetary/planet_site.h"
#include "src/world/planetary/space.h"
#include "src/simulation/orbital/orbit.h"
#include "src/xr/xr.h"
#include "src/xr/vr_mirror.h"
#include "src/rendering/d3d12/desktop_pacing.h"
#include "src/input/water_controls.h"
#include "src/core/diagnostics/live_telemetry.h"
#include "src/audio/sim_sound.h"
#include "tests/simulation/coast_test.h"
#include "tests/simulation/tire_test.h"
#include "src/recording.h"
#include "CompetitionRun.h"
#include "src/world/editor_launch.h"
#include "SessionSnapshot.h"
#include "ResumeHold.h"
#include "tests/integration/resume_test.h"
#include "tests/integration/recording_test.h"
#include "tests/rendering/surface_budget.inl"
#include "tests/rendering/tree_profile.inl"

// Keep the existing human-readable cache line for the offline geometry cooker.
static fleet::Model checkedVehicle(const filesystem::path &file,const string &livery)
try {
    string base;
    auto root=fleet::resolvedVehicle(file,&base);
    auto model=fleet::legacy::assembleResolved(file,root,livery);
    auto info=fleet::startInfo(root,file.stem().string());
    auto quote=[](const string &value){
        string result="\"";
        constexpr char hex[]="0123456789abcdef";
        for(unsigned char c:value){
            if(c<32){
                result+="\\u00";
                result+=hex[c>>4];
                result+=hex[c&15];
            }else{
                if(c=='"'||c=='\\')result+='\\';
                result+=char(c);
            }
        }
        return result+'"';
    };
    auto list=[&](const vector<string> &values){
        string result="[";
        for(auto &value:values){
            if(result.size()>1)result+=',';
            result+=quote(value);
        }
        return result+']';
    };
    vector<string> motors;
    for(auto &motor:root.child("Motors").child("Motors").children)
        motors.push_back(motor.attr("Type"));
    cout<<"Metadata: {\"name\":"<<quote(info.displayName)<<",\"category\":"<<quote(info.category)
        <<",\"carrierBase\":"<<quote(base)<<",\"motors\":"<<list(motors)
        <<",\"startupProfiles\":"<<list(info.names)<<"}"<<endl;
    return model;
}catch(const exception &e){
    throw runtime_error(file.string()+": "+e.what());
}

#include "weather_report.h"
#include "actor_entry.h"
static bool weatherReportRequested=false;
static int tapeRequest=0;
Camera camera;
bool running = true;
static bool orbitKeyDown=false, toggleVR=false, toggleDroneHold=false;
static ULONGLONG controllerRefreshAt=0;
LRESULT CALLBACK events(HWND h, UINT msg, WPARAM w, LPARAM l)
{
    switch (msg)
    {
    case WM_DEVICECHANGE:
        if(w==7)controllerRefreshAt=GetTickCount64()+600;
        break;
    case WM_CLOSE:
        running = false;
        return 0;
    case WM_KEYDOWN:
        if(w==VK_F6 && GetKeyState(VK_CONTROL)<0 && GetKeyState(VK_SHIFT)<0){
            if(!(l&(1LL<<30)))weatherReportRequested=true;
            return 0;
        }
        if(w==VK_F4 && GetKeyState(VK_CONTROL)<0 && GetKeyState(VK_SHIFT)<0){
            if(!(l&(1LL<<30)))toggleDroneHold=true;
            return 0;
        }
        if(w>=VK_F1 && w<=VK_F3 && GetKeyState(VK_CONTROL)<0 && GetKeyState(VK_SHIFT)<0){
            if(!(l&(1LL<<30)))tapeRequest=int(w);
            return 0;
        }
        if (w == VK_TAB && (GetKeyState(VK_CONTROL) & 0x8000) && !(GetKeyState(VK_SHIFT) & 0x8000))
        {
            if (!(l & (1LL << 30))) toggleVR = true;
            return 0;
        }
        if(w=='O'&&!(l&(1LL<<30))&&!(GetKeyState(VK_CONTROL)&0x8000))orbitKeyDown=true;
        if (w == VK_ESCAPE)
            running = false;
        break;
    case WM_SYSKEYDOWN:
    case WM_SYSKEYUP:
        if (w == VK_F10)
            return 0;
        break;
    case WM_MOUSEWHEEL:
        input::wheel += GET_WHEEL_DELTA_WPARAM(w) / 120.;
        return 0;
    case WM_KILLFOCUS:
        if (GetCapture() == h)
            ReleaseCapture();
        break;
    }
    return DefWindowProc(h, msg, w, l);
}
// Render a stationary loading view before advancing the simulation. No
// headset image is acquired and the scratch target dies before live frames.
static void warmEarthView(GPU &gpu, Camera view, World &world, UINT width, UINT height, bool stereo)
{
    if(!planet::earth::shared || !planet::earth::prewarm || world.body!=Body::Earth)return;
    auto start=simperf::Clock::now();
    world.prepareTileQueue(gpu);
    auto scratch=gpu.make({D3D12_RESOURCE_DIMENSION_TEXTURE2D,0,width,height,1,1,gpu.format,{1,0},
        D3D12_TEXTURE_LAYOUT_UNKNOWN,D3D12_RESOURCE_FLAG_ALLOW_RENDER_TARGET},D3D12_RESOURCE_STATE_COMMON);
    Frame frame=view.frame(world,float(width)/height,0,stereo);
    if(stereo){
        XrView nominal{XR_TYPE_VIEW};
        nominal.pose.orientation.w=1;
        nominal.fov={-.86f,.74f,.8f,-.8f};
        frame=XR::eyeFrame(frame,nominal);
        frame.patch.w=gpu.format==DXGI_FORMAT_R8G8B8A8_UNORM_SRGB;
    }
    int ready=0,draws=0;
    do {
        double cost=gpu.render(scratch.Get(),frame);
        ready=cost<(stereo?7.:12.)?ready+1:0;
        ++draws;
    } while(ready<2 && draws<32 && simperf::ms(start,simperf::Clock::now())<350);
    cout<<"Earth prewarm "<<draws<<" draws, "<<simperf::ms(start,simperf::Clock::now())<<" ms"<<endl;
}
int runSimulator(int argc, char **argv)
{
    if (!filesystem::exists("data/slc.bin"))
    {
        char path[MAX_PATH];
        GetModuleFileNameA(nullptr, path, MAX_PATH);
        filesystem::current_path(filesystem::path(path).parent_path().parent_path().parent_path());
    }
    planet::earth::arguments(argc,argv);
    string mode = argc > 1 ? argv[1] : "";
    const bool earthFlight=mode=="--earth-flight";
    const bool profileBenchmark=mode=="--profile-bench";
    const bool imageryTest=mode=="--imagery-test";
    if(profileBenchmark)mode="--bench";
    if(mode=="--tire-test")return simsound::tireTest(argc==3?argv[2]:"");
    if(mode=="--coast-test")return simsound::coastTest(argc==3?argv[2]:"");
    if((mode=="--r44-start"||mode=="--v8-run") && argc==3)return simsound::drivetrainPreview(argv[2],mode=="--r44-start");
    if(mode=="--road-preview" && argc==4){
        string model=argv[2];
        if(model!="Corvette"&&model!="ArmoredCar"&&model!="Bavaria")return 2;
        return simsound::roadPreview(argv[3],false,-1,model,model=="Corvette");
    }
    if(mode=="--corvette-stems" && argc==3)return simsound::corvetteStems(argv[2]);
    if(mode=="--corvette-load" && argc==3)return simsound::roadPreview(argv[2],true);
    if(mode=="--corvette-preview" && argc==3)return simsound::roadPreview(argv[2]);
    if(mode=="--r44-preview" && argc==3)return simsound::preview(argv[2],false,true);
    if(mode=="--jet-preview" && argc==3)return simsound::preview(argv[2],true);
    if(mode=="--air-preview" && argc==3)return simsound::airPreview(argv[2]);
    if(mode=="--air-flight-preview" && argc==3)return simsound::flightAirPreview(argv[2]);
    if(mode=="--piston-preview" && argc==3)return simsound::pistonPreview(argv[2]);
    if(mode=="--shaft-preview" && argc==3)return simsound::shaftPreview(argv[2]);
    if(mode=="--f16-audio" && argc==3)return simsound::falconPreview(argv[2]);
    if(mode=="--raceta-audio" && argc==3)return simsound::rocketPreview(argv[2]);
    if(mode=="--r44-cycle" && argc==3)return simsound::shaftPreview(argv[2],true);
    if(mode=="--sound-preview" && argc==3)return simsound::preview(argv[2]);
    if(mode=="--landmark-test"){
        const auto &points=geography::landmarks();
        for(auto &p:points){
            if(p.impact.radius){
                roaming::Source source(p.body);
                double h=source.height(p.lon,p.lat,true);
                if(!isfinite(h)||abs(h-source.height(p.lon+360,p.lat,true))>.01)
                    throw runtime_error("Landmark seam "+p.name);
                double r=bodyRadius(p.body);
                geography::Basin basin(p);
                double u=clamp(1-p.impact.peakOffset/p.impact.peakWidth,0.,1.);
                double expected=p.impact.peak*u*u*(3-2*u)-p.impact.depth;
                double center=basin.height(r*basin.x,r*basin.y,r*basin.z,r);
                double angle=p.impact.radius/r;
                double east=p.lon*planet::radians;
                double rim=basin.height(r*(basin.x*cos(angle)-sin(east)*sin(angle)),
                    r*(basin.y*cos(angle)+cos(east)*sin(angle)),r*basin.z*cos(angle),r);
                double w=clamp(1-(1-p.impact.peakOffset)/p.impact.peakWidth,0.,1.);
                double expectedRim=p.impact.rim+p.impact.peak*w*w*(3-2*w);
                if(abs(center-expected)>.02 || abs(rim-expectedRim)>.02 || source.basins.empty())
                    throw runtime_error("Landmark profile "+p.name);
            }
            cout<<bodyNames[int(p.body)]<<" "<<p.name<<" "<<p.lat<<" "<<p.lon<<endl;
        }
        return 0;
    }
    if(mode=="--sound-test"||mode=="--sound-device-test")return simsound::test(mode=="--sound-device-test");
    if(mode!="--session-test"){
        entries::installed=airfield::destinations(airfield::definitions());
        entries::publish(entries::readText());
    }
    SetProcessDPIAware();
#include "tests/world/launcher_map_test.inl"
    if (mode == "--help")
    {
        cout << "Sim2027 [--start | --vr] [--space] [--orbit NAME] [--surface Mercury|Europa|Enceladus|Titan] [--density 0..3] [--surface-detail 0..3] [--surface-profile FILE] [--clouds 0..3] [--volumetrics 0..3] [--air-region departure|fixed|basin lat lon radiusKm fadeKm visibilityKm ceilingM depthM transitionM valleys01] [--clarity off|exceptional|clear|standard|hazy] [--atmosphere standard|inversion|mist|fog|haze|custom visibilityKm ceilingMSL depthM transitionM confined01] [--weather natural|local|global] [--weather-area km km] [--weather-seed N] [--evolution 0..20] [--seasonal 0|1] [--surface-weather mode lineM snow wet cleared lat lon radiusKm fadeKm] [--snow-width metres] [--snowmelt riseM hours] [--cloud-motion 0|1] [--cloud-layers 0|1] [--cloud-layer base top cover density east north] [--ao 0..2] [--normals 0..4] [--wind knots fromDeg] [--wind-mode dynamic|steady|uniform] [--sea-state 0..4] [--whitecaps 0..1] [--effects 0..3] [--water-detail 0..2] [--road-detail 0..2] [--runway-detail 0..2] [--directional 0..1] [--reflections 0..1] [--entry ID] [--actor Actor1.XML] [--vehicle FOLDER [--profile NAME] | "
                "--scenario FILE] "
                "[--humidity 0..1] [--condensation auto|off|force] "
                "[--date YYYY-MM-DD] [--time HH:MM] [--zone "
                "local|UTC|Windows-zone-name] [--window WIDTHxHEIGHT | --fullscreen]\n";
        cout << "--journey-test [balanced]   Three interplanetary round trips\n";
        cout << "--tree-profile-test   Tree silhouette pairs and Provo Canyon pass\n";
        cout << "--evergreen-test      Ground approaches to four Wasatch evergreens\n";
        cout << "--surface-budget [--supersample | --desktop]   Paired surface detail GPU timings\n";
        cout << "--earth-vr-clouds full|balanced --earth-prewarm (Shared Earth)\n";
        cout << "--earth-renderer classic|shared (default shared) --earth-budget MiB  --earth-route FILE [normal|low|balanced|ultra]\n--earth-flight slc|oahu|downtown|wasatch|coast|deck|kslc34r desktop|stereo|xr SECONDS [low|no-ao|no-clouds|no-clutter|--install-profile DIR]\n";
        cout << "Earth imagery: --imagery 0..3 (1/8, 1/4, 1/2, full). Also supported by --profile-bench and --imagery-test." << endl;
        cout << "Sim2027 --check-vehicle path/to/definition.veh" << endl;
        cout<<"Sim2027 --inspect-vehicle path/to/definition.veh"<<endl;
        cout<<"Sim2027 --p38-view (stereo cockpit regression captures)"<<endl;
        for (auto &name : pilot::scenarios())
            cout << "Scenario " << name << endl;
        for (auto &id : fleet::catalog())
            cout << "Vehicle " << id << endl;
        for (auto &p : places)
            cout << p.id << "   " << bodyNames[int(p.body)] << " / " << p.name << endl;
        return 0;
    }
#include "tests/vehicles/raceta_fixtures.inl"
#include "tests/vehicles/scout_test.inl"
    if (mode == "--check-vehicle"||mode=="--inspect-vehicle")
    {
        if (argc != 3 && !(argc==5 && string(argv[3])=="--livery"))
            throw runtime_error("Expected --check-vehicle path/to/definition.veh [--livery name]");
        auto m = checkedVehicle(argv[2],argc==5 ? argv[4] : "");
        auto &r = *m.native;
        if(mode=="--inspect-vehicle")fleet::inspectVehicle(argv[2],m);
        auto &o=m.options;
        cout<<"Resolved vehicle: "<<filesystem::path(argv[2])<<endl
            <<"Profiles: sound="<<o.sound<<" mast="<<o.mast<<" airflow="<<(o.dynamicAir?"Dynamic":"Standard")
            <<" referenceGravity="<<o.referenceGravity<<" suspensionScale="<<o.suspensionScale
            <<" titanPower="<<o.titanPower<<" titanSlip="<<o.titanSlip<<endl
            <<"Components: wheels="<<m.spec.wheels.size()<<" panels="<<m.spec.panels.size()
            <<" articulatedHook="<<(r.hookHinge.node>=0)<<" hookLengthM="<<(r.tailHook-r.hookHinge.pivot).length()
            <<" jetStartKey="<<(r.engines.empty() || !r.engines.front().jetStartKey?'-':r.engines.front().jetStartKey)
            <<" beltClutch="<<(r.heli.beltClutch?1:0)
            <<" mainSoundBlades="<<(o.mainSoundBlades?o.mainSoundBlades:r.heli.hubs.empty()?0:r.heli.hubs.front().blades)
            <<" openSeats="<<count_if(r.views.begin(),r.views.end(),[](auto &view){return view.openSide!=0;})
            <<" rotors="<<r.heli.hubs.size()<<" jets="<<r.hasJets<<" props="<<r.hasProps
            <<" electric="<<r.car.electric<<" deck="<<!r.deckFaces.empty()
            <<" f16="<<r.flcs.installed<<" raceta="<<m.raceta
            <<" aircraftLights="<<r.exteriorLights.lights.size()<<" fixedGuns="<<r.guns.size()<<" damageComponents="<<r.damageProfile.ids.size()
            <<" separableSurfaces="<<r.damageProfile.surfaces.size()<<endl;
        if(r.paintCoat.w)cout<<"Clearcoat: reflection="<<r.paintCoat.x<<" grazing="<<r.paintCoat.y
                            <<" roughness="<<r.paintCoat.z<<endl;
        if(o.legacySound)cerr<<"Legacy folder fallback for SoundProfile"<<endl;
        if(o.legacyRover)cerr<<"Legacy Kestrel fallback for expedition settings"<<endl;
        cout << r.nodes.size() << " pivots, " << r.sections.size() << " sections, " << r.groups.size()
             << " groups, " << r.images.size() << " textures, " << r.normalImages.size() << " normal maps, dry kg " << setprecision(12) << m.spec.dry
             << ", cache " << r.folder << endl;
        return 0;
    }
    if(mode=="--prop-test"&&argc==3)return fleet::testProp(argv[2]);
    if(mode=="--components-test")return fleet::testComponents();
    if (mode == "--bavaria-panel-test") return fleet::testBavaria(true);
    if (mode == "--bavaria-test")
        return fleet::testBavaria();
    if(mode=="--ah64-test")return fleet::testApache();
    if(mode=="--r44-test")return fleet::testR44();
    if (mode == "--tree-profile-test")return treeProfileTest();
    if (mode == "--evergreen-test")return evergreenTest();
    if (mode == "--surface-budget")
    {
        string option=argc>2?argv[2]:"";
        if (argc>3 || (argc==3 && option!="--supersample" && option!="--desktop" && option!="--roadside" && option!="--global" && option!="--rocky"))
            throw runtime_error("Use --surface-budget [--supersample | --desktop | --roadside | --global | --rocky]");
        return surfaceBudget(option);
    }
    if (mode == "--f14-test")return pilot::testTomcat();
    if (mode == "--scene-test")
        return pilot::testScene();
    bool utility = earthFlight || imageryTest || mode=="--p38-view" || mode=="--fighter-views" || mode=="--fighter-paint" || mode=="--fighter-lights";
    for (auto option : {"--test", "--math", "--probe", "--vr-test", "--runway-sweep", "--terrain-sweep", "--mirror-test", "--stereo", "--cloud-test", "--weather-test", "--cloud-pan", "--cloud-flight", "--cloud-shape", "--cloud-entry",
                        "--tour", "--tour-preview", "--bench", "--building-test", "--damage-test", "--gun-test", "--gun-view", "--effects-test", "--vapor-test", "--carrier-test", "--titan-test", "--callisto-test", "--outer-test", "--ice-test", "--orbit-test", "--star-test", "--space-test", "--earth-route", "--journey-test", "--mercury-transfer-test", "--glare-test", "--airport-test", "--hawaii-test", "--water-test", "--lighting-test", "--route", "--smoke", "--recording-test", "--session-test", "--planet-test", "--dynamics-test",
                        "--exterior-test", "--cabin-test", "--svs-test", "--navigation-test", "--surface-test", "--landing-survey-test", "--strata-test", "--planet-audit", "--climb-test", "--arrival-test", "--titan-air-test", "--raceta-test", "--canopy-test", "--clutter-test", "--spin-test", "--cockpit-glass-test", "--glass-test", "--ah64-view", "--f14-view", "--f16-view", "--vehicle-test", "--scene-render", "--f15-test"})
        if (mode == option)
            utility = true;
    if(mode=="--car-lights") utility=true;
    bool cloudStress=mode=="--cloud-test" && argc==3 && string(argv[2])=="--supersample";
    bool recoveryTest=mode=="--carrier-test" && argc==3 && string(argv[2])=="--recovery";
    bool placementTest=mode=="--carrier-test" && argc==3 && string(argv[2])=="--placement";
    bool motionTest = mode=="--carrier-test" && argc==3 && string(argv[2])=="--seakeeping";
    bool bridgeTest = motionTest || (mode=="--carrier-test" && argc==3 && string(argv[2])=="--bridge");
    const bool imageryOverride=(profileBenchmark||imageryTest||mode=="--hawaii-test") && argc==4 && string(argv[2])=="--imagery";
    const bool balancedJourney=mode=="--journey-test" && argc==3 && string(argv[2])=="balanced";
    const bool renderScout=mode=="--scene-render"&&argc==3&&string(argv[2])=="scout";
    const bool swissTest=mode=="--airport-test" && argc==3 && string_view(argv[2])=="swiss";
    const bool hawaiiRoads=mode=="--airport-test" && argc==3 && string_view(argv[2])=="hawaii-roads";
    const bool roadRegions=mode=="--airport-test" && argc==3 && string_view(argv[2])=="roads";
    const bool northAirports=mode=="--airport-test" && argc==3 && string_view(argv[2])=="northern-utah";
    const bool rangeLights=mode=="--airport-test" && argc==3 && string_view(argv[2])=="lighting";
    if (utility && !swissTest && !hawaiiRoads && !roadRegions && !rangeLights && !northAirports && !renderScout && !earthFlight && !balancedJourney && mode!="--earth-route" && argc > 2 && !imageryOverride && !cloudStress && !placementTest && !recoveryTest && !bridgeTest && !(mode=="--cloud-test" && argc==3 && (string(argv[2])=="--ridge" || string(argv[2])=="--iris")))
        throw runtime_error("Use a single diagnostic switch.");
#include "tests/integration/operator_controls.inl"
#include "tests/integration/actor_commands.inl"
    if(mode=="--controller-inventory"){
        input::enumerate();
        input::controllerInventory(cout);
        // Compare an empty installation with the current actor without saving either.
        input::selectActor("Actor1.XML");
        pilot::Actor selected;
        selected.load(pilot::resolve("actors","Actor1.XML"));
        input::actorDefaults=selected.mapped;
        input::loadProfiles();
        input::loadControllerRegistry();
        for(bool existing:{false,true}){
            auto p=existing?input::profiles:input::Profiles{};
            auto registry=existing?input::controllerRegistry:input::ControllerRegistry{};
            auto effective=p;
            registry.detect(effective);
            cout<<(existing?"Actor 1 review":"Factory profile review")<<endl;
            for(int i=0;i<int(input::sticks.size());++i){
                auto plan=registry.plan(i,p);
                cout<<input::sticks[i].name<<(registry.unseen(i,p)?" (new)":" (known)")<<endl;
                for(auto &s:plan.suggestions){
                    auto &row=effective.global[s.action];
                    bool used=find(row.begin(),row.end(),s.code)!=row.end();
                    cout<<(used?"  [x] ":"  [ ] ")<<input::actions[s.action].name;
                    if(used && effective.underlying.contains(s.action))cout<<" / Automatic";
                    else if(!used && !s.conflict.empty())cout<<" / "<<s.conflict;
                    cout<<endl;
                }
            }
        }
        input::refreshControllers();
        auto corvette=input::contextFor("Corvette");
        auto active=input::routed(corvette,input::profiles.resolve(corvette));
        input::selectConnectedAxes(active);
        for(int a:{input::Steering,input::Accelerator,input::CarBrake})
            for(auto &key:active[a])for(auto &j:input::sticks)
                if(key.starts_with(j.prefix))cout<<"Corvette "<<input::actions[a].name<<" / "<<j.name<<" / "<<key.substr(j.prefix.size())<<endl;
        return 0;
    }
    if(mode=="--mapper-test"){
        input::enumerate();
        launcher::Mapper::smokeTest();
        return 0;
    }
    if (mode == "--f15-test")
        return fleet::testF15();
    if (mode == "--dynamics-test")
        return fleet::test();
#include "tests/performance/building_test.inl"
#include "tests/vehicles/damage_test.inl"
#include "tests/vehicles/gun_test.inl"
    if(mode=="--resume-test")return resume::test();
    if(mode=="--pilot-reasoning-test"){resume::pilotReasoningTest();return 0;}
    if(mode=="--recording-test")return recording::test();
    if(mode=="--pilot-competition")return recording::runCompetition(argc>2?argv[2]:"PilotChallenge.xml",
        argc>3 && string(argv[3])=="--six-minutes");
    if (mode == "--session-test")
        return verifySessions();
#include "tests/vehicles/raceta_exterior_test.inl"
#include "tests/vehicles/raceta_cabin_test.inl"
#include "tests/vehicles/raceta_svs_test.inl"
#include "tests/vehicles/raceta_navigation_test.inl"
#include "tests/vehicles/raceta_surface_test.inl"
#include "tests/vehicles/raceta_arrival_test.inl"
#include "tests/vehicles/landing_survey_test.inl"
#include "tests/rendering/strata_test.inl"
#include "tests/rendering/planet_audit.inl"
#include "tests/vehicles/raceta_climb_test.inl"
#include "tests/vehicles/titan_air_test.inl"
#include "tests/rendering/venus_test.inl"
    if(mode=="--outer-test"||mode=="--callisto-test"){
        GPU g;g.init();g.pipeline();
        auto target=g.make({D3D12_RESOURCE_DIMENSION_TEXTURE2D,0,1440,900,1,1,g.format,{1,0},
            D3D12_TEXTURE_LAYOUT_UNKNOWN,D3D12_RESOURCE_FLAG_ALLOW_RENDER_TARGET},D3D12_RESOURCE_STATE_COMMON);
        if(mode=="--callisto-test"){
            World w(Body::Callisto);
            auto &p=places[placeIndex("basins")];
            w.init(g,p.lon,p.lat,true);
            w.native->seekDay=true;
            g.beginObjects();
            int index=0;
            for(auto pose: {array<double,5>{-22.6807770960296,52.080266727662,466.471117016128,68.4585768378022,-34.3560585760179},
                            array<double,5>{-23.3764861381917,53.379379216959,-389.035948788383,118.428716567018,-39.22619983463}}){
                Camera fly;fly.planet=p.body;
                fly.lat=pose[0];fly.lon=pose[1];fly.alt=pose[2]*.3048;
                fly.yaw=pose[3]*rad;fly.pitch=pose[4]*rad;
                vector<double> timing;
                for(int j=0;j<100;++j){
                    w.stream(g,fly.lon,fly.lat,fly.alt);
                    double cost=g.render(target.Get(),fly.frame(w,1.6f,0));
                    if(j==10)dump(g,target,"build/callisto-"+to_string(index)+".rgba");
                    if(j>=20)timing.push_back(cost);
                    if(j>=10)fly.translate(.35,0);
                }
                sort(timing.begin(),timing.end());
                cout<<"Callisto "<<index++<<" moving GPU ms "<<timing[40]<<" p95 "<<timing[75]<<endl;
            }
            return 0;
        }
        pilot::Actor actor;actor.load("actors/Actor1.XML");
        Launch opts;
        launcher::Panel panel{opts};
        for(int i=0;i<int(places.size());++i)if(outerWorld(places[i].body)){
            opts.selectLocation(i);
            panel.center();panel.elevation();panel.globe();
            if(panel.pixels.empty())throw runtime_error("Missing launcher preview");
        }
        int orbitCount=0;
        for(auto &p:places)if(orbitEntry(p)){
            if(string_view(bodyNames[int(p.body)])!=OrbitAtlas::targets[int(p.body)-3].name)
                throw runtime_error("Orbital catalogue order");
            ++orbitCount;
        }
        if(orbitCount!=16)throw runtime_error("Orbital catalogue count");
        cout<<"Verified all outer world launcher previews"<<endl;
        for(string id:{"grooves","basins","mimasice","tethysice","dioneice","rheaice","pele","venera13","caloris","prokofiev","discoveryrupes","huygens","europaice","enceladusjets","titandunes","titanshore","vidflumina","ligeia"}){
            opts.selectLocation(placeIndex(id));
            auto &p=places[opts.location];
            World w(p.body);w.init(g,p.lon,p.lat);
            w.native->seekDay=true;
            if(id=="titanshore"){
                // A gently sloping shore on the authored one-metre field.
                // Drive the actual six-wheel Scout from dry land into liquid.
                opts.vehicle="Scout/Scout.veh";
                pilot::Scene crossing;crossing.init(opts,w,actor);
                auto &rover=*crossing.driver();
                auto chart=w.native->homeChart();
                auto [lon,lat]=chart.ll(-279,2);
                rover.origin.alt+=w.ground(lon,lat)-w.ground(rover.origin.lon,rover.origin.lat);
                rover.origin.lon=lon;rover.origin.lat=lat;
                if(!w.traversable(lon,lat)||rover.vehicle.spec.wheels.size()!=6)
                    throw runtime_error("Invalid Scout shore start");
                rover.u.brake=1;
                for(int j=0;j<240;j++)rover.advance(1./60,w);
                double clearance=rover.origin.alt-w.ground(lon,lat);
                array<bool,256> keys{};
                keys['S']=keys['P']=keys['1']=true;
                bool submerged=false;
                for(int j=0;j<1200;j++){
                    rover.carControls(1./60,&keys);rover.advance(1./60,w);
                    keys={};keys['A']=true;
                    auto &o=rover.origin;
                    double bed=w.contact(o.lon,o.lat,true).height;
                    if(bed<-.5 && o.alt<clearance-.25 && !w.traversable(o.lon,o.lat)){
                        cout<<"Scout shore crossing bed "<<bed<<" altitude "<<o.alt<<endl;
                        submerged=true;break;
                    }
                }
                if(!submerged)throw runtime_error("Scout failed to follow submerged bed");
            }
            for(string model:{"ArmoredCar/ArmoredCarEV.veh","Kestrel"}){
                cout<<id<<" "<<model<<endl;
                string exe="Sim2027",entryArg="--entry",vehicleArg="--vehicle";
                char *args[]={exe.data(),entryArg.data(),id.data(),vehicleArg.data(),model.data()};
                opts.arguments(5,args);
                if(opts.location!=placeIndex(id)||opts.vehicle!=model)throw runtime_error("Vehicle entry arguments");
                pilot::Scene sim;sim.init(opts,w,actor);
                auto &car=*sim.driver();
                Camera view;
                car.u.brake=1;
                bool drop=findSite(w.body)->material==6&&model[0]=='K';
                if(drop)car.origin.alt+=.65;
                for(int i=0;i<(drop?1200:360);i++)car.advance(1./60,w);
                if(drop){
                    double worst=0;int loaded=0;
                    for(auto &wheel:car.vehicle.spec.wheels){
                        auto arm=car.vehicle.body.attitude.rotate(wheel.mount+dyn::Z*wheel.compression);
                        Camera point=car.origin;point.translate(arm.x,arm.y);
                        worst=max(worst,abs(point.alt+arm.z-wheel.radius-w.ground(point.lon,point.lat)));
                        loaded+=wheel.load>0;
                    }
                    cout<<id<<" touchdown wheels "<<loaded<<" gap "<<worst<<endl;
                    if(!loaded||loaded!=int(car.vehicle.spec.wheels.size())||worst>.025)
                        throw runtime_error("Kestrel touchdown");
                }
                cout<<"parked "<<car.vehicle.body.velocity.length()<<" gravity "<<car.environment().gravity<<endl;
                sim.interact(w,view);
                if(sim.driver())throw runtime_error("Exit: "+sim.message);
                auto start=sim.walker;
                for(double step:{.25,-.25}){
                    sim.groundTravel({step,0,0},w);
                    if(step>0 && fleet::delta(start,sim.walker).length()<.1)
                        throw runtime_error("Walk after exit");
                }
                sim.interact(w,view);
                if(!sim.driver())throw runtime_error("Reentry: "+sim.message);
                if(w.body==Body::Mercury&&model[0]=='A'){
                    Camera walk;
                    walk.enter(opts.location,w,opts.epochHours());
                    g.beginObjects();
                    g.render(target.Get(),walk.frame(w,1.6f,0));
                    dump(g,target,"build/mercury-"+id+".rgba");
                    walk.alt+=185;
                    walk.pitch=-.43;
                    g.render(target.Get(),walk.frame(w,1.6f,0));
                    dump(g,target,"build/mercury-"+id+"-overhead.rgba");
                    if(id=="prokofiev"){
                        for(int deg=0;deg<360;deg++){
                            double a=deg*rad,top=-100;
                            for(int r=12;r<450;r+=2)
                                top=max(top,(w.native->ground(float(r*sin(a)),float(r*cos(a)))-w.native->ground(0,0)-2.)/r);
                            if(top<tan((1.-4.85*cos(a))*rad))throw runtime_error("Polar entry sun clearance");
                        }
                    }
                }
                g.beginObjects();sim.draw(view,g,w,false);
                auto f=view.frame(w,1.6f,0);
                if(f.solar[17].w!=44||f.patch.z!=2)throw runtime_error("Surface frame");
                if(model[0]=='A')cout<<"Daylight "<<w.native->clockLabel()<<endl;
                if((id=="huygens"||w.body==Body::Mercury)&&model[0]=='A'){
                    auto stereo=g.make({D3D12_RESOURCE_DIMENSION_TEXTURE2D,0,2160,2160,1,1,g.format,{1,0},
                        D3D12_TEXTURE_LAYOUT_UNKNOWN,D3D12_RESOURCE_FLAG_ALLOW_RENDER_TARGET},D3D12_RESOURCE_STATE_COMMON);
                    vector<double> timing;
                    for(int j=0;j<60;j++){
                        double cost=0;
                        for(float x:{-.032f,.032f}){
                            auto eye=view.frame(w,1,0,true);eye.frustum={-1,1,-1,1};eye.right.w=x;
                            cost+=g.render(stereo.Get(),eye,x>0);
                        }
                        if(j>=20)timing.push_back(cost);
                    }
                    sort(timing.begin(),timing.end());
                    cout<<id<<" stereo GPU ms/pair "<<timing[20]<<" p95 "<<timing[37]<<" "<<w.native->clockLabel()<<endl;
                }
                g.render(target.Get(),f);
                dump(g,target,"build/native-"+id+(model[0]=='K'?"-k":"")+".rgba");
                array<bool,256> keys{};
                keys['S']=keys['P']=keys['1']=true;
                for(int j=0;j<240;j++){
                    car.carControls(1./60,&keys);car.advance(1./60,w);
                    keys={};keys['A']=true;
                }
                double speed=car.vehicle.body.velocity.length();
                cout<<"drive "<<speed<<" m/s"<<endl;
                if(!isfinite(speed)||speed<.01||speed>30)throw runtime_error("Surface drive");
                if(w.native->global()&&model[0]=='K'){
                    auto original=w.native->homeChart();
                    // Put a moving test vehicle just inside the old stop and
                    // then over a streamed patch. No controller teleport in between steps.
                    for(double start:{759.8,2480.}){
                        auto [lon,lat]=original.ll(start,0);
                        double clearance=car.origin.alt-w.contact(car.origin.lon,car.origin.lat,true).height;
                        w.stream(g,lon,lat,0);
                        car.origin.lon=lon;car.origin.lat=lat;
                        car.origin.alt=clearance+w.contact(lon,lat,true).height;
                        car.vehicle.body.velocity={5,0,0};
                        for(int tick=0;tick<12;tick++)car.advance(1./60,w);
                        auto [end,side]=original.xy(car.origin.lon,car.origin.lat);
                        cout<<id<<" crossing "<<start<<" to "<<end<<" m"<<endl;
                        if(!(end>start+.25&&end<start+3&&isfinite(car.origin.alt)))
                            throw runtime_error("Vehicle blocked at terrain boundary");
                    }
                }
            }
        }
        // Exercise the former wall, streamed pages, polar projection, wrap and return.
        for(auto key:{"huygens","titandunes","titanshore","vidflumina","ligeia","grooves","basins","mimasice","tethysice","dioneice","rheaice","caloris","prokofiev","venera13","pele","europaice","enceladusjets"}){
            auto &p=places[placeIndex(key)];
            World w(p.body);w.init(g,p.lon,p.lat,true);
            auto &a=*w.native;a.seekDay=true;
            auto home=a.homeChart();
            auto first=w.ground(p.lon,p.lat);
            g.beginObjects();
            if(string(key)=="europaice"||string(key)=="enceladusjets"||string(key)=="caloris"||string(key)=="venera13"){
                Camera fly;fly.planet=p.body;
                bool ice=p.body==Body::Europa||p.body==Body::Enceladus;
                fly.lat=ice?-61.6333717780898:p.lat;
                fly.lon=ice?-11.760196124594:p.lon;
                fly.alt=9806.5896768661*.3048;
                fly.yaw=-169.649292081045*rad;fly.pitch=-26.0695796784524*rad;
                w.stream(g,fly.lon,fly.lat,fly.alt);
                auto anchor=fly;
                int seq=0;
                for(double offset:{0.,2.,505.,910.,0.}){
                    fly=anchor;fly.translate(offset,0);
                    w.stream(g,fly.lon,fly.lat,fly.alt);
                    auto f=fly.frame(w,1.6f,0);
                    g.render(target.Get(),f);
                    dump(g,target,string("build/pan-")+key+"-"+to_string(seq++)+".rgba");
                }
                w.stream(g,p.lon,p.lat,0);
            }
            double worst=0,step=0;
            auto probe=[&](double lon,double lat,int seq){
                auto old=a.chart().xy(lon,lat);
                double before=w.ground(lon,lat);
                w.stream(g,lon,lat,0);
                auto h=w.ground(lon,lat);
                auto [east,north]=a.chart().xy(lon,lat);
                bool shore=a.titanBasin(east,north);
                if(!isfinite(h)||w.traversable(lon,lat)!=( !shore||h>.05))
                    throw runtime_error("Invalid streamed contact");
                if(max(abs(old.first),abs(old.second))<1100)step=max(step,abs(h-before));
                Camera top;top.planet=p.body;top.lon=lon;top.lat=lat;
                top.alt=h+7;top.pitch=-90*rad;top.yaw=0;
                auto frame=top.frame(w,1.6f,0);
                // Depth of the terrain itself, excluding the separate pebble draw.
                g.drawSurfaceStones=false;
                g.render(target.Get(),frame);
                g.drawSurfaceStones=true;
                ostringstream depth;dump(g,g.depth,"",&depth,true);
                auto pixels=depth.str();
                for(int row:{390,450,510})for(int col:{600,720,840}){
                    float z;memcpy(&z,pixels.data()+4*(1440*row+col),4);
                    if(!(z>0))throw runtime_error(string("Missing streamed terrain ")+key+" "+to_string(seq));
                    double range=.08/z;
                    Camera point=top;
                    point.translate(((col+.5)/720-1)*frame.frustum.y*range,(1-(row+.5)/450)*frame.frustum.w*range);
                    auto gap=abs(top.alt-range-w.ground(point.lon,point.lat));
                    if(gap>.03)cout<<key<<" seq "<<seq<<" gap "<<gap<<" at "<<col<<","<<row<<endl;
                    worst=max(worst,gap);
                }
                if(seq==4||seq==10){
                    top.alt=h+4;top.pitch=-.17;
                    g.render(target.Get(),top.frame(w,1.6f,0));
                    dump(g,target,string("build/roam-")+key+"-"+to_string(seq)+".rgba");
                }
            };
            int n=0;
            for(double d:{755.,905.,1440.,1910.,2450.,2950.,3470.,3950.}){
                auto [lon,lat]=home.ll(d,20);
                probe(lon,lat,n++);
            }
            for(double d:{7310.,8100.,8850.,9650.,10400.}){
                auto [lon,lat]=home.ll(d,20);
                probe(lon,lat,n++ + 20);
            }
            probe(179.999,35,8);probe(-179.999,35,9);probe(23.,89.86,10);
            probe(p.lon,p.lat,11);
            cout<<key<<" streaming contact error "<<worst<<" m, page step "<<step<<" m, returned "<<w.ground(p.lon,p.lat)-first<<endl;
            if(worst>.04||step>.03||abs(w.ground(p.lon,p.lat)-first)>.001||!a.page)
                throw runtime_error("Rolling terrain continuity");
        }
        return 0;
    }
    if (mode == "--planet-test")
    {
        GPU g;
        g.init();
        g.pipeline();
        Launch options;
        for (Body b : {Body::Moon, Body::Mars})
        {
            World w(b);
            w.init(g, w.siteLon(), w.siteLat());
#include "tests/rendering/survey_test.inl"
            for(string start:b==Body::Moon?vector<string>{"cophangar","cophabs","copnorth","copsouth","coprim","tranquilityground","coprille"}:vector<string>{"jezero","jezdrive","jezdelta","jezmesa","jezbed"})
            {
                Camera landing;
                int dest=placeIndex(start);
                landing.enter(dest,w,0);
                if(b==Body::Moon && (places[dest].clearance>=5 || landing.planet!=b))
                    throw runtime_error("Invalid lunar surface entry "+start);
                bool six=start=="coprille" || start=="jezmesa" || start=="jezbed";
                fleet::Session rover(six?"Kestrel/Kestrel.veh":"ArmoredCar/ArmoredCarEV.veh",landing,w);
                if(six && (rover.vehicle.spec.wheels.size()!=6 || rover.rig->car.links.size()!=6))
                    throw runtime_error("Kestrel wheel configuration");
                array<bool,256> controls{};
                controls['S']=controls['P']=controls['1']=true;
                for(int i=0;i<240;i++){
                    rover.carControls(1./60,&controls);rover.advance(1./60,w);
                    controls={};controls['A']=true;
                }
                auto &drive=rover.rig->car;
                double speed=rover.vehicle.body.velocity.length();
                cout<<"EV "<<start<<" at 4s "<<speed<<" m/s"<<endl;
                if(!(drive.electric&&drive.running&&drive.energy<drive.capacityKWh&&speed>.25&&speed<12&&
                     rover.vehicle.spec.wheels.front().surface==dyn::Surface::Regolith))
                    throw runtime_error("Planetary rover ground drive "+start);
                if(b==Body::Moon){
                    int contacts=0;
                    for(auto &wheel:rover.vehicle.spec.wheels)contacts+=wheel.load>0;
                    if(contacts!=(six?6:4))throw runtime_error("Lunar wheel contact "+start);
                }
                if(six){
                    auto &wheels=rover.vehicle.spec.wheels;
                    for(int k=0;k<60;k++){
                        rover.u={};rover.u.steer=.45;rover.u.leftToe=1;
                        rover.advance(1./60,w);
                    }
                    cout<<"Kestrel steering "<<wheels[2].roadAngle<<" brake "<<rover.rig->sections.at(1).value<<endl;
                    if(abs(wheels[2].roadAngle)<.01 || rover.rig->sections.at(1).value<.1)
                        throw runtime_error("Kestrel pedal or steering linkage");
                    for(int j=0;j<2;j++)
                        if(abs(wheels[j].roadAngle+wheels[j+2].roadAngle)>1e-6 ||
                           abs(wheels[j+4].roadAngle)>1e-6 || abs(wheels[j].mount.y)<1.65)
                            throw runtime_error("Kestrel counter steer");
                    rover.trailMode=2;
                    rover.advance(1./60,w);
                    for(auto &wheel:wheels)if(abs(wheel.roadAngle-wheels.front().roadAngle)>1e-6)
                        throw runtime_error("Kestrel parallel steer");
                }
            }
            fleet::PlanetSite site;
            if (!w.local.empty())
            {
                double datum = b == Body::Moon ? -3495 : -3844;
                // Straddle survey posts beyond the apron in both travel directions.
                double worst=0;
                for(int k=-32;k<=32;k++){
                    double x=w.siteLon()+(k+.5)/w.sitePPD();
                    double y=w.siteLat()-15.5/w.sitePPD();
                    double step=.1/(rad*bodyRadius(b));
                    double h=w.ground(x,y);
                    for(int axis=0;axis<2;axis++){
                        double dx=axis?0:step/cos(y*rad),dy=axis?step:0;
                        worst=max(worst,abs(w.ground(x+dx,y+dy)+w.ground(x-dx,y-dy)-2*h)/.1);
                    }
                }
                cout<<"Peak grade change across 10 cm intervals "<<worst<<endl;
                if(worst>.005)throw runtime_error("Planet survey slope discontinuity");
                // Start off the pad, 12 metres south of a grid line. Allow
                // the initially level chassis to settle onto the local slope.
                Camera at;
                at.planet=b;
                at.lon=w.siteLon();
                double line=w.siteLat()-15.5/w.sitePPD();
                at.lat=line-12/(rad*bodyRadius(b));
                at.yaw=0;
                at.alt=w.ground(at.lon,at.lat)+2.1;
                fleet::Session traverse("ArmoredCar/ArmoredCarEV.veh",at,w);
                array<bool,256> keys{};
                keys['S']=keys['P']=keys['1']=true;
                int unloaded=0;
                pilot::Effects::Treads trail;
                Camera stepStart=traverse.origin,stepEnd=stepStart;
                stepEnd.translate(1.4,0);
                trail.walk(stepStart,stepEnd);
                if(trail.marks.size()!=2 || !trail.marks.front().boot ||
                   trail.marks.front().y*trail.marks.back().y>=0)
                    throw runtime_error("Missing alternating boot impressions");
                trail.scour(1,stepEnd,.7);
                auto deposited=trail.marks.size();
                trail.scour(1,stepEnd,.7);
                if(deposited!=386 || trail.marks.size()!=deposited)
                    throw runtime_error("Landing wash deposition changed at rest");
                trail={};
                for(int frame=0;frame<900;frame++){
                    traverse.carControls(1./60,&keys);
                    traverse.advance(1./60,w);
                    trail.deposit(0,traverse);
                    keys={};
                    keys['A']=true;
                    if(frame>=180)
                        for(auto &wheel:traverse.vehicle.spec.wheels)
                            unloaded+=wheel.load<=0;
                }
                if(trail.marks.size()<200)throw runtime_error("Missing wheel impressions");
                {
                    Camera view=traverse.origin;
                    view.hour=b==Body::Moon?4599:4463;
                    view.yaw=3.141592653589793;view.pitch=-.57;
                    view.alt+=1.5;
                    D3D12_RESOURCE_DESC td={D3D12_RESOURCE_DIMENSION_TEXTURE2D,0,1280,720,1,1,g.format,{1,0},
                        D3D12_TEXTURE_LAYOUT_UNKNOWN,D3D12_RESOURCE_FLAG_ALLOW_RENDER_TARGET};
                    auto dst=g.make(td,D3D12_RESOURCE_STATE_COMMON);
                    g.beginObjects();
                    trail.draw(g,view);
                    if(!g.trackOffset.z || !any_of(g.trackPage.begin(),g.trackPage.end(),[](unsigned v){return v!=0;}))
                        throw runtime_error("Missing GPU tire imprint");
                    g.render(dst.Get(),view.frame(w,16.f/9,0));
                    dump(g,dst,b==Body::Moon?"build/moon-tracks.rgba":"build/mars-tracks.rgba");
                    g.beginObjects();
                }
                double beyond=(traverse.origin.lat-line)*rad*bodyRadius(b);
                cout<<"Traverse beyond post "<<beyond<<" m, unloaded wheel samples "<<unloaded<<endl;
                if(beyond<3 || unloaded)throw runtime_error("Planet off-pad wheel contact");
                // Drop the inverted cab onto the graded pad. Check the actual
                // authored points support it well above the emergency CG floor.
                Camera pad=at;
                pad.lon=w.siteLon();pad.lat=w.siteLat();pad.alt=datum+2;
                // The station now occupies the datum origin. Use clear apron west of it.
                pad.translate(-42,0);
                fleet::Session inverted("ArmoredCar/ArmoredCarEV.veh",pad,w);
                auto &hull=inverted.vehicle;
                if(hull.spec.contacts.size()!=12)throw runtime_error("Missing ArmoredCar contacts");
                hull.body.attitude=dyn::Q::rotation(dyn::X*3.141592653589793);
                inverted.origin.alt=datum+1.85;
                for(int frame=0;frame<480;frame++)inverted.advance(1./60,w);
                double low=1e6;
                int supporting=0;
                for(auto &p:hull.spec.contacts){
                    double gap=inverted.origin.alt-datum+hull.body.attitude.rotate(p.mount).z;
                    low=min(low,gap);
                    supporting+=gap<=0;
                }
                cout<<"Inverted cab height "<<inverted.origin.alt-datum<<" support points "<<supporting
                    <<" penetration "<<-low<<" speed "<<hull.body.velocity.length()<<endl;
                if(!(supporting>=3 && low>-.08 && inverted.origin.alt-datum>1 &&
                     hull.body.velocity.length()<.1 && hull.body.attitude.rotate(dyn::Z).z<-.8))
                    throw runtime_error("Inverted cab support");
                if(!inverted.rightVehicle(w))throw runtime_error("Recovery failed");
                for(int k=0;k<180;k++)inverted.advance(1./60,w);
                if(inverted.vehicle.body.attitude.rotate(dyn::Z).z<.94 || inverted.cabinKW<=0)
                    throw runtime_error("Recovery unstable");
                // Drive one side over a low rock at walking speed on a flat
                // pad. The same obstacle reaches the rear axle on a straight pass.
                fleet::Session slow("ArmoredCar/ArmoredCarEV.veh",pad,w);
                auto &car=slow.vehicle;
                car.body.attitude={};
                car.body.velocity={2,0,0};
                for(auto &wheel:car.spec.wheels)wheel.rate=2/wheel.radius;
                double minUp=1,peakLift=0;
                auto env=slow.environment();
                double level=datum-slow.origin.alt;
                bool struck=false;
                for(int j=0;j<1200;j++){
                    auto p=car.body.position;
                    slow.rockContact(3-p.x,1.04-p.y,level-p.z,.52,.7);
                    struck|=car.body.force.length()>0;
                    car.tick({},env,[&](dyn::V){return dyn::Ground{level,dyn::Z,dyn::Surface::Regolith};});
                    minUp=min(minUp,car.body.attitude.rotate(dyn::Z).z);
                    peakLift=max(peakLift,car.body.position.z);
                }
                cout<<"Low rock minimum up "<<minUp<<" peak lift "<<peakLift<<endl;
                if(!struck || minUp<.8 || peakLift>.6)throw runtime_error("Low-speed rock strike");
                bool checkedRock=false;
                w.rocks(at.lon,at.lat,120,[&](double x,double y,double h,double r,double,double aspect){
                    if(checkedRock || r*aspect<.55)return;
                    auto &body=traverse.vehicle.body;
                    auto &wheel=traverse.vehicle.spec.wheels.front();
                    auto arm=body.attitude.rotate(wheel.mount+dyn::Z*wheel.compression);
                    traverse.origin=at;
                    traverse.origin.translate(x-arm.x+r*.78+wheel.radius-.15,y-arm.y);
                    traverse.origin.alt=h-arm.z;
                    body.force={};
                    body.velocity={-3,0,0};
                    traverse.rockForces(w);
                    if(body.force.x<=0)throw runtime_error("No boulder reaction");
                    body.force={};
                    traverse.origin.alt+=10;
                    traverse.rockForces(w);
                    if(body.force.length()>0)throw runtime_error("Boulder collision above surface");
                    checkedRock=true;
                });
                if(!checkedRock)throw runtime_error("Missing planetary rock field");
                if(b==Body::Mars && !w.relief.empty()){
                    double peak=0;
                    for(int i=-20;i<=20;i++)peak=max(peak,w.looseSand(at.lon+i*.001,at.lat));
                    if(peak<.7 || w.looseSand(w.siteLon(),w.siteLat())!=0)
                        throw runtime_error("Invalid Mars sand coverage");
                }
                for (int east : {-190, 0, 190})
                    for (int north : {-140, 0, 140})
                    {
                        auto sample = w.contact(w.siteLon() + east / (bodyRadius(b)*rad*cos(w.siteLat()*rad)),
                                                w.siteLat() + north / (bodyRadius(b)*rad));
                        if (sample.quality != Contact::Regional || abs(sample.height-datum) > .01 || sample.normal.y < .999)
                            throw runtime_error("Base grading mismatch");
                    }
                auto seam = Patch::load(0,21600,b);
                if (seam.pixels != Patch::load(86400,21600,b).pixels)
                    throw runtime_error("Planetary longitude seam");
            }
            D3D12_RESOURCE_DESC desc = {D3D12_RESOURCE_DIMENSION_TEXTURE2D,
                                        0,
                                        1280,
                                        720,
                                        1,
                                        1,
                                        g.format,
                                        {1, 0},
                                        D3D12_TEXTURE_LAYOUT_UNKNOWN,
                                        D3D12_RESOURCE_FLAG_ALLOW_RENDER_TARGET};
            auto target = g.make(desc, D3D12_RESOURCE_STATE_COMMON);
#include "tests/world/hub_test.inl"
#include "tests/world/meridian_test.inl"
            for (int i = 0; i < int(size(places)); i++)
                if (places[i].body == b)
                {
                    Camera c;
                    c.enter(i, w, options.epochHours());
                    g.beginObjects();
                    if(places[i].clearance<5){
                        // Render surface views in daylight. The overhead LOD and shadow checks
                        // below require the original, elevated settlement viewpoints.
                        for(int k=0;k<720 && c.frame(w,1,0).sun.y<.3;k++)c.hour+=1;
                        string id=places[i].id;
                        bool six=id=="coprille" || id=="jezmesa" || id=="jezbed";
                        if(six || string(places[i].id)=="coprim" || string(places[i].id)=="jezdrive" || string(places[i].id)=="jezdelta"){
                            fleet::Session parked(six?"Kestrel/Kestrel.veh":"ArmoredCar/ArmoredCarEV.veh",c,w);
                            parked.u.brake=1;
                            for(int j=0;j<180;j++)parked.advance(1./60,w);
                            if(six){
                                parked.rig->cockpit=true;
                                Camera seat;
                                parked.draw(seat,g,w,false);
                                seat.hour=b==Body::Moon?191*24+15:185*24+23;
                                pilot::Scene nav;
                                nav.expedition.update(w,&parked,seat,.016,false);
                                nav.expedition.visible=true;
                                nav.expedition.draw(g,w,seat,&parked,false);
                                site.draw(g,w,seat);
                                g.render(target.Get(),seat.frame(w,16.f/9,0));
                                dump(g,target,"build/"+id+"-seat.rgba");
                                g.beginObjects();
                                Camera overlook=c;
                                overlook.alt+=95;
                                overlook.pitch=-22*rad;
                                overlook.hour=seat.hour;
                                site.draw(g,w,overlook);
                                g.render(target.Get(),overlook.frame(w,16.f/9,0));
                                dump(g,target,"build/"+id+"-survey.rgba");
                                g.beginObjects();
                            }
                            if(six)parked.rig->car.running=true;
                            parked.orbit=six?2.35:-1.34;
                            parked.elevation=six?.26:.09;
                            parked.zoom=six?1.23:.86;
                            parked.rig->cockpit=false;
                            Camera side;
                            parked.draw(side,g,w,false);
                            // Match the daylight shortcuts, measured from 21 June 2026 UTC.
                            side.hour=b==Body::Moon ? 191*24+15 : 185*24+23;
                            side.viewZoom=1.22;
                            site.draw(g,w,side);
                            g.render(target.Get(),side.frame(w,16.f/9,0));
                            dump(g,target,string("build/")+places[i].id+"-parked.rgba");
                            // Isolate terrain triangles under each tire.
                            // A loaded suspension alone cannot detect GPU filtering errors.
                            g.beginObjects();
                            Camera top=parked.origin;
                            top.alt+=6;
                            top.pitch=-90*rad;
                            top.yaw=0;
                            auto frame=top.frame(w,16.f/9,0);
                            g.render(target.Get(),frame);
                            ostringstream depth;
                            dump(g,g.depth,"",&depth,true);
                            auto pixels=depth.str();
                            double worstGap=0;
                            for(auto &wheel:parked.vehicle.spec.wheels){
                                auto arm=parked.vehicle.body.attitude.rotate(wheel.mount+dyn::Z*wheel.compression);
                                Camera point=parked.origin;
                                point.translate(arm.x,arm.y);
                                double gap=point.alt+arm.z-wheel.radius-w.ground(point.lon,point.lat);
                                if(!(abs(gap)<.025 && wheel.load>0)){cout<<id<<" tire "<<wheel.mount.x<<","<<wheel.mount.y<<" gap "<<gap<<" load "<<wheel.load<<endl;throw runtime_error("Parked EV tire contact");}
                                double distance=top.alt-w.ground(point.lon,point.lat);
                                int col=int(640*(1+arm.x/(distance*frame.frustum.y)));
                                int row=int(360*(1-arm.y/(distance*frame.frustum.w)));
                                if(col<0 || col>=1280 || row<0 || row>=720)throw runtime_error("Tire outside depth probe");
                                float z;
                                memcpy(&z,pixels.data()+4*(1280*row+col),4);
                                if(!(z>0))throw runtime_error("Missing ground depth");
                                // Invert the reversed-Z projection at the sampled pixel centre.
                                double range=.08/z;
                                Camera sample=top;
                                sample.translate(((col+.5)/640-1)*frame.frustum.y*range,
                                                 (1-(row+.5)/360)*frame.frustum.w*range);
                                worstGap=max(worstGap,abs(top.alt-range-w.ground(sample.lon,sample.lat)));
                            }
                            cout<<places[i].id<<" peak GPU ground error "<<worstGap*1000<<" mm"<<endl;
                            if(worstGap>.025)throw runtime_error("Rendered terrain differs from tire contact");
                            g.beginObjects();
                        }
                        if(!w.local.empty())site.draw(g,w,c);
                    }
                    else if(places[i].clearance<1000 && !w.local.empty())
                    {
                        for(int k=0;k<720 && (c.frame(w,1,0).sun.y<.35 || c.frame(w,1,0).sun.y>.66);k++)c.hour+=1;
                        cout << places[i].id << " sun " << c.frame(w,1,0).sun.y << " hour " << c.hour << endl;
                        checkPlanetSoil(g, target, w, c);
                        // Isolate terrain casters with no structures in the draw list.
                        {
                            Camera overlook=c;
                            overlook.alt=w.ground(c.lon,c.lat)+5200;
                            overlook.pitch=-65*rad;
                            overlook.yaw=0;
                            Frame low=overlook.frame(w,16.f/9,0);
                            const float elevation=b==Body::Moon?.07f:.095f;
                            low.sun={sqrtf(1-elevation*elevation),elevation,0,low.sun.w};
                            g.beginObjects();
                            auto captureRidge=[&](bool enabled){
                                g.terrainShadows=enabled;
                                g.render(target.Get(),low);
                                ostringstream pixels;
                                dump(g,target,"",&pixels,true);
                                dump(g,target,string("build/")+bodyNames[int(b)]+(enabled?"-ridge.rgba":"-open.rgba"));
                                return pixels.str();
                            };
                            auto open=captureRidge(false);
                            UINT updates=g.ridgeUpdates;
                            auto shaded=captureRidge(true);
                            g.render(target.Get(),low);
                            size_t darker=0;
                            for(size_t j=0;j<open.size();j+=4)
                                darker+=(unsigned char)open[j]>(unsigned char)shaded[j]+5;
                            cout<<bodyNames[int(b)]<<" ridge shadow pixels "<<darker<<endl;
                            if(darker<500 || g.ridgeUpdates!=updates+1)
                                throw runtime_error("Planetary terrain shadow or cache failure");
                        }
                        if(b==Body::Moon){
                            for(int altitude:{3,17}){
                                Camera dish=c;
                                dish.lon=w.siteLon();dish.lat=w.siteLat();
                                dish.translate(270,-54);
                                dish.alt=w.ground(w.siteLon(),w.siteLat())+altitude;
                                dish.clearance=2;dish.yaw=0;dish.pitch=(altitude==3?22:-30)*rad;
                                dish.viewZoom=1.65;
                                g.beginObjects();
                                site.draw(g,w,dish);
                                g.render(target.Get(),dish.frame(w,16.f/9,0));
                                dump(g,target,"build/dish-"+to_string(altitude)+".rgba");
                            }
                        }
                        for(double height : {25000., 6000., 4020., 3980., 1200., 10.})
                        {
                            Camera probe=c;
                            // The approach cameras are hundreds of metres off centre.
                            // Centre transition probes so height equals slant distance.
                            if(height==3980 || height==4020){
                                probe.lon=w.siteLon();probe.lat=w.siteLat();
                            }
                            probe.alt=w.ground(probe.lon,probe.lat)+height;
                            g.beginObjects();
                            site.draw(g,w,probe);
                            if(g.meshes.empty())throw runtime_error("Missing settlement LOD");
                            if(height>=3980 && height<6000){
                                probe.viewZoom=5;
                                if((height>4000)!=(site.distant && g.meshes.size()==2 && g.meshes[0].vertices.BufferLocation==
                                    site.distant->GetGPUVirtualAddress()))throw runtime_error("Incorrect settlement LOD transition");
                            }
                            if (height >= 3980)
                            {
                                probe.pitch = -90 * rad;
                                probe.yaw = 0;
                                g.render(target.Get(), probe.frame(w, 16.f / 9, 0));
                                dump(g, target, string("build/") + places[i].id + "-" + to_string(int(height)) + ".rgba");
                            }
                        }
                        g.beginObjects();
                        site.draw(g,w,c);
                        if(g.meshes.empty() || w.contact(c.lon,c.lat).quality!=Contact::Regional)
                            throw runtime_error("Missing site mesh or regional ground");
                        checkPlanetShadows(g, target, w, c);
                    }
                    g.render(target.Get(), c.frame(w, 16.f / 9, 0));
                    dump(g, target, string("build/") + places[i].id + ".rgba");
                }
            checkPlanetNight(g, target, w);
        }
        return 0;
    }
    Launch config;
    if(mode=="--cloud-test")config.selectScenario("CloudFlight.xml");
    const bool hardwareFlight=earthFlight && argc==7 && string(argv[5])=="--install-profile";
    const bool qualificationRoute=mode=="--earth-route" && (argc==4 || (argc==5 && (string_view(argv[4])=="roads" || string_view(argv[4])=="hawaii-roads" || string_view(argv[4])=="swiss"))) &&
        (string(argv[3])=="balanced" || string(argv[3])=="ultra");
    if(profileBenchmark || (mode=="--earth-route" && !qualificationRoute) || (earthFlight && !hardwareFlight))config.loadDensity();
    if(qualificationRoute)launcher::Panel::applyGraphics(config,launcher::Panel::profilesGfx[string(argv[3])=="balanced"?1:3]);
    if(mode=="--journey-test"){
        config.location=placeIndex("slc");
        launcher::Panel::applyGraphics(config,launcher::Panel::profilesGfx[balancedJourney?1:planet::earth::limitMiB && planet::earth::limitMiB<=4096?0:3]);
    }
    bool phaseRoute=mode=="--earth-route" && argc==4 && (string(argv[3])=="normal" || string(argv[3])=="low");
    if(phaseRoute && string(argv[3])=="low")launcher::Panel::applyGraphics(config,launcher::Panel::profilesGfx[0]);
    int flightSeconds=0;
    string exercise=earthFlight && argc>2?argv[2]:"";
    if(earthFlight){
        string variant=argc==6?argv[5]:"";
        if((!hardwareFlight && argc!=5 && argc!=6) || (argc==6 && variant!="low" && variant!="no-clouds" && variant!="no-ao" && variant!="no-clutter") ||
           (exercise!="slc" && exercise!="oahu" && exercise!="downtown" && exercise!="wasatch" &&
            exercise!="coast" && exercise!="deck" && exercise!="kslc34r") ||
           (string(argv[3])!="desktop" && string(argv[3])!="stereo" && string(argv[3])!="xr"))
            throw runtime_error("--earth-flight slc|oahu|downtown|wasatch|coast|deck|kslc34r desktop|stereo|xr SECONDS [low|no-ao|no-clouds|no-clutter|--install-profile DIR]");
        size_t used=0;
        flightSeconds=stoi(argv[4],&used);
        if(used!=strlen(argv[4]) || flightSeconds<1 || flightSeconds>600)
            throw runtime_error("Flight duration must be 1 to 600 seconds");
        if(hardwareFlight){
            filesystem::path dir=argv[6];
            auto seed=dir/"initial-graphics.txt";
            if(!filesystem::is_regular_file(seed))throw runtime_error("Missing installer recommendation");
            launcher::Panel::initialGraphics(config,string(argv[3])!="desktop",dir,seed);
            cout<<"Earth graphics";
            for(int value:launcher::Panel::graphicsValues(config))cout<<" "<<value;
            cout<<endl;
        }
        config.location=placeIndex(exercise=="coast"?"oahu":exercise=="deck"?"slc":exercise);
        if(exercise=="deck"){
            config.cloudOverride=true;
            config.setCloudLayer({"3000","4800","1","2","8","2"});
        }
        config.vr=string(argv[3])=="xr";
        if(variant=="low")launcher::Panel::applyGraphics(config,launcher::Panel::profilesGfx[0]);
        if(variant=="no-clouds")config.clouds=0;
        if(variant=="no-ao")config.ao=0;
        if(variant=="no-clutter")config.density={0,0,0};
    }
    if(imageryOverride)config.arguments(argc-1,argv+1);
    bool tour = mode=="--tour" || mode=="--tour-preview";
    if(recoveryTest)config.selectScenario("TrumanRecovery.xml");
    else if(placementTest)config.selectScenario("MauiAirWing.xml");
    else if(tour || mode=="--carrier-test")config.selectScenario("Truman.xml");
    optional<editorLaunch::Ocean> editorOcean;
    recording::Archive previous;
    unsigned resumeFormat=resume::version;
    bool resuming=false;
    double sessionSeconds=0;
    if (!utility)
    {
        bool headset=any_of(argv+1,argv+argc,[](const char* s){return string_view(s)=="--vr";});
        launcher::Panel::initialGraphics(config,headset,input::profile().parent_path());
        if(mode=="--session-view"){
            if(argc!=2)throw runtime_error("Use --session-view on its own");
            previous=resume::read(resume::path(),resumeFormat);
            resume::launch(previous,config,resumeFormat);
            resuming=true;
        }else if(mode=="--from-world-editor"){
            if(argc!=3)throw runtime_error("Expected one World Editor launch argument");
            editorOcean=editorLaunch::decode(argv[2],config);
            mode.clear(); // use the normal interactive launcher
        }else if (!mode.empty())
            config.arguments(argc, argv);
        auto loadOperator=[&]{
            input::selectActor(config.actor);
            pilot::Actor selected;
            selected.load(pilot::resolve("actors",config.actor));
            input::actorDefaults=selected.mapped;
            input::loadProfiles();
            input::loadControllerRegistry();
        };
        loadOperator();
        input::enumerate();
        input::refreshControllers();
        if (mode.empty() || (argc == 3 && mode == "--actor"))
        {
            try{
                auto file=resume::path();
                if(!editorOcean && filesystem::exists(file))previous=resume::read(file,resumeFormat);
            }catch(const exception &e){cerr<<"Resume unavailable: "<<e.what()<<endl;}
            if (!launcher::show(config,previous.reading,resuming))return 0;
            if(resuming){
                resume::launch(previous,config,resumeFormat);
                loadOperator();
                input::refreshControllers();
            }else previous={};
        }
    }
    if(!resuming)config.scenarioClouds();
    if(orbitEntry(places[config.location])){
        if(!config.vehicle.empty()||!config.scenario.empty())
            throw runtime_error("Orbital views require the free camera. Choose a surface entry for vehicles.");
        config.orbitName=bodyNames[int(places[config.location].body)];
        config.location=placeIndex("slc");
    }
    if(outerWorld(places[config.location].body)&&config.space)
        throw runtime_error("Select the orbital entry for this world to explore from space.");
    char profileFlag[2]={};
    unique_ptr<simperf::Trace> trace;
    if(profileBenchmark || ((earthFlight || !utility || mode=="--vr-test" || mode=="--smoke" || mode=="--route") &&
       GetEnvironmentVariableA("SIM2027_PROFILE",profileFlag,2)==1 && profileFlag[0]=='1'))
        trace=make_unique<simperf::Trace>(profileBenchmark);
    if(!temperatureAtlas.load())cerr<<"Temperature atlas unavailable, using analytic seasonal fallback"<<endl;
    World world(places[config.location].body);
    if(trace)trace->sample("world_cpu");
    if (mode == "--math")
    {
        XR testXR;
        XrPosef head{{}, {1, 2, 3}};
        for (float yaw : {-2.7f, 0.f, 1.2f})
        {
            XMFLOAT4 q;
            XMStoreFloat4(&q, XMQuaternionRotationRollPitchYaw(.4f, yaw, -.3f));
            head.orientation = {q.x, q.y, q.z, q.w};
            testXR.recenterAt(head);
            auto pose = testXR.center;
            auto r = pose.orientation;
            if (pose.position.x != 1 || pose.position.y != 2 || pose.position.z != 3 ||
                r.x != 0 || r.z != 0 || abs(r.y-sinf(yaw*.5f)) > 1e-5f || abs(r.w-cosf(yaw*.5f)) > 1e-5f)
                throw runtime_error("VR recenter position or heading");
            head.orientation = {.70710678f, 0, 0, .70710678f};
            testXR.recenterAt(head);
            if (testXR.center.orientation.y != r.y)
                throw runtime_error("VR recenter vertical gaze");
        }
        return verifyTransforms(world);
    }
    if (mode == "--test")
    {
        for (int i = 0; i < 288; i++)
            if (filesystem::file_size("data/earth/" + to_string(i) + ".bin") != 25920000)
                return 1;
        double airport = world.ground(-111.977, 40.788);
        cout << "Airport " << airport << " m" << endl;
        if (airport < 1270 || airport > 1310 || world.ground(-111.677, 40.58) < 2100)
            return 1;
        auto a = Patch::load(0, 1024), b = Patch::load(86400, 1024);
        if (a.pixels != b.pixels || wrap(181) != -179)
            return 1;
        return 0;
    }
    GPU gpu;
    unique_ptr<XR> xr;
    gpu.trace=trace.get();
    gpu.imageryQuality=config.imageryQuality;
    bool vrTest = mode == "--vr-test";
    bool vr = config.vr || vrTest;
    if (vr || mode == "--probe")
    {
        xr = make_unique<XR>();
        xr->open(gpu);
        if (!vr)
            return 0;
    }
    else
        gpu.init();
    if ((world.body == Body::Earth || config.space || (!utility && config.vehicle.empty() && config.scenario.empty())) &&
        (earthFlight || profileBenchmark || mode=="--earth-route" || tour || !utility || mode == "--airport-test" || mode == "--lighting-test" || mode=="--cloud-test" || mode=="--hawaii-test" || mode == "--route" || mode == "--clutter-test" || mode == "--canopy-test" || mode == "--glass-test" || mode=="--cockpit-glass-test" || vrTest))
        gpu.density = config.density;
    gpu.surfaceDetail = config.surfaceDetail;
    if(!config.surfaceProfile.empty())gpu.surfaceProfileFile=config.surfaceProfile;
    if (!utility && world.body != Body::Earth)
        gpu.density = config.density;
    gpu.seaState = world.seaState = config.seaState;
    sea::Controls waterControls;
    waterControls.start(config.scenario,config.weather);
    if(editorOcean && config.scenario.empty())editorOcean->apply(waterControls,config.weather);
    gpu.waterDetail = config.waterDetail;
    gpu.runwayDetail = config.runwayDetail;
    gpu.roadDetail = config.roadDetail;
    gpu.whitecaps = config.whitecaps;
    gpu.ao = config.ao;
    gpu.clouds=utility && !earthFlight && !vrTest && !tour && !profileBenchmark && mode!="--earth-route" ? 0 : config.clouds;
    gpu.planetaryWeather=earthFlight || profileBenchmark || mode=="--earth-route" || mode=="--raceta-test" || !utility || tour || vrTest || mode=="--weather-test" || mode=="--cloud-test" ||
        mode=="--cloud-pan" || mode=="--cloud-flight" || mode=="--cloud-shape" || mode=="--cloud-entry";
    if(config.weather.ground.airport.enabled){
        auto &ap=config.weather.ground.airport;
        ap.resolve(airfield::catalog().sites);
        for(int i=0;i<ap.count;++i)if(ap.rule(i).site<0)
            cerr<<"Unavailable airport weather target "<<ap.rule(i).id<<", ignoring this rule"<<endl;
    }
    gpu.weather=config.weather;
    gpu.weatherLon=places[config.location].lon;gpu.weatherLat=places[config.location].lat;
    const double surfaceStart=utility?0.:config.epochHours();
    world.roadWeather=config.weather.ground;
    world.roadWeatherSeed=config.weather.seed;
    world.roadWeatherStart=surfaceStart-config.editor.meltOffset;
    if(gpu.planetaryWeather && !utility)gpu.weatherEpoch=surfaceStart;
    if(utility && mode.rfind("--cloud-",0)==0 && mode!="--cloud-test"){
        gpu.weatherLon=-111.97468;gpu.weatherLat=40.788;
    }
    gpu.cloudBase=config.cloudBase; gpu.cloudTop=config.cloudTop; gpu.cloudCover=config.cloudCover;
    gpu.cloudDensity=config.cloudDensity; gpu.cloudEast=config.cloudEast; gpu.cloudNorth=config.cloudNorth;
    auto applyWeatherAt=[&](double lon,double lat,double alt,double hour){
        const auto &d=config.weather.dynamic;
        auto &model=config.weather.thermal;
        if((!d.enabled && !model.mode) || world.body!=Body::Earth){weatherTemperature={};return;}
        double elapsed=max(0.,hour-world.roadWeatherStart);
        gpu.updateWeather(config.weather,lon,lat,alt,hour,elapsed,config.cloudCover);
        if(model.mode)gpu.prepareClimate(world,lon,lat);
        if(config.editor.active && !config.editor.fog)gpu.weather.presetAir(0);
        if(d.enabled && d.autoSurface)world.roadWeather=gpu.weather.ground;
        if(model.mode)world.roadWeather.track=gpu.weather.ground.track;
        weatherTemperature={d.enabled?d.at(elapsed).temperature:d.temperature,d.lapse};
    };
    if(!utility)applyWeatherAt(gpu.weatherLon,gpu.weatherLat,0.,surfaceStart);
    gpu.directional = config.directional;
    gpu.environmentReflections=config.environmentReflections;
    gpu.normalStrength = .5f * config.normals;
    gpu.autoExposure=earthFlight || profileBenchmark || !utility || tour || vrTest;
    if(config.editor.active){
        const auto &p=config.editor;
        gpu.buildingDetail=GPU::BuildingDetail(p.buildings);
        gpu.orbitalAirMode=p.orbit;
        gpu.orbitalOzone=p.ozone;
        gpu.editorClearAir=!p.fog && (world.body==Body::Earth || world.body==Body::Mars || world.body==Body::Titan);
        gpu.editorCloudLayer=p.clouds && (world.body==Body::Mars || world.body==Body::Titan);
        if(!p.fog)gpu.weather.presetAir(0);
        if(world.body==Body::Earth){
            gpu.autoExposure=p.tone==1 || p.tone==2;
            gpu.exposureLock=p.tone==2;
            gpu.exposureBias=p.tone ? p.ev : 0.f;
            gpu.fixedTone=p.tone==3 ? GPU::FixedTone::Simulator :
                p.tone==4 ? GPU::FixedTone::GlobeDemo : GPU::FixedTone::Clamp;
        }
    }
    if(trace){
        trace->system<<"vr="<<vr<<"\nclouds="<<gpu.clouds<<"\nao="<<gpu.ao<<"\nvolumetrics="<<gpu.weather.lightingQuality
            <<"\ndensity="<<gpu.density[0]<<','<<gpu.density[1]<<','<<gpu.density[2]
            <<"\nwater="<<gpu.waterDetail<<"\nroads="<<gpu.roadDetail<<"\nrunway="<<gpu.runwayDetail
            <<"\nimagery_quality="<<gpu.imageryQuality<<"\nhawaii_installed="<<filesystem::exists("data/hawaii/index.bin")<<endl;
        trace->sample("device");
    }
    gpu.pipeline();
    if (vr) gpu.selectOutput(xr->format, true);
    if(trace)trace->sample("pipeline");
    const auto &entry = places[config.location];
    world.init(gpu, entry.lon, entry.lat,!orbitEntry(entry));
    if(world.body==Body::Venus && world.native){
        world.native->venusView=config.venusView;
        if(config.venusDay)world.native->seekDay=true;
    }
    if(trace)trace->sample("world_gpu");
#include "tests/world/earth_route.inl"
#include "tests/world/earth_flight.inl"
    if(imageryTest){
        auto check=[&](int slot,UINT width,int levels){
            auto d=gpu.textures[slot]->GetDesc();
            if(d.Width!=width || d.MipLevels!=levels)
                throw runtime_error("Unexpected imagery dimensions in slot "+to_string(slot));
        };
        int skip=planet::earth::shared?planet::earth::mip(gpu.imageryQuality,0,gpu.earthBudget):3-gpu.imageryQuality;
        int overview=planet::earth::shared?planet::earth::overviewMip(gpu.earthBudget):0;
        check(2,10800>>overview,10-overview);
        int airportSkip=planet::earth::shared && planet::earth::tiles().airport?max(2,skip):skip;
        check(6,16384>>airportSkip,10-airportSkip);
        check(30,16384>>skip,9-skip);
        check(13,1,1);
        world.streamImagery(gpu,-157.92,21.32);
        check(6,512,5);
        check(30,512,4);
        if(HawaiianIslands::get().count){
            check(13,904,1);
            check(14,1024>>skip,8-skip);
            if(filesystem::exists("data/hawaii/airports.bc7"))check(15,8192>>skip,10-skip);
            auto resident=gpu.textures[13].Get();
            world.streamImagery(gpu,179,25);
            world.streamImagery(gpu,-150,25);
            if(resident!=gpu.textures[13].Get())throw runtime_error("Island residency lost at boundary");
        }
        world.streamImagery(gpu,-111.977,40.788);
        check(13,1,1);
        check(3,12288>>skip,10-skip);
        check(6,16384>>airportSkip,10-airportSkip);
        check(30,16384>>skip,9-skip);
        if(gpu.localTint.width!=96)throw runtime_error("Unexpected lighting mip");
        cout<<"Regional imagery round trip passed at quality "<<gpu.imageryQuality<<endl;
        return 0;
    }
    fleet::PlanetSite sites[3];
    SpaceFlight flight;
    OrbitAtlas atlas;
    atlas.venusView=config.venusView;
    if(!config.orbitName.empty()){
        if(config.space||!config.vehicle.empty()||!config.scenario.empty()||world.body!=Body::Earth)
            throw runtime_error("Use --orbit NAME on its own or with --vr");
        for(int i=0;i<int(size(atlas.targets));++i)
            if(!_stricmp(config.orbitName.c_str(),atlas.targets[i].name))atlas.select(gpu,i);
        if(atlas.id<0)throw runtime_error("Unknown orbital destination "+config.orbitName);
        if(config.iceSurface)atlas.land(gpu);
    }
    if(config.space && config.vehicle.empty() && config.scenario.empty())flight.preload(world,gpu);
    if (!utility)
        camera.enter(config.location, world, config.epochHours());
    pilot::Actor actor;
    pilot::Scene scene;
    bool playing = !config.vehicle.empty() || !config.scenario.empty();
    if (!utility)
        actor.load(pilot::resolve("actors", config.actor));
    if(mode=="--cloud-test")actor.load("actors/Actor1.XML");
    if (playing)
    {
        scene.init(config, world, actor);
    }
    if(resuming){
        resume::snapshot(previous,world,gpu,camera,scene,flight,atlas,waterControls,sessionSeconds,actor,resumeFormat);
        previous={};
    }
    if(mode=="--session-view"){
        // Read-only checkpoint capture. Keep the saved camera and both clocks
        // fixed while the terrain streams and the exposure history settles.
        if(world.body!=Body::Earth || atlas.id>=0 || flight.active)
            throw runtime_error("Session view requires an Earth surface checkpoint");
        gpu.weatherEpoch=camera.hour;
        gpu.surfaceClockOffset=camera.hour-surfaceStart+config.editor.meltOffset;
        const auto deadline=chrono::steady_clock::now()+chrono::seconds(60);
        for(;;){
            world.stream(gpu,camera.lon,camera.lat,camera.alt,false,camera.viewZoom);
            if(!world.roadWork.valid()&&!world.pavementWork.valid()&&!world.job.valid()&&
               !world.patchWork.valid()&&!world.detailWork.valid()&&!world.tileWork.valid())break;
            if(chrono::steady_clock::now()>deadline)throw runtime_error("Session terrain did not settle");
            Sleep(2);
        }
        auto target=gpu.make({D3D12_RESOURCE_DIMENSION_TEXTURE2D,0,1280,720,1,1,gpu.format,{1,0},
            D3D12_TEXTURE_LAYOUT_UNKNOWN,D3D12_RESOURCE_FLAG_ALLOW_RENDER_TARGET},D3D12_RESOURCE_STATE_COMMON);
        auto frame=camera.frame(world,1280.f/720,float(sessionSeconds),false,false);
        for(int i=0;i<8;++i){
            Camera view=camera;
            if(playing)scene.draw(view,gpu,world,false);
            else gpu.beginObjects();
            gpu.render(target.Get(),frame);
        }
        filesystem::create_directories("build");
        dump(gpu,target,"build/session-view.rgba");
        resume::desktopHint(gpu,1280,720);
        gpu.render(target.Get(),frame);
        dump(gpu,target,"build/session-paused.rgba");
        cout<<setprecision(16)<<"Session view lon/lat/alt "<<camera.lon<<' '<<camera.lat<<' '<<camera.alt
            <<" yaw/pitch "<<camera.yaw/rad<<' '<<camera.pitch/rad<<" zoom "<<camera.viewZoom
            <<" epoch hours "<<camera.hour<<" elapsed seconds "<<sessionSeconds<<" water seconds "<<world.waterTime
            <<" cloud cover "<<gpu.cloudCover<<" wetness "<<gpu.weather.ground.wet<<endl;
        return 0;
    }
    if(playing){
        // Upload visible vehicle meshes before starting the simulation clock.
        scene.draw(camera, gpu, world, config.vr);
    }
    shared_ptr<fleet::Session> drive;
    bool resetting = false;
    auto spawn = [&] {
        camera.enter(config.location, world, config.epochHours());
        drive = make_unique<fleet::Session>(config.vehicle, camera, world);
        drive->draw(camera, gpu, world, config.vr);
    };

#include "tests/rendering/weather_test.inl"
#include "tests/rendering/cloud_pan.inl"
#include "tests/rendering/cloud_test.inl"
#include "tests/world/airport_test.inl"
#include "tour.inl"
if(mode=="--titan-test"){
        auto target=gpu.make({D3D12_RESOURCE_DIMENSION_TEXTURE2D,0,1440,900,1,1,gpu.format,{1,0},
            D3D12_TEXTURE_LAYOUT_UNKNOWN,D3D12_RESOURCE_FLAG_ALLOW_RENDER_TARGET},D3D12_RESOURCE_STATE_COMMON);
        atlas.select(gpu,13);
        auto captureTitan=[&](string label){
            auto f=atlas.frame(camera,world,1.6f,2,false);
            auto ms=gpu.render(target.Get(),f);
            string file="build/titan-"+label+".rgba";
            dump(gpu,target,file);
            cout<<label<<" "<<f.sun.y<<" "<<ms<<" ms"<<endl;
        };
        captureTitan("orbit");
        atlas.infrared=true;
        atlas.distance=2.35f;
        captureTitan("infrared");
        atlas.longitude=3.14159f;
        captureTitan("reverse");
        atlas.infrared=false;
        for(int site=0;site<5+int(size(titanLookouts));site++){
            atlas.selectTitanSite(gpu,site);
            if(site>=5){
                auto &v=titanLookouts[site-5];
                if(placeIndex(v.id)<0 || siteNumber(Body::Titan,v.lat)!=site ||
                   !atlas.titanPassable(v.lon,v.lat))
                    throw runtime_error(string("Invalid Titan overlook ")+v.id);
                cout<<v.id<<" dry ground "<<atlas.ground(0,0)<<" m"<<endl;
            }
            if(site==0){
                auto low=atlas.frame(camera,world,1.6f,2,false);
                low.solar[14].y=atlas.ground(atlas.east,atlas.north)+.28f;
                gpu.render(target.Get(),low);
                dump(gpu,target,"build/low-cobbles.rgba");
            }
            captureTitan(to_string(site));
            if(site==2){
                // Oblique, fixed camera for checking wave direction and motion.
                atlas.north=62;atlas.lift=4;atlas.tilt=-.42f;atlas.heading=.51f;
                captureTitan("shallows");
                auto later=atlas.frame(camera,world,1.6f,2,false);
                later.solar[14].w+=1.5f;
                gpu.render(target.Get(),later);
                dump(gpu,target,"build/titan-shallows-later.rgba");
                atlas.home();
            }
            if(site==0){
                gpu.editorClearAir=true;
                // Same ground and sun, different terrain-page origins.
                for(int j=0;j<3;j++){
                    auto [lon,lat]=atlas.homeChart().ll(j==1?910:0,0);
                    atlas.stream(gpu,lon,lat);
                    auto [x,z]=atlas.chart().xy(atlas.homeChart().lon,atlas.homeChart().lat);
                    atlas.east=x;atlas.north=z;
                    atlas.tilt=-.43f;
                    auto closeView=atlas.frame(camera,world,1.6f,2,false);
                    closeView.solar[14].y=atlas.ground(x,z)+.85f;
                    closeView.sun={j==2?-.8f:.8f,.48f,.36f,0};
                    gpu.render(target.Get(),closeView);
                    dump(gpu,target,"build/titan-clear-rock"+to_string(j)+".rgba");
                }
                {
                    auto a=readFile("build/titan-clear-rock0.rgba");
                    auto b=readFile("build/titan-clear-rock1.rgba");
                    size_t changed=0;
                    for(size_t j=0;j<a.size();j+=4)
                        changed+=abs(int((unsigned char)a[j])-int((unsigned char)b[j]))>12;
                    cout<<"Titan page handoff changed "<<changed<<" red samples by >12 levels"<<endl;
                    if(changed>1440*900/100)throw runtime_error("Titan stone registration changed across pages");
                }
                atlas.home();
                for(int alt:{900,5300,28000,608000}){
                    auto f=atlas.frame(camera,world,1.6f,2,false);
                    float pitch=alt>50000?-1.3f:-.49f;
                    f.right={1,0,0,0};f.forward={0,sinf(pitch),cosf(pitch),0};
                    f.up={0,cosf(pitch),-sinf(pitch),0};
                    f.solar[14].y=float(alt);
                    f.backdropOnly=alt>40000;
                    f.sun={.8f,.48f,.36f,0};
                    gpu.render(target.Get(),f);
                    dump(gpu,target,"build/titan-clear-"+to_string(alt)+".rgba");
                }
                // Oblique editor view across the 8 m / 64 m DEM transition.
                constexpr double lon=167.75069199583,lat=-10.6444816798031;
                atlas.stream(gpu,lon,lat);
                auto [x,z]=atlas.chart().xy(lon,lat);
                atlas.east=x;atlas.north=z;
                atlas.lift=float(2173.05403512144*.3048)-atlas.ground(x,z)-1.7f;
                atlas.heading=float(-21.2115149710996*rad);
                atlas.tilt=float(-24.35070629306*rad);
                auto oblique=atlas.frame(camera,world,1.6f,2,false);
                oblique.sun={.8f,.48f,.36f,0};
                gpu.render(target.Get(),oblique);
                dump(gpu,target,"build/titan-clear-oblique.rgba");
                atlas.home();
                atlas.stream(gpu,atlas.homeChart().lon,atlas.homeChart().lat);
                gpu.editorClearAir=false;
            }
            auto stereo=gpu.make({D3D12_RESOURCE_DIMENSION_TEXTURE2D,0,2160,2160,1,1,gpu.format,{1,0},
                 D3D12_TEXTURE_LAYOUT_UNKNOWN,D3D12_RESOURCE_FLAG_ALLOW_RENDER_TARGET},D3D12_RESOURCE_STATE_COMMON);
            vector<double> timings;
            for(int sample=0;sample<12;sample++){
                double ms=0;
                for(float x:{-.032f,.032f}){
                    auto eye=atlas.frame(camera,world,1,float(sample)*.01f,true);
                    eye.right.w=x;eye.frustum={-1,1,-1,1};
                    ms+=gpu.render(stereo.Get(),eye);
                }
                if(sample>=2)timings.push_back(ms);
            }
            sort(timings.begin(),timings.end());
            gpu.measureEarth();
            cout<<"Titan stereo ms/pair "<<timings[5]<<" max "<<timings.back()
                <<" local MiB "<<gpu.earthUsage<<" / "<<gpu.earthBudget<<endl;
            atlas.mode(OrbitAtlas::Rotor);
            for(int j=0;j<720;j++)atlas.advanceTitan(1.f/60,0,0,1);
            if(atlas.lift<30)throw runtime_error("Rotor ascent");
            atlas.tilt=-.41f;captureTitan("air"+to_string(site));
            auto startEast=atlas.east,startNorth=atlas.north;
            atlas.mode(OrbitAtlas::Wing);
            for(int j=0;j<300;j++)atlas.advanceTitan(1.f/60,.4f,.25f,0);
            if(atlas.ride!=OrbitAtlas::Wing||hypot(atlas.east-startEast,atlas.north-startNorth)<40)throw runtime_error("Wing flight");
            if(site==3 && filesystem::exists("data/orbit/TitanHydro.bin")){
                // Follow the same rolling DEM from a mapped bend through the
                // mouth to the reconstructed inlet. Check both sides of a rebase.
                struct View {const char* label;double lon,lat;float heading,height;};
                for(auto v:{View{"bend",117.13379,73.48728,320,290},
                            View{"mouth",114.41286,74.26044,320,380},
                            View{"inlet",112.83,74.70,340,320}}){
                    float remote=atlas.terrainAt(v.lon,v.lat);
                    atlas.stream(gpu,v.lon,v.lat);
                    auto [x,z]=atlas.chart().xy(v.lon,v.lat);
                    float contact=atlas.ground(x,z);
                    cout<<v.label<<" remote "<<remote<<" contact "<<contact<<endl;
                    if(!(abs(remote)<.1 && abs(contact)<.1))
                        throw runtime_error("Titan liquid contact across page transition");
                    atlas.east=x;atlas.north=z;atlas.lift=v.height;
                    atlas.heading=float(v.heading*rad);atlas.tilt=-.45f;
                    captureTitan(v.label);
                    if(string_view(v.label)=="inlet"){
                        // Hold the azimuth on the distant coast while climbing.
                        atlas.tilt=-.16f;
                        for(int h:{80,500,1800,4500}){
                            atlas.lift=float(h);
                            captureTitan("horizon"+to_string(h));
                            if(h==4500){
                                // At this pitch every ray in the lower strip hits
                                // the inlet or a bank beyond the old 2 km mesh.
                                ostringstream depth;
                                dump(gpu,gpu.depth,"",&depth,true);
                                auto pixels=depth.str();
                                for(int col=180;col<1440;col+=180){
                                    float z;
                                    memcpy(&z,pixels.data()+4*(1440*820+col),4);
                                    if(!(z>0 && .08/z>5000 && .08/z<12000))
                                        throw runtime_error("Missing distant Titan terrain");
                                }
                            }
                        }
                    }
                }
            }
        }
        atlas.site=0;atlas.land(gpu);atlas.mode(OrbitAtlas::Probe);
        atlas.tilt=-.52f;captureTitan("entry");
        for(int j=0;j<6602;j++){
            atlas.advanceTitan(1.f/60,0,0,0);
            if(j==1300){atlas.tilt=1.47f;captureTitan("chute");}
            if(j==6100){atlas.tilt=-.69f;captureTitan("approach");}
        }
        if(atlas.ride!=OrbitAtlas::Foot||atlas.lift!=0)throw runtime_error("Titan touchdown");
        return 0;
    }
    if(mode=="--ice-test"){
        auto target=gpu.make({D3D12_RESOURCE_DIMENSION_TEXTURE2D,0,1440,900,1,1,gpu.format,{1,0},
            D3D12_TEXTURE_LAYOUT_UNKNOWN,D3D12_RESOURCE_FLAG_ALLOW_RENDER_TARGET},D3D12_RESOURCE_STATE_COMMON);
        for(int worldId:{5,6,8,10,11,12,3,4,9,1,0,13}){
            atlas.select(gpu,worldId);
            atlas.site=0;
            atlas.surface=false;
            atlas.beginLanding(gpu);
            float last=atlas.lift;
            for(int step=0;step<4000&&atlas.descending;++step){
                atlas.approach(1.f/60);
                if(!isfinite(atlas.lift)||atlas.lift<0||atlas.lift>last+.1f)throw runtime_error("Invalid descent");
                last=atlas.lift;
            }
            if(!atlas.surface||atlas.lift!=0||atlas.descending)throw runtime_error("Landing incomplete");
            for(float altitude:{0.f,350.f,1500.f,8000.f,58000.f,120000.f,float(bodyRadius(Body(worldId+3))*1.6)}){
                atlas.lift=altitude;
                atlas.tilt=altitude==0?-.14f:altitude<10000?-.31f:altitude<200000?-.48f:-1.54f;
                auto f=atlas.frame(camera,world,1.6f,0,false);
                if(f.siteSphere.x!=float(bodyRadius(Body(worldId+3)))||abs(f.solar[14].y-atlas.ground(atlas.east,atlas.north)+atlas.datum-1.7f-altitude)>2)
                    throw runtime_error("Surface ascent coordinates");
                gpu.render(target.Get(),f);
                string path=string("build/ascent-")+atlas.targets[worldId].name+"-"+to_string(int(altitude))+".rgba";
                dump(gpu,target,path);
                auto pixels=readFile(path);
                size_t visible=0;
                for(size_t j=0;j<pixels.size();j+=4)visible+=uint8_t(pixels[j])>14;
                if(visible<1440*12)throw runtime_error("Empty surface or orbital shell: "+path);
                cout<<path<<" sun "<<f.sun.y<<endl;
            }
        }

        for(int i:{4,9}){
            atlas.select(gpu,i);
            atlas.land(gpu);
            for(int j=0;j<3;j++){
                atlas.lift=j==1?115.f:0;
                atlas.tilt=j==1?-.35f:.13f;
                atlas.north=j==2?64:0;
                auto f=atlas.frame(camera,world,1.6f,float(j),false);
                auto ms=gpu.render(target.Get(),f);
                string file=string("build/ice-")+atlas.targets[i].name+to_string(j)+".rgba";
                dump(gpu,target,file);
                cout<<file<<" sun "<<f.sun.y<<" / "<<f.sun.z<<" ms "<<ms<<endl;
                if(j==0){
                    auto data=readFile(file);
                    size_t lit=0;
                    for(size_t k=1440*720*4;k<data.size();k+=4)lit+=uint8_t(data[k+1])>20;
                    if(lit<1440*100 || f.solar[17].w!=44 || f.solar[0].y<=0)
                        throw runtime_error("Ice surface or parent missing");
                    auto stereo=gpu.make({D3D12_RESOURCE_DIMENSION_TEXTURE2D,0,2160,2160,1,1,gpu.format,{1,0},
                        D3D12_TEXTURE_LAYOUT_UNKNOWN,D3D12_RESOURCE_FLAG_ALLOW_RENDER_TARGET},D3D12_RESOURCE_STATE_COMMON);
                    vector<double> times;
                    for(int k=0;k<12;k++){
                        double pair=0;
                        for(float x:{-.032f,.032f}){
                            auto eye=atlas.frame(camera,world,1,float(k)*.01f,true);
                            eye.right.w=x;eye.frustum={-1,1,-1,1};
                            pair+=gpu.render(stereo.Get(),eye);
                        }
                        if(k>1)times.push_back(pair);
                    }
                    sort(times.begin(),times.end());
                    cout<<"Ice stereo 2160x2160 median ms/pair "<<times[5]<<endl;
                }
            }
        }
        // Grazing sunlight exposes blockers even on low-relief dunes.
        for(int id:{4,9,13}){
            atlas.select(gpu,id);
            for(int site=0;site<(id==13?3:1);++site){
                atlas.site=site;
                atlas.land(gpu);
                atlas.lift=65;atlas.tilt=-.52f;
                auto low=atlas.frame(camera,world,1.6f,0,false);
                low.sun={.9998f,.02f,0,0};
                auto capture=[&](bool enabled){
                    gpu.terrainShadows=enabled;
                    gpu.render(target.Get(),low);
                    ostringstream pixels;
                    dump(gpu,target,"",&pixels,true);
                    return pixels.str();
                };
                auto open=capture(false);
                UINT updates=gpu.ridgeUpdates;
                auto shaded=capture(true);
                low.right.w=.032f;
                gpu.render(target.Get(),low);
                size_t darker=0;
                for(size_t j=0;j<open.size();j+=4)
                    darker+=uint8_t(open[j])>uint8_t(shaded[j])+3;
                cout<<atlas.targets[id].name<<" site "<<site<<" ridge shadow pixels "<<darker<<endl;
                if(darker<100 || gpu.ridgeUpdates!=updates+1)
                    throw runtime_error("Surface ridge shadow or stereo reuse failed");
            }
        }
        return 0;
    }
    if(mode=="--orbit-test"){
        auto target=gpu.make({D3D12_RESOURCE_DIMENSION_TEXTURE2D,0,1440,900,1,1,gpu.format,{1,0},
            D3D12_TEXTURE_LAYOUT_UNKNOWN,D3D12_RESOURCE_FLAG_ALLOW_RENDER_TARGET},D3D12_RESOURCE_STATE_COMMON);
        for(int i=0;i<int(size(atlas.targets));++i){
            atlas.select(gpu,i);
            gpu.render(target.Get(),atlas.frame(camera,world,1.6f,0,false));
            string file=string("build/orbit-")+atlas.targets[i].name+".rgba";
            dump(gpu,target,file);
            auto bytes=readFile(file);
            int lit=0;
            for(size_t j=0;j<bytes.size();j+=4)lit+=uint8_t(bytes[j+1])>32;
            cout<<file<<" "<<lit<<endl;
            if(lit<(atlas.family(i)?500:10000)||lit>900000)throw runtime_error("Invalid orbital disc");
            if(i==7){
                // Independent Horizons sample at 2026-12-28 00:30 TDB.
                auto p=atlas.saturn(0,9131.5+726+.5/24,dyn::Z);
                if((p-dyn::V{-182806.3483096545,34682.50416127568,13011.08809564951}).length()>.001)
                    throw runtime_error("Mimas ephemeris interpolation");
            }
            if(i==2||i==7){
                atlas.travel(gpu,i+1);
                for(int step=0;step<=10;step++){
                    atlas.elapsed=step;
                    auto frame=atlas.frame(camera,world,1.6f,float(step),false);
                    for(int j=0;j<int(frame.solar[13].x);++j){
                        auto b=frame.solar[j];
                        if(!(hypot(hypot(b.x,b.y),b.z)>b.w))throw runtime_error("Orbit transfer collision");
                    }
                    if(step==5){
                        gpu.render(target.Get(),frame);
                        dump(gpu,target,"build/transfer-"+to_string(i)+".rgba");
                    }
                }
            }
        }
        return 0;
    }
#include "tests/world/space_test.inl"
#include "tests/world/journey_test.inl"
    if(mode=="--raceta-test"){
        config.vehicle="Raceta";
        {
            // Exercise the launcher's static Session constructor and rotating viewport.
            auto view=make_unique<fleet::VehicleViewport>();
            for(bool parked:{true,false}){
                auto preview=make_unique<fleet::Session>(
                    fleet::load(filesystem::path("vehicles")/config.vehicle,config.livery),parked,config.startupProfile);
                if(!preview->rig || !preview->rig->engines.empty())
                    throw runtime_error("Unexpected legacy engines in Raceta preview");
                view->radius=preview->model.spec.bodyRadius;
                view->distance=view->radius*2.25;
                for(int frame=0;frame<3;++frame){
                    view->yaw+=.014;
                    view->basis();
                    view->renderFrame([&]{preview->append(view->gpu,view->eye,false,1e8);},640,360);
                    if(view->pixels.empty() || view->gpu.meshes.empty())throw runtime_error("Empty Raceta preview");
                }
                cout<<"Raceta launcher preview passed, parked="<<parked<<endl;
            }
        }
        config.location=placeIndex("runway");
        scene.init(config,world,actor);
        auto &s=*scene.driver();
        auto target=gpu.make({D3D12_RESOURCE_DIMENSION_TEXTURE2D,0,1440,900,1,1,gpu.format,{1,0},
            D3D12_TEXTURE_LAYOUT_UNKNOWN,D3D12_RESOURCE_FLAG_ALLOW_RENDER_TARGET},D3D12_RESOURCE_STATE_COMMON);
        auto capture=[&](string view){
            scene.mode=view;
            scene.draw(camera,gpu,world,false);
            camera.hour=18;
            gpu.render(target.Get(),camera.frame(world,1.6f,0));
            dump(gpu,target,"build/raceta-"+view+".rgba");
        };
        auto run=[&](int seconds){for(int i=0;i<60*seconds;i++)s.advance(1./60,world);};
        if(!s.model.raceta||s.rig->views.size()<10)throw runtime_error("Cruiser import");
        for(auto name:{"AirlockDoorLeft","AirlockDoorRight","RearDoor","RearDoorRamp","PistonsOuter",
                       "GearDoorLeft_B","GearDoorRight_B","GearDoorNose_B","GearLeft","GearRight",
                       "GearDoorLeftOuter","GearDoorRightOuter","GearNoseStrut","GearNose","GearNosePiston","GearNosePistonBase"}){
            auto &links=s.rig->cruiserMotion.links;
            if(none_of(links.begin(),links.end(),[&](auto &l){return s.rig->nodes[l.node].name==name;}))
                throw runtime_error(string("Raceta missing motion: ")+name);
        }
        {
            scene.mode="Normal";s.walking=true;s.rig->seat=s.rig->vrSeat={-11,0,.12};
            scene.azimuth=dyn::pi;scene.elevation=.28;
            auto walk=[&](double target,bool aft){
                pilot::Actions input;input.fired.insert(aft?"ActorWalkForward":"ActorWalkBackward");
                auto position=[&]{return scene.driver()?s.rig->seat:scene.shipLocal(s,scene.walker);};
                for(int frame=0;frame<650;frame++){
                    auto old=position();
                    bool moving=aft?old.x>target+.16:old.x<target-.16;
                    scene.update(moving?input:pilot::Actions{},1./60,world,camera,false,0,0);
                    if((position()-old).length()>.09)throw runtime_error("Aft walk continuity");
                    if(!moving&&scene.walkingSpeed.length()<.001)return;
                }
                throw runtime_error("Raceta blocked walking path");
            };
            using PM=decltype(s.pressureMode);
            if(!s.throughAccess() || abs(s.cabinKpa-86.7)>.5)throw runtime_error("Field pressure");
            s.pages[0]=5;
            s.panelAction({0,s.screenX(0,600),129});
            if(s.pressureMode!=PM::Sealed)throw runtime_error("Select sealed");
            s.pages[0]=0;
            s.mechanisms(1);
            if(abs(s.cabinRate-.35)>.001)throw runtime_error("Pressure rate");
            s.mechanisms(50);
            if(!s.equal(101.3)||!s.lockAction('B')||s.lockAction('C')||!s.lockAction('B'))throw runtime_error("Sealed differential");
            if(!s.setPressure(PM::Equalize))throw runtime_error("Select equalize");
            s.mechanisms(50);
            if(!s.throughAccess()||!s.setPressure(PM::Auto))throw runtime_error("Field equalize");
            s.origin.alt+=2000;s.clearanceM+=2000;s.mechanisms(60);
            if(!s.equal(101.3)||s.setPressure(PM::Equalize))throw runtime_error("Cruise pressure");
            s.origin.alt-=2000;s.clearanceM-=2000;s.mechanisms(60);
            if(!s.lockAction('B')||!s.lockAction('C')||s.lockAction('P')||s.setPressure(PM::Sealed))throw runtime_error("Through access");
            run(11);
            if(!s.rampReady())throw runtime_error("Ramp extension");
            scene.azimuth=.65;scene.elevation=.08;scene.distanceScale=.68;
            capture("Follow");dump(gpu,target,"build/raceta-ramp.rgba");
            scene.mode="Normal";scene.azimuth=dyn::pi;scene.elevation=-.14;
            scene.draw(camera,gpu,world,false);
            gpu.render(target.Get(),camera.frame(world,1.6f,0));
            dump(gpu,target,"build/raceta-egress.rgba");
            scene.elevation=.28;
            walk(-19.6,true);if(scene.driver())throw runtime_error("Ramp exit");
            walk(-12,false);if(scene.driver()!=&s||!s.walking)throw runtime_error("Ramp boarding");
            if(!s.lockAction('C'))throw runtime_error("Outer close");
            run(11);
            if(!s.innerWanted||!s.equal(s.cabinKpa))throw runtime_error("Through boarding");
            walk(-11,false);s.lockAction('B');run(3);
            if(!s.sealed())throw runtime_error("Lock seal");
            if(!s.lockAction('C')||!s.lockAction('B'))throw runtime_error("Outer-first access");
            run(11);
            if(!s.rampReady()||s.inner!=1||!s.lockAction('B')||!s.lockAction('C'))throw runtime_error("Through closing");
            run(11);
            if(!s.sealed())throw runtime_error("Through seal");
            s.walking=false;s.rig->selectView(0);scene.mode="Follow";scene.centerLook();scene.distanceScale=1;
            s.toggleGear();if(!s.gearReady())throw runtime_error("Ground gear interlock");
            cout<<"Raceta pressure interlocks and continuous two-way ramp walk passed"<<endl;
        }
        // Inject DIJOYSTATE2 samples through the actual binding resolver.
        {
            using namespace input;
            auto savedBindings=bindings;auto savedSticks=move(sticks);
            auto savedValues=value;bool wasFocused=input::focused;
            bindings={};sticks.resize(3);input::focused=true;
            for(int i=0;i<3;i++){sticks[i].prefix="joyTest"+to_string(i)+"/";sticks[i].live=true;}
            auto bindAxis=[](Action a,int n,string code){bindings[a][0]=sticks[n].prefix+code;};
            bindAxis(Roll,0,"0full");bindAxis(Pitch,0,"4full");bindAxis(Rudder,2,"20full");
            bindAxis(Throttle,1,"8reverse");bindAxis(LeftToe,2,"16full");bindAxis(RightToe,2,"12full");
            bindAxis(ShipUp,1,"4-");bindAxis(ShipDown,1,"4+");
            bindAxis(ShipLeft,1,"0-");bindAxis(ShipRight,1,"0+");bindAxis(ShipStop,1,"48");
            bindAxis(ShipFree,1,"49");bindAxis(ShipDock,1,"50");bindAxis(ShipLand,1,"53");
            auto &stick=sticks[0].state,&th=sticks[1].state,&pedal=sticks[2].state;
            auto sample=[&]{mapActions(true);s.cruiserControls(.016,0,0,true,0,false);};
            pedal.lRx=pedal.lRy=-10000;stick.rgdwPOV[0]=0;th.lZ=-10000;
            th.lX=-1400;th.lY=-850;sample();
            if(s.lift||s.strafe)throw runtime_error("Raceta mini-stick drift or view hat conflict");
            th.lX=-6000;th.lY=4000;sample();
            if(abs(s.strafe-.5)>1e-6||abs(s.lift+.25)>1e-6)throw runtime_error("Raceta analog diagonal");
            th.lY=-10000;th.lX=0;sample();
            if(s.lever!=0||s.lift!=1)throw runtime_error("Raceta idle gate / lift");
            th.lZ=10000;sample();th.lZ=-5000;stick.rgdwPOV[0]=9000;th.lY=0;th.lX=10000;
            stick.lX=stick.lY=pedal.lRz=10000;sample();
            if(s.lever!=.75||s.strafe!=-1||s.stickPitch!=1||s.stickRoll!=1||s.yawInput!=-1)
                throw runtime_error("Raceta HOTAS axes");
            th.lX=stick.lX=stick.lY=pedal.lRz=0;stick.rgdwPOV[0]=0xffff;
            pedal.lRx=5000;sample();
            if(s.braking<.7||s.lever)throw runtime_error("Raceta toe braking");
            pedal.lRx=-10000;
            th.rgbButtons[1]=128;sample();if(s.hover||s.damp)throw runtime_error("Raceta free");
            th.rgbButtons[1]=0;th.rgbButtons[2]=128;sample();
            if(s.assist!=fleet::Session::Assist::Dock)throw runtime_error("Raceta dock");
            th.rgbButtons[2]=0;th.rgbButtons[0]=128;sample();th.rgbButtons[0]=0;sample();
            if(!s.hover||s.lever||s.throttleReady)throw runtime_error("Raceta brake gate");
            bindings=savedBindings;sticks=move(savedSticks);value=savedValues;input::focused=wasFocused;
            cout<<"Raceta simulated HOTAS passed"<<endl;
        }

        {
            auto switchTo=[&](string name){
                pilot::Actions a;a.fired.insert("View"+name);
                scene.update(a,.016,world,camera,false,0,0);
            };
            switchTo("Normal");
            s.walking=true;s.rig->seat=s.rig->vrSeat={-10,0,-.12};
            scene.azimuth=.8;scene.zoom=2;
            switchTo("Follow");
            switchTo("Normal");
            if(!s.walking||s.rig->seat.x!=-10||scene.azimuth!=.8||scene.zoom!=2)
                throw runtime_error("Raceta cabin recall");
            switchTo("Normal");
            if(s.walking||s.rig->view||scene.azimuth||scene.zoom!=1||s.rig->seat.x<10)
                throw runtime_error("Raceta captain return");
            switchTo("External");
            pilot::Actions down;down.hatY=-1;
            for(int n=0;n<35;n++){
                scene.update(down,.05,world,camera,true,0,0);
                scene.positionOrbit(camera,world);
            }
            double agl=camera.alt-world.surfaceAt(camera.lon,camera.lat,camera.alt);
            auto low=camera.frame(world,1,0,true);
            if(abs(agl-.12)>.005||low.forward.y<=0)throw runtime_error("VR inspection clearance");
            down.hatY=1;down.hatX=.5;double yaw=scene.azimuth;
            scene.update(down,.05,world,camera,true,0,0);
            scene.positionOrbit(camera,world);
            if(camera.alt-world.surfaceAt(camera.lon,camera.lat,camera.alt)<.15||scene.azimuth==yaw)
                throw runtime_error("VR orbit immediate reversal");
            switchTo("Follow");
            cout<<"Cabin recall, VR orbit and ground limit passed"<<endl;
        }
        scene.effects.detail=2;
        s.lift=1;s.advance(.1,world);
        scene.effects.update(scene.units,world,s.origin,.1);
        if(scene.effects.jets.size()!=4 || scene.effects.pool.empty())throw runtime_error("Lift effects");
        auto liftAudio=simsound::capture(s);
        if(liftAudio.jet || liftAudio.rocket.lift<=0 || abs(liftAudio.rocket.lift-s.wash)>1e-5)
            throw runtime_error("Cruiser lift audio must follow live lift thrust");
        s.lift=1;run(2);
        if(s.clearanceM>4 || s.vehicle.body.velocity.z>3.3)throw runtime_error("Excessive hover thrust");
        run(4);s.lift=0;run(5);
        cout<<"Hover "<<s.clearanceM<<" m, vertical "<<s.vehicle.body.velocity.z<<endl;
        if(s.clearanceM<10||abs(s.vehicle.body.velocity.z)>.2)throw runtime_error("Hover");
        s.toggleGear();run(3);
        scene.elevation=-.34;scene.azimuth=.85;scene.distanceScale=.7;
        scene.draw(camera,gpu,world,false);gpu.render(target.Get(),camera.frame(world,1.6f,0));
        dump(gpu,target,"build/raceta-gear-up.rgba");
        if(s.mains||s.bays||s.noseFold!=1)throw runtime_error("Gear retract");
        s.toggleGear();run(3);
        if(!s.gearReady())throw runtime_error("Gear extend");
        scene.draw(camera,gpu,world,false);gpu.render(target.Get(),camera.frame(world,1.6f,0));
        dump(gpu,target,"build/raceta-gear-down.rgba");
        scene.elevation=.28;scene.azimuth=0;scene.distanceScale=1;
        cout<<"Raceta landing gear passed"<<endl;
        capture("Follow");capture("Normal");
        if(gpu.bridgeScreen.size()<=10868 || s.screenFaces.size()!=50)throw runtime_error("Raceta instrument geometry");
        for(int i=0;i<2;i++){
            auto eye=s.rig->views[i].eye;
            auto aim=dyn::V{16.662,i?-.6:.6,-.195}-eye;
            if(s.screenHit(eye,aim.unit(),2).panel!=i)throw runtime_error("Raceta panel picking");
        }
        for(int i=0;i<2;i++){
            for(int p=0;p<8;p++){
                double x=s.screenX(i,s.tabWidth()*(p+.5));
                auto eye=s.rig->views[i].eye;
                auto tip=dyn::V{16.592,1.2-i*1.2-x*.001,-.325};
                auto hit=s.screenHit(eye,(tip-eye).unit(),2);
                if(hit.panel!=i||hit.y<296)throw runtime_error("Raceta forward panel rays");
                s.panelAction(hit);
                if(s.pages[i]!=p)throw runtime_error("Raceta forward touch routing");
            }
            s.panelAction({i,i?200.:1000.,318});
            if(s.pages[i]!=7)throw runtime_error("Raceta repeater changed page");
            s.pages[i]=i;
        }
        for(int p=0;p<8;p++){
            s.panelAction({0,s.screenX(0,s.tabWidth()*(p+.5)),318});
            if(s.pages[0]!=p || s.pages[1]!=1)throw runtime_error("Raceta page isolation");
            scene.azimuth=0;scene.elevation=-.065;
            scene.draw(camera,gpu,world,false);camera.hour=18;
            gpu.render(target.Get(),camera.frame(world,1.6f,0));
            dump(gpu,target,"build/raceta-page-"+to_string(p)+".rgba");
        }
        s.pages[0]=0;
        camera.hour=5;scene.draw(camera,gpu,world,false);camera.hour=5;
        gpu.render(target.Get(),camera.frame(world,1.6f,0));
        dump(gpu,target,"build/raceta-night.rgba");
        scene.azimuth=0;
        for(int station:{1,2,3,-1}){
            if(station<0){
                s.walking=true;s.rig->seat={-11.98,.25,-.12};scene.azimuth=-dyn::pi*.5;
            }else s.rig->selectView(station);
            scene.elevation=station<0?.28:station==1?-.04:-.23;
            scene.draw(camera,gpu,world,false);
            camera.hour=18;
            gpu.render(target.Get(),camera.frame(world,1.6f,0));
            dump(gpu,target,"build/raceta-panel-"+to_string(station)+".rgba");
        }
        s.walking=false;s.rig->selectView(0);scene.azimuth=0;scene.elevation=.28;
        scene.mode="Normal";scene.azimuth=0;scene.elevation=-.065;
        auto savedOrigin=s.origin;auto savedBody=s.vehicle.body;auto savedClearance=s.clearanceM;
        s.pages[0]=0;
        {
            auto &body=s.vehicle.body;
            auto initial=body.attitude;
            s.stickPitch=s.stickRoll=.6;s.yawInput=-.45;s.strafe=.7;run(2);
            if(body.attitude.rotate(dyn::X).z<.15||body.attitude.rotate(dyn::Y).z<.17||
               body.velocity.length()<1||body.attitude.rotate(dyn::X).dot(initial.rotate(dyn::Y))>-.15)
                throw runtime_error("Raceta coupled maneuver");
            scene.draw(camera,gpu,world,false);gpu.render(target.Get(),camera.frame(world,1.6f,0));dump(gpu,target,"build/raceta-bank.rgba");
            s.clearAxes();run(15);
            if(body.attitude.rotate(dyn::Z).z<.999||body.velocity.length()>.1)
                throw runtime_error("Raceta attitude recovery");
            s.setAssist(fleet::Session::Assist::Dock);s.strafe=1;run(4);
            if(body.velocity.length()>1.1)throw runtime_error("Dock acceleration");
            run(7);
            if(abs(body.velocity.length()-2)>.1)throw runtime_error("Dock speed");
            s.clearAxes();s.setAssist(fleet::Session::Assist::Approach);run(40);
            if(s.clearanceM>.05||body.velocity.length()>.1)throw runtime_error("Raceta approach");
            cout<<"Raceta rotation, recovery, docking and landing passed"<<endl;
            array<bool,256> keys{};
            auto readKeys=[&]{s.cruiserControls(.016,0,0,true,0,false,&keys);};
            auto tap=[&](int key,int modifier=0){
                keys[key]=true;if(modifier)keys[modifier]=true;
                readKeys();keys={};readKeys();
            };
            s.focusPanel=0;
            tap('O');
            if(s.circularize||s.pages[0]!=3||s.noticeUntil<s.avTime)throw runtime_error("Low orbit rejection");
            tap(VK_PRIOR);tap('O');
            if(!s.orbitQueued)throw runtime_error("Orbit queue");
            auto tangent=[&](){return hypot(body.velocity.x,body.velocity.y);};
            run(20);
            double earlySpeed=tangent();
            cout<<"Climb at 20 s "<<s.origin.alt<<" m, tangent "<<earlySpeed<<endl;
            run(100);
            cout<<"Climb at 120 s "<<s.origin.alt<<" m, tangent "<<tangent()<<endl;
            if(earlySpeed<1||tangent()<=earlySpeed)throw runtime_error("Missing acceleration during climb");
            for(int j=0;j<10;j++){
                run(50);
                cout<<"Ascent "<<170+j*50<<" s "<<s.origin.alt<<" m, VS "<<body.velocity.z<<" tangent "<<tangent()<<" pitch "<<asin(body.attitude.rotate(dyn::X).z)/rad<<endl;
            }
            cout<<"Managed insertion "<<s.origin.alt<<" m, tangent "<<tangent()<<" error "<<s.orbitError()<<endl;
            if(!s.circularize||s.orbitQueued||!s.orbitCoast)throw runtime_error("Automatic insertion");
            keys[VK_CONTROL]=keys['N']=true;readKeys();
            keys[VK_CONTROL]=false;readKeys();keys={};readKeys();
            if(!s.circularize||s.targetBody!=2)throw runtime_error("Raceta target shortcut cancelled orbit");
            for(int i=2;i<worldCount;i++)tap('N',VK_CONTROL);
            if(s.targetBody!=int(Body::Moon)||!s.circularize)throw runtime_error("Raceta destination wrap");
            s.setAssist();body.velocity={};
            s.origin.alt=150000;
            tap('9',VK_CONTROL);
            if(s.pages[0]!=8)throw runtime_error("Controls page");
            scene.draw(camera,gpu,world,false);gpu.render(target.Get(),camera.frame(world,1.6f,0));
            dump(gpu,target,"build/raceta-control.rgba");
            s.panelAction({0,s.screenX(0,1050),173});
            if(s.assist!=fleet::Session::Assist::Ascent)throw runtime_error("Ascent touch");
            s.setAssist();
            s.origin.alt=145000;tap(VK_PRIOR);run(125);
            cout<<"Raceta ascent "<<s.origin.alt<<" m VS "<<body.velocity.z<<endl;
            if(abs(s.origin.alt-150000)>3||abs(body.velocity.z)>.2)throw runtime_error("Raceta ascent");
            input::value[input::Rudder]=.03;
            tap('O');
            if(!s.circularize||s.pages[0]!=3)throw runtime_error("O after Page Up");
            run(90);readKeys();input::value[input::Rudder]=0;
            scene.draw(camera,gpu,world,false);gpu.render(target.Get(),camera.frame(world,1.6f,0));
            dump(gpu,target,"build/raceta-insert.rgba");
            run(250);
            if(!s.circularize||s.orbitError()>2)throw runtime_error("Orbit did not converge");
            cout<<"Raceta continuous orbit "<<body.velocity.length()<<" m/s"<<endl;
            if(abs(body.velocity.length()-7813)>2||abs(s.origin.alt-150000)>5)throw runtime_error("Raceta continuous orbit");
            run(60);
            if(!s.orbitCoast || s.vehicle.thrust>.1 || abs(s.origin.alt-150000)>5)
                throw runtime_error("Raceta ballistic coast");
            auto orbital=body.velocity;
            tap('H');
            if(s.hover||s.circularize||s.damp||(orbital-body.velocity).length()>.001)throw runtime_error("Direct orbit release");
            tap('4',VK_SHIFT);run(10);
            if(body.attitude.rotate(dyn::X).dot(body.velocity.unit())>-.995)throw runtime_error("Retrograde");
            tap('3',VK_SHIFT);run(10);
            if(body.attitude.rotate(dyn::X).dot(body.velocity.unit())<.995)throw runtime_error("Prograde");
            tap('1',VK_SHIFT);auto aim=body.attitude.rotate(dyn::X);
            body.attitude=dyn::Q::rotation(dyn::Z*.4)*body.attitude;run(6);
            if(body.attitude.rotate(dyn::X).dot(aim)<.995)throw runtime_error("Attitude hold");
            tap('2',VK_SHIFT);double hold=s.origin.alt;s.origin.alt-=15;run(12);
            cout<<"Altitude hold error "<<s.origin.alt-hold<<endl;
            if(abs(s.origin.alt-hold)>.2)throw runtime_error("Altitude hold");
            body.velocity.z=10;tap('5',VK_SHIFT);body.velocity.z=0;run(8);
            if(abs(body.velocity.z-10)>.2)throw runtime_error("Path hold");
            cout<<"Page Up, O, queued insertion, inertial release and five holds passed"<<endl;
            // Exercise the same allocator outside guidance in near vacuum.
            s.freeMode();s.clearAxes();s.liftOutput=0;
            body.velocity={};body.L={};body.attitude={};
            s.reverse=s.strafe=s.lift=1;run(2);
            if(abs(body.velocity.x+2*s.retroMax)>.02 || abs(body.velocity.y-2*s.lateralMax)>.02 ||
               s.liftOutput>s.liftMax+.001 || body.velocity.z>4)throw runtime_error("Directional authority");
            s.clearAxes();s.lift=-1;run(1);
            if(abs(s.liftOutput+s.downMax)>.01)throw runtime_error("Dorsal thrust limit");
            s.clearAxes();body.velocity={60,0,0};s.setAssist();s.requestDock();
            if(!s.fastTransition()||s.assist==fleet::Session::Assist::Dock)throw runtime_error("Fast hover protection");
            run(1);
            if(body.velocity.x<57.9||body.velocity.x>58.2)throw runtime_error("Assisted retro thrust");
            s.clearAxes();body.velocity={};body.L={};body.attitude={};
            cout<<"Independent thrust limits and high-speed hover transition passed"<<endl;
            s.freeMode();s.stickRoll=.35;run(1);s.clearAxes();
            double angular=body.L.length();run(2);
            if(angular<100||abs(body.L.length()-angular)>.001)throw runtime_error("Raceta coasting");
            s.damp=true;run(3);
            if(body.L.length()>2)throw runtime_error("Raceta rate damping");
            s.setAssist();run(10);
            if(body.attitude.rotate(dyn::Z).z<.999)throw runtime_error("Raceta recovery from free flight");
        }

        s.origin=savedOrigin;s.vehicle.body=savedBody;s.clearanceM=savedClearance;s.setAssist();
        s.lever=.75;
        for(int n=0;n<180;n++){
            s.advance(1./60,world);
            if(n%15==0)scene.draw(camera,gpu,world,false);
        }
        if(s.trendSize<4 || s.trend[(s.trendHead+s.trend.size()-1)%s.trend.size()].speed<20)throw runtime_error("Raceta trend sampling");
        s.cycleLayout(1);
        scene.draw(camera,gpu,world,false);camera.hour=18;
        gpu.render(target.Get(),camera.frame(world,1.6f,0));
        dump(gpu,target,"build/raceta-compact.rgba");
        s.cycleLayout(1);s.cycleLayout(1);
        if(s.vehicle.body.velocity.length()<30)throw runtime_error("Main drive");
        scene.effects.update(scene.units,world,s.origin,.1);
        if(scene.effects.jets.size()!=6)throw runtime_error("Drive effects");
        scene.azimuth=.75;scene.elevation=.42;scene.distanceScale=.82;
        capture("Follow");
        s.origin.alt=150000;s.orbitCoast=false;s.circularize=true;s.hover=false;
        s.vehicle.body.velocity=s.vehicle.body.attitude.rotate(dyn::X*7600);
        run(12);
        cout<<"Orbit "<<s.origin.alt<<" m, speed "<<s.vehicle.body.velocity.length()<<endl;
        if(abs(s.origin.alt-150000)>5)throw runtime_error("Orbit hold");
        scene.draw(camera,gpu,world,false);
        for(int angle:{-11,-14}){
            auto frame=camera.frame(world,1.6f,0);
            float el=angle*.017453293f;
            float len=hypotf(frame.forward.x,frame.forward.z);
            frame.sun={-cosf(el)*frame.forward.x/len,sinf(el),-cosf(el)*frame.forward.z/len,frame.sun.w};
            gpu.render(target.Get(),frame);
            dump(gpu,target,"build/raceta-limb"+to_string(angle)+".rgba");
        }
        {
            auto night=camera;
            night.lon=-111.97;night.lat=40.78;night.alt=150000;night.pitch=-1.56;night.hour=7;
            gpu.beginObjects();gpu.lights.clear();
            auto weather=gpu.weather;
            auto cover=gpu.cloudCover;
            auto clouds=gpu.clouds;
            gpu.weather.mode=0;gpu.cloudCover=1;
            for(int quality:{0,2}){
                gpu.clouds=quality;
                gpu.render(target.Get(),night.frame(world,1.6f,0));
                dump(gpu,target,"build/raceta-night"+to_string(quality)+".rgba");
            }
            gpu.clouds=clouds;gpu.weather=weather;gpu.cloudCover=cover;
        }
        scene.azimuth=0;scene.elevation=-.065;
        scene.mode="Normal";
        for(int p:{3,4}){
            s.pages[0]=p;
            scene.draw(camera,gpu,world,false);camera.hour=18;
            gpu.render(target.Get(),camera.frame(world,1.6f,0));
            dump(gpu,target,"build/raceta-space-"+to_string(p)+".rgba");
        }
        s.pages[0]=4;
        s.panelAction({0,s.screenX(0,741),267});
        if(s.requestedBody!=-1 || s.armedBody!=1)throw runtime_error("Raceta transfer arming");
        s.panelAction({0,s.screenX(0,741),267});
        if(s.requestedBody!=1)throw runtime_error("Raceta transfer confirmation");
        s.requestedBody=-1;
        double now=0;
        for(auto dest:{Body::Moon,Body::Mars}){
            array<bool,256> travelKeys{};
            travelKeys[VK_CONTROL]=travelKeys[VK_F9+int(dest)]=true;
            s.cruiserControls(.016,0,0,true,0,false,&travelKeys);
            if(s.requestedBody!=int(dest))throw runtime_error("Raceta travel shortcut");
            flight.start(s.origin,world,Body(s.requestedBody),now,false);
            s.requestedBody=-1;
            if(!flight.active)throw runtime_error("Raceta route launch");
            for(int i=0;i<40 && flight.active;i++){
                flight.step(s.origin,world,gpu,++now,1,false,&s.vehicle.body.attitude);
                if(flight.elapsed>=5 && s.vehicle.body.attitude.rotate(dyn::X).dot(flight.shipTangent)<.99999)
                    throw runtime_error("Transfer nose alignment");
                s.origin.flightAxes={};s.transfer=flight.active;
                s.avTime=now;s.transferSeconds=max(0.,flight.duration-flight.elapsed);s.transferFraction=flight.elapsed/flight.duration;
                if(i==14||i==15){
                    scene.draw(camera,gpu,world,false);
                    gpu.render(target.Get(),camera.frame(world,1.6f,float(now)));
                    if(i==15)dump(gpu,target,"build/raceta-transfer-"+to_string(int(dest))+".rgba");
                }
            }
            if(world.body!=dest || s.origin.planet!=dest || flight.active)throw runtime_error("Cruiser transfer");
            auto &v=s.vehicle.body.velocity;
            s.clearAxes();s.setAssist();v={};s.vehicle.body.L={};
            s.orbitHold();run(130);
            cout<<"Arrival speed "<<v.length()<<" error "<<s.orbitError()<<" pitch "<<s.vehicle.body.attitude.rotate(dyn::X).z<<endl;
            if(!s.circularize||s.orbitError()>2)throw runtime_error("Raceta arrival capture");
            cout<<"Transfer shortcut and capture passed at body "<<int(dest)<<endl;
            s.origin.alt=world.ground(s.origin.lon,s.origin.lat)+3.9;
            s.clearanceM=0;v={};s.lever=0;s.hover=true;s.circularize=false;
            s.lift=1;run(3);s.lift=0;run(10);
            cout<<"Body "<<int(dest)<<" hover "<<s.clearanceM<<" m "<<v.z<<" m/s"<<endl;
            if(s.clearanceM<10 || abs(v.z)>.2)throw runtime_error("Planetary hover");
            s.setAssist(fleet::Session::Assist::Approach);run(30);
            if(s.clearanceM>.05 || s.touchdownSpeed>2.5)throw runtime_error("Planetary touchdown");
            if(s.throughAccess()||s.setPressure(decltype(s.pressureMode)::Equalize))throw runtime_error("Non-Earth isolation");
            if(!s.lockAction('P'))throw runtime_error("Planetary vent");
            run(13);if(!s.equal(s.outsidePressure())||s.lockAction('B'))throw runtime_error("Planetary pressure");
            if(!s.lockAction('P'))throw runtime_error("Planetary fill");
            run(13);if(!s.equal(s.rig->cruiserMotion.cabin))throw runtime_error("Cabin fill");
            cout<<"Planetary pressure cycle passed"<<endl;
            s.origin.alt=150000;
        }
        return 0;
    }
#include "tests/rendering/gun_view.inl"
#include "tests/rendering/effects_test.inl"
#include "tests/vehicles/carrier_test.inl"
#include "tests/rendering/star_test.inl"
    if(mode=="--glare-test"){
        auto target=gpu.make({D3D12_RESOURCE_DIMENSION_TEXTURE2D,0,1440,900,1,1,gpu.format,{1,0},
                        D3D12_TEXTURE_LAYOUT_UNKNOWN,D3D12_RESOURCE_FLAG_ALLOW_RENDER_TARGET},
                        D3D12_RESOURCE_STATE_COMMON);
        camera.enter(placeIndex("runway"),world,19);
        camera.alt+=180;
        auto measure=[&](string label){
            auto frame=label=="enceladus"?atlas.frame(camera,world,1.6f,0,false):camera.frame(world,1.6f,0);
            vector<double> costs[2],delta;
            for(int i=0;i<74;i++){
                double pair[2];
                for(int j=0;j<2;j++){
                    int on=(i+j)&1;
                    gpu.opticalGlare=on!=0;
                    pair[on]=gpu.render(target.Get(),frame);
                    if(i>=13)costs[on].push_back(pair[on]);
                }
                if(i>=13)delta.push_back(pair[1]-pair[0]);
            }
            gpu.opticalGlare=true;
            gpu.render(target.Get(),frame);
            dump(gpu,target,"build/glare-"+label+".rgba");
            auto median=[](vector<double> &v){sort(v.begin(),v.end());return v[v.size()/2];};
            cout<<label<<" GPU median ms off "<<median(costs[0])<<" on "<<median(costs[1])
                <<" paired delta "<<median(delta)<<endl;
        };
        for(int hour:{19,26}){
            camera.hour=hour;
            auto sun=camera.frame(world,1.6f,0).sun;
            camera.pitch=asin(sun.y)-.08;
            camera.yaw=atan2(sun.x,sun.z);
            measure(hour==19?"day":"evening");
        }
        camera.hour=26.85;
        auto sunset=camera.frame(world,1.6f,0).sun;
        camera.yaw=atan2(sunset.x,sunset.z);
        camera.pitch=0;
        measure("sunset");
        camera.hour=7;camera.pitch=0;camera.yaw=0;
        for(int row=0;row<4;row++){
            float d=12.f*(1<<row),h=d*(.22f-row*.13f);
            gpu.lights.push_back({{-.35f*d,h,d,135},{0,0,0,-1},{30,.6f,.2f,.18f}});
            gpu.lights.push_back({{0,h,d,135},{0,0,-1,.8f},{440,345,230,.19f}});
            gpu.lights.push_back({{.35f*d,h,d,135},{0,0,0,-1},{.1f,4,28,.1f}});
        }
        // A spot facing away must stay invisible even with high intensity.
        gpu.lights.push_back({{2,.22f*12,12,135},{0,0,1,.8f},{440,345,230,.19f}});
        measure("lamps");
        auto day=readFile("build/glare-day.rgba"), lamps=readFile("build/glare-lamps.rgba");
        auto pixel=[](const auto &data,int x,int y,int channel=0){
            return int(uint8_t(data.at((1440*y+x)*4+channel)));
        };
        if(pixel(day,732,392)<230 || pixel(day,744,392)<=pixel(day,760,392))
            throw runtime_error("Missing solar glare falloff");
        if(pixel(lamps,466,290)<200 || pixel(lamps,486,290)<20 ||
           pixel(lamps,478,290)<=pixel(lamps,486,290) || pixel(lamps,974,290,2)<200 ||
           pixel(lamps,720,290)<200 || pixel(lamps,841,290)>100)
            throw runtime_error("Incorrect emitter colour, halo or spotlight cone");
        // Cover the nearest white source but leave its outer halo region exposed.
        gpu.parts.push_back({{0,1.32f,6,0},{.15f,0,0,0},{0,.15f,0,0},{0,0,.02f,0},{0,0,0,1}});
        gpu.render(target.Get(),camera.frame(world,1.6f,0));
        dump(gpu,target,"build/glare-blocked.rgba");
        auto blocked=readFile("build/glare-blocked.rgba");
        if(pixel(blocked,720,290)>12 || pixel(lamps,745,290)<pixel(blocked,745,290)+10)
            throw runtime_error("Occluded emitter did not suppress its halo");
        gpu.parts.clear();
        gpu.lights.clear();
        atlas.select(gpu,int(Body::Enceladus)-3);
        atlas.land(gpu);
        atlas.lift=1500;
        auto source=atlas.frame(camera,world,1.6f,0,false).sun;
        if(source.w<0 || source.y<=0)throw runtime_error("Enceladus test requires daylight");
        atlas.heading=atan2(source.x,source.z);
        atlas.tilt=asin(source.y);
        measure("enceladus");
        auto ice=readFile("build/glare-enceladus.rgba");
        // The physical disc is less than one pixel wide at this resolution.
        if(pixel(ice,720,450)<200 || pixel(ice,724,450)<pixel(ice,750,450)+15)
            throw runtime_error("Missing Enceladus solar core or halo");
        return 0;
    }
    if (mode=="--hawaii-test")
    {
        auto target=gpu.make({D3D12_RESOURCE_DIMENSION_TEXTURE2D,0,1440,900,1,1,gpu.format,{1,0},
                        D3D12_TEXTURE_LAYOUT_UNKNOWN,D3D12_RESOURCE_FLAG_ALLOW_RENDER_TARGET},
                        D3D12_RESOURCE_STATE_COMMON);
        world.streamRoads(gpu,-156.4,20.8);
        world.patch=Patch::load(22*240,69*240);
        world.upload(gpu);
        for(int i=placeIndex("maui");i<=placeIndex("kure");++i)
        {
            camera.enter(i,world,22);
            auto hit=world.contact(camera.lon,camera.lat);
            string id=places[i].id;
            cout<<id<<" "<<hit.height<<" m "<<hit.eastSpacing<<" m grid"<<endl;
            if(hit.quality!=Contact::Regional || !isfinite(hit.normal.y) ||
                (id!="maro" && hit.height<=0) || (id=="maunakea" && hit.height<4100) ||
                (id=="haleakala" && hit.height<3000))throw runtime_error("Invalid island terrain: "+id);
            auto frame=camera.frame(world,1.6f,0);
            gpu.render(target.Get(),frame);
            dump(gpu,target,"build/hi-"+id+".rgba");
            if(id=="maui" || id=="oahu" || id=="napali")
            {
                vector<double> times;
                for(int j=0;j<40;j++)
                {
                    double ms=gpu.render(target.Get(),frame);
                    if (j>8) times.push_back(ms);
                }
                sort(times.begin(),times.end());
                cout<<id<<" 1440x900 GPU median "<<times[15]<<" ms"<<endl;
            }
        }
#include "tests/world/island_airport_test.inl"
#include "tests/world/maui_test.inl"
        return 0;
    }
    if (mode=="--water-test")
    {
#include "tests/rendering/water_test.inl"
    }
    if (mode == "--lighting-test")
    {
        config.location = placeIndex("runway");
        config.vehicle = "F15D";
        spawn();
        drive->origin.hour = 19;
        for (int i = 0; i < 180; ++i)
            drive->advance(1. / 60, world);
        if (drive->rig->amount("Canopy") > .5)
            drive->rig->toggle("Canopy");
        for (int i = 0; i < 600; ++i)
            drive->advance(1. / 60, world);
        for (bool stereo : {false, true})
        {
            UINT w = stereo ? 2160 : 2560, h = stereo ? 2160 : 1440;
            auto target = gpu.make({D3D12_RESOURCE_DIMENSION_TEXTURE2D, 0, w, h, 1, 1, gpu.format, {1, 0},
                                    D3D12_TEXTURE_LAYOUT_UNKNOWN, D3D12_RESOURCE_FLAG_ALLOW_RENDER_TARGET},
                                   D3D12_RESOURCE_STATE_COMMON);
            for (bool cockpit : {false, true})
            {
                drive->rig->cockpit = cockpit;
                drive->orbit = cockpit ? 0 : 2.1;
                drive->elevation = cockpit ? .35 : .12;
                drive->zoom = .68;
                drive->draw(camera, gpu, world, stereo);
                auto f = camera.frame(world, float(w) / h, 0, stereo);
                double cpu;
                auto render = [&]() {
                    cpu = 0;
                    auto draw = [&](const auto &frame, bool reuse) {
                        auto start = chrono::steady_clock::now();
                        double elapsed = gpu.render(target.Get(), frame, reuse);
                        cpu += chrono::duration<double, milli>(gpu.drawReady - start).count();
                        return elapsed;
                    };
                    if (!stereo) return draw(f, false);
                    double ms = 0;
                    for (float x : {-.032f, .032f})
                    {
                        XrView eye{XR_TYPE_VIEW};
                        eye.pose.orientation.w = 1;
                        eye.pose.position.x = x;
                        eye.fov = {-.81f + x, .81f + x, .81f, -.81f};
                        ms += draw(XR::eyeFrame(f, eye), x > 0);
                    }
                    return ms;
                };
                string name = string(stereo ? "stereo" : "desktop") + (cockpit ? "-panel" : "-outside");
                vector<double> times[4], recording[4];
                for (int k = 0; k < 25; ++k)
                    for (int j = 0; j < 4; ++j)
                    {
                        int setting = (k+j)%4;
                        gpu.directional = setting != 0;
                        gpu.ao = max(0,setting-1);
                        double ms = render();
                        if (k >= 4)
                        {
                            times[setting].push_back(ms);
                            recording[setting].push_back(cpu);
                        }
                        if (k == 0 && !stereo)
                            dump(gpu, target, "build/" + name + to_string(setting) + ".rgba");
                    }
                cout << name << " median GPU ms (legacy, directional, balanced, high)";
                auto medians = [](auto &samples) {
                    for (auto &t : samples)
                    {
                        sort(t.begin(), t.end());
                        cout << " " << t[t.size()/2];
                    }
                };
                medians(times);
                cout << " CPU recording ms";
                medians(recording);
                cout << endl;
            }
        }
        return 0;
    }
    if (mode == "--canopy-test")
    {
        auto target = gpu.make({D3D12_RESOURCE_DIMENSION_TEXTURE2D,
                                0,
                                1280,
                                720,
                                1,
                                1,
                                gpu.format,
                                {1, 0},
                                D3D12_TEXTURE_LAYOUT_UNKNOWN,
                                D3D12_RESOURCE_FLAG_ALLOW_RENDER_TARGET},
                               D3D12_RESOURCE_STATE_COMMON);
        camera.lat = 40.82924;
        camera.lon = -111.75660;
        camera.alt = 2402;
        camera.hour = 19.0167;
        camera.yaw = 90 * rad;
        camera.pitch = -12 * rad;
        auto still = camera.frame(world, 16.f / 9, 0);
        vector<char> reference;
        for (int i = 0; i < 8; i++)
        {
            gpu.render(target.Get(), still);
            auto path = "build/still-" + to_string(i) + ".rgba";
            dump(gpu, target, path);
            if (i == 0)
                reference = readFile(path);
            else if (readFile(path) != reference)
                throw runtime_error("Stationary canopy frame changed");
        }
        cout << "Eight stationary frames identical" << endl;
        double worst = 0;
        int matched = 0;
        auto probe = camera;
        for (int j = 0; j < 12; j++)
        {
            auto f = probe.frame(world, 16.f / 9, 0);
            gpu.render(target.Get(), f);
            auto before = gpu.sampleClutter(GPU::Canopy);
            probe.translate(.12, 0);
            gpu.render(target.Get(), probe.frame(world, 16.f / 9, 0));
            map<int, vector<XMFLOAT4>> after;
            for (auto &v : gpu.sampleClutter(GPU::Canopy))
                after[int(v.data.w)].push_back(v.data);
            for (auto &v : before)
            {
                auto a = v.data;
                for (auto b : after[int(a.w)])
                {
                    double error = hypot(a.x - b.x - .12, a.z - b.z);
                    if (error < 2)
                    {
                        matched++;
                        worst = max(worst, error);
                    }
                }
            }
            probe.translate(.65, 0);
        }
        cout << "Small-step canopy samples " << matched << " worst error (m) " << worst << endl;
        if (matched < 1000 || worst > .005)
            throw runtime_error("Unstable tree placement");
        for (int i = 0; i < 48; i++)
        {
            auto f = camera.frame(world, 16.f / 9, 0);
            gpu.render(target.Get(), f);
            dump(gpu, target, "build/canopy-" + to_string(i) + ".rgba");
            camera.translate(2.8, 0);
        }
        return 0;
    }
    if (mode == "--clutter-test")
    {
        auto target = gpu.make({D3D12_RESOURCE_DIMENSION_TEXTURE2D,
                                0,
                                2560,
                                1440,
                                1,
                                1,
                                gpu.format,
                                {1, 0},
                                D3D12_TEXTURE_LAYOUT_UNKNOWN,
                                D3D12_RESOURCE_FLAG_ALLOW_RENDER_TARGET},
                               D3D12_RESOURCE_STATE_COMMON);
        struct View
        {
            string name;
            double longitude, latitude, height, heading, pitch;
        };
        for (auto view : vector<View>{{"Downtown", -111.901, 40.752, 260, 32, -18},
                                      {"Wasatch", -111.63, 40.65, 100, 40, -27},
                                      {"Desert", -112.33, 40.55, 3, 40, -10},
                                      {"Runway", -111.97468, 40.788, 2.1, 354, -5},
                                      {"Forest", -111.63, 40.65, 5, 160, -6},
                                      {"Flyover", -111.63, 40.65, 140, 40, -16}})
        {
            camera.lon = view.longitude;
            camera.lat = view.latitude;
            camera.alt = world.ground(camera.lon, camera.lat) + view.height;
            camera.yaw = view.heading * rad;
            camera.pitch = view.pitch * rad;
            if (view.name == "Flyover")
            {
                if (fleet::definitions("vehicles/F15D").empty() && !filesystem::exists("vehicles/F15D/geometry.bin"))
                {
                    cout << "Skipping flyover without local F-15D mesh" << endl;
                    continue;
                }
                fleet::Session aircraft("F15D", camera, world);
                aircraft.elevation = .28;
                aircraft.draw(camera, gpu, world, false);
            }
            auto frame = camera.frame(world, 16.f / 9, 0);
            vector<double> times[4], recording[4];
            for (int i = 0; i < 96; ++i)
            {
                int level = i % 4;
                gpu.density.fill(level);
                auto begin = chrono::steady_clock::now();
                double cost = gpu.render(target.Get(), frame);
                if (i >= 32)
                {
                    times[level].push_back(cost);
                    recording[level].push_back(chrono::duration<double, micro>(gpu.drawReady - begin).count());
                }
                if (i == 95)
                    dump(gpu, target, "build/" + view.name + ".rgba");
            }
            UINT previousCount = 0;
            cout << view.name << " submitted instances";
            for (int level = 1; level <= 3; level++)
            {
                gpu.density.fill(level);
                gpu.render(target.Get(), frame);
                auto counts = gpu.clutterCounts();
                UINT total = 0;
                for (UINT j = 0; j < GPU::BucketCount; ++j)
                {
                    if (counts[j] > GPU::capacity)
                        throw runtime_error("Clutter buffer overflow");
                    if (j < GPU::TreeDepth || j > GPU::BrushDepth)
                        total += counts[j];
                }
                if (view.name == "Wasatch" && (counts[GPU::Brush] || counts[GPU::Sage] || counts[GPU::Rocks]))
                    throw runtime_error("High-altitude ground clutter");
                if (total < previousCount || (view.name == "Downtown" && !counts[GPU::Buildings]) ||
                    (view.name == "Wasatch" && !counts[GPU::Canopy]) ||
                    (view.name == "Desert" && (!counts[GPU::Brush] || !counts[GPU::Rocks])) ||
                    (view.name == "Runway" && (counts[GPU::Brush] || counts[GPU::Canopy])))
                    throw runtime_error("Unexpected scenery distribution: " + view.name);
                previousCount = total;
                cout << " " << total;
            }
            cout << " GPU ms (off/light/standard/dense)";
            auto printMedians = [](auto &samples) {
                for (auto &v : samples)
                {
                    sort(v.begin(), v.end());
                    cout << " " << .5 * (v[7] + v[8]);
                }
            };
            printMedians(times);
            cout << " CPU recording us";
            printMedians(recording);
            cout << endl;
        }
        return 0;
    }
    if (mode == "--car-lights")
    {
#include "tests/vehicles/car_lights.inl"
    }
    if (mode == "--scene-render")
    {
        auto target = gpu.make({D3D12_RESOURCE_DIMENSION_TEXTURE2D,
                                0,
                                1280,
                                720,
                                1,
                                1,
                                gpu.format,
                                {1, 0},
                                D3D12_TEXTURE_LAYOUT_UNKNOWN,
                                D3D12_RESOURCE_FLAG_ALLOW_RENDER_TARGET},
                               D3D12_RESOURCE_STATE_COMMON);
#include "tests/vehicles/scout_render.inl"
        for (string name : {"Walk", "SaltLake", "Apron"})
        {
            config.selectScenario(name + ".xml");
            actor.load("actors/Actor1.XML");
            scene.init(config, world, actor);
            scene.draw(camera, gpu, world, false);
            gpu.render(target.Get(), camera.frame(world, 16.f / 9, 0));
            dump(gpu, target, "build/" + name + ".rgba");
            if (name == "Apron")
            {
                camera.hour += 12;
                gpu.hudLine({-.13f, 0}, {-.04f, 0}, .006f, {.1f, 1, .15f, .8f});
                gpu.hudLine({.04f, 0}, {.13f, 0}, .006f, {.1f, 1, .15f, .8f});
                gpu.render(target.Get(), camera.frame(world, 16.f / 9, 0));
                gpu.hud.clear();
                dump(gpu, target, "build/Apron-night.rgba");
            }
            if (name == "SaltLake")
            {
                // Compare identical geometry and lighting, alternating to reduce GPU clock bias.
                vector<double> samples[2];
                auto frame = camera.frame(world, 16.f / 9, 0);
                for (int i = 0; i < 128; ++i)
                {
                    int mode = i % 2;
                    gpu.detailedVehicleShadows = mode != 0;
                    scene.draw(camera, gpu, world, false);
                    if ((gpu.focus.meshCount != 0) != gpu.detailedVehicleShadows)
                        throw runtime_error("Active aircraft shadow selection");
                    double elapsed = gpu.render(target.Get(), frame);
                    if (i >= 64)
                        samples[mode].push_back(elapsed);
                }
                for (int i = 0; i < 2; ++i)
                {
                    auto &v = samples[i];
                    sort(v.begin(), v.end());
                    cout << "SaltLake 720p median GPU ms " << (i ? "vehicle 4K + cascades " : "cascades only ")
                         << (v[15] + v[16]) * .5 << endl;
                }
                gpu.detailedVehicleShadows = true;
                scene.setView("Fixed", camera);
                scene.fixed = scene.driver()->origin;
                scene.fixed.translate(-16000, -4000);
                scene.fixed.alt += 4000;
                scene.zoom = 256;
                scene.draw(camera, gpu, world, false);
                gpu.render(target.Get(), camera.frame(world, 16.f / 9, 0));
                dump(gpu, target, "build/fixed-zoom.rgba");
            }
        }
        return 0;
    }
    if(mode=="--cockpit-glass-test"){
        auto target=gpu.make({D3D12_RESOURCE_DIMENSION_TEXTURE2D,0,1280,720,1,1,gpu.format,
                              {1,0},D3D12_TEXTURE_LAYOUT_UNKNOWN,D3D12_RESOURCE_FLAG_ALLOW_RENDER_TARGET},
                             D3D12_RESOURCE_STATE_COMMON);
        Camera entry;entry.enter(placeIndex("runway"),world,0);entry.hour=19;
        for(string id:{"AH64","R44","Corvette","F16","P51","F14B","F15D","ArmoredCar","Bavaria","Kestrel"}){
            if(!std::filesystem::exists("vehicles/"+id))continue;
            fleet::Session a(id,entry,world);
            if(!a.rig)continue;
            a.rig->cockpit=true;a.orbit=0;a.elevation=.28;
            for(int seat=0;seat<(id=="AH64"?2:1);++seat){
                a.rig->selectView(seat);
                a.draw(camera,gpu,world,true);
                auto view=camera.frame(world,16.f/9,2,true);
                auto prefix="build/cockpit-"+id+"-"+to_string(seat);
                int panes=count_if(gpu.meshes.begin(),gpu.meshes.end(),[](auto &m){return m.cabinPane;});
                cout<<id<<" seat "<<seat<<" glass batches "<<panes<<endl;
                if(!panes){
                    if(id=="AH64")throw runtime_error("Missing Apache cockpit glass");
                    continue;
                }
                for(auto &m:gpu.meshes)if(m.cabinPane && (!m.focused||!m.glass||m.combiner))
                    throw runtime_error("Non-window draw marked as cockpit glass");
                XrView eye{XR_TYPE_VIEW};
                eye.pose.orientation.x=-.09f;eye.pose.orientation.w=sqrtf(1-.09f*.09f);
                eye.fov={-atanf(.9f),atanf(.9f),-atanf(.50625f),atanf(.50625f)};
                auto render=[&](bool second){
                    eye.pose.position.x=second?.032f:-.032f;
                    return gpu.render(target.Get(),XR::eyeFrame(view,eye),second);
                };
                gpu.environmentReflections=false;render(false);
                if(gpu.interiorValid)throw runtime_error("Stale cockpit probe");
                dump(gpu,target,prefix+"-off.rgba");
                gpu.environmentReflections=true;render(false);
                if(!gpu.interiorValid)throw runtime_error("Missing cockpit probe");
                dump(gpu,target,prefix+"-left.rgba");
                auto face=gpu.interiorFace;render(true);
                if(gpu.interiorFace!=face)throw runtime_error("Duplicate cockpit probe refresh");
                dump(gpu,target,prefix+"-right.rgba");
                if(id=="AH64"){
                    render(false);
                    if(gpu.interiorFace!=(face+1)%6)throw runtime_error("Cockpit probe update count");
                    // Force exterior lighting on the same view for visual comparison.
                    for(auto &m:gpu.meshes)m.cabinPane=false;
                    render(false);
                    dump(gpu,target,prefix+"-exterior-light.rgba");
                    if(readFile(prefix+"-left.rgba")==readFile(prefix+"-exterior-light.rgba"))
                        throw runtime_error("Cockpit shading comparison did not change");
                }
            }
            a.rig->cockpit=false;a.orbit=.6;a.elevation=.25;
            a.draw(camera,gpu,world,false);
            gpu.render(target.Get(),camera.frame(world,16.f/9,2));
            if(gpu.interiorValid||any_of(gpu.meshes.begin(),gpu.meshes.end(),[](auto &m){return m.cabinPane;}))
                throw runtime_error("Interior shading leaked into exterior view");
        }
        return 0;
    }
    if (mode == "--glass-test")
    {
        auto target=gpu.make({D3D12_RESOURCE_DIMENSION_TEXTURE2D,0,1280,720,1,1,gpu.format,
                              {1,0},D3D12_TEXTURE_LAYOUT_UNKNOWN,D3D12_RESOURCE_FLAG_ALLOW_RENDER_TARGET},
                             D3D12_RESOURCE_STATE_COMMON);
        camera.enter(placeIndex("runway"),world,0);
        camera.alt+=2;
        auto model=fleet::loadNative("vehicles/R44/r44.veh");
        auto &rig=*model.native;
        dyn::Vehicle vehicle(model.spec);
        rig.startup(true,"",&vehicle);
        for (int i=0;i<15;++i)
        {
            bool apron=i>=11;
            bool panel=i==9 || i==10;
            bool pilot=panel || (!apron && i%3==2);
            rig.cockpit=pilot;
            camera.hour=i<3?2.8:19;
            dyn::V eye=pilot?rig.seat:dyn::V{i%3==0?3.6:1.4,3.2,.65};
            dyn::V look=pilot?dyn::V{1,.22,-.18}:dyn::V{.65,0,.35}-eye;
            if(panel){
                eye=dyn::V{1.54,i==9?.025:-.135,-.32};
                look=dyn::V{1.84,0,-.425}-eye;
            }
            if(apron){
                camera.enter(placeIndex("kslcapron"),world,0);
                camera.hour=19;
                eye=i==11?dyn::V{2.95,2.2,.32}:i==12?dyn::V{-.45,-2.7,.36}:dyn::V{2.8,-2.5,.52};
                if(i==14)eye={-.8,2.45,.32};
                look=dyn::V{1.25,0,-.12}-eye;
                camera.clearance=.2;
                camera.alt=world.ground(camera.lon,camera.lat)+1.15+eye.z;
                camera.viewZoom=1.75;
            }
            camera.yaw=atan2(look.x,look.y);
            camera.pitch=atan2(look.z,hypot(look.x,look.y));
            rig.evaluate({},vehicle,camera,{},0);
            gpu.beginObjects();
            rig.draw(gpu,vehicle,eye,false);
            gpu.focusVehicle({float(-eye.x),float(-eye.z),float(-eye.y),
                              float(model.spec.bodyRadius*1.05)},0,0,pilot);
            auto view=camera.frame(world,16.f/9,2);
            if(i>=6 && i<9) view.sun={.8f,.6f,0,view.sun.w};
            gpu.environmentReflections=false;
            gpu.render(target.Get(),view);
            dump(gpu,target,"build/static-"+to_string(i)+".rgba");
            auto medianTime=[&](){
                array<double,31> times;
                for(int j=-6;j<int(times.size());++j){
                    double ms=gpu.render(target.Get(),view);
                    if(j>=0)times[j]=ms;
                }
                sort(times.begin(),times.end());
                return times[times.size()/2];
            };
            bool benchmarkView=i==4 || i==11;
            double baseline=benchmarkView?medianTime():0;
            gpu.environmentReflections=true;
            double first=gpu.render(target.Get(),view);
            if(benchmarkView)cout<<"View "<<i<<" reflection GPU ms off "<<baseline<<" initial "<<first<<" steady "<<medianTime()<<endl;
            auto path="build/glass-"+to_string(i)+".rgba";
            dump(gpu,target,path);
            if(i==11){
                auto reference=readFile(path);
                if(reference==readFile("build/static-11.rgba"))throw runtime_error("No apron reflection");
                for(int face=0;face<6;face++){
                    gpu.render(target.Get(),view);
                    dump(gpu,target,"build/reflection-still.rgba");
                    if(readFile("build/reflection-still.rgba")!=reference)
                        throw runtime_error("Stationary apron reflection changed");
                }
                XrView stereo{XR_TYPE_VIEW};
                stereo.pose.orientation.w=1;
                stereo.fov={-.65f,.65f,.42f,-.42f};
                for(int side=0;side<2;side++){
                    stereo.pose.position.x=side?.032f:-.032f;
                    UINT before=gpu.environmentFace;
                    gpu.render(target.Get(),XR::eyeFrame(view,stereo),side!=0);
                    if(gpu.environmentFace!=(before+(side?0:1))%6)
                        throw runtime_error("Stereo reflection update count");
                    dump(gpu,target,side?"build/glass-right.rgba":"build/glass-left.rgba");
                }
                cout<<"Stationary and shared stereo reflections passed"<<endl;
            }
        }
        return 0;
    }
    if (mode == "--spin-test")
    {
        auto target=gpu.make({D3D12_RESOURCE_DIMENSION_TEXTURE2D,0,1280,720,1,1,gpu.format,
                              {1,0},D3D12_TEXTURE_LAYOUT_UNKNOWN,D3D12_RESOURCE_FLAG_ALLOW_RENDER_TARGET},
                             D3D12_RESOURCE_STATE_COMMON);
        camera.enter(placeIndex("runway"),world,0);
        camera.alt+=1500;
        auto series=[&](string name,string path,dyn::V focus,dyn::V eye,array<double,4> speeds,int expected)
        {
            auto model=fleet::loadNative(path);
            auto &rig=*model.native;
            dyn::Vehicle vehicle(model.spec);
            rig.startup(true,"",&vehicle);
            if(name=="aft")eye=rig.seat-focus;
            camera.yaw=atan2(-eye.x,-eye.y);
            camera.pitch=atan2(-eye.z,hypot(eye.x,eye.y));
            int frame=0;
            dyn::V referenceCenter{},referenceNormal{};
            for(double rpm:speeds)
            {
                if(name=="side")
                    for(auto &engine:rig.engines)for(auto &disk:engine.prop.disks)
                        disk.turn=frame*.25;
                rig.heli.rpm=rpm;
                for(auto &engine:rig.engines)engine.rpm=rpm;
                if(name=="pitch")for(auto &engine:rig.engines)for(auto &disk:engine.prop.disks)
                    disk.pitch=lerp(disk.low,disk.high,frame/3.);
                rig.evaluate({},vehicle,camera,{},0);
                if(name=="cone"){
                    auto &hub=rig.heli.hubs.front();
                    hub.coning=frame*.03;
                    hub.bc=frame*.01;
                    hub.lon=frame*1.5;
                }
                gpu.beginObjects();
                auto offset=focus+eye;
                rig.draw(gpu,vehicle,offset,false);
                gpu.focusVehicle({float(-offset.x),float(-offset.z),float(-offset.y),
                                  float(model.spec.bodyRadius*1.05)},0,0,false);
                int discs=0;
                for(auto &part:gpu.parts)if(part.origin.w==4)
                {
                    ++discs;
                    if(name=="pitch")cout<<"Depth bound / R "<<part.volume.z<<endl;
                    if(name!="far" && !(part.volume.w>0 && part.volume.z>0 && part.volume.z<.5))
                        throw runtime_error("Missing swept blade profile");
                    if(name=="far" && part.volume.w!=0)throw runtime_error("Missing distance fallback");
                    if(name=="side"){
                        auto xyz=[](auto a){return dyn::V{a.x,a.y,a.z};};
                        auto center=xyz(part.origin);
                        auto normal=xyz(part.x).cross(xyz(part.y)).unit();
                        if(!frame){referenceCenter=center;referenceNormal=normal;}
                        double drift=(center-referenceCenter).length();
                        double tilt=(normal-referenceNormal).length();
                        cout<<"Quarter turn "<<frame<<" center drift (m) "<<drift<<" normal delta "<<tilt<<endl;
                        if(!(drift<1e-5 && tilt<1e-5))throw runtime_error("Propeller disc wobbles");
                    }
                    cout<<name<<" "<<rpm<<" RPM, blades "<<round(part.x.w)<<" chord/R "<<part.y.w<<" arc "<<part.z.w<<endl;
                    if(round(part.x.w)!=(expected==1?4:2)||!(part.y.w>0&&part.y.w<1&&part.z.w>0&&part.z.w<=1))
                        throw runtime_error("Invalid blade geometry or exposure");
                }
                // The R44 tail shaft crosses the exposure threshold first.
                int active=rpm?expected:0;
                if(expected==2 && rpm>0 && rpm<130)active=1;
                if(discs!=active)throw runtime_error("Unexpected spinning disc count");
                auto view=camera.frame(world,16.f/9,2);
                if(name=="light"){
                    const dyn::V directions[]={{.8,.6,0},{.4,.5,.8},{-.9,.4,0},{.3,-.9,0}};
                    auto sun=directions[frame].unit();
                    view.sun={float(sun.x),float(sun.y),float(sun.z),view.sun.w};
                }
                gpu.render(target.Get(),view);
                dump(gpu,target,"build/spin-"+name+to_string(frame++)+".rgba");
            }
        };
        series("prop","vehicles/P51/p-51d.veh",{3,0,0},{5,2,.7},{0,100,260,2850},1);
        series("pitch","vehicles/P51/p-51d.veh",{3,0,.09},{0,4.1,0},{2850,2850,2850,2850},1);
        series("far","vehicles/P51/p-51d.veh",{3,0,.09},{90,10,0},{0,100,700,2850},1);
        series("aft","vehicles/P51/p-51d.veh",{3,0,.5},{-2.7,0,.45},{0,120,300,2850},1);
        series("light","vehicles/P51/p-51d.veh",{3,0,.09},{3.15,1.1,.45},{2850,2850,2850,2850},1);
        series("side","vehicles/P51/p-51d.veh",{3,0,.09},{.1,5,0},{700,700,700,700},1);
        series("main","vehicles/R44/r44.veh",{-1,0,1},{6,6,8},{0,450,950,1630},2);
        series("cone","vehicles/R44/r44.veh",{0,0,1.5},{0,11,.15},{1630,1630,1630,1630},2);
        series("tail","vehicles/R44/r44.veh",{-6,0,.5},{.6,2.2,.35},{0,80,180,1630},2);
        return 0;
    }
    if (mode == "--fighter-lights")
    {
#include "tests/vehicles/fighter_lights.inl"
    }
    if (mode == "--fighter-paint")
    {
#include "tests/vehicles/fighter_paint.inl"
    }
    if (mode == "--fighter-views" || mode == "--vehicle-test" || mode=="--ah64-view" || mode=="--f14-view" || mode=="--f16-view" || mode=="--p38-view")
    {
        auto target = gpu.make({D3D12_RESOURCE_DIMENSION_TEXTURE2D,
                                0,
                                1280,
                                720,
                                1,
                                1,
                                gpu.format,
                                {1, 0},
                                D3D12_TEXTURE_LAYOUT_UNKNOWN,
                                D3D12_RESOURCE_FLAG_ALLOW_RENDER_TARGET},
                               D3D12_RESOURCE_STATE_COMMON);
        if(mode=="--p38-view"){
#include "tests/vehicles/p38_view.inl"
        }
        if (mode == "--f14-view" || mode == "--fighter-views")
        {
            auto captureStations = [&](const string &aircraft, const string &prefix, initializer_list<int> stations,
                                       double mainFeet = 0, double detailFeet = 0, double middleFeet = 0, double outerFeet = 0) {
                Camera entry;
                entry.enter(placeIndex("slc"), world, 0);
                fleet::Session jet(aircraft, entry, world);
                if (detailFeet > 0)
                    pilot::checkCockpitLayers(*jet.rig, aircraft, mainFeet, detailFeet, middleFeet, outerFeet);
                jet.rig->cockpit = true;
                jet.elevation = .28;
                jet.orbit = 0;
                jet.u.throttle = jet.lever;
                for (int i = 0; i < 60; ++i)
                    jet.advance(1. / 60, world);
                for (int station : stations)
                {
                    jet.rig->selectView(station);
                    jet.draw(camera, gpu, world, true);
                    for (int side : {-1, 1})
                    {
                        XrView eye{XR_TYPE_VIEW};
                        eye.pose.position.x = .032f * side;
                        eye.pose.orientation.x = -.24f;
                        eye.pose.orientation.w = sqrtf(1 - .24f * .24f);
                        float width = .84f, height = width * 9 / 16;
                        eye.fov = {-atanf(width), atanf(width), atanf(height), -atanf(height)};
                        gpu.render(target.Get(), XR::eyeFrame(camera.frame(world, 16.f / 9, 2, true), eye));
                        dump(gpu, target, "build/" + prefix + "-" + to_string(station) + "-" + to_string(side) + ".rgba");
                    }
                    if (mode == "--f14-view")
                    {
                        if (station == 0)
                        {
                            // Fixed inspection poses for the left flight instrument cluster.
                            const double originalHour = jet.origin.hour;
                            for (string view : {"close", "oblique", "night"})
                            {
                                jet.origin.hour = view == "night" ? 7. : originalHour;
                                jet.draw(camera, gpu, world, true);
                                XrView inspection{XR_TYPE_VIEW};
                                const bool oblique = view == "oblique";
                                inspection.pose.position = {oblique ? -.065f : -.224f, -.082f, -.24f};
                                const float yaw = oblique ? .204f : 0.f, pitch = -.297f;
                                inspection.pose.orientation = {cosf(yaw)*sinf(pitch), sinf(yaw)*cosf(pitch),
                                    -sinf(yaw)*sinf(pitch), cosf(yaw)*cosf(pitch)};
                                const float h = atanf(.48f), v = atanf(.27f);
                                inspection.fov = {-h,h,v,-v};
                                gpu.render(target.Get(), XR::eyeFrame(camera.frame(world,16.f/9,2,true),inspection));
                                dump(gpu, target, "build/F14-panel-" + view + ".rgba");
                            }
                            jet.origin.hour = originalHour;
                            jet.draw(camera, gpu, world, true);
                        }
                        // Inspect the actual seat mesh from just under the canopy, facing aft.
                        XrView eye{XR_TYPE_VIEW};
                        eye.pose.position = {.22f, .08f, station == 0 ? -.53f : -.43f};
                        const float yaw = 2.87f / 2, pitch = -.49f / 2;
                        eye.pose.orientation = {cosf(yaw)*sinf(pitch), sinf(yaw)*cosf(pitch),
                                                -sinf(yaw)*sinf(pitch), cosf(yaw)*cosf(pitch)};
                        const float vertical = atanf(.81f), horizontal = atanf(1.44f);
                        eye.fov = {-horizontal, horizontal, vertical, -vertical};
                        gpu.render(target.Get(), XR::eyeFrame(camera.frame(world, 16.f / 9, 2, true), eye));
                        dump(gpu, target, "build/F14-seat-" + to_string(station) + ".rgba");
                    }
                }
            };
            if (mode == "--f14-view")
                captureStations("F14B", "F14", {0, 3});
            else
            {
                captureStations("F15D", "Eagle", {0}, 45, 32, 45, 60);
                captureStations("F16", "Falcon", {0}, 15000, 30, 30, 90);
            }
            return 0;
        }
        if(mode=="--f16-view"){
            Camera entry;entry.enter(placeIndex("slc"),world,0);
            fleet::Session a("F16",entry,world);
            a.rig->cockpit=true;a.elevation=.28;a.orbit=0;
            a.u.throttle=a.lever;
            for(int i=0;i<300;i++)a.advance(1./60,world);
            if(!(abs(a.rig->gLoad-1)<.04 && abs(a.vehicle.body.velocity.z)<.5))
                throw runtime_error("F16 airborne trim drift");
            if(!a.rig->flcs.active || !a.rig->optic.style ||
               none_of(a.rig->batches.begin(),a.rig->batches.end(),[](auto &d){return d.combiner;}))
                throw runtime_error("Missing F16 computer or HUD");
            cout<<"F16 speed "<<a.vehicle.body.velocity.length()<<" m/s, G "<<a.rig->gLoad<<endl;
            for(int view=0;view<4;view++){
                if(view==3){
                    // Test only, mark a point just left and below the nose.
                    auto mark=a.origin;
                    auto offset=a.vehicle.body.attitude.rotate(dyn::V{12000,240,-660});
                    mark.translate(offset.x,offset.y);
                    mark.alt+=offset.z;
                    a.falconRoute.push_back(mark);
                    a.steerpoint=a.falconRoute.size()-1;
                }
                if(view==2){a.rig->flcs.page[0]=2;a.rig->flcs.page[1]=3;}
                a.draw(camera,gpu,world,true);
                for(int side:{-1,1}){
                    XrView eye{XR_TYPE_VIEW};
                    eye.pose.position.x=.032f*side;
                    eye.pose.orientation.x=view==3?-.017f:view?-.18f:0;
                    eye.pose.orientation.w=sqrtf(1-eye.pose.orientation.x*eye.pose.orientation.x);
                    float width=view==3?.175f:.82f,height=width*9/16;
                    eye.fov={-atanf(width),atanf(width),atanf(height),-atanf(height)};
                    gpu.render(target.Get(),XR::eyeFrame(camera.frame(world,16.f/9,2,true),eye));
                    dump(gpu,target,"build/F16-"+to_string(view)+"-"+to_string(side)+".rgba");
                }
            }
            // Exercise the actual session accelerometer and moving tangent frame.
            double startAlt=a.origin.alt,startPower=a.lever;
            for(int i=0;i<90*60;i++){
                a.u.throttle=startPower-(i<15*60?.05:0.);
                a.advance(1./60,world);
            }
            double drift=(a.origin.alt-startAlt)/.3048;
            cout<<"F16 90s power reduction and recovery: "<<drift<<" ft, G "<<a.rig->gLoad
                <<", auto trim "<<a.rig->flcs.autoTrim<<endl;
            if(!(abs(drift)<30 && abs(a.rig->gLoad-1)<.02))
                throw runtime_error("F16 hands-off throttle response");
            return 0;
        }
        if(mode=="--ah64-view") {
            Camera entry;entry.enter(placeIndex("slc"),world,0);
            fleet::Session a("AH64",entry,world);
            a.rig->cockpit=true;a.elevation=.28;a.orbit=0;
            for(int i=0;i<60;i++)a.advance(1./60,world);
            for(int i=0;i<2;i++){
                a.rig->selectView(i);a.draw(camera,gpu,world,true);
                for(int side:{-1,1}){
                    XrView eye{XR_TYPE_VIEW};eye.pose.orientation.w=1;eye.pose.position.x=.032f*side;
                    eye.pose.orientation.x=-.13f;eye.pose.orientation.w=sqrtf(1-.13f*.13f);
                    eye.fov={-atanf(.62f*16/9),atanf(.62f*16/9),atanf(.62f),-atanf(.62f)};
                    gpu.render(target.Get(),XR::eyeFrame(camera.frame(world,16.f/9,2,true),eye));
                    dump(gpu,target,"build-ah64/seat"+to_string(i)+"-"+to_string(side)+".rgba");
                }
            }
            return 0;
        }
        if (std::filesystem::exists("vehicles/Corvette") && std::filesystem::exists("vehicles/Bavaria"))
        {
            Camera entry;
            entry.enter(placeIndex("runway"), world, 0);
            entry.yaw = 0;
            fleet::Session first("Corvette", entry, world), second("Bavaria", entry, world);
            for (int frame = 0; frame < 120; ++frame)
            {
                first.advance(1. / 60, world);
                second.advance(1. / 60, world);
            }
            camera = first.origin;
            camera.alt += 2;
            camera.pitch = -.24;
            gpu.beginObjects();
            first.append(gpu, {2, -8, camera.alt - first.origin.alt}, false);
            second.append(gpu, {-2, -8, camera.alt - second.origin.alt}, false);
            gpu.render(target.Get(), camera.frame(world, 16.f / 9, 2));
            if (gpu.meshCache.size() < 2) throw runtime_error("Missing simultaneous vehicle mesh");
            dump(gpu, target, "build/mixed.rgba");
        }
        for (auto id : config.vehicles)
        {
            config.vehicle = id;
            config.location = placeIndex(fleet::startInfo(id).ground ? "runway" : "slc");
            spawn();
            drive->u.throttle = id == "Roadster" ? .6 : drive->lever;
            for (int j = 0; j < 120; ++j)
                drive->advance(1. / 60, world);
            drive->orbit = .68;
            drive->draw(camera, gpu, world, false);
            gpu.render(target.Get(), camera.frame(world, 16.f / 9, 2));
            auto label=id;
            replace(label.begin(),label.end(),'/','-');
            auto prefix=id=="F15D"?string():label+"-";
            dump(gpu, target, "build/vehicle-" + label + ".rgba");
            if (drive->rig)
            {
                auto capture = [&](string name) {
                    drive->draw(camera, gpu, world, false);
                    auto ms = gpu.render(target.Get(), camera.frame(world, 16.f / 9, 2));
                    dump(gpu, target, "build/" + prefix + name + ".rgba");
                    cout << name << " " << ms << " ms " << drive->vehicle.body.velocity.length() << " m/s" << endl;
                };
                if (drive->model.spec.kind==dyn::Kind::Wing && abs(drive->vehicle.body.velocity.length() -
                        sqrt(2 * drive->vehicle.body.mass * drive->environment().gravity /
                             (dyn::air(dyn::Planet::Earth, drive->origin.alt).density * drive->model.spec.area *
                              drive->model.spec.aero.zeroLift))) > 1)
                    throw runtime_error(id+" initial trim drift");
                drive->orbit = 2.24;
                drive->elevation = -.39;
                drive->zoom = .68;
                capture("underside");
                drive->orbit = 2.38;
                drive->elevation = .33;
                drive->zoom = .64;
                capture("eagle");
                drive->orbit = 0;
                drive->elevation = .28;
                drive->rig->cockpit = true;
                capture("cockpit");
                if (!drive->rig->normalImages.empty() && gpu.normalStrength > 0)
                {
                    const float strength = gpu.normalStrength;
                    auto frame = camera.frame(world, 16.f / 9, 2);
                    vector<double> times[2];
                    for (int k=0; k<25; ++k)
                        for (int j=0; j<2; ++j)
                        {
                            int enabled = (k+j)%2;
                            gpu.normalStrength = enabled ? strength : 0.f;
                            double ms = gpu.render(target.Get(), frame);
                            if (k >= 4) times[enabled].push_back(ms);
                            if (!k) dump(gpu, target, "build/" + prefix + (enabled ? "mapped.rgba" : "flat.rgba"));
                        }
                    gpu.normalStrength = strength;
                    cout << label << " normal maps off/on median GPU ms";
                    for (auto &t : times)
                    {
                        sort(t.begin(),t.end());
                        cout << " " << t[t.size()/2];
                    }
                    cout << endl;
                }
                if (drive->rig->car.active())
                {
                    drive->vehicle.gear = -1;
                    drive->advance(1. / 60, world);
                    capture("reverse");
                    drive->vehicle.gear = 0;
                    drive->advance(1. / 60, world);
                    drive->origin.hour += 12;
                    capture("night");
                    // Replay configured switches with synthetic keyboard state, including key repeat.
                    auto &equipment=drive->rig->car;
                    array<bool,256> keys{};
                    auto tap=[&](auto &cmd){
                        keys[VK_SHIFT]=cmd.shifted;
                        keys[cmd.id.front()]=true;
                        drive->accessoryControls(&keys);
                        drive->accessoryControls(&keys);
                        keys.fill(false);
                        drive->accessoryControls(&keys);
                    };
                    for(auto &cmd:equipment.commands) if(cmd.fn=="ToggleAccessory"){
                        auto before=equipment.switches.at(cmd.target);
                        tap(cmd);
                        if(equipment.switches.at(cmd.target)==before)throw runtime_error("Accessory key repeat");
                        capture("switch-"+cmd.id);
                        if(any_of(gpu.lights.begin(),gpu.lights.end(),[](const auto &l){return l.radianceSize.w>0;})){
                            auto orbit=drive->orbit,elevation=drive->elevation,zoom=drive->zoom;
                            drive->rig->cockpit=false;
                            drive->orbit=dyn::pi;drive->elevation=.12;drive->zoom=.58;
                            capture("glow-"+cmd.id);
                            drive->origin.hour-=12;
                            capture("day-"+cmd.id);
                            drive->origin.hour+=12;
                            drive->orbit=orbit;drive->elevation=elevation;drive->zoom=zoom;
                            drive->rig->cockpit=true;
                        }
                        cout<<"Switch "<<cmd.id<<" active lights "<<gpu.lights.size()<<endl;
                    }
                    for(auto &cmd:equipment.commands) if(cmd.fn=="ToggleAccessory")tap(cmd);
                    drive->origin.hour -= 12;
                }
                if(drive->rig->views.size()>2){
                    drive->rig->selectView(2);capture("rear");drive->rig->selectView(0);
                }
                // Render the same tracked eye at level and knife-edge attitudes.
                auto attitude = drive->vehicle.body.attitude;
                for (int bank : {0, 90})
                {
                    drive->vehicle.body.attitude = attitude * dyn::Q::rotation(dyn::X * (bank * rad));
                    drive->draw(camera, gpu, world, true);
                    XrView eye{XR_TYPE_VIEW};
                    eye.pose.orientation.w = 1;
                    eye.pose.position.x = -.032f;
                    eye.fov = {-atanf(.62f * 16 / 9), atanf(.62f * 16 / 9), atanf(.62f), -atanf(.62f)};
                    gpu.render(target.Get(), XR::eyeFrame(camera.frame(world, 16.f / 9, 2, true), eye));
                    dump(gpu, target, "build/"+prefix+"cockpit-vr-" + to_string(bank) + ".rgba");
                    if(drive->rig->optic.style){
                        if(none_of(gpu.meshes.begin(),gpu.meshes.end(),[](const auto &m){
                            return m.combiner && m.transform.color.w>1;
                        }))throw runtime_error(id+" missing active optical surface");
                        eye.pose.position.x=.032f;
                        gpu.render(target.Get(), XR::eyeFrame(camera.frame(world, 16.f / 9, 2, true), eye));
                        dump(gpu,target,"build/"+prefix+"cockpit-vr-right-"+to_string(bank)+".rgba");
                    }
                }
                drive->vehicle.body.attitude = attitude;
                if(drive->rig->sweepRate>0){
                    drive->rig->cockpit=false;
                    drive->vehicle.body.velocity=attitude.rotate({360,0,0});
                    for(int i=0;i<240*4;i++)drive->rig->evaluate(drive->u,drive->vehicle,drive->origin,drive->environment(),dyn::step);
                    drive->elevation=1.5;drive->orbit=0;drive->zoom=.6;capture("swept");
                }
                config.location = placeIndex("runway");
                spawn();
                drive->orbit = 2.1;
                drive->elevation = .06;
                for (int j = 0; j < 180; j++)
                    drive->advance(1. / 60, world);
                capture("parked");
                if(drive->vehicle.spec.wheels.size()>3){
                    drive->orbit=dyn::pi;drive->elevation=0;drive->zoom=.58;capture("nose");
                    drive->orbit=2.1;drive->elevation=.06;drive->zoom=1;
                }
                if(drive->rig->amount("Canopy")>.5)drive->rig->toggle("Canopy");
                drive->u.roll = .4;
                drive->u.pitch = .35;
                drive->u.yaw = .25;
                for (int j = 0; j < 610; j++)
                    drive->advance(1. / 60, world);
                capture("closed");
                drive->orbit = 0;
                drive->elevation = .28;
                drive->rig->cockpit = true;
                capture("closed-cockpit");
                // Same sun and pose, cropped onto the left instrument displays.
                if (!gpu.focus.cockpit)
                    throw runtime_error("Missing cockpit shadow inset");
                Frame panel = camera.frame(world, 16.f / 9, 2);
                panel.frustum = {-.62f, .14f, -.52f, -.0925f};
                for (bool inset : {false, true})
                {
                    gpu.focus.cockpit = inset;
                    gpu.render(target.Get(), panel);
                    dump(gpu, target, inset ? "build/panel.rgba" : "build/panel-airframe.rgba");
                }
            }
        }
        return 0;
    }
    if (mode == "--runway-sweep")
    {
        runwaySweep(gpu, world);
        return 0;
    }
    if (mode == "--terrain-sweep")
    {
        terrainSweep(gpu, world);
        return 0;
    }
    if (mode == "--mirror-test")
    {
        // Exercise format changes and verify the actual GPU copy without a headset.
        Camera c;
        c.alt = 1320;
        for (auto fmt : {DXGI_FORMAT_R8G8B8A8_UNORM_SRGB, DXGI_FORMAT_R8G8B8A8_UNORM,
                         DXGI_FORMAT_B8G8R8A8_UNORM, DXGI_FORMAT_R8G8B8A8_UNORM})
        {
            gpu.selectOutput(fmt, true);
            D3D12_RESOURCE_DESC d{D3D12_RESOURCE_DIMENSION_TEXTURE2D, 0, 768, 768, 1, 1, fmt,
                                  {1,0}, D3D12_TEXTURE_LAYOUT_UNKNOWN, D3D12_RESOURCE_FLAG_ALLOW_RENDER_TARGET};
            auto eye = gpu.make(d, D3D12_RESOURCE_STATE_COMMON);
            if (fmt == DXGI_FORMAT_R8G8B8A8_UNORM_SRGB) d.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
            d.Height = 432;
            auto mirror = gpu.make(d, D3D12_RESOURCE_STATE_COMMON);
            auto f = c.frame(world, 1, 0, true);
            f.patch.w = fmt == DXGI_FORMAT_R8G8B8A8_UNORM_SRGB;
            gpu.render(eye.Get(), f, false, mirror.Get());
            ostringstream source, copy;
            dump(gpu, eye, "", &source, true);
            dump(gpu, mirror, "", &copy, true);
            if (copy.str() != source.str().substr(168*768*4, 432*768*4))
                throw runtime_error("Left eye mirror crop mismatch");
            gpu.selectOutput(DXGI_FORMAT_R8G8B8A8_UNORM, false);
            d.Format = gpu.format;
            auto desktop = gpu.make(d, D3D12_RESOURCE_STATE_COMMON);
            gpu.render(desktop.Get(), c.frame(world, 16.f/9, 0, false));
        }
        cout << "Mirror crops and desktop format transitions passed" << endl;
        return 0;
    }
    if (mode == "--stereo")
    {
        stereoBenchmark(gpu, world);
        return 0;
    }
    if (mode == "--bench")
    {
        benchmark(gpu, world);
        return 0;
    }
    WNDCLASS wc = {};
    wc.lpfnWndProc = events;
    wc.hInstance = GetModuleHandle(nullptr);
    wc.lpszClassName = "Sim2027";
    wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
    RegisterClass(&wc);
    bool fullscreen = config.fullscreen;
    DWORD style = fullscreen ? WS_POPUP : WS_OVERLAPPEDWINDOW;
    RECT bounds{0, 0, config.width, config.height};
    AdjustWindowRect(&bounds, style, FALSE);
    int x = CW_USEDEFAULT, y = CW_USEDEFAULT;
    if (fullscreen)
    {
        MONITORINFO info{sizeof(info)};
        GetMonitorInfo(MonitorFromPoint({0, 0}, MONITOR_DEFAULTTOPRIMARY), &info);
        bounds = info.rcMonitor;
        x = bounds.left;
        y = bounds.top;
    }
    HWND h = CreateWindow("Sim2027", "Sim2027", style | WS_VISIBLE, x, y, bounds.right - bounds.left,
                          bounds.bottom - bounds.top, nullptr, nullptr, wc.hInstance, nullptr);
    if (!h)
        throw runtime_error("Window creation failed");
    if (!utility)
        input::activate(h);
    POINT lastMouse{};
    bool looking = false;
    bool route = mode == "--route";
    if (mode == "--smoke" || route)
    {
        RECT target{0, 0, 2560, 1440};
        AdjustWindowRect(&target, WS_OVERLAPPEDWINDOW, false);
        SetWindowPos(h, nullptr, 0, 0, target.right - target.left, target.bottom - target.top,
                     SWP_NOMOVE | SWP_NOZORDER);
    }

    DEVMODE dm{};
    dm.dmSize = sizeof(dm);
    EnumDisplaySettings(nullptr, ENUM_CURRENT_SETTINGS, &dm);
    if (!vr)
        cout << "Primary refresh: " << dm.dmDisplayFrequency << " Hz. Desktop VSync enabled." << endl;
    ofstream log;
    if (mode == "--smoke" || route)
    {
        log.open(route ? "build/route.csv" : "build/desktop.csv");
        log << "seconds,frame_ms,gpu_ms,width,height\n";
    }
    recording::Panel tape;
    recording::CompetitionCapture match;
    auto pendingPlayback=config.playback;
    unique_ptr<pilot::Scene> liveScene;
    Camera liveCamera;
    double liveWater=0,lightOffset=0;
    auto closeTape=[&]{
        match.automatic=false;
        tape.finish();
        if(liveScene){
            scene=move(*liveScene);liveScene.reset();
            camera=liveCamera;world.waterTime=liveWater;
            drive=scene.occupied<0?nullptr:scene.units[scene.occupied].sim;
        }
    };
    auto tapeError=[&](const exception &e){
        closeTape();MessageBoxA(h,e.what(),"Session recording",MB_ICONWARNING);
    };
    telemetry::Channel broadcast;
    if (!utility) broadcast.open(true);
    ComPtr<IDXGISwapChain3> swap;
    DesktopPacing pacing;
    char legacyFlag[2]{};
    const bool legacyPresent = GetEnvironmentVariableA("SIM2027_VENUS_LEGACY_PRESENT", legacyFlag, 2) == 1 &&
                               legacyFlag[0] == '1';
    // For unattended A/B runs, keep the dynamics running when Windows
    // launches the profiled window in the background. Device polling still
    // respects focus. Normal flights retain the usual pause on focus loss.
    char flightFlag[2]{};
    const bool profileFlight = trace && config.vehicle=="F15D" &&
        GetEnvironmentVariableA("SIM2027_PROFILE_FLIGHT",flightFlag,2)==1 && flightFlag[0]=='1';
    UINT width = 0, height = 0;
    unique_ptr<VRMirror> display;
    auto prepareWindow = [&](bool paced) {
        RECT rc{};
        GetClientRect(h, &rc);
        if (!rc.right || !rc.bottom || IsIconic(h)) return false;
        UINT w = rc.right, hgt = rc.bottom;
        if (swap && !pacing.matches(paced))
        {
            pacing.reset();
            swap.Reset();
        }
        if (!swap)
            pacing.create(gpu, h, w, hgt, paced, swap);
        else if (width != w || height != hgt)
            DX(swap->ResizeBuffers(0, w, hgt, gpu.format, pacing.resizeFlags()));
        width = w;
        height = hgt;
        return true;
    };
    simsound::System audio(!utility && playing,vr);
    if (!vr && !utility && playing && world.body == Body::Venus)
        audio.preload(scene);
    if(!utility && playing && planet::earth::prewarm && planet::earth::shared && world.body==Body::Earth){
        RECT rect{};
        GetClientRect(h,&rect);
        if(vr)warmEarthView(gpu,camera,world,xr->sizes[0].recommendedImageRectWidth,xr->sizes[0].recommendedImageRectHeight,true);
        else if(rect.right>0 && rect.bottom>0)warmEarthView(gpu,camera,world,rect.right,rect.bottom,false);
    }
    using Clock = chrono::steady_clock;
    resume::Hold hold{resuming || (!utility && scene.startPaused && pendingPlayback.empty())};
    if(hold.paused)SetWindowTextA(h,"Sim2027   |   Paused   |   Enter to resume   |   Ctrl+Tab for VR");
    auto prev=Clock::now(),report=prev;
    auto start=prev-chrono::duration_cast<Clock::duration>(chrono::duration<double>(sessionSeconds));
    unsigned stereoFrames = 0;
    double stereoMS = 0;
    auto desktop = [&] {
        display.reset();
        xr.reset();
        input::xrValues.fill(0);
        gpu.selectOutput(DXGI_FORMAT_R8G8B8A8_UNORM, false);
        vr = config.vr = false;
        prev = Clock::now();
    };
    int frames = 0;
    double gpuMS = 0;
    double workMS = 0, frameMS = 0;
    ofstream xrLog;
    if (vrTest)
    {
        xrLog.open("build/openxr.csv");
        xrLog << "seconds,frame_ms,gpu_ms,period_ms,submitted\n";
    }
    if(trace)trace->sample("scene_ready");
    // Keep the device alive until the worker finishes. Only the main thread
    // changes output pipelines or uses the new session after handoff.
    future<unique_ptr<XR>> opening;
    bool wantVR = vr;
    WeatherReport weatherReport;
    auto perf=sessionlog::Recorder::open(utility,config.vehicle);
    const auto perfStart=Clock::now();
    while (running)
    {
        auto frameStart = Clock::now();
        double presentMS=0;
        if(trace)trace->begin(frameStart,vr?"vr":"desktop",true);
        const bool venusFlight = !vr && !utility && playing && world.body == Body::Venus;
        const bool paced = venusFlight && !legacyPresent;
        double pacingMS = 0;
        if (paced && !IsIconic(h))
        {
            if (!swap || !pacing.matches(true)) prepareWindow(true);
            pacingMS = pacing.wait();
        }
        MSG msg;
        while (PeekMessage(&msg, nullptr, 0, 0, PM_REMOVE))
        {
            if(msg.hwnd==h)hold.message(msg);
            TranslateMessage(&msg);
            DispatchMessage(&msg);
        }
        if(!running)break;
        if (std::exchange(toggleVR, false) && !utility && running)
        {
            wantVR = !wantVR;
            if (vr)
                desktop();
            else if (!opening.valid())
                opening = std::async(std::launch::async, [&gpu] {
                    auto candidate = make_unique<XR>();
                    candidate->open(gpu);
                    return candidate;
                });
        }
        if (opening.valid() && opening.wait_for(chrono::seconds(0)) == future_status::ready)
        {
            try
            {
                auto candidate = opening.get();
                if (wantVR)
                {
                    // DXGI allows only one flip chain per window. The desktop
                    // VSync chain must never become the headset mirror.
                    pacing.reset();
                    swap.Reset();
                    xr = std::move(candidate);
                    stereoFrames = 0;
                    stereoMS = 0;
                    report = Clock::now();
                    frames = 0;
                    workMS = frameMS = 0;
                    gpu.selectOutput(xr->format, true);
                    vr = config.vr = true;
                }
            }
            catch (const std::exception &e)
            {
                cerr << "VR unavailable: " << e.what() << endl;
                if (wantVR)
                    MessageBoxA(h, e.what(), "VR unavailable - staying on desktop", MB_OK | MB_ICONWARNING);
                wantVR = false;
                prev = Clock::now();
            }
        }
        auto now = Clock::now();
        auto inputEnd = now, physicsEnd = now, drawEnd = now;
        bool advanced = false;
        const bool traceFlight = trace && venusFlight && !vr;
        double dt = chrono::duration<double>(now - prev).count();
        prev = now;
        if(hold.paused && GetForegroundWindow()!=h)hold.armed=false;
        if(hold.release)gpu.hud.clear();
        hold.tick(now,start,sessionSeconds,dt);
        bool paused=hold.paused;
        if(paused)tapeRequest=0;
        if(!paused && !utility && playing)try{
            int request=exchange(tapeRequest,0);
            if(!pendingPlayback.empty())request=VK_F2;
            if(request==VK_F3){
                if(tape.window)ShowWindow(tape.window,IsWindowVisible(tape.window)?SW_HIDE:SW_SHOWNOACTIVATE);
            }
            else if(tape.stop || (request==VK_F1 && tape.saving()) || (request==VK_F2 && tape.active()))closeTape();
            else if(request && !tape.window && !flight.active){
                auto startup=exchange(pendingPlayback,filesystem::path{});
                if(tape.choose(h,request==VK_F1,true,startup.empty()?nullptr:startup.c_str())){
                    if(tape.saving()){
                        tape.frame.capture(scene,0,scene.hours+chrono::duration<double>(now-start).count()/3600,world.waterTime);
                        tape.append();
                    }else{
                        liveCamera=camera;liveWater=world.waterTime;
                        liveScene=make_unique<pilot::Scene>(move(scene));
                        auto &samples=tape.frame.units;
                        bool same=samples.size()==liveScene->units.size();
                        for(size_t i=0;i<samples.size();++i){
                            auto &x=samples[i];
                            if(x.body!=int(world.body))throw runtime_error("Start playback on the recorded world.");
                            if(same && (x.id!=liveScene->units[i].id || x.type!=liveScene->units[i].sim->type))same=false;
                        }
                        if(same)scene.init(config,world,actor);
                        else{
                            scene=move(*tape.frame.display());
                            scene.walker=liveCamera;
                            scene.boardingKey=actor.boardingKey;
                            scene.mode="Follow";
                        }
                        scene.occupied=scene.viewed=tape.frame.player;
                        if(tape.frame.competition)scene.setView("Follow",camera,0);
                        lightOffset=0;
                    }
                }
                dt=0;prev=Clock::now();
            }
            if(tape.window)tape.update(dt,&scene,lightOffset);
            if(tape.stop)closeTape();
            if(tape.active()){
                tape.frame.apply(scene);
                scene.hours=tape.frame.hour+lightOffset-chrono::duration<double>(now-start).count()/3600;
                tape.direct(scene,lightOffset);
                world.waterTime=tape.frame.water;
            }
        }catch(const exception &e){tapeError(e);}
        if(!paused && !tape.active())world.waterTime += min(dt,.1);
        gpu.waterTime = world.waterTime;
        gpu.eyeSeconds=float(clamp(dt,0.,.1));
        if (!utility)
        {
            bool foreground = GetForegroundWindow() == h;
            if(exchange(toggleDroneHold,false) && playing && foreground && !paused && !tape.active())
                scene.toggleHold();
            if(!paused && !tape.active()&&orbitKeyDown&&foreground&&playing)
                if(auto s=scene.driver();s&&s->model.raceta)s->orbitTap=true;
            orbitKeyDown=false;
            // Ctrl+Shift with Page Up/Down adjusts EV, End locks, Home resets.
            static int lastExposureKey=0;
            int keyEV=0;
            if(foreground && (GetAsyncKeyState(VK_CONTROL)&0x8000) && (GetAsyncKeyState(VK_SHIFT)&0x8000))
                for(int key:{VK_PRIOR,VK_NEXT,VK_END,VK_HOME})
                    if(GetAsyncKeyState(key)&0x8000)keyEV=key;
            if(keyEV && keyEV!=lastExposureKey){
                if(keyEV==VK_HOME){gpu.exposureBias=0;gpu.exposureLock=false;gpu.eyeValid=false;}
                else if(keyEV==VK_END)gpu.exposureLock=!gpu.exposureLock;
                else gpu.exposureBias=clamp(gpu.exposureBias+(keyEV==VK_PRIOR?1.f:-1.f)/3,-3.f,3.f);
            }
            lastExposureKey=keyEV;
            if(!paused)waterControls.update(world,camera,foreground,min(dt,.1),gpu);
            applyWeatherAt(camera.lon,camera.lat,camera.alt,camera.hour+world.waterTime/3600.);
            static input::ActiveControls operatorControls;
            if(!utility && controllerRefreshAt && GetTickCount64()>=controllerRefreshAt){
                controllerRefreshAt=0;
                input::enumerate();
                input::refreshControllers();
                input::activate(h);
                operatorControls.initialized=false;
            }
            input::pollDevices(foreground);
            auto actions = actor.poll(playing ? scene.mode : "Normal", min(dt, .1), vr, foreground);
            if(paused && hold.armed)actions.fired.erase("RecenterVRHMD"); // Enter is reserved until release.
            if(!paused){
                if (auto pilot = playing && !tape.active() ? scene.driver() : nullptr; pilot && pilot->rig && !pilot->rig->heli.hubs.empty())
                {
                    auto &heli = pilot->rig->heli;
                    int key = heli.startKey;
                    heli.startKeyDown(foreground && (GetAsyncKeyState(key) & 0x8000));
                    if (heli.holdingStart)
                        actions.consumed[key] = true;
                }
                if(auto pilot=playing&&!tape.active()?scene.driver():nullptr;pilot && pilot->rig && pilot->rig->hasJets && foreground)
                    for(auto &engine:pilot->rig->engines)
                        if(engine.jetStartKey && !engine.enabled && (GetAsyncKeyState(engine.jetStartKey)&0x8000)){
                            engine.requestJetStart();
                            actions.consumed[engine.jetStartKey]=true;
                        }
                if(auto pilot=playing&&!tape.active()?scene.driver():nullptr;pilot && pilot->rig && pilot->rig->hasProps)
                    for(auto &engine:pilot->rig->engines){
                        auto &p=engine.prop;
                        if(!p.startKey)continue;
                        p.starter=foreground && (GetAsyncKeyState(p.startKey)&0x8000);
                        if(p.starter)actions.consumed[p.startKey]=true;
                    }
            }
            operatorControls.sample(playing&&!tape.active()?scene.driver():nullptr,foreground,actions.consumed,playing?scene.mode:"Normal");
            actor.mappedActions(actions,input::value);
            if(!utility && !paused && !tape.active() && !flight.active){
                if(playing && actions.has("ToggleRecording") && !match.automatic)tapeRequest=VK_F1;
                if(actions.has("AddWorldEntry")){
                    try{
                        if(atlas.id>=0)throw runtime_error("Exit the orbital atlas before adding an entry.");
                        if(GetCapture()==h)ReleaseCapture();
                        actorEntry::show(h,actorEntry::location(scene,camera,playing),world,config.zones.at(config.zone).name);
                    }catch(const exception &e){MessageBoxA(h,e.what(),"Add entry",MB_ICONWARNING);}
                    auto resumed=Clock::now();
                    start+=resumed-now;
                    now=prev=resumed;
                    dt=0;
                }
            }
            double mouseX = 0, mouseY = 0;
            bool look = foreground && input::value[input::Look] > .5 && !vr;
            if (look)
            {
                POINT mouse;
                GetCursorPos(&mouse);
                if (looking)
                {
                    mouseX = (mouse.x - lastMouse.x) * .004;
                    mouseY = (mouse.y - lastMouse.y) * .004;
                }
                else
                    SetCapture(h);
                lastMouse = mouse;
            }
            else if (looking && GetCapture() == h)
                ReleaseCapture();
            looking = look;
            if (foreground || vr || tape.active() || (profileFlight && traceFlight))
            {
                if (vr)
                {
                    xr->requestRecenter(actions.has("RecenterVRHMD"));
                    xr->adjust(actions.adjustment, actions.rotation);
                }
                // Actor view keys take precedence over legacy camera and vehicle aliases.
                using namespace input;
                bool restart = value[Reset] > .5;
                value[Reset] = restart && !resetting;
                resetting = restart;
                if (playing)
                {
                    if (value[Reset] && !tape.active() && !flight.active &&
                        world.body==places.at(config.location).body && (!paused || !config.scenario.empty())){
                        if(tape.saving())closeTape();
                        match={};
                        if(config.scenario.empty())scene.init(config,world,actor);
                        else try{
                            hold=resume::restartScenario(config,actor,scene,world,gpu,camera,waterControls,paused);
                            sessionSeconds=0;
                            now=prev=start=Clock::now();
                            dt=0;
                            paused=hold.paused;
                            actions={};
                        }catch(const exception &e){
                            MessageBoxA(h,e.what(),"Unable to restart scenario",MB_ICONWARNING);
                            prev=Clock::now();
                            dt=0;
                        }
                    }
                    auto aimTarget=scene.driver();
                    if(!aimTarget&&scene.carrierIndex>=0)aimTarget=scene.units[scene.carrierIndex].sim.get();
                    if(!paused && !tape.active() && vr && aimTarget && (aimTarget->model.raceta || aimTarget->atHelm())){
                        auto &ship=*aimTarget;
                        if(ship.model.raceta){
                            auto q=[](XrQuaternionf a){return dyn::Q{a.w,{a.x,a.y,a.z}};};
                            auto h=q(xr->center.orientation).inverse().rotate(q(xr->lastHead).rotate({0,0,-1}));
                            ship.ext.xrHead={-h.z,-h.x,h.y};
                        }
                        ship.aimValid=xr->controls.rayValid;
                        if(ship.aimValid){
                            auto pose=xr->controls.rayPose;
                            auto local=[&](XrQuaternionf q){return dyn::Q{q.w,{q.x,q.y,q.z}};};
                            auto convert=[&](dyn::V a){
                                auto v=local(xr->center.orientation).inverse().rotate(a);
                                return dyn::V{-v.z,-v.x,v.y};
                            };
                            auto p=pose.position,o=xr->center.position;
                            ship.aimOffset=convert({p.x-o.x,p.y-o.y,p.z-o.z});
                            ship.aimDirection=convert(local(pose.orientation).rotate({0,0,-1}));
                        }
                    }
                    if (traceFlight) inputEnd = Clock::now();
                    if(tape.active())lightOffset+=actions.hours;
                    scene.effects.vaporWeather(gpu.weather,gpu.cloudBase,gpu.cloudTop,gpu.cloudCover);
                    if(scene.competitionActive() && !match.attempted && !utility && !paused && !tape.active() && dt>0)try{
                        if(match.begin(tape,input::profile().parent_path()/L"Competitions",scene,
                            scene.hours+chrono::duration<double>(now-start).count()/3600,world.waterTime)){
                            tape.create(h,true,true);
                            SetWindowTextW(tape.window,match.file.filename().c_str());
                            ShowWindow(tape.window,SW_SHOWNOACTIVATE);
                        }
                    }catch(const exception &e){match.attempted=true;tapeError(e);}
                    scene.update(actions, dt, world, camera, vr, mouseX, mouseY,tape.active(),paused);
                    if(tape.saving() && dt>0)try{
                        double hour=scene.hours+chrono::duration<double>(now-start).count()/3600;
                        if(match.automatic){
                            if(match.sample(tape,scene,hour,world.waterTime))closeTape();
                        }else{
                            tape.frame.capture(scene,tape.frame.time+min(dt,.1),hour,world.waterTime);
                            tape.append();
                        }
                    }catch(const exception &e){tapeError(e);}
                    if (traceFlight) { physicsEnd = Clock::now(); advanced = true; }
                    if(!paused && vr && aimTarget && aimTarget->panelPulse){
                        xr->controls.pulse(xr->session);aimTarget->panelPulse=false;
                    }
                }
                else
                {
                    if(!paused && foreground && (GetAsyncKeyState(VK_CONTROL)&0x8000)){
                        if(atlas.id<0)for(int j=0;j<3;j++)if(GetAsyncKeyState(VK_F9+j)&0x8000)
                            flight.start(camera,world,Body(j),chrono::duration<double>(now-start).count(),vr);
                    }
                    if(atlas.id>=0){if(!paused)atlas.update(gpu,float(min(dt,.05)),mouseX,mouseY);}
                    else if(!flight.active){
                        camera.yaw += mouseX + dt * (actions.axis("ActorTurnRight", "ActorTurnLeft") + actions.hatX);
                        camera.pitch = clamp(camera.pitch - mouseY +
                                                 dt * (actions.axis("ActorLookUp", "ActorLookDown") + actions.hatY),
                                             -1.57, 1.57);
                        if(!paused)camera.hour += actions.hours;
                        camera.viewZoom =
                            pilot::opticalZoom(camera.viewZoom, dt * actions.axis("ViewZoomIn", "ViewZoomOut"));
                        if (actions.has("ViewNormal"))
                            camera.viewZoom = 1;
                        if(!paused)camera.move(min(dt, .05), vr, world);
                    }
                }
            }
            if (playing)
            {
                if (traceFlight && !advanced) inputEnd = physicsEnd = Clock::now();
                scene.draw(camera, gpu, world, vr);
                if (traceFlight) drawEnd = Clock::now();
                drive = scene.occupied < 0 ? nullptr : scene.units[scene.occupied].sim;
            }
            input::wheel = 0;
        }

        if(!paused)sessionSeconds=chrono::duration<double>(now-start).count();
        float t = float(sessionSeconds);
        if (mode == "--smoke")
        {
            if (t > 12)
                break;
            camera.alt = 3000 + 14500000 * pow(sin(t * 3.14159265 / 12), 4);
            camera.pitch = -.21 - 1.36 * min(1., (camera.alt - 3000) / 200000);
            camera.lon = wrap(-111.977 + 30 * t);
        }
        if (route)
        {
            // Five seconds at the airport, then five minutes of continuous flight.
            double u = max(0., double(t) - 5);
            if (u >= 300)
                break;
            double phase = clamp((u - 65) / 185, 0., 1.);
            double flight = pow(sin(phase * 3.14159265359), 4);
            camera.lon = wrap(-111.977 + .34 * sin(u * .065) + 360 * (phase - sin(phase * 6.2831853) / 6.2831853));
            camera.lat = 40.788 + .11 * sin(.09 * u) + 49 * flight;
            camera.alt = 1320 + 2900 * pow(sin(.032 * u), 2) + 14500000 * flight;
            camera.pitch = -.15 - 1.36 * min(1., flight * 40);
            camera.yaw = 1.52 + .65 * sin(u * .45) + 1.2 * sin(u * .18);
            camera.hour = 19.5 + 7.5 * sin(u * .029);
        }
        if(!paused && !tape.active() && playing && drive && drive->model.raceta && !scene.transferReady() && drive->requestedBody>=0){
            drive->requestedBody=-1;
            drive->announce(drive->cargo.installed&&!drive->cargo.secured?"SECURE CARGO BAY":"TRANSFER NEEDS SINGLE SHIP");
        }
        if(!paused && !tape.active() && playing && drive && drive->model.raceta && scene.transferReady()){
            auto &ship=*drive;
            if(!flight.active && ship.origin.alt>=100000 && !ship.walking && ship.rig->view<4){
                int dest=ship.requestedBody;
                if(dest>=0&&dest<worldCount){
                    flight.start(ship.origin,world,Body(dest),t,vr,
                        ship.siteBody==dest?ship.model.spec.rating/ship.vehicle.body.mass:0,ship.siteLon,ship.siteLat);
                    ship.transfer=flight.active;
                    if(!ship.transfer)ship.announce("TRANSFER / CHECK ROUTE CLEARANCE");
                    if(ship.transfer){
                        scene.transferBearing=ship.heading;
                        ship.targetBody=int(flight.destination);
                        ship.departureBody=int(flight.source);
                        ship.routeBends=int(flight.planned.bends.size());
                        auto at=flight.systemAt(ship.origin,t+flight.duration);
                        auto ray=(at.center[dest]-at.center[ship.departureBody]).unit();
                        auto normal=flight.departure.cross(ray).unit();
                        ship.arrivalInclination=acos(clamp(normal.dot(at.axes[dest].z),-1.,1.))/rad;
                        ship.dayCapture=ray.dot(at.center[dest])>=0;
                        ship.disarm();
                    }
                }
            }
            ship.requestedBody=-1;
            if(ship.transfer){
                flight.step(ship.origin,world,gpu,t,min(dt,.05),vr,&ship.vehicle.body.attitude);
                ship.origin.flightAxes={};
                ship.transferFraction=flight.active?flight.elapsed/flight.duration:0;
                ship.transferSeconds=max(0.,flight.duration-flight.elapsed);
                ship.transfer=flight.active;
                if(!ship.transfer)ship.pages[ship.focusPanel]=3;
                ship.clearanceM=ship.origin.alt-world.ground(ship.origin.lon,ship.origin.lat)-3.9;
                ship.vehicle.body.velocity=ship.transfer?dyn::V{}:flight.shipTangent*(flight.targeted?nav::entrySpeed(world.body):nav::circular(int(world.body)));
                ship.lever=0;
                ship.clearAxes();ship.setAssist();ship.vehicle.body.L={};
                ship.circularize=true;
                ship.hover=false;
                if(!ship.transfer&&flight.targeted)ship.arriveSite();
                ship.vehicle.spool=ship.transfer && flight.elapsed>=5 && flight.elapsed<20.5?1.:0.;
                ship.vehicle.thrust=ship.vehicle.spool*ship.model.spec.rating;
                ship.liftOutput=ship.wash=ship.rcsLoad=0;ship.recovering=false;
                for(auto &jet:ship.liftJets)jet={};
                scene.draw(camera,gpu,world,vr);
            }
        }else if(!paused && flight.active)flight.step(camera,world,gpu,t,min(dt,.05),vr);
        if(!paused && !tape.active())scene.followCargo();
        if(!utility){
            gpu.weatherEpoch=camera.hour;
            gpu.surfaceClockOffset=camera.hour-surfaceStart+config.editor.meltOffset;
        }
        if(!utility)weatherReport.update(h,std::exchange(weatherReportRequested,false),config,camera,world);
        audio.output.vr.store(vr);
        audio.update(scene,camera,dt,!paused && playing && (!tape.active() || tape.rate>0) && (vr || GetForegroundWindow()==h));
        if (!utility) broadcast.publish(scene, camera.hour + t / 3600.);
        auto updateEnd=(trace || perf)?Clock::now():Clock::time_point{};
        if(trace)trace->updateEnd=updateEnd;
        if(atlas.id>=0)camera.alt=1e9;
        else if(!(playing&&drive&&drive->model.raceta&&world.body==Body::Titan&&drive->transfer))
            flight.stream(camera,world,gpu);
        auto streamEnd=(trace || perf)?Clock::now():Clock::time_point{};
        if(trace)trace->streamEnd=streamEnd;
        if(world.body!=Body::Earth&&!outerWorld(world.body))
        {
            if(!playing)gpu.beginObjects();
            sites[int(world.body)].draw(gpu,world,camera,scene.hub);
        }
        auto simulationView=[&](float aspect,bool headset){
            auto f=atlas.frame(camera,world,aspect,t,headset);
            const auto &p=config.editor;
            if(p.active){
                Body body=f.surfaceBody>=0 ? Body(f.surfaceBody) : world.body;
                if(body==Body::Titan && f.solar[17].w==43 && !p.fog)f.solar[13].w=-1;
                if(body==Body::Venus && f.solar[11].x==0){
                    f.solar[10].x=p.clouds?0.f:1.f;
                    f.solar[10].y=p.fog?0.f:1.f;
                    if(!p.clouds && !p.fog)f.solar[11].x=6;
                }
            }
            return f;
        };
        uint64_t gaps=0;
        bool perfSubmitted=!vr;
        if (vr)
        {
            if (vrTest && t >= 15)
                break;
            gpuMS = 0;
            auto previous = xr->submitted;
            auto priorMissed=xr->missed;
            xr->waitFrameMS=0;
            auto disableMirror = [&](const std::exception &e) {
                cerr << "Disabling VR mirror for this session: " << e.what() << endl;
                display.reset();
                xr->mirrorSupported = false;
            };
            ID3D12Resource *mirror = nullptr;
            if ((!utility || vrTest) && xr->mirrorSupported)
            {
                try
                {
                    if (!display) display = make_unique<VRMirror>();
                    auto &eye = xr->sizes[0];
                    mirror = display->prepare(gpu, h, eye.recommendedImageRectWidth, eye.recommendedImageRectHeight);
                }
                catch (const std::exception &e) { disableMirror(e); }
            }
            bool connected = false;
            try
            {
                connected = xr->draw(gpu, simulationView(1,true), gpuMS, mirror,paused?resume::eyeHint:nullptr);
            }
            catch (const XRFailure &e)
            {
                if (vrTest) throw;
                cerr << "Returning to desktop: " << e.what() << endl;
            }
            if (!connected)
            {
                if (vrTest) break;
                desktop();
                wantVR = false;
                if (trace) trace->end(0);
                continue;
            }
            gaps=xr->missed-priorMissed;
            perfSubmitted=xr->submitted!=previous;
            if (xr->submitted != previous)
            {
                hold.presented=true;
                ++stereoFrames;
                stereoMS += gpuMS;
                if (mirror)
                {
                    auto mark = Clock::now();
                    try { display->present(); }
                    catch (const std::exception &e) { disableMirror(e); }
                    presentMS = simperf::ms(mark, Clock::now());
                }
            }
            if (vrTest)
                xrLog << t << ',' << dt * 1000 << ',' << gpuMS << ',' << xr->period << ',' << (xr->submitted - previous)
                      << '\n';
        }
        else
        {
            if (!prepareWindow(paced))
            {
                Sleep(50);
                continue;
            }
            Resource back;
            DX(swap->GetBuffer(swap->GetCurrentBackBufferIndex(), IID_PPV_ARGS(&back)));
            if(paused)resume::desktopHint(gpu,float(width),float(height));
            gpuMS = gpu.render(back.Get(), simulationView(float(width)/height,false));
            // Back-buffer availability can stall the fence inside render(). Use
            // CPU preparation plus timestamped GPU work to exclude that wait.
            workMS += chrono::duration<double, milli>(gpu.drawReady - frameStart).count() - pacingMS + gpuMS;
            auto presentStart=(trace || perf)?Clock::now():Clock::time_point{};
            DX(swap->Present(1, 0));
            hold.presented=true;
            pacing.presented();
            if(trace || perf)presentMS=simperf::ms(presentStart,Clock::now());
            frameMS += chrono::duration<double, milli>(Clock::now() - frameStart).count();
        }
        if(paused)gpu.hud.clear();
        if(perf) {
            auto end=Clock::now();
            auto &weather=config.weather.dynamic;
            perf->record({simperf::ms(perfStart,end)/1000.,simperf::ms(frameStart,end),gpuMS,vr?xr->period:0.,
                simperf::ms(frameStart,updateEnd)-pacingMS,simperf::ms(updateEnd,streamEnd),
                vr?xr->waitFrameMS:pacingMS,presentMS,camera.lat,camera.lon,camera.alt,
                double(weather.precipitation),double(gpu.cloudCover),gaps,
                int(vr?xr->sizes[0].recommendedImageRectWidth:width),int(vr?xr->sizes[0].recommendedImageRectHeight:height),
                int(world.body),int(gpu.clouds),int(gpu.weather.lightingQuality),int(gpu.weather.thermal.mode),
                int(gpu.weather.ground.history.count),vr,perfSubmitted,paused,bool(weather.enabled),bool(weather.autoSurface)});
        }
        if(trace)trace->end(presentMS,pacingMS);
        if(traceFlight)trace->desktopFrame(swap.Get(),dt,pacingMS,now,inputEnd,physicsEnd,drawEnd,advanced);
        gpu.stars.update(gpuMS,vr?xr->period:1000./120,dt);
        gpu.updateSurfaceBudget(dt);
        if (log.is_open())
            log << t << ',' << dt * 1000 << ',' << gpuMS << ',' << width << ',' << height << '\n';
        frames++;
        double elapsed = chrono::duration<double>(now - report).count();
        if (elapsed > .4)
        {
            char title[256], load[48]{};
            if (!vr && frameMS > 0)
                sprintf_s(load, "   |   Frame load %.1f%%", 100.0 * workMS / frameMS);
            auto utc = Astronomy_UtcFromTime(Astronomy_AddDays(Astronomy_MakeTime(2026, 6, 21, 0, 0, 0),
                                                               camera.hour / 24 + t / 86400. + .000001 / 86400));
            sprintf_s(title,
                      "Sim2027   |   %s   |   %04d-%02d-%02d %02d:%02d UTC   |   %.5f, %.5f   |   %.0f m   |   %.1fx   "
                      "|   %.0f fps%s   |   GPU %.2f ms",
                      bodyNames[int(world.body)], utc.year, utc.month, utc.day, utc.hour, utc.minute, camera.lat,
                      camera.lon, camera.alt, playing&&drive&&drive->model.raceta&&drive->flyingSite?double(drive->entryRate()):camera.speed, frames / elapsed, load, gpuMS);
            if (vr)
            {
                double average = stereoFrames ? stereoMS / stereoFrames : 0;
                sprintf_s(title, "Sim2027  |  VR %.0f / %.0f fps  |  GPU %.2f ms (%.0f%%)  |  Missed %llu%s  |  %s",
                          stereoFrames / elapsed, xr->period > 0 ? 1000 / xr->period : 0,
                          average, xr->period > 0 ? 100 * average / xr->period : 0,
                          xr->missed, xr->mirrorSupported ? "" : "  |  Mirror unavailable", bodyNames[int(world.body)]);
                stereoFrames = 0;
                stereoMS = 0;
            }
            if (opening.valid() && wantVR)
                strcat_s(title, "  |  Connecting VR (Ctrl+Tab to cancel)");
            if (mode == "--smoke")
                cout << title << endl;
            if(paused)
                SetWindowTextA(h,opening.valid() && wantVR?"Sim2027   |   Paused   |   Connecting VR":
                               "Sim2027   |   Paused   |   Enter to resume   |   Ctrl+Tab to switch VR   |   Esc to exit");
            else if (drive)
            {
                auto &v = drive->vehicle;
                char status[192];
                if(drive->rig&&!drive->rig->heli.hubs.empty()){
                    auto &h=drive->rig->heli;
                    string state = h.running ? (h.command >= .9 ? "GOV" : "Manual") :
                        drive->lever > h.startLimit ? "Lower collective to 5% or less" :
                        h.starter ? "Cranking" : string("Cold - hold ") + h.startKey + " to start";
                    sprintf_s(status," | %.32s  %.0f kt  Collective %.0f%%  Engine %.0f RPM  Rotor %.0f RPM  %s",
                        drive->type.c_str(),v.body.velocity.length()*3600/1852,drive->lever*100,h.rpm,h.rpm*h.hubs.front().ratio,
                        state.c_str());
                }
                else if(drive->model.raceta){
                    const char *state=drive->walking?"CABIN":drive->flightMode();
                    sprintf_s(status," | Raceta  %s  %.1f m/s  AGL %.1f m   Drive %.0f%%   %s",
                        state,v.body.velocity.length(),drive->clearanceM,drive->lever*100,
                        drive->lockLabel());
                }
                else if(drive->isDeck()){
                    sprintf_s(status," | %.32s  %.1f kt  Shaft %.0f RPM  Power %.0f%%  Elevators 1-4",
                        drive->type.c_str(),v.body.velocity.length()*3600/1852,v.rpm,drive->lever*100);
                }
                else if (drive->rig && drive->rig->car.active())
                {
                    auto &car = drive->rig->car;
                    string gear = v.gear < 0 ? "R" : v.gear == 0 ? "N" : to_string(v.gear);
                    sprintf_s(status, " | %.32s  %.0f km/h  Gear %s  %.0f RPM  %.64s  Gas %.0f%%  Pedal brake %.0f%%",
                              drive->type.c_str(), v.body.velocity.length() * 3.6, gear.c_str(), v.rpm,
                              car.dashboardStatus(drive->rig->parking).c_str(), drive->lever * 100,
                              max(drive->u.leftToe, drive->u.brake) * 100);
                }
                else if (drive->rig)
                {
                    auto &rig = *drive->rig;
                    string station;
                    if(drive->rail>=0)station=" "+drive->host->rig->rails[drive->rail].name+(drive->shooting?" launching":" connected");
                    else if(drive->wire>=0)station=" arrested";
                    else if(rig.amount("Hook")>.99)station=" hook down";
                    else if(rig.amount("LaunchHook")>.99)station=" bar down";
                    double gear = rig.amount(rig.gearName);
                    sprintf_s(status,
                              " | %.32s  %.0f kt  %.0f%%  %.0f lb fuel  %.0f RPM  Gear %s  Flaps %.0f%%  Brakes L "
                              "%.0f%% R %.0f%%",
                              (drive->type+station+(rig.parking?" PARK":"")).c_str(), v.body.velocity.length() * 3600 / 1852, drive->lever * 100,
                              v.fuel / .45359237, v.rpm,
                              gear == 0   ? "down"
                              : gear == 1 ? "up"
                                          : "moving",
                              100 * rig.amount("Flaps"), v.spec.wheels.empty()?0.:100*max(0.,v.spec.wheels[0].brake), v.spec.wheels.size()<2?0.:100*max(0.,v.spec.wheels[1].brake));
                }
                else
                    sprintf_s(status, " | %.32s  %.1f m/s  %.0f%%  %.1f kg fuel  %.0f RPM  G%d", drive->type.c_str(),
                              v.body.velocity.length(), drive->lever * 100, v.fuel, v.rpm, v.gear);
                if (v.spec.hull.volume && v.spec.rating==0)
                    sprintf_s(status," | %.32s  %.1f m/s",drive->type.c_str(),v.body.velocity.length());
                string label = string(title) + status;
                if (drive->immersion>0)
                {
                    label+=" | Immersed "+to_string(lround(100*drive->immersion))+"%";
                    if (drive->flooding>0) label+="  Flooded "+to_string(lround(100*drive->flooding))+"%";
                }
                label+=scene.status(world);
                SetWindowText(h, label.c_str());
            }
            else
                if(!vr && atlas.id>=0)SetWindowText(h,(string("Sim2027  |  ")+atlas.targets[atlas.id].name+atlas.clockLabel()+(atlas.estimated?" (estimated)":"")+(atlas.descending?"  |  Descending   End to stop":!atlas.surface&&localWorld(Body(atlas.id+3))?"  |  End to land":"")+(atlas.surface&&atlas.id==13?atlas.titanStatus():atlas.surface&&atlas.id==0?"  |  1 Caloris   2 Prokofiev   3 Discovery   WASD move   E/Q height   L daylight":atlas.id==13?(atlas.infrared?"  |  Cassini infrared   I for haze":"  |  I for Cassini infrared   Arrows orbit   W/S zoom"):atlas.surface?"  |  WASD walk   Arrows look   E/Q altitude   L daylight   +/- time   Home return":atlas.from>=0?"  |  In transit":"  |  PgUp/PgDn destination   Arrows orbit   A/D pan   W/S distance   Q/E lighting   +/- time   R reset")).c_str());
                else SetWindowText(h, (string(title) + (playing ? scene.status(world) : "")).c_str());
            frames = 0;
            workMS = frameMS = 0;
            report = now;
        }
    }
    if(tape.window || liveScene)closeTape();
    if(!utility && !hold.paused && config.playback.empty()){
        try{
            recording::Archive save;
            resume::launch(save,config);
            resume::snapshot(save,world,gpu,camera,scene,flight,atlas,waterControls,sessionSeconds,actor);
            resume::commit(resume::path(),save);
        }catch(const exception &e){
            MessageBoxA(nullptr,e.what(),"Sim2027 - Could not save session",MB_ICONWARNING);
        }
    }
    if (vrTest)
    {
        cout << xr->submitted << " stereo submissions, predicted period " << xr->period << " ms" << endl;
        if (!xr->submitted)
            return 2;
    }
    return 0;
}
