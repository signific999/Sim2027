#pragma once
#include "src/environment/venus.h"
#include <algorithm>
#include <numeric>
#include <memory>
#include <filesystem>
#include <cmath>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace dyn
{
using std::clamp;
using std::max;
using std::min;
constexpr double step = 1. / 240, pi = 3.141592653589793;
struct V
{
    double x = 0, y = 0, z = 0;
    V operator+(V b) const
    {
        return {x + b.x, y + b.y, z + b.z};
    }
    V operator-(V b) const
    {
        return {x - b.x, y - b.y, z - b.z};
    }
    V operator*(double s) const
    {
        return {x * s, y * s, z * s};
    }
    double dot(V b) const
    {
        return x * b.x + y * b.y + z * b.z;
    }
    V cross(V b) const
    {
        return {y * b.z - z * b.y, z * b.x - x * b.z, x * b.y - y * b.x};
    }
    double length() const
    {
        return sqrt(dot(*this));
    }
    V unit() const
    {
        return *this * (1 / max(1e-12, length()));
    }
};
constexpr V X{1, 0, 0}, Y{0, 1, 0}, Z{0, 0, 1};
struct Q
{
    double w = 1;
    V v;
    static Q rotation(V angle)
    {
        double h = .5 * angle.length();
        return {cos(h), angle * (h < 1e-9 ? .5 : .5 * sin(h) / h)};
    }
    Q inverse() const
    {
        return {w, v * (-1)};
    }
    Q operator*(Q b) const
    {
        Q q{w * b.w - v.dot(b.v), v * b.w + b.v * w + v.cross(b.v)};
        double s = 1 / sqrt(q.w * q.w + q.v.dot(q.v));
        return {q.w * s, q.v * s};
    }
    V rotate(V a) const
    {
        return a + v.cross(a * w + v.cross(a)) * 2;
    }
};
// Right handed SI. Body axes forward, left, up. Momentum is world-relative.
struct Rigid
{
    double mass = 1;
    V inertia{1, 1, 1}, position, velocity, L;
    Q attitude;
    V force, torque;
    V omega(Q q, V momentum) const
    {
        V l = q.inverse().rotate(momentum);
        return q.rotate({l.x / inertia.x, l.y / inertia.y, l.z / inertia.z});
    }
    void apply(V f, V arm = {})
    {
        force = force + f;
        torque = torque + arm.cross(f);
    }
    void integrate(double dt)
    {
        V dv = force * (dt / mass);
        position = position + (velocity + dv * .5) * dt;
        velocity = velocity + dv;
        // Midpoint inverse inertia in world space captures free precession.
        Q mid = Q::rotation(omega(attitude, L) * (.5 * dt)) * attitude;
        attitude = Q::rotation(omega(mid, L + torque * (dt * .5)) * dt) * attitude;
        L = L + torque * dt;
        force = torque = {};
    }
};
inline bool encounter(const Rigid &a, double ra, const Rigid &b, double rb, double dt)
{
    V d = a.position - b.position, v = a.velocity - b.velocity;
    double t = clamp(-d.dot(v) / max(1e-16, v.dot(v)), 0., dt);
    return (d + v * t).length() <= ra + rb;
}
struct Sensor
{
    const Rigid *body;
    double radius;
};
template <class Callback> void sense(const std::vector<Sensor> &objects, double dt, Callback report)
{
    for (size_t i = 0; i < objects.size(); ++i)
        for (size_t j = i + 1; j < objects.size(); ++j)
        {
            auto a = objects[i], b = objects[j];
            if (encounter(*a.body, a.radius, *b.body, b.radius, dt))
                report(i, j);
        }
}
enum class Planet
{
    Earth,
    Moon,
    Mars, Europa, Enceladus, Titan, Mercury, Venus, Io, Airless
};
struct Air
{
    double temperature, pressure, density;
};
inline Air air(Planet planet, double h)
{
    if(planet==Planet::Venus){
        auto a=venus::column(h);
        return {a.kelvin,a.pressure,a.density};
    }
    if(planet==Planet::Io||planet==Planet::Airless)return {};
    if(planet==Planet::Titan){
        double ratio=exp(-clamp(h,-1000.,400000.)/20500.);
        return {93.65,146700*ratio,5.3*ratio};
    }
    if (planet == Planet::Mercury || planet == Planet::Moon || planet==Planet::Europa || planet==Planet::Enceladus)
        return {};
    if (planet == Planet::Mars)
    {
        double t = clamp(215 - .001 * h, 145., 255.), p = 610 * exp(-max(-10000., h) / 10800);
        return {t, p, p / (188.92 * t)};
    }
    h = clamp(h, -1000., 150000.);
    double t = 288.15, p = 101325, z = 0;
    constexpr double R = 287.05287, g = 9.80665;
    constexpr std::pair<double, double> layers[] = {{11000, -.0065}, {20000, 0},      {32000, .001},  {47000, .0028},
                                                    {51000, 0},      {71000, -.0028}, {84852, -.002}, {150000, 0}};
    for (auto [end, lapse] : layers)
    {
        double dz = min(h, end) - z, T = t + dz * lapse;
        p *= lapse == 0 ? exp(-g * dz / (R * t)) : pow(T / t, -g / (R * lapse));
        t = T;
        z = end;
        if (h <= end)
            break;
    }
    if (h >= 150000)
        return {t, 0, 0};
    return {t, p, p / (R * t)};
}
enum class Surface
{
    Pavement,
    Dirt,
    Grass,
    Ice,
    Rock, Regolith
};
inline double friction(Surface s)
{
    constexpr double mu[] = {1.0, .62, .48, .09, .75, .46};
    return mu[int(s)];
}
struct TireSurface {
    float wetness=0,snowCover=0,ice=0,waterMm=0;
    double liquid()const{return wetness*(1.-ice);}
    double depth()const{return waterMm/25.;}
    double rubber()const{return (1.-ice)*(1.-snowCover)*(1.-wetness);}
};
struct Ground
{
    double height = 0;
    V normal = Z;
    Surface material = Surface::Pavement; V velocity{}; double looseSand=0; double tireGrip=1;
    TireSurface tireSurface;
};
struct Environment
{
    Planet planet = Planet::Earth;
    double altitude = 0, gravity = 9.80665;
    V wind;
    double isaOffsetK=0;
    Air atmosphere() const {
        auto a=air(planet,altitude);
        if(isaOffsetK!=0 && a.temperature>0){
            double t=max(1.,a.temperature+isaOffsetK);
            a.density*=a.temperature/t;
            a.temperature=t;
        }
        return a;
    }
};
struct Controls
{
    double throttle = 0, brake = 0, clutch = 0, steer = 0, roll = 0, pitch = 0, yaw = 0, flaps = 0, speedBrake = 0,
           gear = 1, leftToe = 0, rightToe = 0;
};
enum class Kind
{
    Car,
    Wing,
    Rotor,
    Space
};
enum class Engine
{
    Piston,
    Turbojet,
    Turbofan,
    Turbine,
    Rocket
};
struct Wheel
{
    V mount;
    double radius = .32;
    bool driven = false, steers = false;
    double rate = 0, angle = 0, load = 0, compression = 0, spring = 0, damper = 0, brake = -1;
    double rearRatio=0, axleRatio=0;
    bool coordinated=false, parallel=false;
    double axleOffset = 0, motorTorque = 0, maxBrake = 0, rolling = .014;
    Q alignment{};
    double slipSpeed=0,groundSpeed=0;
    double longSlip=0,sideSlip=0; // m/s, positive longitudinal means overspin in either direction
    double lateralN=0, longitudinalN=0, utilization=0, roadAngle=0, absPressure=1;
    double corneringSlope=7, brakeGripLimit=0, taxiCornering=1.35;
    Surface surface=Surface::Pavement;
    TireSurface tireSurface;
    V steeredMount(double radians) const
    {
        if (!steers || !axleOffset)
            return mount;
        return mount + (Q::rotation(Z * radians).rotate(Y) - Y) * axleOffset;
    }
};
#include "src/simulation/aerodynamics/balance.inl"
struct PolarPoint
{
    double alpha, cl, cd, cm;
};
using Polar = std::vector<PolarPoint>;
struct Panel
{
    enum Control { Fixed, Flap, Roll, Pitch, Yaw } control = Fixed;
    V arm, normal, span;
    double area = 0, chord = 0, incidence = 0, aspect = 0;
    double angle = 0, trimScale = 0, flapGain = 0, flapDrag = 0, flapMoment = 0;
    double slatOffset=0, pivot=0, baseSweep=0, slatShift=0, slatLift=0, slatDrag=0, differential=0, flaperon=0;
    bool spoiler=false, brake=false, mirror=false;
    int parent = -1;
    std::shared_ptr<const Polar> polar;
    double attachedSlope=0, attachedOffset=0; // CL per degree, CL at zero
};
struct Wake { V hub, axis; double radius, pressure; };
struct Aero
{
    double drag = .32, zeroLift = .32, liftSlope = 4.9, maxLift = 1.55, induced = .052, rotorEfficiency = .75;
    V authority{.10, .16, .09};
    V damping{.24,.32,.25};
    double pitchStability=.32,yawStability=.15;
    double groundSpan=0;
    double waveStart=0,wavePeak=0,waveEnd=0,peakDrag=1,endDrag=1;
    double liftScale=1,downwash=.65;
    double flapMaxLift=0, incidenceDrag=.85;
    double liftArmY=0; // lateral displacement of aggregate lift in body metres
};
struct RoadDynamics {
    double dirtGrip=1,grassGrip=1,rockGrip=1;
    double terrainGrip(Surface s)const{
        switch(s){
            case Surface::Dirt:return dirtGrip;
            case Surface::Grass:return grassGrip;
            case Surface::Rock:return rockGrip;
            default:return 1.;
        }
    }
    double frontGrip=1,rearGrip=1,longGrip=1,frontSlope=16,rearSlope=18,stiffness=19;
    double loadSensitivity=.10,slide=.84,ackermann=.7,frontBar=0,rearBar=0;
    double frontSpring=1,rearSpring=1,frontDamper=1,rearDamper=1;
    double rollScale=1,pitchScale=1,yawScale=1,brakeScale=1,absSlip=0;
    bool enabled=false;
};
struct TireForces {double longitudinal,lateral,usage;};
// Elliptical combined-slip demand with a smooth peak followed by sliding.
// Velocity floors limit contact stiffness near rest for the 240 Hz integrator.
inline TireForces tireForces(const RoadDynamics &p,bool front,double speed,double slip,double lateral,double load,double nominal,Surface surface){
    if(load<=0)return {};
    double x=slip*min(1.55,p.stiffness/max(.1,abs(speed)));
    double y=-lateral*min(1.35,(front?p.frontSlope:p.rearSlope)/max(.1,abs(speed)));
    double q=hypot(x,y);
    double grip=friction(surface)*p.terrainGrip(surface)*load*pow(clamp(nominal/load,.35,3.),p.loadSensitivity);
    double usage=q<2? q*(1-.25*q):p.slide+(1-p.slide)*exp(-.18*(q-2)*(q-2));
    double scale=grip*usage/max(1.e-9,q);
    return {x*scale*p.longGrip,y*scale*(front?p.frontGrip:p.rearGrip),usage};
}
struct Spec
{
    RoadDynamics road;
    Aero aero;
    std::vector<Panel> panels;
    std::vector<std::pair<std::filesystem::path,std::filesystem::file_time_type>> polarFiles;
    // SI hull envelope in body coordinates. Zero volume selects a floodable approximation.
    struct Hull
    {
        double length=0,beam=0,height=0,bottom=0,volume=0,floodSeconds=0,axialDrag=.52;
        double gm=0,rollRadius=0,rollAdded=0,rollDamping=0;
    } hull;
    bool nativeComponents=false, wings=false;
    Kind kind = Kind::Car;
    Engine engine = Engine::Piston;
    double dry = 1200, fuel = 60, rating = 120000, consumption = 8e-8, area = 2.2, span = 4, gear = 10, bodyRadius = 2;
    V inertia{600, 1700, 1900};
    std::vector<Wheel> wheels;
    struct Contact { V mount; double spring, damping, friction; };
    std::vector<Contact> contacts;
};
struct Vehicle
{
    Spec spec;
    Rigid body;
    V massMoment{}; // First moment relative to the original model datum, kg m.
    bool hubForces = false, manualCar = false;
    double groundClearance=1e9;
    double liftDeficit=0; // read-only observation for cockpit sound
    // Last force evaluation, indexed by sign of lateral body coordinate (-,+).
    // Observations only. Never feed these values back into the solver.
    struct WingLoad { double liftN=0, flap=0; } wingLoad[2];
    double sweepDegrees=0;
    std::vector<Wake> wakes;
    double externalThrust = -1, tailPressure = 0;
    double fuel, spool = 0, rpm = 0, shaft = 0, thrust = 0, ratio = 0;
    int gear = 1;
    explicit Vehicle(Spec s) : spec(s), fuel(s.fuel)
    {
        body.inertia = s.inertia;
        if(s.road.enabled){
            body.inertia.x*=s.road.rollScale;body.inertia.y*=s.road.pitchScale;body.inertia.z*=s.road.yawScale;
        }
        body.mass = s.dry + fuel;
    }
    double impactSpeed=0;
    V impactPoint;
    Sensor sensor() const
    {
        return {&body, spec.bodyRadius};
    }
    double power(const Controls &u, Air a, double dt)
    {
        bool rocket = spec.engine == Engine::Rocket;
        double lag = rocket ? .03 : spec.engine == Engine::Piston ? .18 : 1.4;
        spool += (clamp(u.throttle, 0., 1.) - spool) * (1 - exp(-dt / lag));
        double output = spec.rating * spool * (rocket ? 1 : clamp(a.density / 1.225, 0., 1.25));
        double used = output * spec.consumption * dt;
        if (used > fuel)
            output *= fuel / used;
        fuel = max(0., fuel - used);
        return output;
    }
    double applyForces(const Controls &u, Environment env, double dt=step);
    struct RestContact {
        size_t index;
        V arm,forward,side,ground;
        double limitX,limitY,inertia,brake,rate;
    };
    std::vector<RestContact> resting;
    void solveRestContacts(double dt);
    template <class Terrain> void tick(const Controls &u, Environment env, Terrain terrain, double dt = step)
    {
        if (spec.aero.groundSpan>0)
            groundClearance=max(0.,body.position.z-terrain(body.position).height);
        double drive=applyForces(u,env,dt);
        resting.clear();
        auto &b=body;
        Q q=b.attitude, inv=q.inverse();
        V omega=b.omega(q,b.L);
        const auto &road=spec.road;
        double wb=0,twist[2]{},axleMax=-1e6,axleMin=1e6;
        if(road.enabled){
            for(auto &w:spec.wheels){
                axleMax=max(axleMax,w.mount.x);axleMin=min(axleMin,w.mount.x);
                // Prior-step axle deflection prevents left/right iteration order bias.
                twist[w.mount.x>=0]+=copysign(w.compression,w.mount.y);
            }
            wb=axleMax-axleMin;
        }
        for (auto &wheel : spec.wheels)
        {
            wheel.tireSurface={};
            wheel.lateralN=wheel.longitudinalN=wheel.utilization=0;
            if (u.gear < .99)
            {
                wheel.compression = wheel.load = 0;
                continue;
            }
            bool front=wheel.mount.x>=0;
            double angle=.5*u.steer*(wheel.steers?1.:wheel.rearRatio);
            if(wheel.coordinated && wb>.1){
                // Shared instantaneous centre on the middle axle. Parallel mode has no toe.
                double t=tan(clamp(.5*u.steer,-.85,.85));
                angle=wheel.parallel?atan(t):atan(wheel.axleRatio*t/max(.35,1-2*wheel.mount.y*t/wb));
            }else if(road.enabled&&wheel.steers&&wb>.1){
                angle=clamp(angle,-.85,.85);
                double tangent=tan(angle);
                angle=atan(tangent/max(.45,1-road.ackermann*wheel.mount.y*tangent/wb));
            }
            wheel.roadAngle=angle;
            V arm = q.rotate(wheel.steeredMount(road.enabled?angle:.5*u.steer)), center = b.position + arm;
            Ground g = terrain(center);
            double depth = wheel.radius - (center.z - g.height) * g.normal.z;
            wheel.compression = clamp(depth, 0., .23);
            V contactArm = arm - g.normal * (wheel.radius - wheel.compression);
            V vel = b.velocity + omega.cross(contactArm) - g.velocity;
            if(depth>0 && wheel.load==0 && -vel.dot(g.normal)>impactSpeed){
                impactSpeed=-vel.dot(g.normal);
                impactPoint=q.inverse().rotate(contactArm);
            }
            double sprung = b.mass / spec.wheels.size();
            double spring = wheel.spring > 0 ? wheel.spring : sprung * 135;
            double damper = wheel.damper > 0 ? wheel.damper : sprung * 17;
            double bar=0;
            if(road.enabled){
                spring*=front?road.frontSpring:road.rearSpring;
                damper*=front?road.frontDamper:road.rearDamper;
                bar=twist[front]*(wheel.mount.y>0?1:-1)*(front?road.frontBar:road.rearBar);
            }
            wheel.load = depth > 0 ? clamp(spring * depth - damper * vel.dot(g.normal)+bar, 0., sprung * 150) : 0;
            if(hubForces && wheel.radius==0){
                V slip=vel-g.normal*vel.dot(g.normal);
                b.apply(g.normal*wheel.load-slip*std::min(sprung/dt,friction(g.material)*wheel.load/max(.001,slip.length())),contactArm);
                continue;
            }
            V axis = q.rotate(Q::rotation(Z * angle).rotate(X));
            V side = g.normal.cross(axis).unit(), forward = side.cross(g.normal);
            double slip = wheel.rate * wheel.radius - vel.dot(forward);
            wheel.sideSlip=vel.dot(side);
            wheel.longSlip=(vel.dot(forward)<0?-slip:slip);
            wheel.slipSpeed=hypot(slip,wheel.sideSlip);
            wheel.groundSpeed=hypot(vel.dot(forward),vel.dot(side));
            wheel.surface=g.material;
            if(wheel.load>0)wheel.tireSurface=g.tireSurface;
            // A rolling aircraft tire builds side force with slip angle. Blend
            // into the static slip-speed law near walking speed.
            double cornering=1.35;
            if(spec.wings)cornering=min(wheel.taxiCornering,wheel.corneringSlope/max(.1,abs(vel.dot(forward))));
            V traction = forward * (slip * 1.55) - side * (vel.dot(side) * cornering);
            traction = traction * (friction(g.material) * wheel.load / max(1., traction.length()));
            if(road.enabled){
                auto f=tireForces(road,front,vel.dot(forward),slip,wheel.sideSlip,wheel.load,sprung*9.80665,g.material);
                traction=forward*f.longitudinal+side*f.lateral;
                wheel.utilization=f.usage;
            }else wheel.utilization=traction.length()/max(.01,friction(g.material)*wheel.load);
            if(g.material==Surface::Regolith)traction=traction*(1-.24*g.looseSand);
            // Additional rolling-speed penalty on contaminated aircraft tires.
            // This is a bounded grip approximation, not a hydroplaning solver.
            double gripScale=g.tireGrip;
            if(!manualCar && !road.enabled && g.tireSurface.wetness>0){
                auto &surface=g.tireSurface;
                gripScale*=1-clamp(wheel.groundSpeed/75.,0.,1.)*surface.liquid()
                    *(1-surface.snowCover)*(.16+.30*surface.depth());
            }
            if(gripScale!=1)traction=traction*gripScale;
            wheel.longitudinalN=traction.dot(forward);wheel.lateralN=traction.dot(side);
            double I = max(1., sprung * .09 * wheel.radius * wheel.radius);
            double motor=manualCar?wheel.motorTorque:(wheel.driven?drive:0);
            double pedal=wheel.brake<0?u.brake:wheel.brake;
            if(road.enabled){
                if(road.absSlip>0&&pedal>0&&abs(vel.dot(forward))>3&&wheel.load>0){
                    double skid=-wheel.longSlip/abs(vel.dot(forward));
                    wheel.absPressure=clamp(wheel.absPressure+dt*(skid>road.absSlip?-18.:5.),.04,1.);
                }else wheel.absPressure=1;
                pedal*=wheel.absPressure*road.brakeScale;
            }
            double torque = pedal * (wheel.maxBrake > 0 ? wheel.maxBrake : sprung * 15 * wheel.radius);
            // Optional aircraft brake limiter. Reserve lateral grip during rollout,
            // then restore unrestricted differential braking at taxi speed.
            if(wheel.brakeGripLimit>0 && wheel.load>0 && !road.enabled){
                double blend=clamp((wheel.groundSpeed-3)/5,0.,1.);
                double limit=wheel.brakeGripLimit*friction(g.material)*wheel.load*wheel.radius*gripScale;
                torque-=blend*max(0.,torque-limit);
            }
            double brake = (torque +
                            (wheel.rolling+(g.material==Surface::Regolith?.055+.04*g.looseSand:0.)) * wheel.load * wheel.radius) *
                           dt / I;
            if(wheel.load>0 && wheel.radius>0 && wheel.groundSpeed<.12 && wheel.slipSpeed<.12){
                double grip=friction(g.material)*wheel.load*gripScale;
                if(g.material==Surface::Regolith)grip*=1-.24*g.looseSand;
                if(road.enabled)grip*=road.terrainGrip(g.material)*
                    pow(clamp(sprung*9.80665/wheel.load,.35,3.),road.loadSensitivity);
                resting.push_back({size_t(&wheel-spec.wheels.data()),contactArm,forward,side,g.velocity,
                    grip*(road.enabled?road.longGrip:1),grip*(road.enabled?(front?road.frontGrip:road.rearGrip):1),
                    I,brake,wheel.rate+dt*motor/I});
                wheel.longitudinalN=wheel.lateralN=wheel.utilization=0;
                b.apply(g.normal*wheel.load,contactArm);
                continue;
            }
            b.apply(g.normal * wheel.load + traction, contactArm);
            wheel.rate += dt*(motor-traction.dot(forward)*wheel.radius)/I;
            wheel.rate -= clamp(wheel.rate, -brake, brake);
            wheel.angle = std::remainder(wheel.angle + wheel.rate * dt, 2 * pi);
        }
        for(const auto &c:spec.contacts){
            V arm=q.rotate(c.mount), center=b.position+arm;
            Ground g=terrain(center);
            double depth=(g.height-center.z)*g.normal.z;
            if(depth<=0)continue;
            V velocity=b.velocity+omega.cross(arm)-g.velocity;
            double closing=-velocity.dot(g.normal);
            if(closing>impactSpeed){impactSpeed=closing;impactPoint=c.mount;}
            // The effective mass at a wingtip is far below the body mass.
            // Keep a stiff damper from reversing its velocity in one step.
            V normalLever=arm.cross(g.normal);
            double normalInv=1/b.mass+normalLever.dot(b.omega(q,normalLever));
            double damping=min(c.damping,.8/(dt*normalInv));
            double load=max(0.,c.spring*depth+damping*closing);
            V slip=velocity+g.normal*closing;
            // Limit sliding friction to the impulse that stops local slip,
            // including the rotational response of a distant wingtip.
            V tangent=slip.unit();
            V lever=arm.cross(tangent);
            double inverseMass=1/b.mass+lever.dot(b.omega(q,lever));
            double drag=min(c.friction*friction(g.material)*load,slip.length()/(dt*inverseMass));
            b.apply(g.normal*load-tangent*drag,arm);
        }
        // Translate the resultant non-gravitational moment to the remaining CG.
        if(massMoment.dot(massMoment)>0)
            b.torque=b.torque-q.rotate(massMoment*(1/b.mass)).cross(b.force+Z*(b.mass*env.gravity));
        if(!resting.empty())solveRestContacts(dt);
        b.integrate(dt);
    }
};
} // namespace dyn
