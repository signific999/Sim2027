#pragma once
#include "rotor.h"
namespace dyn
{
struct Helicopter
{
    struct Stabilizer
    {
        V position, normal;
        double area, drag, induced, slope;
        double incidence=0; // radians, trailing edge down positive
        V force{};
    };
    std::vector<Stabilizer> stabilizers;
    // Configurable schedule for an all-moving horizontal tail. Degrees, positive
    // trailing edge down. Only the NOE command is a documented Apache setpoint.
    struct Stabilator {
        double mode=0, lowKt=0, highKt=120, lowDeg=0, highDeg=0;
        double collectiveGain=0, referenceDeg=0, pitchRateGain=0, slew=10;
        double command=0, angle=0;
        double target(double kt,double bladeDeg,double pitchDps) const {
            if(!mode)return 0;
            if(mode==2 && kt<=80)return 25;
            double blend=clamp((kt-lowKt)/(highKt-lowKt),0.,1.);
            return clamp(std::lerp(lowDeg,highDeg,blend)+collectiveGain*(bladeDeg-referenceDeg)
                         +pitchRateGain*pitchDps,-10.,35.);
        }
        void update(double kt,double bladeDeg,double pitchDps,double dt){
            command=target(kt,bladeDeg,pitchDps);
            angle+=clamp(command-angle,-slew*dt,slew*dt);
        }
    } stabilator;
    V dragArea;
    std::vector<Rotor> hubs;
    std::vector<double> curve;
    struct Shaft { double watts, lapse, psfc, torque=0, output=0; };
    std::vector<Shaft> shafts;
    double target = 0, gain = 0, limit = 0, rpm = 0, inertia = 0, friction = 0, cap = 0, idle = 0, idleTorque = 0;
    double idlePressure = 0, ratedPressure = 0;
    double throttle = .65, command = 1, load = 0;
    char startKey = 'S';
    bool running = true, starter = false, holdingStart = false;
    // Both speeds use the governor's equivalent shaft RPM.
    bool beltClutch=false, engaged=true, locked=true;
    double crank=0, tension=1;
    double engineSpeed() const { return locked ? rpm : crank; }
    void toggleClutch(){
        if(!beltClutch)return;
        if(locked)crank=rpm;
        locked=false;
        engaged=!engaged;
        tension=0;
    }
    double starterTorque = 0, cutout = 0;
    static constexpr double startLimit = .05;
    void startKeyDown(bool down)
    {
        holdingStart = down && (!running || holdingStart);
        if (!holdingStart)
            starter = false;
    }
    void updateStarter(double collective)
    {
        starter = holdingStart && !running && collective <= startLimit;
    }
    // Optional rate feedback. Gains in normalized control per rad/s.
    V rateGain{}, correction{};
    double authority=.1, response=.08;
    void damp(Controls &u, V omega, double dt)
    {
        auto channel=[&](double &command,double &servo,double gain,double rate){
            double target=clamp(-gain*rate,-authority,authority);
            servo += (target-servo)*(1-exp(-dt/response));
            command=clamp(command+servo,-1.,1.);
        };
        channel(u.roll,correction.x,rateGain.x,omega.x);
        channel(u.pitch,correction.y,rateGain.y,-omega.y);
        channel(u.yaw,correction.z,rateGain.z,omega.z);
    }
    double trimCollective = 0;
    double pitchTrim = 0, rollTrim = 0, pedalTrim = 0;
    static V flip(V v)
    {
        return {v.x, -v.y, -v.z};
    }
    double available(double speed=-1) const
    {
        if(!shafts.empty()){
            double sum=0;
            for(auto &s:shafts)sum+=s.torque;
            return sum;
        }
        double x = clamp((speed<0?rpm:speed) * .0019, 0., 19.);
        int i = std::min(18, int(x));
        return std::lerp(curve[i], curve[i + 1], x - i);
    }
    double loss() const
    {
        return std::min(cap, friction * rpm * pi / 30);
    }
    void tick(Vehicle &v, const Environment &env, double agl, double dt)
    {
        auto &body = v.body;
        V velocity = body.attitude.inverse().rotate(body.velocity - env.wind);
        V rate = body.attitude.inverse().rotate(body.omega(body.attitude, body.L));
        double density = env.atmosphere().density;
        // Body drag and tail loads use the local flow, including yaw and pitch rates.
        auto drag = [&](double speed, double area) { return -.5 * density * area * speed * abs(speed); };
        body.apply(body.attitude.rotate(
            {drag(velocity.x, dragArea.x), drag(velocity.y, dragArea.y), drag(velocity.z, dragArea.z)}));
        if(stabilator.mode)
            stabilator.update(velocity.length()*3600/1852,hubs.front().collective,-rate.y*180/pi,dt);
        for (auto &fin : stabilizers)
        {
            auto wind = velocity + rate.cross(fin.position);
            double across = wind.dot(fin.normal);
            double incidence=fin.incidence;
            if(stabilator.mode && abs(fin.normal.z)>.7)incidence=stabilator.angle*pi/180;
            double lift = clamp(fin.slope * (atan2(-across, max(.1, abs(wind.x))) + incidence), -1.2, 1.2);
            auto normal = (fin.normal * abs(wind.x) - X * std::copysign(1., wind.x) * across).unit();
            V force = (normal * lift - wind.unit() * (fin.drag + fin.induced * lift * lift)) *
                      (.5 * density * fin.area * (wind.x * wind.x + across * across));
            fin.force=force;
            body.apply(body.attitude.rotate(force), body.attitude.rotate(fin.position));
        }
        load = 0;
        for (auto &hub : hubs)
        {
            Q world = body.attitude * hub.frame;
            double speed = rpm * pi / 30 * hub.ratio;
            V local = hub.frame.inverse().rotate(velocity + rate.cross(hub.mount));
            double height = agl + body.attitude.rotate(hub.mount).z;
            auto result = hub.update(dt, density, height, speed, flip(local), flip(hub.frame.inverse().rotate(rate)));
            body.apply(world.rotate(flip(result.force)), body.attitude.rotate(hub.mount));
            body.torque = body.torque + world.rotate(flip(result.moment));
            load += result.shaft * hub.ratio;
            hub.turn = std::fmod(hub.turn + speed * dt / (2 * pi), 1.);
        }
        if(!locked){
            // Approximate unloaded crank inertia and progressive belt take-up.
            // At synchronization the normal combined-inertia governor resumes.
            double step=dt*30/(pi*inertia);
            double drag=min(cap,friction*crank*pi/30);
            double torque=starter?starterTorque:0.;
            if(running){
                if(engaged)tension=min(1.,tension+dt/3.);
                double coupling=clamp((tension-.25)/.75,0.,1.);
                double capacity=available(crank);
                double transfer=coupling*capacity*clamp(crank/idle,0.,1.);
                double correction=clamp((idle-crank)/65.,-1.,2.)*idleTorque;
                torque=clamp(transfer+drag+correction,0.,capacity);
                throttle=torque/max(1.,capacity);
                torque-=transfer;
                rpm=max(0.,rpm+step*(transfer-loss()-load)/.88);
            }else{
                throttle=0;
                rpm=max(0.,rpm-step*(loss()+load)/.88);
            }
            crank=max(0.,crank+step*(torque-drag)/.12);
            if(starter && crank>=cutout){running=true;starter=false;}
            if(running && engaged && tension>=1 && rpm>=crank && crank>=.9*idle)
                locked=true;
            v.rpm=rpm;
            return;
        }
        if (!running)
        {
            double torque = (starter ? starterTorque : 0.) - loss() - load;
            v.rpm = rpm = max(0., rpm + dt * torque / inertia * 30 / pi);
            if (starter && rpm >= cutout)
            {
                running = true;
                starter = false;
            }
            return;
        }
        double drive = std::max(available() * throttle, idleTorque * clamp((idle - rpm) / 100., 0., 1.));
        if(!shafts.empty()){
            // Torque-limited below governed speed, power-limited above it.
            drive=0;
            for(auto &s:shafts){
                s.output=s.torque*throttle;
                drive+=s.output;
            }
        }
        double delta = (drive - loss() - load) / inertia * 30 / pi;
        if (command >= .9)
        {
            double desired = clamp((target - rpm) / target * gain, -limit, limit);
            throttle = clamp(throttle + .01 * (desired - delta) * dt, 0., 1.);
        }
        else
            throttle = command;
        rpm = std::max(0., rpm + dt * delta);
        v.rpm = rpm;
    }
};
} // namespace dyn
