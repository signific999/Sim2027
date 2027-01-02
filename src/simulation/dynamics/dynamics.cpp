#include "dynamics.h"
namespace dyn
{
#include "panel_forces.inl"
// Project end-of-step relative velocities onto rolling and lateral no-slip
// constraints. Each correction changes the prediction for the other tires.
void Vehicle::solveRestContacts(double dt)
{
    auto &b=body;
    V cg=b.attitude.rotate(massMoment*(1/b.mass));
    for(int pass=0;pass<12;++pass){
        for(const auto &c:resting){
            auto &w=spec.wheels[c.index];
            V v=b.velocity+b.force*(dt/b.mass)-c.ground+
                b.omega(b.attitude,b.L+b.torque*dt).cross(c.arm);
            auto mobility=[&](V axis){
                V rotation=b.omega(b.attitude,(c.arm-cg).cross(axis));
                return dt*max(.1/b.mass,1/b.mass+c.arm.cross(axis).dot(rotation));
            };
            double k=mobility(c.forward);
            double x=w.longitudinalN-v.dot(c.forward)/k;
            double y=w.lateralN-v.dot(c.side)/mobility(c.side);
            // First try a locked wheel. Any spin beyond the brake's capacity
            // must be shared between wheel inertia and chassis motion.
            double spinPerN=dt*w.radius/c.inertia;
            auto spin=[&](double force){
                double rate=c.rate-force*spinPerN;
                return rate-clamp(rate,-c.brake,c.brake);
            };
            x+=w.radius*spin(x)/(k+w.radius*spinPerN);
            if(c.limitX<=0)x=0;
            if(c.limitY<=0)y=0;
            double demand=hypot(x/max(1e-12,c.limitX),y/max(1e-12,c.limitY));
            x/=max(1.,demand);
            y/=max(1.,demand);
            b.apply(c.forward*(x-w.longitudinalN)+c.side*(y-w.lateralN),c.arm-cg);
            w.longitudinalN=x;
            w.lateralN=y;
            w.utilization=min(1.,demand);
            w.rate=spin(x);
        }
    }
    for(const auto &c:resting){
        auto &w=spec.wheels[c.index];
        w.angle=std::remainder(w.angle+w.rate*dt,2*pi);
    }
}
double Vehicle::applyForces(const Controls &u, Environment env, double dt)
{
    auto &b = body;
    Q q = b.attitude, inv = q.inverse();
    V v = inv.rotate(b.velocity - env.wind), omega = b.omega(q, b.L), w = inv.rotate(omega);
    double speed = v.length();
    Air a = env.atmosphere();
    double output = (hubForces || manualCar)                         ? 0
                    : (spec.nativeComponents || externalThrust >= 0) ? externalThrust
                                                                     : power(u, a, dt);
    b.mass = spec.dry + fuel;
    b.apply(Z * (-b.mass * env.gravity));
    double dynamic = .5 * a.density * speed * speed * spec.area;
    const auto &aero = spec.aero;
    double cd = aero.drag;
    thrust = 0;
    wingLoad[0]=wingLoad[1]={};
    ratio = spec.gear;
    double drive = 0;
    int driven = 0;
    for (auto &wheel : spec.wheels)
        if (wheel.driven)
            ++driven;
    if (!spec.nativeComponents && spec.kind == Kind::Car && !manualCar)
    {
        double rate = 0;
        for (auto &wheel : spec.wheels)
            if (wheel.driven)
                rate += std::abs(wheel.rate) / max(1, driven);
        if (rate * ratio / pow(1.52, gear - 1) > 560 && gear < 5)
            ++gear;
        else if (rate * ratio / pow(1.52, gear - 1) < 220 && gear > 1)
            --gear;
        ratio /= pow(1.52, gear - 1);
        double shaftSpeed = max(95., rate * ratio);
        rpm = fuel > 0 ? shaftSpeed * 30 / pi : 0;
        drive = min(spec.rating / 330., output / shaftSpeed) * ratio * .91 * (1 - u.clutch) / max(1, driven);
    }
    if (spec.nativeComponents ? spec.wings : spec.kind == Kind::Wing)
    {
        if (!spec.panels.empty())
        {
            panelForces(*this,u,v,w,a.density);
            cd=aero.drag+.025*u.gear;
            if (aero.wavePeak>0)
            {
                double mach=speed/sqrt(401.87*a.temperature);
                cd*=mach<aero.wavePeak ?
                    std::lerp(1.,aero.peakDrag,clamp((mach-aero.waveStart)/(aero.wavePeak-aero.waveStart),0.,1.)) :
                    std::lerp(aero.peakDrag,aero.endDrag,clamp((mach-aero.wavePeak)/(aero.waveEnd-aero.wavePeak),0.,1.));
            }
        }
        else
        {
        double alpha = atan2(-v.z, max(.1, v.x)), beta = atan2(v.y, max(.1, std::abs(v.x)));
        double cl = clamp(aero.zeroLift + .55 * u.flaps + aero.liftSlope * alpha, -aero.maxLift, aero.maxLift + aero.flapMaxLift * u.flaps) *
                    clamp(1.45 - 1.6 * std::abs(alpha), 0., 1.);
        double lift = .5 * a.density * max(0., v.x) * max(0., v.x) * spec.area * cl;
        // An aggregate lift offset is equivalent to unequal loads centered
        // at the two quarter-span stations.
        double bias=clamp(2*aero.liftArmY/max(.01,spec.span),-.5,.5);
        wingLoad[0]={lift*(.5-bias),u.flaps};
        wingLoad[1]={lift*(.5+bias),u.flaps};
        cd = aero.drag + .09 * u.flaps + .16 * u.speedBrake +
             (spec.nativeComponents || externalThrust >= 0 ? .025 * u.gear : 0) + aero.induced * cl * cl +
             aero.incidenceDrag * sin(alpha) * sin(alpha);
        V liftForce=V{-v.z, 0, v.x}.unit()*lift;
        b.apply(q.rotate(liftForce+Y*(-.7*dynamic*beta)));
        if(aero.liftArmY!=0)b.torque=b.torque+q.rotate((Y*aero.liftArmY).cross(liftForce));
        double k = spec.span / max(15., speed);
        V moment{aero.authority.x * u.roll - aero.damping.x * k * w.x,
                 -aero.authority.y * u.pitch + aero.pitchStability * alpha - aero.damping.y * k * w.y,
                 aero.authority.z * u.yaw + aero.yawStability * beta - aero.damping.z * k * w.z};
        b.torque = b.torque + q.rotate(moment * (dynamic * spec.span));
        if (tailPressure > 0)
        {
            double wash = spec.span / sqrt(speed * speed + 2 * tailPressure / max(.01, a.density));
            V tail{0, -aero.authority.y * u.pitch - aero.damping.y * wash * w.y,
                   aero.authority.z * u.yaw - aero.damping.z * wash * w.z};
            b.torque = b.torque + q.rotate(tail * (tailPressure * spec.area * spec.span));
        }
        }
        bool prop = spec.engine == Engine::Piston || spec.engine == Engine::Turbine;
        thrust = prop ? .8 * output / max(28., std::abs(v.x)) : output;
        if (externalThrust < 0 && spec.engine == Engine::Turbofan)
            thrust *= clamp(1 - .0008 * speed, .55, 1.);
        if (!spec.nativeComponents && externalThrust < 0)
            rpm = output > 0 ? (prop ? 2600 : 11000) * sqrt(spool) : 0;
    }
    if (!spec.nativeComponents && spec.kind == Kind::Rotor)
    {
        if (!hubForces)
        {
            // Actuator disk induced power with climb and cyclic tilt.
            double disk = pi * spec.span * spec.span * .25;
            double hover = cbrt(2 * a.density * disk * output * output * aero.rotorEfficiency * aero.rotorEfficiency);
            thrust = hover / (1 + max(0., v.z) * hover / max(1., output));
            rpm = output > 0 ? 6000 * sqrt(spool) : 0;
            b.apply(q.rotate(V{-.22 * u.pitch, -.22 * u.roll, 1}.unit() * thrust));
            V m{2 * u.roll - 2 * w.x, -2 * u.pitch - 2 * w.y, 1.2 * u.yaw - 1.5 * w.z};
            b.torque = b.torque + q.rotate(m * (thrust * .13 * spec.span));
        }
    }
    if (!spec.nativeComponents && spec.kind == Kind::Space)
    {
        thrust = output;
        // Paired attitude jets use the propellant tank independently of main throttle.
        V demand = V{u.roll, -u.pitch, u.yaw} - w * .85;
        V moment = demand * (.05 * spec.rating * spec.bodyRadius / max(1., demand.length()));
        double cost = moment.length() / spec.bodyRadius * spec.consumption * dt;
        if (cost > fuel)
            moment = moment * (fuel / cost);
        fuel = max(0., fuel - cost);
        b.mass = spec.dry + fuel;
        b.torque = b.torque + q.rotate(moment);
    }
    if (spec.nativeComponents)
        thrust = max(0., externalThrust);
    else if (spec.kind == Kind::Wing || spec.kind == Kind::Space)
        b.apply(q.rotate(X * thrust));
    b.apply(q.rotate(v.unit() * (-dynamic * cd)));
    shaft = std::remainder(shaft + rpm * pi / 30 / ratio * dt, 2 * pi);
    return drive;
}
} // namespace dyn
