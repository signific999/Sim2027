#include "src/vehicles/pcfs.h"
#include "src/simulation/aerodynamics/air_data.h"
#include "src/vehicles/instruments/combined_asi.h"
namespace fleet
{
void Rig::ApproachReceiver::sample(const Camera &origin)
{
    distance=bearing=deviation=glide=0;
    if(!strip || origin.planet!=Body::Earth)return;
    auto [x,s]=strip->local(origin.lon,origin.lat);
    double threshold=reverse?strip->length()-strip->ends.z:strip->ends.y;
    double ahead=reverse?s-threshold:threshold-s;
    double right=reverse?-x:x;
    double height=origin.alt-strip->profile(0,threshold);
    double slant=hypot(hypot(ahead,right),height);
    if(slant>rangeNm*1852 || slant<.01)return;
    distance=slant/1852;
    double delta=atan2(-right,ahead)/rad;
    bearing=fmod(course+delta+360.,360.);
    // Front course only. Keep distance and bearing available on the back course.
    if(ahead<=0 || abs(delta)>90)return;
    deviation=delta;
    // Simulated approach, nominal threshold crossing height 15 m.
    glide=strip->guidance[reverse].slope-atan2(height-15.,ahead)/rad;
}
void Rig::power(Vehicle &v, const Environment &env, double dt)
{
    auto a = env.atmosphere();
    double density = a.density / 1.225, ft = env.altitude / .3048;
    double m = (v.body.velocity-env.wind).length() / sqrt(max(1., 1.4 * 287.05 * a.temperature));
    v.wakes.clear();
    v.tailPressure = 0;
    v.externalThrust = v.fuel = v.rpm = 0;
    for (auto &e : engines)
    {
        if (!e.prop.disks.empty())
        {
            propPower(e, v, env, dt);
            continue;
        }
        if (e.watts)
        {
            // Actuator disk in water. Solve P = 2 rho A vi (V+vi)^2.
            auto q = v.body.attitude;
            double speed = max(0., q.inverse().rotate(v.body.velocity).x);
            e.spool += (clamp(e.throttle, 0., 1.) * double(e.enabled) - e.spool) * (1 - exp(-dt / 6));
            double p = e.watts * e.spool * clamp(submerged * 3., 0., 1.) / (2050 * e.disk);
            double vi = cbrt(p);
            for (int k = 0; k < 6 && vi > 0; k++)
            {
                double u = speed + vi;
                vi = (2 * vi * vi * u + p) / (u * (speed + 3 * vi));
            }
            e.force = 2050 * e.disk * vi * (speed + vi);
            v.externalThrust += e.force;
            e.rpm = e.maxRPM * cbrt(e.spool);
            v.rpm += e.rpm;
            if (dt > 0)
            {
                double side = (e.force * .32 + 20000 * speed * speed * submerged) * e.rudder;
                v.body.apply(q.rotate({e.force, side, 0}), q.rotate(X * (-.42 * v.spec.hull.length)));
            }
            continue;
        }
        if (!e.jet)
        {
            v.fuel += e.pounds * .45359237;
            continue;
        }
        const auto &mach = e.configured ? e.mach : this->mach;
        const auto &altitude = e.configured ? e.altitude : this->altitude;
        double ceiling = e.configured ? e.ceiling : this->ceiling,
               minDensity = e.configured ? e.minDensity : this->minDensity;
        double lapse = e.configured ? e.lapse : this->lapse;
        bool ramDrag = e.configured ? e.ramDrag : this->ramDrag;
        // The optional starter turns the core before light-off. Throttle
        // authority returns at idle, with the standard spool lag.
        double startFraction=1;
        if(e.jetStartKey && !e.enabled){
            e.spool=0;
            if(e.startSeconds>=0){
                if(ft>ceiling || density<minDensity || (e.metered && e.pounds<=0))
                    e.startSeconds=-1;
                else if((e.startSeconds+=dt)>=e.startDuration){
                    e.startSeconds=-1;
                    e.enabled=true;
                }
            }
            startFraction=clamp(e.startSeconds/e.startDuration,0.,1.);
        }else e.spool += (e.throttle - e.spool) * (1 - exp(-dt / (e.throttle > e.spool ? e.up : e.down)));
        double rpmFraction = lerp(e.idle / e.maxRPM, 1., min(1., e.spool / e.mil));
        // Low-RPM response sampled from JetEngine's normalized speed curve.
        static const double forceCurve[] = {0, .001, .001, .002, .002, .01, .03, .10, .20, .40, .70, 1, 1};
        double pos = clamp(rpmFraction * 19., 0., 11.);
        if (!std::isfinite(pos))
            throw runtime_error("Invalid jet RPM fraction");
        int j = int(pos);
        double dry = rpmFraction * lerp(forceCurve[j], forceCurve[j + 1], pos - j);
        dry = max(dry, e.idleForce);
        double ab = rpmFraction > e.mil ? max(0., (e.throttle - e.mil) / (1 - e.mil)) : 0;
        bool running = e.enabled && ft <= ceiling && density >= minDensity && (!e.metered || e.pounds > 0);
        double light=clamp((startFraction-.22)/.78,0.,1.);
        if(e.startSeconds>=0)running=light>0;
        e.burner = running && e.extra > 0 && e.startSeconds<0 ? ab : 0;
        if(e.egtLag>0){
            double target=running ? lerp(e.egtIdle,e.egtMil,clamp(e.spool/e.mil,0.,1.))
                                  + e.burner*(e.egtAb-e.egtMil) : max(0.,a.temperature-273.15);
            if(e.indicatedEgt<0)e.indicatedEgt=target;
            else if(dt>0)e.indicatedEgt+= (target-e.indicatedEgt)*(-expm1(-dt/max(.2,e.egtLag)));
        }
        e.rpm = e.startSeconds>=0 ? e.idle*startFraction : running ? e.maxRPM*rpmFraction : 0;
        // Interpolate installed thrust and fuel flow between dry and wet
        // ratings. Switching the entire engine to the wet lapse at ignition
        // otherwise leaves a gap in attainable steady thrust at altitude.
        double ram=running ? lookup(mach,m) : 0.;
        double dryFactor=running ? clamp(ram*pow(density,lapse),0.,1.) : 0.;
        double wetFactor=e.burner>0 ? clamp(ram*lookup(altitude,ft),0.,1.) : dryFactor;
        double core=dry*e.dry*lerp(dryFactor,wetFactor,e.burner);
        core*=light*light;
        double augment=e.burner*e.extra*wetFactor;
        core*=e.jetHealth*damageSystems.powerLimit();
        augment*=e.jetHealth*damageSystems.powerLimit();
        double flow=(core*e.rate+augment*e.abRate)/3600;
        if (running && e.idlePph > 0)
            flow = max(flow, light*e.idlePph / 3600);
        e.flow = !e.metered ? 0. : dt > 0 ? min(flow, e.pounds / dt) : flow;
        e.pounds = max(0., e.pounds - e.flow * dt);
        e.force = 4.448221615 * (core + augment);
        if (ramDrag)
            e.force *= max(0., 1 - .01 * m);
        if (e.metered && flow > 0)
            e.force *= e.flow / flow;
        if (dt > 0 && v.spec.nativeComponents)
        {
            auto q = v.body.attitude;
            if (e.outlets.empty())
                v.body.apply(q.rotate(X * e.force));
            for (auto &nozzle : e.outlets)
                v.body.apply(q.rotate(nozzle.axis * (nozzle.share * e.force)), q.rotate(nozzle.position));
        }
        v.externalThrust += e.force;
        v.rpm += e.rpm / engines.size();
        v.fuel += .45359237 * e.pounds;
    }
}
Controls Rig::evaluate(Controls input, Vehicle &v, const Camera &origin, const Environment &env, double dt)
{
    if (!heli.hubs.empty())
    {
        // Blend out the hover corrections when the rotor is unloaded on the ground.
        double trimWeight=heli.shafts.empty() || heli.trimCollective<=0 ? 1. :
            clamp(input.throttle/heli.trimCollective,0.,1.);
        input.pitch = clamp(input.pitch + trimWeight*heli.pitchTrim, -1., 1.);
        input.roll = clamp(input.roll + trimWeight*heli.rollTrim, -1., 1.);
        input.yaw = clamp(input.yaw + trimWeight*heli.pedalTrim, -1., 1.);
        if(dt>0 && heli.rateGain.length()>0){
            auto &body=v.body;
            auto q=body.attitude;
            heli.damp(input,q.inverse().rotate(body.omega(q,body.L)),dt);
        }
    }
    time += dt;
    double actuatorTime=dt*damageSystems.pressure;
    animate(actuatorTime);
    auto &b = v.body;
    V f = b.attitude.rotate(X), left = b.attitude.rotate(Y), up = b.attitude.rotate(Z);
    V local = b.attitude.inverse().rotate(b.velocity-env.wind);
    double speed = local.length();
    double machNow = speed / sqrt(max(1., 1.4 * 287.05 * env.atmosphere().temperature));
    if (sweepRate > 0)
    {

        double flap = flapSection >= 0    ? sections.at(flapSection).value
                      : flapActuator >= 0 ? actuators.at(flapActuator).value
                                          : 0;
        double target=scheduledSweep(machNow,flap);
        sweep += clamp(target - sweep, -sweepRate * actuatorTime, sweepRate * actuatorTime);
        v.sweepDegrees=sweep;
    }
    auto velocityUnits = [](double value, const string &units) {
        if (units == "MilesPerHour")
            return value / .44704;
        if (units == "KilometersPerHour")
            return value * 3.6;
        if (units == "MetersPerSecond")
            return value;
        if (units == "FeetPerMinute")
            return value * 60 / .3048;
        return value * 3600 / 1852;
    };
    if(flcs.active){
        auto &c=flcs;
        // Apply equilibrium bias only to surface demand. Cockpit controls retain pilot input.
        V w=b.attitude.inverse().rotate(b.omega(b.attitude,b.L));
        double eas=speed*sqrt(env.atmosphere().density/1.225);
        double blend=clamp((eas-36)/44,0.,1.);
        double authority=clamp(125/max(45.,eas),.22,1.);
        double alpha=atan2(-local.z,max(1.,local.x))/rad;
        // Filter the pilot command, never the measured angular rate.
        c.pitchStick+=(input.pitch-c.pitchStick)*(1-exp(-dt/.15));
        double stick=c.pitchStick;
        double target=stick*(stick<0?c.negativeRate:c.pitchRate);
        // Clean configuration: blend pitch-rate demand with normal acceleration.
        // Bound the rate using the flight-path curvature for the requested load.
        // Keep the ground/approach rate law independent of load feedback.
        auto gear=findAct(gearName);
        double clean=gear && gear->open!=gear->shut ?
            clamp((gear->value-gear->shut)/(gear->open-gear->shut),0.,1.) : 1.;
        double loadError=1+stick*(stick>0?8:4)-gLoad;
        double rateLimit=(stick<0?4.:8.)*env.gravity/max(45.,speed);
        target=lerp(target,clamp(target,-rateLimit,rateLimit),clean);
        // Ease the push-over gain at high dynamic pressure to reduce transient undershoot.
        double push=clamp(-stick*2,0.,1.)*clamp((eas-175)/150,0.,1.);
        // Integrate only while the pilot holds a load command. Limit the
        // accumulated trim and bleed it off on release or command reversal.
        double biasLimit=.38*clean*clamp((eas-130)/85,0.,1.)*abs(stick);
        double correction=clamp(.46*loadError,-.75,.75);
        if(input.pitch*c.loadBias<=0 && abs(c.loadBias)>1e-5)
            c.loadBias*=exp(-dt/.1);
        else if(abs(c.servo.y)<.98 && alpha<c.alphaLimit-3)
            c.loadBias+=dt*correction;
        // Push-over requires much less sustained tail deflection.
        double pushLimit=biasLimit*lerp(.65,.32,clamp((eas-190)/125,0.,1.));
        c.loadBias=clamp(c.loadBias,-pushLimit,biasLimit);
        double pitch=authority*(1.65*(target+w.y)+clean*lerp(.105,.055,push)*loadError+c.loadBias);
        pitch-=.08*max(0.,alpha-c.alphaLimit+2)+.12*max(0.,gLoad-8.5);
        pitch+=.15*max(0.,-2.6-gLoad);
        // Retain the equilibrium tail setting independently of maneuver feedback.
        // Project specific force onto the flight-path normal, removing the
        // axial acceleration seen by the body-Z accelerometer at positive AoA.
        double accel=c.previousSpeed>0 && dt>0 ? (speed-c.previousSpeed)/dt : 0.;
        c.previousSpeed=speed;
        double along=clamp(accel/env.gravity+b.velocity.z/max(1.,speed),-2.,2.);
        double incidence=alpha*rad;
        double normal=(gLoad+along*sin(incidence))/max(.7,cos(incidence));
        double trimWeight=clean*blend;
        bool steady=abs(input.pitch)<.02 && abs(stick)<.015 && abs(input.roll)<.05 &&
            abs(w.x)<.1 && abs(w.y)<.07 && abs(alpha)<15 && abs(normal-1)<.45;
        if(trimWeight<.01)c.autoTrim*=exp(-dt*2);
        else if(steady && dt>0){
            // Anticipate the change in tail authority as speed changes.
            // A pure load integrator otherwise lags through long throttle transients.
            double scheduleRate=-1.35*(c.trim.y+c.autoTrim)*accel/max(80.,speed);
            double rate=clamp(scheduleRate+.65*authority*(1-c.curvatureG-normal),-.085,.085);
            if(rate*c.servo.y<0 || abs(c.servo.y)<.95)
                c.autoTrim=clamp(c.autoTrim+dt*trimWeight*rate,-.45,.45);
        }
        pitch+=trimWeight*c.autoTrim;
        c.demand={input.roll,input.pitch,input.yaw};
        auto servo=[&](double &val,double direct,double feedback){
            double goal=clamp(lerp(direct,feedback,blend),-1.,1.);
            val+=clamp(goal-val,-dt*c.slew,dt*c.slew);
        };
        // Track body roll rate through the mixed surfaces. Reduce the request
        // at low equivalent speed, high incidence and in landing configuration.
        double margin=clamp((c.alphaLimit-abs(alpha))/16.,.2,1.);
        double schedule=clamp((eas-50)/130,.25,1.)*margin;
        double rollRequest=input.roll*c.rollRate*lerp(.5,schedule,clean);
        double rollError=(rollRequest-w.x)/c.rollRate;
        // Approximate the deflection needed to balance roll damping. Correct
        // deviations with rate feedback, retaining physical travel limits.
        double feedForward=rollRequest*30./max(100.,speed);
        double rollGain=c.rollGain*clamp(260./max(1.,speed),.48,1.);
        servo(c.servo.x,input.roll,c.trim.x+feedForward+rollGain*rollError);
        servo(c.servo.y,input.pitch,c.trim.y+pitch);
        servo(c.servo.z,input.yaw,c.trim.z+input.yaw+authority*(-.55*w.z+.4*atan2(local.y,max(1.,local.x))));
    }
    const double groundKnots = hypot(b.velocity.x, b.velocity.y) * 3600 / 1852;
    auto ramp = [](double t) {
        t = clamp(t, 0., 1.);
        return t*t*(3-2*t);
    };
    double leftBrake = input.leftToe, rightBrake = input.rightToe;
    if (v.spec.wings && !car.active() && heli.hubs.empty())
    {
        // Preserve total pedal demand while suppressing small rollout imbalances.
        double difference = leftBrake - rightBrake;
        double assist = ramp((groundKnots-10)/70) * (1-ramp((abs(difference)-.10)/.25));
        leftBrake -= .5*difference*assist;
        rightBrake += .5*difference*assist;
    }
    double asiDegrees=0;
    if(combinedAirspeed)
        asiDegrees=gauges::needle(dyn::airdata::indicated(speed,env.atmosphere()));
    if(approach)approach->sample(origin);
    auto read = [&](const Group &g) -> double {
        if(flcs.active){
            if(g.name=="Ailerons")return flcs.servo.x;
            if(g.name=="Stabilators")return flcs.servo.y;
            if(g.name=="Rudder")return -flcs.servo.z;
        }
        const auto &s = g.source;
        int i = g.index;
        // Park powered indicators on bus loss. Pitot, static and mechanical
        // engine instruments continue to follow their physical sources.
        if(!damageSystems.powered() && (s=="RadarAltitude" || s=="FuelQty" ||
            s=="FuelFlow" || s=="EngineTemp"))return 0.;
        if(approach){
            if(s=="ApproachFrequency")return approach->mhz;
            if(s=="ApproachCourse")return round(approach->course);
            if(s=="ApproachBearing")return approach->bearing;
            if(s=="ApproachRange")return approach->distance;
            if(s=="ApproachDeviation")return approach->deviation;
            if(s=="ApproachGlide")return approach->glide;
        }
        if(s=="OxygenLitres")return max(0.,oxygenLitres-oxygenLitresPerHour*time/3600.);
        if (s == "F14SweepGoverner")
            return sweep;
        if (s == "WingSweep")
            return g.units == "Degrees" ? sweep + 20 : 0.;
        if (s=="EngineTemp" && car.cluster.installed && i==int(car.motor) && g.units=="Celsius")
            return car.cluster.coolant;
        if (s == "EngineTemp")
        {
            auto &e = engines.at(i);
            double nominal=e.egtLag>0 ? max(0.,e.indicatedEgt)
                 : e.spool < e.mil ? lerp(e.egtIdle, e.egtMil, e.spool / e.mil)
                                   : lerp(e.egtMil, e.egtAb, (e.spool - e.mil) / (1 - e.mil));
            // Illustrative thermal excursion using the engine's authored EGT span.
            return nominal + damageSystems.temperature * max(0.,e.egtAb-e.egtMil);
        }
        if (s == "TwoAxisInputController")
            return i % 2 ? input.pitch : input.roll;
        if (s == "AirspeedIndicatorController" && g.pairedDial)
            return i ? gauges::machDisk(asiDegrees,machNow) : asiDegrees;
        if (s == "AirspeedIndicatorController")
            return i ? machNow : speed * 3600 / 1852;
        if (s == "RotorTurn")
            return heli.hubs.at(i).turn;
        if (s == "ManifoldPressure"){
            if(!heli.beltClutch)
                return lerp(heli.idlePressure, heli.ratedPressure, heli.throttle);
            // Naturally aspirated intake. At rest the manifold equalizes
            // with local static pressure. Cranking establishes suction.
            double ambient=env.atmosphere().pressure/3386.389;
            double pumping=clamp(heli.engineSpeed()/heli.cutout,0.,1.);
            double demand=heli.running?heli.throttle:0.;
            double manifold=lerp(heli.idlePressure,heli.ratedPressure,demand);
            return lerp(ambient,min(manifold,ambient),pumping);
        }
        if (s == "EngineRPMController")
            return engines.at(i).rpm;
        if (s == "ManifoldPressureIndicatorController")
            return engines.at(i).prop.mp;
        if (s == "Throttle2")
            return hasProps ? propCommand : heli.command;
        if(s=="PropThrottle" || s=="PropGovernorLever" || s=="PropMixture" || s=="PropPitchMeterController"){
            auto &p=engines.at(i).prop;
            if(s=="PropThrottle")return p.powerAxis<0?input.throttle:p.powerAxis;
            if(s=="PropGovernorLever")return p.governorAxis<0?propCommand:p.governorAxis;
            if(s=="PropMixture")return p.mixture;
            return p.disks.empty()?0.:p.disks.front().pitch;
        }
        if (s == "BodyTurnRate")
            return -b.attitude.inverse().rotate(b.omega(b.attitude,b.L)).z/rad;
        if (s == "SideslipAngle")
            return atan2(-local.y,max(1.,hypot(local.x,local.z)))/rad;
        if (s == "BankAngle")
            return atan2(left.z, up.z) / rad;
        if (s == "PitchAngle")
            return asin(clamp(f.z, -1., 1.)) / rad;
        if (s == "DirectionGyro")
            return fmod(atan2(f.x, f.y) / rad + 360, 360);
        // Percent tachometers share the governed reference, even while
        // the crank and rotor turn independently during belt take-up.
        if (s=="EngineSpeed" && g.units=="Percent" && heli.beltClutch && i==int(rotorMotor))
            return heli.engineSpeed()/heli.target;
        if (s == "ShaftRotationVelocity")
            return heli.rpm / heli.target;
        if (s == "WheelRPM")
        {
            auto &wheel = v.spec.wheels.at(i);
            return g.units == "RotationsPerMinute" ? abs(wheel.rate) * 30 / pi
                                                   : velocityUnits(abs(wheel.rate) * wheel.radius, g.units);
        }
        if (s == "EngineSpeed" && g.units == "RotationsPerMinute")
            return engines.at(i).rpm;
        if (s == "Steering")
            return -input.steer;
        if (s == "Accelerator")
            return input.rightToe;
        if (s == "Brake")
            return input.leftToe;
        if (s == "RightToe" && car.active())
            return max(input.rightToe, hasJets ? 0. : input.throttle);
        if (s == "Aileron")
            return input.roll;
        if (s == "Elevator")
            return input.pitch;
        if (s == "TaxiSteering")
        {
            // Linear taxi response, taper to fine directional control on rollout.
            // Retain full lock through walking speed and blend back to the
            // original high-speed limit between 35 and 75 knots.
            double scale = 18 - 6*ramp((groundKnots-35)/40);
            double ratio = max(0., groundKnots-5) / scale;
            return -input.yaw / (1 + ratio*ratio);
        }
        if (s == "Rudder")
            return -input.yaw; // Legacy rudder is positive for right pedal.
        if (s == "Throttle")
            return input.throttle;
        if (s == "ParkingBrake")
            return parking ? 1. : 0.;
        if (s == "LeftToe")
            return max(leftBrake, input.brake);
        if (s == "RightToe")
            return max(rightBrake, input.brake);
        if (s == "Actuator")
            return actuators.at(i).value;
        if (s == "AttdGyroController")
            return i ? asin(clamp(f.z, -1., 1.)) / rad : atan2(left.z, up.z) / rad;
        if (s == "AltimeterController" || s == "AltitudeMSL")
            return env.altitude / .3048;
        if (s == "VerticalSpeedIndicatorController" || s == "VerticalVelocity")
        {
            double fpm=b.velocity.z * 60 / .3048;
            return g.vsiLimit>0?clamp(fpm,-g.vsiLimit,g.vsiLimit):fpm;
        }
        if (s == "AccelerometerController" || s == "Acceleration")
            return gLoad;
        if (s == "DirectionGyroController")
            return fmod(atan2(f.x, f.y) / rad + 360, 360);
        if(s=="ShipDisplayDigit"){
            // True heading (000..359) and speed over ground (00.0 knots).
            int heading=int(round(atan2(f.x,f.y)/rad)+360)%360;
            int tenths=int(clamp(round(hypot(b.velocity.x,b.velocity.y)*36000/1852),0.,999.));
            if(i<0 || i>=6)return 0.;
            return (i<3?heading:tenths)/array<int,3>{100,10,1}[i%3]%10;
        }
        if(s=="ShipTurnRate")return -b.omega(b.attitude,b.L).z*60/rad;
        if (s == "Airspeed")
            return velocityUnits(speed, g.units);
        if (s == "RadarAltitude")
            return radarFeet;
        if (s=="FuelQty" && car.electric && i==int(car.motor))
            return 100*car.energy/car.capacityKWh;
        if (s == "FuelQty" && g.units == "Percent" && i >= 0)
            return 100 * engines.at(i).pounds / max(.01, engines.at(i).capacity);
        if (s == "FuelQty")
            return i < 0 ? v.fuel / .45359237 : engines.at(i).pounds;
        if (s == "EngineSpeed")
            return engines.at(i).rpm / engines.at(i).maxRPM;
        if (s == "FuelFlow")
            return engines.at(i).flow * 3600;
        if (s == "WingAOA"){
            // Jet panel probes sample the same swept arm and sectional flow
            // as the force solver, before any control deflection.
            if(hasJets && !hasProps && i>=0 && i<int(v.spec.panels.size())){
                auto &p=v.spec.panels[i];
                if(p.area>0){
                    V arm=p.arm;
                    if(p.pivot>0){
                        double angle=p.baseSweep+v.sweepDegrees*rad;
                        double length=(abs(arm.y)-p.pivot)/cos(p.baseSweep);
                        arm.x-=length*(sin(angle)-sin(p.baseSweep));
                        arm.y=copysign(p.pivot+length*cos(angle),arm.y);
                    }
                    V rate=b.attitude.inverse().rotate(b.omega(b.attitude,b.L));
                    V flow=local+rate.cross(arm);
                    flow=flow-p.span*flow.dot(p.span);
                    return (atan2(-flow.dot(p.normal),max(.1,flow.x))+p.incidence)/rad;
                }
            }
            return atan2(-local.z, max(.1, local.x)) / rad;
        }
        if (s == "Time" || s == "ClockController")
            return fmod(fmod(origin.hour / 24 + time / 86400, 1.) + 1, 1.);
        return 0;
    };
    if(car.cluster.installed && dt>0)
        car.cluster.advance(dt,env.atmosphere().temperature-273.15,car.cranking,car.running,
            engines.at(car.motor).rpm/car.maxRPM,clamp(input.rightToe,0.,1.),speed);
    clearPose();
    for (auto &g : groups)
    {
        double value;
        if (auto link = propGroups.find(g.name); link != propGroups.end())
        {
            auto [motor, disk] = link->second;
            value = engines.at(motor).prop.disks.at(disk).turn;
        }
        else if (auto it = car.adjustments.find(g.name); it != car.adjustments.end() && g.source == "None")
            value = it->second;
        else if (g.source == "None")
            continue;
        else
            value = read(g);
        applyGroup(g, value, g.source == "Rudder" && !heli.hubs.empty());
    }
    for (auto &p:v.spec.panels) p.angle=p.slatOffset=p.flaperon=0;
    double roll = 0, pitchCommand = 0, rudder = 0, flaps = 0, brake = 0, differential = 0;
    int na = 0, ne = 0, nr = 0, nf = 0, nb = 0;
    for (auto &s : sections)
    {
        double output;
        if (!applySection(s, speed, dt, output))
            continue;
        if (s.target == "MarineRudder")
            engines.at(s.index).rudder = clamp(output / 60., -1., 1.);
        if (s.target == "Rotor")
        {
            auto &hub = heli.hubs.at(s.index);
            if (s.item == "Collective")
                hub.collective = output;
            if (s.item == "Pitch")
                hub.lon = output;
            if (s.item == "Roll")
                hub.lat = output;
        }
        if (s.target == "Motor")
            engines.at(s.index).throttle = output;
        if (s.target == "MainBrakes")
            input.brake = clamp(output, 0., 1.);
        if (s.target == "Steering")
            steering = output * rad;
        if (s.target == "Wheel")
            v.spec.wheels.at(s.index).brake = parking ? 1. : output;
        if (s.target == "Airfoil")
        {
            if (s.item == "Propeller")
                for (auto &motor : engines)
                    for (auto &disk : motor.prop.disks)
                        if (disk.foil == s.index)
                            disk.lever = clamp(output, 0., 1.);
            if (!v.spec.panels.empty() && (s.item=="Angle" ||
                (s.item=="TrailingAppendage" && (s.surface==Section::SurfaceRole::Rudder || (flcs.installed && s.surface==Section::SurfaceRole::Aileron)))))
            {
                auto &p=v.spec.panels.at(s.index);
                double trim=p.control==Panel::Roll ? propTrim.x :
                            p.control==Panel::Pitch ? -propTrim.y :
                            p.control==Panel::Yaw ? propTrim.z : 0.;
                if(flcs.installed && s.surface==Section::SurfaceRole::Aileron)
                    p.flaperon=.52*output;
                else p.angle=output+p.trimScale*trim;
            }
            if (!v.spec.panels.empty() && s.item=="LeadingAppendage")
                v.spec.panels.at(s.index).slatOffset=abs(output-s.bias)/max(1e-9,abs(s.gain*s.mult));
            if (!v.spec.panels.empty() && s.item=="TrailingAppendage" && s.surface==Section::SurfaceRole::Flap)
                v.spec.panels.at(s.index).angle=abs(output-s.bias)/max(1e-9,abs(s.gain*s.mult));
            // Reduce the bound deflections to normalized channels for the aggregate solver.
            double command = (output - s.bias) / max(1e-9, abs(s.gain * s.mult));
            if (s.surface == Section::SurfaceRole::Aileron)
            {
                roll += s.side * command;
                na++;
            }
            if (s.surface == Section::SurfaceRole::Elevator)
            {
                pitchCommand -= command;
                differential += s.side * command;
                ne++;
            }
            if (s.surface == Section::SurfaceRole::Rudder)
            {
                rudder += command;
                nr++;
            }
            if (s.surface == Section::SurfaceRole::Flap)
            {
                flaps += abs(command);
                nf++;
            }
            if (s.surface == Section::SurfaceRole::Airbrake)
            {
                brake += abs(command);
                nb++;
            }
        }
    }
    if (na)
        input.roll = roll / na;
    else if (ne)
        input.roll = differential / ne;
    if (ne)
        input.pitch = pitchCommand / ne;
    if (nr)
        input.yaw = rudder / nr;
    if (ne)
        for (auto &p:v.spec.panels)
            if (p.control==Panel::Pitch)
            {
                    p.differential=p.angle+(input.pitch+propTrim.y)*p.trimScale;
                    if (ne>1 && !na)
                    {
                        double roll=std::copysign(p.trimScale,p.arm.y)*propTrim.x;
                        p.differential+=roll;
                        p.angle+=roll;
                    }
                }
    if (nf)
        input.flaps = flaps / nf;
    // Preserve differential flap travel while allowing a common test setting.
    for (auto &p:v.spec.panels)
        if (p.control==Panel::Flap)
        {
            p.angle-=input.flaps;
            p.slatOffset-=input.flaps;
        }
    if (nb)
        input.speedBrake = brake / nb;
    if (hasProps)
    {
        input.roll = clamp(input.roll + propTrim.x, -1., 1.);
        input.pitch = clamp(input.pitch + propTrim.y, -1., 1.);
        input.yaw = clamp(input.yaw + propTrim.z, -1., 1.);
    }
    // Use the same pivot chain as the rendered wing, starting at its
    // unswept vertex each step so that sweep never accumulates.
    for(auto &c:movingContacts){
        V p=c.rest;
        for(auto &part:damageProfile.surfaces)if(part.sweepNode==c.node&&c.node>=0){
            auto &tip=nodes[part.node];
            double cut=tip.pivot.y;
            if((p.y-cut)*cut>0){
                if(tip.separated)p.y=cut;
                else p.z+=tip.flex.height(p.y);
            }
        }
        for(int id=c.node;id>=0;id=nodes[id].parent){
            auto &n=nodes[id];
            p=n.pivot+n.shift+n.rotation.rotate(p-n.pivot);
        }
        v.spec.contacts.at(c.index).mount=p;
    }
    // Center the fork during the initial gear dwell while the leg is still down.
    if (centerSteeringOnRetract)
        if (auto a = findAct(gearName); a && a->open != a->shut)
            steering *= clamp(1. - 8. * (a->value - a->shut) / (a->open - a->shut), 0., 1.);
    input.steer = steering / .5;
    if (car.active())
    {
        if (parking)
            input.brake = 1;
        for (auto &wheel : v.spec.wheels)
            wheel.motorTorque = 0;
        auto drive = [&](WheelDrive &d, int gear) {
            auto &e = engines.at(d.motor);
            auto command = input;
            command.throttle = e.controlled ? e.throttle : input.rightToe;
            double fuel = e.pounds * .45359237;
            d.tick(v, command, dt, e.rpm, fuel, gear);
            e.flow = dt > 0 ? (e.pounds - fuel / .45359237) / dt : 0;
            e.pounds = fuel / .45359237;
        };
        drive(car, v.gear);
        for (auto &d : car.extra)
            drive(d, d.selectedGear);
        if (!hasJets)
            input.throttle = engines[car.motor].throttle;
        refreshCluster();
        for (auto &n : nodes)
            if (car.indicators.count(n.name))
                n.hidden = car.indicators.at(n.name) != v.gear;
    }
    else
        input.brake = 0;
    input.gear = 1 - amount(gearName);
    if (hasProps || flcs.installed)
        if (auto a = findAct(gearName); a && a->open != a->shut)
            input.gear = clamp((a->open - a->value) / (a->open - a->shut), 0., 1.);
    for (auto &motor : engines)
        for (auto &disk : motor.prop.disks)
            for (int id : disk.blades)
            {
                auto &blade = nodes.at(id);
                V radial = blade.pivot - disk.hub;
                radial = radial - disk.axis * radial.dot(disk.axis);
                if (radial.length() > .001)
                    blade.rotation = Q::rotation(radial.unit() * ((disk.pitch - disk.low) * rad));
                if (blade.parent < 0)
                {
                    auto rotation = Q::rotation(disk.axis * (disk.turn * 2 * pi));
                    V arm = blade.pivot - disk.hub;
                    blade.shift = blade.shift + rotation.rotate(arm) - arm;
                    blade.rotation = rotation * blade.rotation;
                }
            }
    for (auto &e : engines)
        if ((e.jet || !e.prop.disks.empty()) && !e.controlled)
            e.throttle = input.throttle;
    power(v, env, dt);
    if (car.active())
        v.rpm = engines[car.motor].rpm;
    if (!heli.hubs.empty())
    {
        v.hubForces = true;
        for(size_t i=0;i<heli.shafts.size();++i){
            auto &shaft=heli.shafts[i];
            auto &e=engines.at(i);
            double sigma=clamp(env.atmosphere().density/1.225,0.,1.);
            shaft.torque=e.enabled && e.pounds>0 ? shaft.watts*pow(sigma,shaft.lapse)*30/(pi*max(heli.target,heli.rpm)):0.;
            shaft.output=heli.running ? shaft.torque*heli.throttle : 0;
        }
        if(!heli.shafts.empty() && heli.available()<=0){
            heli.running=false;
            heli.starter=false;
            heli.throttle=0;
        }
        if (dt > 0)
            heli.tick(v, env, radarFeet * .3048, dt);
        engines[rotorMotor].rpm = heli.engineSpeed();
        for(size_t i=0;i<heli.shafts.size();++i){
            auto &e=engines.at(i);
            auto &shaft=heli.shafts[i];
            e.rpm=shaft.torque>0?heli.rpm:0;
            e.throttle=shaft.torque>0&&heli.running?heli.throttle:0;
            // PCFS specific consumption in lb/shp-hour, flow in lb/s.
            double watts=shaft.output*heli.rpm*pi/30;
            e.flow=heli.running && shaft.torque>0 ? max(e.idlePph,watts*shaft.psfc/745.7)/3600:0;
            double burn=min(e.pounds,e.flow*dt);
            e.pounds-=burn;v.fuel-=burn*.45359237;
        }
        v.rpm = heli.rpm;
    }
    return input;
}

// Solve once on airborne entry. Probe copies so iterations cannot advance
// fuel, control actuators, or the live airframe.
double Rig::trimPanels(Vehicle &v,const Camera &origin,const Environment &env)
{
    using Vec=vector<double>;
    Vec x={0,0,hasJets?.4:.8,0,0,0}, lo={-.25,-.15,0,-1,-1,-1}, hi={.35,.15,1,1,1,1};
    for (auto &e:engines) if (!e.prop.disks.empty())
    {
        x.push_back(.5);
        lo.push_back(0);
        hi.push_back(1);
    }
    const Q heading=v.body.attitude;
    auto air=env.atmosphere();
    sweep=scheduledSweep((v.body.velocity-env.wind).length()/sqrt(401.87*air.temperature),0);
    auto initialize=[&](Rig &rig,const Rigid &b,const Vec &z)
    {
        for (auto &e:rig.engines) if (e.jet) e.spool=e.throttle;
        size_t i=6;
        Vec f(z.size());
        for (auto &e:rig.engines) if (!e.prop.disks.empty())
        {
            auto &first=e.prop.disks.front();
            f[i]=e.rpm=lerp(first.minRPM,e.maxRPM,first.lever);
            for (auto &d:e.prop.disks)
            {
                d.pitch=lerp(d.low,d.high,z[i]);
                double speed=b.attitude.rotate(d.axis).dot(b.velocity-env.wind);
                for (int n=0;n<12;n++)
                    d.loads(abs(e.rpm*pi/30*d.ratio),speed,air.density,sqrt(401.87*air.temperature),.07);
            }
            ++i;
        }
        return f;
    };
    auto residual=[&](const Vec &z)
    {
        Rig rig=*this;
        Vehicle trial=v;
        auto &b=trial.body;
        b.force=b.torque={};
        b.attitude=heading*Q::rotation(Z*(-z[1]))*Q::rotation(Y*(-z[0]));
        rig.propTrim={z[3],z[4],z[5]};
        Controls u{};
        u.throttle=z[2];
        if(rig.flcs.installed){
            // Trim through the same section mixer as FlightLab, including differential tails.
            rig.flcs.active=false;
            rig.propTrim={};
            u.roll=z[3];u.pitch=z[4];u.yaw=z[5];
        }
        rig.evaluate(u,trial,origin,env,0);
        auto f=initialize(rig,b,z);
        size_t i;
        auto cmd=rig.evaluate(u,trial,origin,env,step);
        trial.applyForces(cmd,env);
        i=6;
        for (auto &e:rig.engines) if (!e.prop.disks.empty())
        {
            f[i]=(e.rpm-f[i])/(step*e.maxRPM);
            ++i;
        }
        double weight=b.mass*env.gravity;
        V m=b.attitude.inverse().rotate(b.torque)*(1/(weight*v.spec.span));
        V force=heading.inverse().rotate(b.force)*(1/weight);
        f[0]=force.z; f[1]=force.y; f[2]=force.x;
        f[3]=m.x; f[4]=m.y; f[5]=m.z;
        return f;
    };
    trimResidual=solveBalance(x,lo,hi,residual);
    if(flcs.installed){
        flcs.autoTrim=flcs.previousSpeed=0;
        flcs.trim=flcs.servo={x[3],x[4],x[5]};
        propTrim={};
    }else propTrim={x[3],x[4],x[5]};
    v.body.attitude=heading*Q::rotation(Z*(-x[1]))*Q::rotation(Y*(-x[0]));
    Controls input{};
    input.throttle=x[2];
    evaluate(input,v,origin,env,0);
    initialize(*this,v.body,x);
    return x[2];
}
} // namespace fleet
