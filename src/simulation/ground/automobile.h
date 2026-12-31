#pragma once
#include "src/simulation/dynamics/dynamics.h"
#include <array>
#include <map>
namespace dyn
{
struct WheelDrive
{
    std::vector<double> gears;
    std::array<double, 20> curve{};
    size_t motor = 0;
    struct Link
    {
        size_t wheel;
        double ratio;
    };
    std::vector<Link> links;
    double efficiency = .94, biasGain = 15, biasLimit = 150;
    double torqueAt(double rpm) const
    {
        double p = clamp(rpm * .0019, 0., 19.);
        int i = min(18, int(p));
        return std::lerp(curve[i], curve[i + 1], p - i);
    }
    double finalDrive = 1, stall = 0, peak = 0, inertia = 0, friction = 0, loss = 0, idle = 0, idleTorque = 0;
    double starter = 0, lightOff = 0, cutout = 0, maxRPM = 0, fuelRate = 0;
    int initial = 0, selectedGear = 0;
    bool metered = true;
    bool limited = false, running = false, cranking = false, starterEngaged = false;
    // Optional fluid clutch lock-up and closed-throttle losses. RPM thresholds
    // refer to the transmission input, after final drive and selected gear.
    bool electric=false;
    double driveLimit=1;
    double fullThrottleSlipAllowance=0;
    double powerKW=0,capacityKWh=0,energy=0,regenNm=0,batteryKW=0;
    double lockRPM=0, releaseRPM=0, lockSeconds=.45, pumpingNm=0;
    double lock=0, transmittedNm=0, combustionNm=0, pumpingLoss=0;
    bool locking=false, fuelCut=false;
    int previousGear=0;
    bool active() const
    {
        return !gears.empty();
    }
    void shift(int &selection, int gear)
    {
        if (gear >= -1 && gear < int(gears.size()) - 1)
            selection = gear;
    }
    void tick(Vehicle &v, const Controls &u, double dt, double &rpm, double &fuel, int gear)
    {
        const double ratio = gears.at(gear + 1) * finalDrive;
        double average = 0;
        for (auto link : links)
            average += v.spec.wheels.at(link.wheel).rate * link.ratio;
        average /= links.size();
        if(electric){
            if(cranking&&energy>0)running=true;
            if(energy<=0)running=false;
            starterEngaged=false;
            double shaft=average*ratio;
            rpm=std::abs(shaft)*30/pi;
            lock=gear!=0&&running;
            double throttle=u.brake>.01?0.:clamp(u.throttle,0.,1.);
            double limit=min(peak,1000*powerKW/max(1.,std::abs(shaft)));
            double demand=driveLimit*throttle*limit*clamp((maxRPM-rpm)/160.,0.,1.);
            double regen=regenNm*clamp(shaft/28.,0.,1.)*clamp(1.-throttle*12,0.,1.)
                         *clamp((capacityKWh-energy)*100.,0.,1.);
            transmittedNm=combustionNm=batteryKW=0;
            if(!lock)return;
            // Limit torque independently at each contact using its last measured slip.
            double extraSlip=fullThrottleSlipAllowance*clamp((throttle-.45)/.55,0.,1.);
            for(auto link:links){
                auto &w=v.spec.wheels.at(link.wheel);
                double travel=w.rate*w.radius;
                double slip=(std::abs(travel)-w.groundSpeed)/max(2.,w.groundSpeed);
                double drive=demand*clamp((.19+extraSlip-slip)/(.12+.5*extraSlip),0.,1.);
                double recovery=regen*clamp((.15+slip)/.1,0.,1.);
                double torque=(drive-recovery)/links.size();
                double omega=w.rate*ratio*link.ratio;
                double power=torque*omega*.001;
                w.motorTorque+=torque*ratio*link.ratio*(power>=0?efficiency:1/max(.1,efficiency));
                transmittedNm+=torque;combustionNm+=drive/links.size();
                batteryKW+=power*(power>=0?1/.92:.78);
            }
            batteryKW+=.65;
            energy=clamp(energy-batteryKW*dt/3600,0.,capacityKWh);
            return;
        }
        bool supplied = !metered || fuel > 0;
        if (!supplied)
            running = false;
        // The key controls starter torque. Combustion can sustain the engine before starter cutout.
        if (!cranking || !supplied || rpm >= cutout)
            starterEngaged = false;
        else if (!running)
            starterEngaged = true;
        double gas = clamp(u.throttle, 0., 1.);
        const double clutch=1-clamp(u.clutch,0.,1.);
        const double shaft=average*ratio*30/pi;
        const bool connected=running && ratio!=0 && clutch>0;
        const bool enhanced=lockRPM>0;
        if(!connected || gear!=previousGear || !enhanced){
            locking=false;
            lock=0;
            fuelCut=false;
        }
        previousGear=gear;
        if(enhanced && connected){
            if(shaft<releaseRPM || shaft>maxRPM+100)locking=false;
            else if(shaft>=lockRPM && shaft<=maxRPM)locking=true;
            // Ease the clutch in after a shift. Release quickly before a stop.
            lock=clamp(lock+(locking?dt/lockSeconds:-dt/.12),0.,1.);
        }
        double drag = min(loss, friction * rpm * pi / 30);
        // Fuel cut has hysteresis. Idle control resumes before the converter unlocks.
        if(!connected || !enhanced || gas>.015 || rpm<idle+200 || shaft<releaseRPM || lock<.4)
            fuelCut=false;
        else if(gas<.005 && rpm>idle+450 && lock>.75)
            fuelCut=true;
        const double closed=clamp(1.-gas/.18,0.,1.);
        pumpingLoss=running && enhanced ? pumpingNm*closed*clamp((rpm-idle)/(maxRPM-idle),0.,1.) : 0.;
        drag+=pumpingLoss;
        double torque = 0;
        if (running && !fuelCut)
        {
            double idleDrive =
                rpm <= idle ? drag + idleTorque * clamp((idle - rpm) / max(100., idle * .25), 0., 1.) : 0.;
            torque = max(idleDrive, torqueAt(rpm) * gas * clamp((maxRPM - rpm) / 200., 0., 1.));
            if (metered)
                fuel = max(0., fuel - dt * fuelRate * max(.15, gas));
        }
        combustionNm=torque;
        if (starterEngaged)
            torque += starter;
        double slip = rpm - shaft;
        double normalized=clamp(slip/stall,-1.,1.);
        double coupling=connected?clutch*peak*normalized*std::abs(normalized):0.;
        if(lock>0 && dt>0){
            // Solve a bounded impulse for equal shaft speeds. Include driven
            // wheel inertia reflected back through the selected gear. Tire
            // traction is applied separately in Vehicle::tick at 240 Hz.
            double inverse=0;
            for(auto link:links){
                auto &w=v.spec.wheels.at(link.wheel);
                double iw=max(1.,v.body.mass/v.spec.wheels.size()*.09*w.radius*w.radius);
                double k=ratio*link.ratio/links.size();
                inverse+=k*k/iw;
            }
            double freeSlip=slip*pi/30+dt*(torque-drag)/inertia;
            double factor=freeSlip<0?1/max(.01,efficiency):efficiency;
            double sync=freeSlip/(dt*(1/inertia+inverse*factor));
            double capacity=peak*1.3*clutch*lock;
            coupling+=clamp(sync-coupling,-capacity,capacity);
        }
        transmittedNm=coupling;
        // During backdrive more power leaves the wheels than reaches the crank.
        double transfer=enhanced && coupling<0 && shaft>0?1/max(.01,efficiency):efficiency;
        rpm = clamp(rpm + dt * (torque - drag - coupling) / inertia * 30 / pi, 0., maxRPM);
        if (starterEngaged && rpm >= (lightOff > 0 ? lightOff : cutout))
            running = true;
        if (rpm >= cutout)
            starterEngaged = false;
        for (auto link : links)
        {
            auto &w = v.spec.wheels.at(link.wheel);
            double bias =
                limited && ratio != 0 ? clamp((average - w.rate * link.ratio) * biasGain, -biasLimit, biasLimit) : 0.;
            w.motorTorque += (coupling * ratio * transfer / links.size() + bias) * link.ratio;
        }
    }
};
struct Automobile : WheelDrive
{
    std::vector<WheelDrive> extra;
    double column = 0;
    unsigned width = 256, height = 256;
    std::map<std::string, double> adjustments;
    double mirrorZoom[6]{1, 1, 1, 1, 1, 1};
    int side[6]{1, 0, 0, -1, 0, 0};
    struct CameraFeed
    {
        V point;
        double yaw, pitch, zoom, aspect;
        unsigned width, height;
        int gear;
    };
    std::map<int, CameraFeed> cameras;
    struct Command
    {
        std::string id, fn;
        double amount;
        bool shifted = false, held = false;
        std::string target;
        bool control = false;
        int motor = -1;
    };
    std::vector<Command> commands;
    // Switches and emitters belong to this vehicle instance, including non-car rigs.
    std::map<std::string, bool> switches;
    struct Indicators {
        enum class Direction { Off, Left, Right };
        Direction direction=Direction::Off;
        bool hazards=false;
        double phase=0;
        bool active(Direction side) const {return hazards || direction==side;}
        void toggle(Direction side) {
            if(side==Direction::Off) hazards=!hazards;
            else {
                direction=direction==side?Direction::Off:side;
                if(hazards) return; // Keep both sides synchronized while the stalk moves.
            }
            phase=0;
        }
        void advance(double dt) {
            if(dt>0 && (hazards || direction!=Direction::Off))
                phase=std::fmod(phase+dt*1.5,1.0);
        }
    } turnSignals;
    struct LightInput {
        enum Kind { None, Switch, Always, Engine, Brake, Reverse, Running, DRL,
                    SignalLeft, SignalRight, LeftActive, RightActive } kind=None;
        std::string name;
    };
    bool lightPower(const LightInput &input,bool brake,bool reverse) const {
        using I=LightInput;
        using D=Indicators::Direction;
        auto selected=[&](const char *name){
            auto it=switches.find(name);
            return it!=switches.end() && it->second;
        };
        switch(input.kind){
        case I::None: return false;
        case I::Switch: return switches.at(input.name);
        case I::Always: return true;
        case I::Engine: return running;
        case I::Brake: return brake;
        case I::Reverse: return reverse;
        case I::Running: return selected("Headlamps") || selected("ParkingLights");
        case I::DRL: return running && !selected("Headlamps");
        case I::SignalLeft: return turnSignals.active(D::Left) && turnSignals.phase<.5;
        case I::SignalRight: return turnSignals.active(D::Right) && turnSignals.phase<.5;
        case I::LeftActive: return turnSignals.active(D::Left);
        case I::RightActive: return turnSignals.active(D::Right);
        }
        return false;
    }
    struct Cluster {
        enum Lamp { Low, High, Fog, Left, Right, Hazard, Belt, Park, Fuel, Engine, Count };
        std::array<std::string,Count> names{};
        std::array<int,Count> ids{};
        bool installed=false, initialized=false, previousStart=false, failed=false;
        double coolant=20, test=0, attempt=0, lowFuel=.15;
        void advance(double dt,double ambient,bool crank,bool running,double rpmFraction,double load,double speed) {
            if(!initialized){coolant=ambient;initialized=true;}
            if(crank && !previousStart){test=1.5;attempt=0;}
            previousStart=crank;
            test=std::max(0.,test-dt);
            if(crank && !running)attempt+=dt;
            if(running)failed=false;
            else if(attempt>=4)failed=true;
            // Lumped thermal mass. Thermostat opens above 87 C, with airflow-dependent cooling.
            double heat=running ? .19+.13*rpmFraction+.36*load : 0;
            double cooling=(coolant-ambient)*(.00065+.000012*std::min(speed,60.));
            double radiator=std::max(0.,coolant-87)*(.035+.001*std::min(speed,60.));
            coolant+=dt*(heat-cooling-radiator);
        }
    } cluster;
    std::array<bool,Cluster::Count> panelLamps(double fraction,bool parking) const {
        bool low=switches.at("Headlamps"), high=low && switches.at("HighBeam");
        bool powered=running || cranking;
        return {low && !high,high,switches.at("Fog"),
                lightPower({LightInput::SignalLeft,{}},false,false),
                lightPower({LightInput::SignalRight,{}},false,false),
                turnSignals.hazards && turnSignals.phase<.5,
                powered && !switches.at("Belt"),parking,powered && fraction<cluster.lowFuel,
                cluster.failed || cluster.coolant>=115};
    }
    struct Fixture {
        LightInput source, requiresOn, unlessOn;
        int lens = -1, level = 0;
        V at{}, axis{}, rgb{};
        double range = 0, cone = -1;
        double size = 0, glowCone = -1, dayScale = 1, softRadius = 0;
        double bloom=1, spread=1, glare=1, diffraction=.05;
    };
    std::vector<Fixture> fixtures;
    std::string dashboardStatus(bool parking) const
    {
        std::string start, park;
        for (const auto &cmd : commands)
        {
            auto key = std::string(cmd.control ? "Ctrl+" : "") + (cmd.shifted ? "Shift+" : "") + cmd.id;
            if (cmd.fn == "SetEngineStarterOn" && (cmd.motor < 0 || size_t(cmd.motor) == motor) && start.empty())
                start = key;
            if (cmd.fn == "ToggleControlGroup" && cmd.target == "ParkBrake" && park.empty())
                park = key;
        }
        std::string state = running ? "Running" : starterEngaged ? "Cranking" :
                            start.empty() ? "Stopped" : "Hold " + start + " to start";
        if(electric)state=running?"EV ready":energy<=0?"Battery empty":"Press S to enable EV";
        if (parking)
            state += park.empty() ? "  PARK" : "  PARK (" + park + " to release)";
        return state;
    }
    double brightness = 1, yaw[6]{}, pitch[6]{};
    std::string mirror[6], screen;
    V camera, mirrorCenter[6];
    double cameraYaw = 180, cameraPitch = 0, aspect = 1, zoom = 1;
    std::map<string, int> indicators;
};
} // namespace dyn
