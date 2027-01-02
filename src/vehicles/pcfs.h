#pragma once
#include "src/world/world.h"
#include "src/simulation/rotorcraft/rotorcraft.h"
#include "src/simulation/ground/automobile.h"
#include "src/vehicles/carrier/visibility.h"
#include "src/vehicles/loading/resource.h"
#include <iomanip>
#include <optional>
#include "flight_hold.h"
#include "src/vehicles/instruments/awg9.h"
namespace fleet
{
struct Rig
{
    struct FixedGun {
        V muzzle, direction;
        int rounds, tracer;
        double rate, speed, mass;
        bool cannon=false,rotary=false;
    };
    vector<FixedGun> guns;
    struct Store {
        string name,label;
        V position;
        Q orientation{};
        double mass=0,dragArea=0;
        bool radar=false,attached=true;
        shared_ptr<Rig> model;
    };
    vector<Store> stores;
    static constexpr int foldCount=6;
    static constexpr double foldWidth=.07;
    struct Flex {
        double slope=0,offset=0;
        double height(double y)const{return slope*y+offset;}
    };
    struct DamageProfile {
        double root=0,aft=0,nose=0,nacelleRadius=0;
        bool jet=false,twin=false,bodyOnly=false;
        struct Mount {V hub;int engine=-1;};
        array<Mount,2> mounts{};
        // Stable component keys in wing, tail, center and engine order.
        vector<string> ids;
        struct Surface {
            string id;
            enum Role { Aileron, Elevator, Rudder, Flap, Door, Wing } role=Aileron;
            int section=-1,node=-1,panel=-1,cap=-1;
            int folds=-1,aileron=-1;
            int sweepNode=-1,spoiler=-1;
            vector<pair<int,int>> members; // outboard mesh, animated source
            bool sharedPanel=false;
            bool owns(int i)const{
                if(i==node||(folds>=0&&i>=folds&&i<folds+foldCount))return true;
                for(auto &m:members)if(m.first==i)return true;
                return false;
            }
            double fraction=0;
            bool vertical=false;
            bool removesPanel()const{return panel>=0&&!sharedPanel&&role!=Flap&&role!=Wing;}
            V center;
            double mass=0,span=0,chord=0;
        };
        vector<Surface> surfaces;
    } damageProfile;
    unsigned partitionNodes=0;
    Helicopter heli;
    Automobile car;
    size_t rotorMotor=0;
    bool hasJets=false;
    struct ApproachReceiver {
        // The airport catalog is immutable for the life of a session.
        const airfield::Strip *strip=nullptr;
        bool reverse=false;
        double mhz=0, rangeNm=0, course=0;
        double distance=0, bearing=0, deviation=0, glide=0;
        void sample(const Camera &origin);
    };
    optional<ApproachReceiver> approach;
    double oxygenLitres=0, oxygenLitresPerHour=0;
    optional<Awg9> radar;
    bool combinedAirspeed=false, attitudeScreen=false, headingScreen=false;
    double attitudePeriod=.015,headingPeriod=.1,headingAspect=.9;
    double bodySpan=0;
    struct Pose
    {
        V offset;
        Q q;
        V apply(V p) const
        {
            return offset + q.rotate(p);
        }
    };
    struct Node
    {
        string name;
        int parent, mesh = 0;
        size_t faces = 0, vertices = 0;
        V pivot, axis[3];
        Q rotation;
        V shift, uv;
        double stretch[3]{};
        bool stretchAxis[3]{};
        int coverLevels=0;
        bool scaled = false;
        bool hidden = false;
        Pose pose;
        int suspensionWheel = -1;
        int motionSource=-1;
        Flex flex;
        double bend=0; // Local vertical shear per metre aft of the hinge.
        bool separated=false;
    };
    struct Section
    {
        string name, behavior, target;
        enum class Visibility { GreaterThan, GreaterOrEqual, LessThan, LessOrEqual, EqualTo,
            NotEqualTo, RangeInnerIncl, RangeInnerExcl, RangeOuterIncl, RangeOuterExcl };
        Visibility visibility=Visibility::GreaterThan;
        double visibilityLow=0,visibilityHigh=1;
        void setVisibility(string_view rule){
            if(behavior!="Visibility" || rule.empty())return;
            constexpr string_view names[]={"GreaterThan","GreaterOrEqual","LessThan","LessOrEqual",
                "EqualTo","NotEqualTo","RangeInnerIncl","RangeInnerExcl","RangeOuterIncl","RangeOuterExcl"};
            auto it=find(begin(names),end(names),rule);
            if(it==end(names))throw runtime_error("Invalid VisibilityFilter in "+name);
            visibility=Visibility(it-begin(names));
        }
        bool visible(double value) const {
            switch(visibility){
            case Visibility::GreaterThan:return value>threshold;
            case Visibility::GreaterOrEqual:return value>=threshold;
            case Visibility::LessThan:return value<threshold;
            case Visibility::LessOrEqual:return value<=threshold;
            case Visibility::EqualTo:return value==threshold;
            case Visibility::NotEqualTo:return value!=threshold;
            case Visibility::RangeInnerIncl:return value>=visibilityLow && value<=visibilityHigh;
            case Visibility::RangeInnerExcl:return value>visibilityLow && value<visibilityHigh;
            case Visibility::RangeOuterIncl:return value<=visibilityLow || value>=visibilityHigh;
            case Visibility::RangeOuterExcl:return value<visibilityLow || value>visibilityHigh;
            }
            return false;
        }
        int axis, steps, index;
        string item;
        double visualScale = 1,travel=1;
        struct VisualMap
        {
            bool logarithmic = false;
            vector<pair<double, double>> points;
            double evaluate(double x) const
            {
                if (points.empty() || isnan(x))
                    return 0;
                if (x < points.front().first)
                    return points.front().second;
                if (x >= points.back().first)
                    return points.back().second;
                auto next = upper_bound(points.begin(), points.end(), x,
                                        [](double v, const auto &point) { return v < point.first; });
                auto [a, lo] = *prev(next);
                auto [b, hi] = *next;
                double t = logarithmic ? log(x / a) / log(b / a) : (x - a) / (b - a);
                return std::lerp(lo, hi, t);
            }
        };
        std::optional<VisualMap> visualMap;
        enum class SurfaceRole
        {
            Other,
            Aileron,
            Elevator,
            Rudder,
            Flap,
            Airbrake
        };
        SurfaceRole surface = SurfaceRole::Other;
        int side = 1;
        bool squared,range=false,active=true; double from=0,to=0;
        double speedScale, inertia, damping, quantize, percent, current = 0, velocity = 0;
        double gain, low, high, pre, scale, offset, exponent, threshold, mult, bias, input = 0, value = 0;
        vector<int> nodes;
    };
    struct Link
    {
        int section;
        double scale;
        bool relative;
    };
    struct Group
    {
        string name, source, units;
        int index;
        vector<Link> links;
        double vsiLimit=0;
        bool pairedDial=false;
        double exponent = 1;
    };
    struct Actuator
    {
        string name;
        double value, rate, target;
        vector<int> opened, closed, stepped;
        string onOpen="ActuatorToggleTrigger",onClose="ActuatorToggleTrigger",onStep;
        void command(string_view event){
            if(event=="ActuatorOpenTrigger")target=open;
            else if(event=="ActuatorCloseTrigger")target=shut;
            else if(event=="ActuatorToggleTrigger")target=target==open?shut:open;
            else if(event=="ActuatorNextTrigger"){
                auto i=upper_bound(steps.begin(),steps.end(),target);
                target=i==steps.end()?open:*i;
            }else if(event=="ActuatorPreviousTrigger"){
                auto i=lower_bound(steps.begin(),steps.end(),target);
                target=i==steps.begin()?shut:*prev(i);
            }
        }
        vector<double> steps;
        double shut = 0, open = 1;
    };
    // Raceta's flight computer supplies normalized commands to the authored mechanisms.
    struct CruiserMotion {
        enum Channel { Inner, Rear, Extension, Bays, Mains, Nose, Count };
        struct Link { size_t node; int channel,axis; bool rotate; double gain; };
        vector<Link> links;
        double rate[Count]={.4,.2,.2,1,1,1};
        double seconds=12,cabin=101.3,lightScale=1.5;
        bool lightsOn=false; V lightColor{1,.87,.72};
    } cruiserMotion;
    struct Batch
    {
        int mesh, node;
        bool glass;
        UINT first, count;
        double range;
        bool combiner=false;
        double minRange = -1; // Negative includes the origin. Rebuilt from XML after cache load.
        bool inRange(double distance, double zoom) const
        {
            return distance <= range * zoom && (minRange < 0 || distance > minRange * zoom);
        }
    };
    struct FlightComputer {
        bool installed=false, active=false;
        double autoTrim=0, previousSpeed=0, curvatureG=0;
        double loadBias=0, pitchStick=0, rollGain=2.5, pitchRate=.48, negativeRate=.42, rollRate=4, slew=14, alphaLimit=26;
        V demand{}, servo{}, trim{};
        int page[2]={0,1}, range=20;
        V waypointBody{};
        double bearing=0;
        int waypointIndex=0;
        float brightness[2]={.85f,.85f};

    } flcs;
    struct OpticalDisplay {
        enum Style { Off, Legacy, Digital, Gyro } style=Off;
        string surface;
        bool material=false;
        double spanFt=35, rangeYd=300, muzzleMps=850;
        // Future weapon computer output in body coordinates, independent of camera pose.
        optional<V> cue;
    } optic;
    using Curve=vector<pair<double,double>>;
    struct DeckFace { int node; V a,b,c; };
    struct Rail { string name; V start; double angle,length; string shield; };
    vector<DeckFace> deckFaces;
    // One placement frame per vehicle. All distances in metres, headings clockwise from forward.
    struct Station {
        string id,name,catapult;
        V point{};
        double heading=0;
    };
    struct Level {
        string id,name,actuator;
        vector<int> surfaces;
        vector<Station> stations;
        V low{1e12,1e12,1e12},high{-1e12,-1e12,-1e12};
        bool owns(int node)const{return find(surfaces.begin(),surfaces.end(),node)!=surfaces.end();}
        const Station *station(const string &key)const{
            for(auto &s:stations)if(s.id==key)return &s;
            return nullptr;
        }
    };
    vector<Level> levels;
    int isolatedLevel=-1; // Editor-only cutaway. Never serialized.
    const Level *level(const string &key)const{
        for(auto &l:levels)if(l.id==key)return &l;
        return nullptr;
    }
    // Resolve a vertical ray against the authored triangles in bind space.
    optional<double> floorAt(const Level &level,double forward,double port)const{
        optional<double> best;
        for(auto &f:deckFaces)if(level.owns(f.node)){
            V u=f.b-f.a,v=f.c-f.a,d=V{forward,port,0}-f.a;
            auto n=u.cross(v);
            if(abs(n.z)<1e-8 || abs(n.z)<.5*n.length())continue;
            double a=d.cross(v).z/n.z,b=u.cross(d).z/n.z;
            if(min({a,b,1-a-b})< -1e-6)continue;
            double z=f.a.z+a*u.z+b*v.z;
            if(!best || z>*best)best=z;
        }
        return best;
    }
    struct WalkBarrier {
        V center,half,along,across;
        V local(V p) const { V d=p-center;return {d.dot(along),d.dot(across),d.z}; }
    };
    vector<WalkBarrier> walkBarriers;
    struct ShipLamp { V at,rgb; double size,azimuth,halfSector; bool flight=false; };
    vector<ShipLamp> shipLamps;
    struct CargoMount {
        int node=-1;
        double kg=0;
        bool detached=false,only=false;
        fs::path carrier;
        Pose pose{};
    } mountPod;
    struct RoverBay {
        string payload;
        int mesh=-1;
        array<int,7> nodes{};
        double netMass=0;
    } bay;
    struct ShipLamps {
        enum Circuit { Nav, Beacon, Strobe, Formation, Hull, Landing, Taxi, Corner,
            ForeLeft, ForeRight, AftLeft, AftRight, Ramp, Threshold, Search, Bay,
            Main, Jet0, Jet1, Jet2, Jet3, Roll, Pitch, Yaw, Count };
        static constexpr string_view names[]={"Nav","Beacon","Strobe","Formation","Hull","Landing","Taxi","Corner",
            "ForeLeft","ForeRight","AftLeft","AftRight","Ramp","Threshold","Search","Bay",
            "Main","Jet0","Jet1","Jet2","Jet3","Roll","Pitch","Yaw"};
        double gain[Count]{},clock=0,steer=0,tilt=0;
        V search{1,0,0},status{0,1,0};
        Q aim(V rest) const {
            V axis=rest.cross(search);
            double angle=atan2(axis.length(),rest.dot(search));
            if(axis.length()<1e-8)axis=rest.cross(abs(rest.z)<.9?Z:X);
            return Q::rotation(axis.unit()*angle);
        }
    } cruiserLamps;
    struct AircraftLight {
        enum Role { Position, AntiCollision, Formation, Landing, Taxi, Recognition, Refuel, Flood, Approach };
        Role role;
        V at, end, axis, rgb;
        // Nonzero aperture selects independent glare. Lens axes are local half-extents.
        double aperture=0;
        bool lens=false;
        int coverSlot=-1;
        int emitter=-1;
        double diameter=0;
        V restAxis{};
        V lensU{}, lensV{}, lensN{};
        double size, sector, range, beam, power, period, on, phase;
        double low, high, minSweep, maxSweep;
        int node=-1, section=-1, gear=0, circuit=-1;
        bool strip=false, gearOverride=false;
    };
    struct AircraftLighting {
        vector<AircraftLight> lights;
        bool physical=false;
        int searchIndex=-1;
        vector<int> refuelActuators;
        int gearActuator=-1;
        bool master=true, position=true, antiCollision=true, formation=true, flood=true, refuel=false;
        bool hasLanding=false, hasTaxi=false;
        enum Beam { Automatic, TaxiOnly, LandingOnly, Off } beam=Automatic;
        void cycleBeam(){
            do {
                beam=Beam((int(beam)+1)%4);
            } while ((beam==TaxiOnly && !hasTaxi) || (beam==LandingOnly && !hasLanding));
        }
    } exteriorLights;
    bool lightEnabled(const AircraftLight &light, double speed, bool running) const;
    int drawAircraftLights(GPU &gpu, const Pose &body, double speed);
    bool deckDark=false;
    shared_ptr<vector<XMFLOAT4>> hangarGrid;
    XMFLOAT4 hangarTint{};
    struct LandingLights {
        enum Mode { Normal, Cut, WaveOff, Off, Fault };
        Mode mode=Normal;
        bool installed=false;
        bool stabilized=true;
        V center{},target{},forward{};
        double slope=0,cell=0,eyeHeight=0,sector=0,range=0;
        struct Signal { bool visible; double ball; };
        // Eye relative to this frame's translating ship origin, in local ENU.
        // Always follow the displacement of the actual touchdown point. In
        // stabilized mode the glide angle stays referenced to gravity.
        Signal sample(V eye,Q attitude={}) const {
            V d=attitude.rotate(target)-eye;
            V axis=attitude.rotate(forward);
            V up=stabilized?Z:attitude.rotate(Z);
            axis=axis-up*axis.dot(up);
            if(axis.length()<1e-6)return {};
            axis=axis.unit();
            double along=d.dot(axis);
            double lateral=d.dot(up.cross(axis));
            if(!installed || mode==Off || mode==Fault || along<1 || along>range ||
               abs(lateral)>along*tan(sector)+4)return {};
            double error=atan2(-d.dot(up)-eyeHeight,along)-slope;
            return {true,clamp(error/cell,-2.,2.)};
        }
    } landingLights;
    struct ShipDetail {
        vector<double> thresholds;
        vector<unsigned> masks;
        vector<unsigned char> zones;
        ShipVisibility visibility;
        int tier=-1;
        int choose(double distance){
            if(tier<0)tier=int(upper_bound(thresholds.begin(),thresholds.end(),distance)-thresholds.begin());
            while(tier<int(thresholds.size()) && distance>thresholds[tier]*1.075)++tier;
            while(tier>0 && distance<thresholds[tier-1]*.925)--tier;
            return tier;
        }
    } shipDetail;
    vector<Rail> rails;
    vector<pair<V,V>> cables;
    V launchBar,tailHook;
    struct HookHinge {
        int node=-1;
        V pivot;
        double travel=0,hold=0,damping=0;
        V tip(V deployed,double lift) const {
            return pivot+Q::rotation(Y*lift).rotate(deployed-pivot);
        }
    } hookHinge;
    double launchSpeed=0, submerged=0;
    bool launchCommand=false;
    #include "src/simulation/propulsion/propeller.inl"
    map<string,pair<size_t,size_t>> propGroups;
    struct EngineData
    {
        double dry, extra, mil, idle, maxRPM, rate, abRate, pounds;
        double watts=0,disk=0,rudder=0;
        bool jet=true,configured=false,enabled=true,metered=true,controlled=false;
        Curve mach,altitude;
        double lapse=0,ceiling=0,minDensity=0;
        bool ramDrag=false;
        struct Nozzle{V position,axis; double share,diameter=.9,visualOffset=0;};
        double burner=0,jetHealth=1,propHealth=1;
        vector<Nozzle> outlets;
        double capacity = 0, idlePph = 0;
        double up = 1.4, down = 1.4, idleForce = 0, egtIdle = 0, egtMil = 0, egtAb = 0;
        double egtLag=0, indicatedEgt=-1;
        double throttle = 0, spool = 0, flow = 0, rpm = 0, force = 0;
        PropDrive prop;
        char jetStartKey=0;
        double startSeconds=-1;
        static constexpr double startDuration=25.;
        void requestJetStart(){
            if(jetStartKey && !enabled && startSeconds<0 && (!metered || pounds>0))
                startSeconds=0;
        }
    };
    struct Image
    {
        int width, height, levels;
    };
    using Table = vector<pair<double, double>>;
    vector<Node> nodes;
    struct MovingContact { size_t index; int node; V rest; };
    vector<MovingContact> movingContacts;
    vector<Section> sections;
    vector<Group> groups;
    vector<Actuator> actuators;
    vector<Batch> batches;
    vector<Image> images, normalImages;
    vector<EngineData> engines = vector<EngineData>(2);
    #include "src/vehicles/damage_systems.inl"
    vector<int> parent = vector<int>(3), wheelMesh{3, 3, 3};
    int bodyCount = 3;
    struct View
    {
        string name;
        V eye, vr;
        double pitch;
        int openSide=0; // stereo convention: -1 left, +1 right
    };
    vector<View> views;
    size_t view = 0;
    vector<string> foilNames;
    vector<double> width = vector<double>(3);
    bool centerSteeringOnRetract = false;
    V seat, vrSeat;
    double pitch;
    Table altitude, mach;
    bool ramDrag;
    double lapse, ceiling, minDensity, steering = 0, time = 0, gLoad = 1;
    fs::path folder;
    std::shared_ptr<void> cachePin;
    bool cockpit = false;
    bool wheelRimsOutward = false;
    float exteriorBump = 0;
    XMFLOAT4 paintCoat{}; // face and grazing reflectance, roughness, shader selector
    Rig() = default;
    explicit Rig(fs::path dir) : folder(dir)
    {
        ifstream f(folder / "rig.txt");
        f.exceptions(ios::failbit | ios::badbit);
        auto count = [&]() {
            unsigned n;
            f >> n;
            if (n > 10000)
                throw runtime_error("Rig count");
            return n;
        };
        auto vec = [&](V &v) { f >> v.x >> v.y >> v.z; };
        string version;
        f >> quoted(version);
        if (version != "PCFS1")
            throw runtime_error("Unsupported rig");
        images.resize(count());
        if (images.size() > 32)
            throw runtime_error("Too many textures");
        for (auto &i : images)
        {
            f >> i.width >> i.height >> i.levels;
            if (i.width < 1 || i.height < 1 || i.levels < 1 || i.levels > 10)
                throw runtime_error("Texture dimensions");
        }
        nodes.resize(count());
        for (auto &n : nodes)
        {
            f >> quoted(n.name) >> n.parent;
            vec(n.pivot);
            for (auto &axis : n.axis)
                vec(axis);
            if (n.parent < -1 || n.parent >= int(&n - nodes.data()))
                throw runtime_error("Non-topological bind hierarchy");
        }
        batches.resize(count());
        auto vertices = fs::file_size(folder / "geometry.bin") / 48;
        for (auto &d : batches)
        {
            f >> d.mesh >> d.node >> d.glass >> d.first >> d.count >> d.range;
            if (uint64_t(d.first) + d.count > vertices || d.count % 3)
                throw runtime_error("Invalid batch");
        }
        sections.resize(count());
        for (auto &s : sections)
        {
            string filter;
            f >> quoted(s.name) >> quoted(s.behavior) >> s.axis >> s.gain >> s.low >> s.high >> s.pre >> s.scale >>
                s.offset >> s.exponent >> s.squared >> s.steps >> s.speedScale >> s.inertia >> s.damping >>
                s.quantize >> s.percent >> quoted(filter) >> s.threshold >> quoted(s.target) >> s.index >> s.mult >>
                s.bias;
            s.setVisibility(filter);
            if (s.axis < 0 || s.axis >= 3 || s.scale == 0 || s.low > s.high)
                throw runtime_error("Invalid section " + s.name);
            // Precompiled PCFS1 files share the original fixed surface table.
            if (s.target == "Airfoil")
            {
                using Role = Section::SurfaceRole;
                constexpr Role roles[] = {Role::Flap,     Role::Flap,     Role::Other,  Role::Aileron, Role::Aileron,
                                          Role::Elevator, Role::Elevator, Role::Rudder, Role::Rudder,  Role::Airbrake};
                if (unsigned(s.index) < size(roles))
                    s.surface = roles[s.index];
                s.side = s.index == 4 || s.index == 6 ? -1 : 1;
            }
            s.nodes.resize(count());
            for (int &i : s.nodes)
                f >> i;
        }
        groups.resize(count());
        for (auto &g : groups)
        {
            f >> quoted(g.name) >> quoted(g.source) >> g.index;
            g.links.resize(count());
            for (auto &l : g.links)
                f >> l.section >> l.scale >> l.relative;
        }
        actuators.resize(count());
        for (auto &a : actuators)
        {
            f >> quoted(a.name) >> a.value >> a.rate;
            a.target = a.value;
            for (auto v : {&a.opened, &a.closed})
            {
                v->resize(count());
                for (int &i : *v)
                    f >> i;
            }
        }
        for (int i = 0; i < 3; i++)
            f >> parent[i] >> width[i];
        vec(seat);
        vec(vrSeat);
        f >> pitch;
        for (auto &e : engines)
            f >> e.dry >> e.extra >> e.mil >> e.idle >> e.maxRPM >> e.rate >> e.abRate >> e.pounds;
        f >> ceiling >> minDensity >> lapse >> ramDrag;
        for (auto v : {&altitude, &mach})
        {
            v->resize(count());
            if (v->empty())
                throw runtime_error("Empty thrust curve");
            for (auto &p : *v)
                f >> p.first >> p.second;
        }
    }
    GPU::MeshResources &upload(GPU &gpu);
    Actuator &act(string_view name)
    {
        for (auto &a : actuators)
            if (a.name == name)
                return a;
        throw runtime_error("Unknown actuator " + string(name));
    }
    double radarFeet = 0;
    int flapSection = -1, flapActuator = -1;
    double scheduledSweep(double mach,double flap) const
    {
        if (sweepRate<=0) return 0;
        double target=1.5*clamp((mach-.44)/.18,0.,1.)+46.5*clamp((mach-.62)/.33,0.,1.);
        return flap>sweepThreshold ? min(target,max(0.,sweepLimit-20)) : target;
    }
    double sweep = 0, sweepRate = 0, sweepThreshold = .05, sweepLimit = 20;
    string gearName = "Gear Struts";
    // Resolve authored targets once. Indices and switch names survive copies
    // of a rig, unlike pointers into another vehicle's mutable state.
    struct Auxiliary {
        int actuator=-1;
        string accessory;
    };
    array<Auxiliary,2> auxiliary{};
    void resolveAuxiliary(const VehicleOptions &options)
    {
        array<Auxiliary,2> resolved{};
        for(size_t i=0;i<resolved.size();++i){
            auto name="Auxiliary"+to_string(i+1);
            auto item=options.inputActions.find(name);
            if(item==options.inputActions.end())continue;
            auto &[fn,target]=item->second;
            if(fn=="ToggleAccessory"){
                if(target.empty() || !car.switches.contains(target))
                    throw runtime_error(name+" references unknown accessory '"+target+"'");
                resolved[i].accessory=target;
            }else if(fn=="ToggleActuator"){
                auto it=find_if(actuators.begin(),actuators.end(),[&](auto &a){return a.name==target;});
                if(target.empty() || it==actuators.end())
                    throw runtime_error(name+" references unknown actuator '"+target+"'");
                resolved[i].actuator=int(it-actuators.begin());
            }
        }
        auxiliary=move(resolved);
    }
    Actuator *findAct(string_view name)
    {
        for (auto &a : actuators)
            if (a.name == name)
                return &a;
        return nullptr;
    }
    double amount(string_view name)
    {
        auto a = findAct(name);
        return a ? clamp(a->value, 0., 1.) : 0;
    }
    void selectView(size_t i)
    {
        if (views.empty())
            return;
        view = i % views.size();
        seat = views[view].eye;
        vrSeat = views[view].vr;
        pitch = views[view].pitch;
    }
    map<string, double> runwayProfile, flightProfile;
    bool parking = false, hasParking = false;
    void refreshCluster(){
        if(auto &c=car.cluster;c.installed && car.active()){
            auto &motor=engines.at(car.motor);
            auto lamps=car.panelLamps(motor.pounds/max(.01,motor.capacity),parking);
            for(size_t j=0;j<lamps.size();++j)
                nodes.at(c.ids[j]).hidden=c.test<=0 && !lamps[j];
        }
    }
    struct Profile{
        optional<FlightHold> hold;
        map<string,double> groups;
        map<int,string> motors;
        map<int,int> gears;
    };
    map<string,Profile> profiles;
    string groundProfile,airProfile;
    void startup(bool parked,string name="",Vehicle *vehicle=nullptr)
    {
        if(name.empty())name=parked?groundProfile:airProfile;
        if(!name.empty()&&!profiles.count(name))throw runtime_error("Unknown startup profile "+name);
        auto &profile = name.empty()?(parked ? runwayProfile : flightProfile):profiles.at(name).groups;
        if(!name.empty()&&vehicle){
            auto &p=profiles.at(name);
            auto setup=[&](WheelDrive &d){
                if(!d.active())return;
                int i=int(d.motor);
                if(p.motors.count(i)){
                    d.running=p.motors.at(i)!="Off";
                    engines.at(i).rpm=d.running?d.idle:0.;
                }
                if(p.gears.count(i))d.shift(&d==&car?vehicle->gear:d.selectedGear,p.gears.at(i));
            };
            setup(car);for(auto &d:car.extra)setup(d);
            for(auto &[i,state]:p.motors){
                engines.at(i).enabled=state!="Off";
                if(engines.at(i).jetStartKey){
                    auto &jet=engines.at(i);
                    jet.startSeconds=-1;
                    if(!jet.enabled)jet.rpm=jet.spool=jet.burner=jet.flow=jet.force=0;
                }
                if(!heli.hubs.empty()&&i==rotorMotor){
                    heli.running=state!="Off";heli.rpm=heli.running?heli.target:0;
                }
            }
        }
        if (!exteriorLights.lights.empty() && !engines.empty())
            exteriorLights.master = any_of(engines.begin(), engines.end(), [](const auto &e){ return e.enabled; });
        for(auto &e:engines)if(!e.prop.disks.empty())e.rpm=e.enabled?(parked?e.idle:e.maxRPM):0;
        if (profile.empty())
        {
            if(!parked&&hasProps&&actuatorCommands.count("G")){
                for(auto &key:actuatorCommands.at("G"))if(auto a=findAct(key))a->value=a->target=a->open;
            }else if (!parked && name.empty())
                retract();
            return;
        }
        for (auto &[name, value] : profile)
        {
            if (name == "ParkBrake")
            {
                parking = parked && value > .5;
                continue;
            }
            auto a = findAct(name);
            for (auto &g : groups)
                if (g.name == name && g.source == "Actuator")
                    a = &actuators.at(g.index);
            if (a)
                a->value = a->target = value;
        }
    }
    void retract()
    {
        for (auto name : {"Gear Struts", "Gear Doors 3", "Nose Gear Doors", "GearLever", "Canopy", "Nose Gear",
                          "Gear Doors", "RearNsGrDoor"})
            if (auto a = findAct(name))
                a->value = a->target = a->target == a->open ? a->shut : a->open;
    }
    void toggle(string_view name)
    {
        if (auto a = findAct(name))
            a->target = a->target == a->open ? a->shut : a->open;
    }
    map<string, vector<string>> actuatorCommands;
    void command(string key, string fallback)
    {
        if (auto it = actuatorCommands.find(key); it != actuatorCommands.end())
        {
            for (auto &name : it->second)
                toggle(name);
        }
        else
            toggle(fallback);
    }
    void flapStep(bool reverse)
    {
        auto a = findAct("Flaps");
        if (!a)
            return;
        auto &steps = a->steps;
        if (steps.empty())
        {
            a->target = clamp(a->target + (reverse ? -.25 : .25), 0., 1.);
            return;
        }
        auto it = lower_bound(steps.begin(), steps.end(), a->target);
        if (reverse)
        {
            if (it != steps.begin())
                a->target = *prev(it);
        }
        else if (auto nextStep = upper_bound(steps.begin(), steps.end(), a->target); nextStep != steps.end())
            a->target = *nextStep;
    }
    void gear()
    {
        if (actuatorCommands.count("G"))
        {
            auto doors = findAct("Gear Doors Main");
            if (!doors || (doors->value == doors->shut && doors->target == doors->shut))
                command("G", gearName);
            return;
        }
        if (!findAct("Gear Doors Main"))
        {
            toggle(gearName);
            toggle("Gear Doors");
            toggle("RearNsGrDoor");
            return;
        }
        if (act("Gear Doors Main").value == 0 && act("Gear Doors Main").target == 0)
        {
            toggle("Gear Doors Main");
            toggle("GearLever");
        }
    }
    void animate(double dt)
    {
        for (auto &a : actuators)
        {
            if (a.value == a.target)
                continue;
            a.value += clamp(a.target - a.value, -a.rate * dt, a.rate * dt);
            if (abs(a.value - a.target) < 1e-9)
            {
                a.value = a.target;
                auto &targets=a.value==a.open?a.opened:a.value==a.shut?a.closed:a.stepped;
                auto &command=a.value==a.open?a.onOpen:a.value==a.shut?a.onClose:a.onStep;
                for(int i:targets) actuators.at(i).command(command);
            }
        }
    }
    static double lookup(const Table &table, double x)
    {
        if (x <= table.front().first)
            return table.front().second;
        for (size_t i = 1; i < table.size(); ++i)
        {
            auto [hi, y] = table[i];
            auto [lo, z] = table[i - 1];
            if (x <= hi)
                return lerp(z, y, (x - lo) / (hi - lo));
        }
        return table.back().second;
    }
    #include "src/simulation/propulsion/prop_power.inl"
    void power(Vehicle &v, const Environment &env, double dt);
    #include "src/simulation/propulsion/prop_trim.inl"
    #include "src/simulation/rotorcraft/hover_trim.inl"
#include "src/vehicles/animation/rig_pose.inl"
    Controls evaluate(Controls input, Vehicle &v, const Camera &origin, const Environment &env, double dt);
    void illuminate(GPU &, const Vehicle &, size_t, double, V);
    void cockpitViews(GPU &gpu, const Vehicle &v, V offset, size_t firstMesh, bool vr, double altitudeM, V wind)
    {
        illuminate(gpu,v,firstMesh,altitudeM,wind);
        auto body=v.body.attitude;
        unsigned mask=0;
        for(int i=0;i<6;++i){
            auto camera=car.cameras.find(i);
            bool fixed=camera!=car.cameras.end();
            if(!fixed&&car.mirror[i].empty())continue;
            if(fixed&&camera->second.gear!=INT_MIN&&camera->second.gear!=v.gear)continue;
            mask|=1u<<i;
            auto &feed=gpu.feeds.views[i];
            feed.mirrorVR=vr && !fixed;
            int side=car.side[i];
            V local=fixed?camera->second.point:car.mirrorCenter[i];
            V eye=body.rotate(local)-offset;
            double heading=fixed?camera->second.yaw:180.-side*22.+car.yaw[i];
            double tilt=fixed?camera->second.pitch:car.pitch[i]-(side?7.:4.);
            Q q = body * Q::rotation(Z * (heading * rad)) * Q::rotation(Y * (-tilt * rad));
            auto pack = [&](V axis, double delta) {
                auto a = q.rotate(axis);
                return XMFLOAT4(float(a.x), float(a.z), float(a.y), float(delta));
            };
            feed.right = pack(Y * -1, eye.x);
            feed.up = pack(Z, eye.z);
            feed.forward = pack(X, eye.y);
            feed.width=fixed?camera->second.width:side?256:384;
            feed.height=fixed?camera->second.height:side?160:128;
            float h=fixed?float(1/max(.1,camera->second.zoom)):float((side?.32:.17)/car.mirrorZoom[i]);
            float w=h*(fixed?float(camera->second.aspect):float(feed.width)/feed.height);
            feed.frustum={-w,w,-h,h};
        }
        if(!mask)return;
        gpu.feeds.enabled=true;
        for(size_t j=firstMesh;j<gpu.meshes.size();j++){
            auto &params=gpu.meshes[j].transform;
            params.x.w=1;params.y.w=float(mask | (int(params.y.w) & ~63));
        }
    }
    void draw(GPU &gpu, Vehicle &v, V offset, bool vr, double magnification = 1, bool showWheels = true, Q localOrientation = {});
};
} // namespace fleet
#include "src/vehicles/loading/native_vehicle.h"
