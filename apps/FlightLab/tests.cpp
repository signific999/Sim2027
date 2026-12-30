#include "src/simulation/aerodynamics/air_data.h"
#include "lab.h"
#include "src/vehicles/pcfs.h"
#include <thread>
#include <mutex>
#include <numeric>
namespace lab
{
using namespace fleet;
using namespace dyn;
double numeric(string s)
{
    size_t n = 0;
    double x;
    try
    {
        x = stod(s, &n);
    }
    catch (...)
    {
        throw runtime_error("Expected number: " + s);
    }
    if (!isfinite(x) || n != s.size())
        throw runtime_error("Invalid number: " + s);
    return x;
}
fs::path definition(string id)
{
    fs::path p = id;
    if (!fs::is_regular_file(p))
        p = fs::path("vehicles") / id;
    if (fs::is_directory(p))
    {
        auto files = definitions(p);
        if (!files.empty())
            p = files.front();
    }
    if (!fs::is_regular_file(p))
        throw runtime_error("No vehicle definition for " + id);
    return fs::absolute(p);
}
Model model(string id, bool reload)
{
    static mutex lock;
    lock_guard guard(lock);
    static fs::path saved;
    static fs::file_time_type time;
    static Model cached;
    auto path = definition(id);
    auto stamp = fs::last_write_time(path);
    if (!reload && saved==path)
        for (auto &[polar,modified]:cached.spec.polarFiles)
            if (fs::last_write_time(polar)!=modified) reload=true;
    if (reload || saved != path || stamp != time)
    {
        auto xml = pilot::Element::read(path);
        auto m = legacy::assemble(path, xml, "", true);
        if(m.native->heli.hubs.empty()&&!m.native->car.active()&&(!m.spec.wings||(!m.native->hasProps&&!m.native->hasJets)))
            throw runtime_error("Choose a fixed-wing aircraft, helicopter or wheeled automobile");
        // Aircraft with moving ground contacts need the same node transforms
        // as the simulator, even when no mesh is drawn.
        auto &r = *m.native;
        if(r.movingContacts.empty()){
            for (auto &s : r.sections)
                s.nodes.clear();
            r.nodes.clear();
        }
        for (auto &e : r.engines)
            for (auto &d : e.prop.disks)
                d.blades.clear();
        r.batches.clear();
        cached = move(m);
        saved = path;
        time = stamp;
    }
    return cached;
}
using namespace dyn::airdata;
double factor(string unit, Air a)
{
    if (unit == "mph")
        return .44704;
    if (unit == "kt")
        return 1852. / 3600;
    if (unit == "mps")
        return 1;
    if (unit == "mach")
        return sqrt(401.87 * a.temperature);
    if (unit == "keas")
        return 1852. / 3600 * sqrt(1.225 / a.density);
    throw runtime_error("Speed unit must be mph, kt, mps, mach or keas");
}
struct Bench
{
    Rig rig;
    Vehicle v;
    Camera camera{};
    Environment env;
    Controls input{}, cmd{};
    double tas, alt, gear, flaps;
    V propForce, propMoment;
    Bench(const Model &m, const Request &request) : rig(*m.native), v(m.spec)
    {
        rig.flcs.active=false; // Identify and trim the bare airframe.
        const auto &a = request.values;
        auto val = [&](string k, double lo, double hi) {
            double x = a.at(k);
            if (!(x >= lo && x <= hi))
                throw runtime_error(k + " outside supported range");
            return x;
        };
        alt = env.altitude = val("altitude", -1500, 85000) * .3048;
        env.gravity = 9.80665 * pow(6371000. / (6371000 + alt), 2);
        env.isaOffsetK = val("isa", -80, 80);
        auto atmosphere = env.atmosphere();
        double speed = val("speed", 0, 5000);
        tas = request.unit == "kias"
                  ? sqrt(401.87 * atmosphere.temperature) *
                        machForPressure(101325 / atmosphere.pressure * pitot(speed * 1852 / 3600 / 340.294))
                  : speed * factor(request.unit, atmosphere);
        if (tas > 1600)
            throw runtime_error("Airspeed exceeds 1600 m/s");
        gear = val("gear", 0, 1);
        flaps = val("flaps", 0, 1);
        rig.startup(runwayTest(request.test), "", &v);
        if (!v.spec.panels.empty())
            rig.sweep=rig.scheduledSweep(tas/sqrt(401.87*atmosphere.temperature),flaps);
        rig.propCommand = val("prop", 0, 1);
        input.throttle = val("throttle", 0, 1);
        input.roll = val("roll", -1, 1);
        input.pitch = val("pitch", -1, 1);
        input.yaw = val("yaw", -1, 1);
        v.fuel = 0;
        for (auto &e : rig.engines)
        {
            e.pounds *= val("fuel", 0, 1);
            v.fuel += e.pounds * .45359237;
        }
        v.spec.dry += val("ballast", 0, 100000) * .45359237;
        v.body.mass = v.spec.dry + v.fuel;
        pose(val("alpha", -90, 90) * rad, val("beta", -80, 80) * rad,
             {val("p", -1200, 1200) * rad, -val("q", -1200, 1200) * rad, val("r", -1200, 1200) * rad});
    }
    void pose(double alpha, double beta, V rates = {})
    {
        auto &b = v.body;
        b.attitude = Q::rotation(Z * (-beta)) * Q::rotation(Y * (-alpha));
        b.velocity = X * tas;
        b.L = b.attitude.rotate({rates.x * b.inertia.x, rates.y * b.inertia.y, rates.z * b.inertia.z});
        b.force = b.torque = {};
    }
    void evaluate(double dt)
    {
        auto &b = v.body;
        b.force = b.torque = {};
        env.altitude = camera.alt = alt + b.position.z;
        if(rig.flcs.installed){
            auto &a=rig.act(rig.gearName);
            a.target=a.value=lerp(a.open,a.shut,gear);
        }
        cmd = rig.evaluate(input, v, camera, env, dt);
        cmd.gear = gear;
        cmd.flaps = flaps;
        if (flaps>rig.sweepThreshold && rig.sweepRate>0)
            v.sweepDegrees=rig.sweep=min(rig.sweep,max(0.,rig.sweepLimit-20));
        propForce = b.force;
        propMoment = b.torque;
    }
    void loads()
    {
        evaluate(step);
        v.applyForces(cmd, env);
    }
    // At a prescribed speed, settle the shaft, governor and inflow while the balance holds the airframe.
    void settle(double seconds)
    {
        evaluate(0);
        for (auto &e : rig.engines)
        {
            e.spool = e.throttle;
            if (e.prop.disks.empty())
                continue;
            auto fuel = e.pounds;
            for (int k = 0; k < int(seconds / step); k++)
            {
                v.body.force = v.body.torque = {};
                v.wakes.clear();
                rig.propPower(e, v, env, step);
                e.pounds = fuel;
            }
        }
        loads();
    }
    // A governed shaft is in equilibrium when the residual acceleration is zero.
    // Extend the pitch coordinate past its stops with off-governor RPM.
    using Vec = vector<double>;
    Vec balance(const Vec &x, double path = 0)
    {
        if (!v.spec.panels.empty())
            rig.sweep=rig.scheduledSweep(tas/sqrt(401.87*env.atmosphere().temperature),flaps);
        pose(x[0], x[1]);
        if (path != 0)
        {
            auto rotation = Q::rotation(Y * (-path));
            v.body.attitude = rotation * v.body.attitude;
            v.body.velocity = rotation.rotate(v.body.velocity);
        }
        input.throttle = x[2];
        input.roll = x[3];
        input.pitch = x[4];
        input.yaw = x[5];
        evaluate(0);
        auto a = env.atmosphere();
        auto &b = v.body;
        auto q = b.attitude;
        size_t j = 6;
        Vec error(x.size());
        for (auto &e : rig.engines)
        {
            e.spool = e.throttle;
            if (e.prop.disks.empty())
                continue;
            auto &first = e.prop.disks.front();
            double command = lerp(first.minRPM, e.maxRPM, first.lever);
            double fraction = clamp(x[j], 0., 1.);
            e.rpm = command * (1 + x[j] - fraction);
            error[j++] = e.rpm;
            for (auto &d : e.prop.disks)
            {
                d.pitch = lerp(d.low, d.high, fraction);
                d.inflow = 0;
                double axial = q.rotate(d.axis).dot(b.velocity);
                for (int n = 0; n < 10; n++)
                    d.loads(abs(e.rpm * pi / 30 * d.ratio), axial, a.density, sqrt(401.87 * a.temperature), .07);
            }
        }
        loads();
        j = 6;
        for (auto &e : rig.engines)
            if (!e.prop.disks.empty())
            {
                error[j] = (e.rpm - error[j]) / (step * e.maxRPM);
                j++;
            }
        double weight = b.mass * env.gravity;
        V m = q.inverse().rotate(b.torque) * (1 / (weight * v.spec.span));
        error[0] = b.force.z / weight;
        error[1] = b.force.y / weight;
        error[2] = b.force.x / weight;
        error[3] = m.x;
        error[4] = m.y;
        error[5] = m.z;
        return error;
    }
    double trim(bool maximum = false, bool climb = false)
    {
        auto &a = v.spec.aero;
        double qs = .5 * env.atmosphere().density * tas * tas * v.spec.area;
        if (qs < 1)
        {
            loads();
            return 1;
        }
        double cl = v.body.mass * env.gravity / qs;
        Vec x = {clamp((cl - a.zeroLift - .55 * flaps) / a.liftSlope, -.18, .27), 0, .65, 0, 0, 0};
        // Start on the rising dry-thrust curve. A large first Newton step
        // from military power can land on the flat idle segment.
        if (rig.hasJets && !v.spec.panels.empty())
        {
            x[2]=.35;
            // Start off center for squared pedal mappings with zero slope at neutral.
            x[5]=.05;
        }
        Vec lo = {-.25, -.35, 0, -1, -1, -1}, hi = {.32, .35, 1, 1, 1, 1};
        for (auto &e : rig.engines)
            if (!e.prop.disks.empty())
            {
                x.push_back(.35);
                lo.push_back(-.9);
                hi.push_back(1.45);
            }
        if (maximum)
        {
            lo[2] =
                max(20., sqrt(2 * v.body.mass * env.gravity / (env.atmosphere().density * v.spec.area * a.maxLift))) /
                300.;
            hi[2] = 4.;
            x[2] = max(lo[2], rig.hasProps ? .55 * cbrt(1.225 / env.atmosphere().density) : 1.25);
            x[0] =
                clamp((v.body.mass * env.gravity / (.5 * env.atmosphere().density * pow(300 * x[2], 2) * v.spec.area) -
                       a.zeroLift) /
                          a.liftSlope,
                      -.15, .2);
            fill(x.begin() + 6, x.end(), .52);
        }
        if (climb)
        {
            x[2] = .08;
            lo[2] = -.4;
            hi[2] = 1.49;
        }
        auto initial = rig.engines;
        auto residual = [&](const Vec &z) {
            rig.engines = initial;
            auto state = z;
            if (maximum)
            {
                tas = 300 * z[2];
                state[2] = 1;
            }
            if (climb)
                state[2] = 1;
            return balance(state, climb ? z[2] : 0);
        };
        if (!maximum || !rig.hasProps)
            return dyn::solveBalance(x,lo,hi,residual);
        // Full power can balance drag on both sides of the power curve.
        // Try several governor states and keep the fastest converged root.
        Vec best = x;
        double error = numeric_limits<double>::infinity();
        for (double pitch : {.52, .35, .65, .8})
        {
            Vec trial = x;
            fill(trial.begin() + 6, trial.end(), pitch);
            double norm = dyn::solveBalance(trial,lo,hi,residual);
            if (isfinite(norm) && (error >= .001 ? norm < error : norm < .001 && trial[2] > best[2]))
            {
                best = trial;
                error = norm;
            }
        }
        residual(best);
        return error;
    }
    Row sample()
    {
        auto &b = v.body;
        auto q = b.attitude;
        auto inv = q.inverse();
        auto a = env.atmosphere();
        V speed = inv.rotate(b.velocity), rate = inv.rotate(b.omega(q, b.L));
        V f = inv.rotate(b.force), m = inv.rotate(b.torque), pm = inv.rotate(propMoment);
        V aero = b.force - propForce + Z * (b.mass * env.gravity);
        double qs = .5 * a.density * b.velocity.dot(b.velocity) * v.spec.area;
        double lift = aero.dot(b.velocity.unit().cross(q.rotate(Y)).unit());
        double drag = -aero.dot(b.velocity.unit());
        double rpm = 0, mp = 0, blade = 0, flow = 0, propRPM = 0;
        for (auto &e : rig.engines)
        {
            flow += e.flow * 3600;
            rpm += e.rpm / rig.engines.size();
            if (!e.prop.disks.empty())
            {
                auto &d = e.prop.disks.front();
                mp = e.prop.mp;
                blade = d.pitch;
                propRPM = e.rpm * d.ratio;
            }
        }
        double shaft = 0, torque = 0, tip = 0;
        for (auto &e : rig.engines)
            for (auto d : e.prop.disks)
            {
                V local = speed + rate.cross(d.hub);
                double axial = local.dot(d.axis), omega = abs(e.rpm * pi / 30 * d.ratio);
                double sound = sqrt(401.87 * a.temperature);
                double load = d.loads(omega, axial, a.density, sound, 0).second;
                torque += load;
                shaft += omega * load;
                tip = max(tip, hypot(omega * d.radius, axial) / sound);
            }
        double bank = atan2(q.rotate(Y).z, q.rotate(Z).z) / rad;
        Row row{{"Altitude_ft", env.altitude / .3048},
                {"TAS_mps", speed.length()},
                {"SweepTravel_deg",v.sweepDegrees},
                {"KIAS", indicated(speed.length(), a)},
                {"Mach", speed.length() / sqrt(401.87 * a.temperature)},
                {"Temperature_C", a.temperature - 273.15},
                {"Density_kgm3", a.density},
                {"Pressure_Pa", a.pressure},
                {"Path_deg", atan2(b.velocity.z, hypot(b.velocity.x, b.velocity.y)) / rad},
                {"Alpha_deg", atan2(-speed.z, speed.x) / rad},
                {"Beta_deg", atan2(speed.y, hypot(speed.x, speed.z)) / rad},
                {"Roll_dps", rate.x / rad},
                {"Pitch_dps", -rate.y / rad},
                {"Yaw_dps", rate.z / rad},
                {"Bank_deg", bank},
                {"Pitch_deg", asin(clamp(q.rotate(X).z, -1., 1.)) / rad},
                {"Heading_deg", atan2(q.rotate(X).y, q.rotate(X).x) / rad},
                {"Lift_N", lift},
                {"Drag_N", drag},
                {"CL", qs > 0 ? lift / qs : 0},
                {"CD", qs > 0 ? drag / qs : 0},
                {"L_over_D", drag > 0 ? lift / drag : 0},
                {"Fx_N", f.x},
                {"Fy_N", f.y},
                {"Fz_N", f.z},
                {"Mx_Nm", m.x},
                {"My_Nm", m.y},
                {"Mz_Nm", m.z},
                {"PropulsionX_N", inv.rotate(propForce).x},
                {"PropulsionRoll_Nm", pm.x},
                {"PropulsionPitch_Nm", pm.y},
                {"PropulsionYaw_Nm", pm.z},
                {"AirframeRoll_Nm", m.x - pm.x},
                {"AirframePitch_Nm", m.y - pm.y},
                {"AirframeYaw_Nm", m.z - pm.z},
                {"G", f.z / (env.gravity * b.mass) + q.rotate(Z).z},
                {"Climb_fpm", b.velocity.z * 60 / .3048},
                {"Throttle", input.throttle},
                {"Aileron", cmd.roll},
                {"Elevator", cmd.pitch},
                {"Rudder", cmd.yaw},
                {"Gear", gear},
                {"Flaps", flaps},
                {"Shaft_kW", shaft * .001},
                {"PropTorque_Nm", torque},
                {"TipMach", tip},
                {"PropEfficiency", shaft > 0 ? propForce.dot(b.velocity) / shaft : 0},
                {"RPM", rpm},
                {"Blade_deg", blade},
                {"Manifold_inHg", mp},
                {"PropRPM", propRPM},
                {"Fuel_lbph", flow},
                {"Mass_kg", b.mass},
                {"ExcessPower_kW", b.force.dot(b.velocity) * .001}};
        if (rig.engines.size() > 1)
            for (size_t i = 0; i < rig.engines.size(); ++i)
            {
                auto &e = rig.engines[i];
                if (e.prop.disks.empty()) continue;
                string prefix = "Engine" + to_string(i + 1) + "_";
                row[prefix + "RPM"] = e.rpm;
                row[prefix + "PropRPM"] = e.rpm * e.prop.disks.front().ratio;
                row[prefix + "Thrust_N"] = e.force;
                row[prefix + "Manifold_inHg"] = e.prop.mp;
            }
        return row;
    }
};

#include "runway.inl"
bool dynamicTest(string name)
{
    return name=="throttle-step" || name == "doublet" || name.ends_with("-rate");
}
vector<Row> experiment(const Model &m, const Request &request, atomic_bool *cancel)
{
    Bench b(m, request);
    auto &a = request.values;
    auto mode = request.test;
    if (runwayTest(mode)) return runway(b,request,cancel);
    double residual = 0;
    if (mode == "stall")
    {
        // Peak aerodynamic CL in a quasi-static, wings-level sweep. Use the
        // engine's forces, excluding the thrust vector and gravity.
        double best = 0, angle = 0;
        b.tas = 80;
        b.input = {};
        for (int k = 0; k <= 360; k++)
        {
            b.pose(k * .1 * rad, 0);
            b.v.applyForces(Controls{.flaps = b.flaps, .gear = b.gear}, b.env);
            auto &body = b.v.body;
            double cl = (body.force.z - b.propForce.z + body.mass * b.env.gravity) /
                        (.5 * b.env.atmosphere().density * b.tas * b.tas * b.v.spec.area);
            if (cl > best)
            {
                best = cl;
                angle = k * .1;
            }
        }
        if (!(best > 0))
            throw runtime_error("No positive lift in stall sweep");
        auto air = b.env.atmosphere();
        double speed =
            sqrt(2 * b.v.body.mass * b.env.gravity / (air.density * m.spec.area * best));
        return {{{"StallSpeed", request.unit == "kias" ? indicated(speed, air) : speed / factor(request.unit, air)},
                 {"Mass_kg", b.v.body.mass},
                 {"TAS_mps", speed},
                 {"KIAS", indicated(speed, air)},
                 {"Valid", 1},
                 {"CL", best},
                 {"Alpha_deg", angle},
                 {"Altitude_ft", b.alt / .3048},
                 {"Density_kgm3", air.density}}};
    }
    if (a.at("duration") < step || a.at("duration") > 120 || a.at("hold") < step || a.at("settle") < 0 ||
        a.at("settle") > 60 || abs(a.at("input")) > 1 || (dynamicTest(mode) && a.at("hold") > a.at("duration")))
        throw runtime_error("Invalid maneuver duration, settling time or input");
    if (mode == "polar" || mode == "tunnel" || mode == "propeller" || (request.untrimmed && dynamicTest(mode)))
    {
        b.settle(a.at("settle"));
    }
    else
        residual = b.trim(mode == "max-speed", mode == "climb");
    auto first = b.sample();
    first["Residual"] = residual;
    first["Valid"] = isfinite(residual) && residual < .001;
    if (mode == "max-speed")
        first["MaxSpeed"] = request.unit == "kias" ? indicated(b.tas, b.env.atmosphere())
                                                   : b.tas / factor(request.unit, b.env.atmosphere());
    if ((mode == "envelope" || mode == "map") && first["Valid"])
    {
        b.input.throttle = 1;
        b.settle(a.at("settle"));
        auto full = b.sample();
        first["ExcessPower_kW"] = full.at("ExcessPower_kW");
        first["SpecificExcessPower_mps"] = 1000 * full.at("ExcessPower_kW") / (b.v.body.mass * b.env.gravity);
        first["ClimbEstimate_fpm"] = first["SpecificExcessPower_mps"] * 60 / .3048;
        first["AvailableThrust_N"] = full.at("PropulsionX_N");
    }
    if (!dynamicTest(mode) || !first["Valid"])
        return {first};
    vector<Row> history;
    Controls base = b.input;
    auto &fc=b.rig.flcs;
    fc.active=fc.installed && !std::getenv("SIM2027_F16_DIRECT");
    if(fc.active){
        fc.servo=fc.trim={base.roll,base.pitch,base.yaw};
        base.roll=base.pitch=base.yaw=0;
    }
    auto &body = b.v.body;
    double duration = a.at("duration"), hold = a.at("hold"), peak = 0, yaw = 0, minHeight = 0, roll90 = -1,
           roll180 = -1, bank = 0, oldBank = first.at("Bank_deg"), last = 0, sum = 0;
    int count = 0;

    for (int i = 0; i <= int(round(duration / step)); i++)
    {
        if (cancel && *cancel)
            throw runtime_error("Cancelled");
        double t = i * step;
        b.input = base;
        double delta = t < hold ? a.at("input") : 0;
        if (mode == "doublet" && t >= hold * .5)
            delta = -delta;
        auto &lever = mode == "roll-rate" ? b.input.roll : mode == "yaw-rate" ? b.input.yaw : b.input.pitch;
        if(mode=="throttle-step")b.input.throttle=clamp(base.throttle+delta,0.,1.);
        else lever = clamp(lever + delta, -1., 1.);
        b.loads();
        V w = body.attitude.inverse().rotate(body.omega(body.attitude, body.L));
        double measured = (mode == "roll-rate" ? w.x : mode == "yaw-rate" ? w.z : -w.y) / rad;
        if (!isfinite(measured) || !isfinite(body.velocity.length()) || body.velocity.length() > 2500)
            throw runtime_error("Unstable integration");
        if (abs(measured) > abs(peak))
            peak = measured;
        yaw = max(yaw, abs(w.z / rad));
        minHeight = min(minHeight, body.position.z);
        double current = atan2(body.attitude.rotate(Y).z, body.attitude.rotate(Z).z) / rad;
        bank += remainder(current - oldBank, 360.);
        oldBank = current;
        if (abs(bank) >= 90 && roll90 < 0)
            roll90 = t;
        if (abs(bank) >= 180 && roll180 < 0)
            roll180 = t;
        if (t >= .75 * hold && t < hold)
        {
            sum += measured;
            count++;
        }
        if (i == 1)
            first["InitialAccel_dps2"] = (measured - last) / step;
        last = measured;
        if (request.trace)
        {
            auto row = b.sample();
            row["Time_s"] = t;
            row["Valid"] = 1;
            row["Residual"] = residual;
            row["Travel_deg"] = bank;
            if(fc.installed){
                row["FBW"]=fc.active;
                row["StickPitch"]=b.input.pitch;
                row["FilteredPitch"]=fc.pitchStick;
                row["LoadBias"]=fc.loadBias;
                row["AutoTrim"]=fc.autoTrim;
                row["RollServo"]=fc.servo.x;
                row["PitchServo"]=fc.servo.y;
                row["StickRoll"]=b.input.roll;
                row["SurfacePitch"]=b.cmd.pitch;
                row["SurfaceRoll"]=b.cmd.roll;
                row["SurfaceYaw"]=b.cmd.yaw;
            }
            history.push_back(move(row));
        }
        if(fc.active)b.rig.gLoad=b.sample().at("G");
        body.integrate(step);
    }
    if (request.trace)
        return history;
    first["Peak_dps"] = peak;
    first["LateRate_dps"] = sum / max(1, count);
    first["Time90_s"] = roll90;
    first["Time180_s"] = roll180;
    first["PeakYaw_dps"] = yaw;
    first["HeightLoss_m"] = -minHeight;
    first["EndRate_dps"] = last;
    return {first};
}
vector<double> rangeValues(string text)
{
    replace(text.begin(), text.end(), ':', ' ');
    istringstream stream(text);
    string a, b, c, extra;
    if (!(stream >> a >> b >> c) || stream >> extra)
        throw runtime_error("Expected start:end:step");
    double x = numeric(a), end = numeric(b), inc = numeric(c);
    if (!inc || !isfinite((end - x) / inc) || (end - x) / inc < 0 || (end - x) / inc > 1999)
        throw runtime_error("Invalid range or more than 2000 points");
    vector<double> values;
    for (int i = 0; i <= int(floor((end - x) / inc + 1e-8)); i++)
        values.push_back(x + i * inc);
    return values;
}
#include "road.inl"
#include "hover_pilot.inl"
#include "helicopter.inl"
Result run(Request req, atomic_bool *cancel)
{
    auto start = chrono::steady_clock::now();
    if (!heliTest(req.test) && !roadTest(req.test) && find(tests.begin(), tests.end(), req.test) == tests.end())
        throw runtime_error("Unknown test " + req.test);
    auto &a = req.values;
    if (a.at("duration") <= 0 || a.at("duration") > 120 || a.at("hold") <= 0 || a.at("settle") < 0 ||
        a.at("settle") > 60 || abs(a.at("input")) > 1)
        throw runtime_error("Check duration, hold, input and settling time");
    if (dynamicTest(req.test) && a.at("hold") > a.at("duration"))
        throw runtime_error("Hold must fit inside duration");
    auto m = model(req.vehicle, req.reload);
    if(heliTest(req.test))return helicopterRun(m,req,cancel);
    if(!m.native->heli.hubs.empty())throw runtime_error("Choose a helicopter test");
    if(roadTest(req.test))return roadRun(m,req,cancel);
    if(m.native->car.active()&&!m.spec.wings)throw runtime_error("Choose an automobile test");
    legacy::applyFlightDynamics(m.spec.aero, req.overrides);
    Result out;
    out.source = definition(req.vehicle).string();
    out.modified = fs::last_write_time(out.source);
    for (auto &[name, p] : legacy::flightParameters(m.spec.aero))
    {
        bool panels=!m.spec.panels.empty();
        if (panels && (name=="CL0" || name=="LiftSlope" || name=="MaxLift"))
            out.startup[name]=*p;
        if (panels && name!="Cd0" && name!="Induced" && name!="Downwash" &&
            name!="LiftScale" && !name.ends_with("Authority")) continue;
        if (!panels && (name=="LiftScale" || name=="Downwash")) continue;
        out.parameters[name] = *p;
    }
    for (auto &[key,value]:req.overrides)
        if (!out.parameters.count(key)) throw runtime_error(key+" is inactive for this aerodynamic model");
    if (req.test == "propeller" && !m.native->hasProps)
        throw runtime_error("Select a propeller aircraft");
    if (req.test == "map")
    {
        if (req.altitudes.empty())
            req.altitudes = "0:35000:2500";
        if (req.range.empty())
        {
            req.sweep = "speed";
            req.range = m.native->hasProps ? "100:450:10" : "180:850:20";
        }
    }
    if (req.test == "polar" && req.range.empty())
    {
        req.sweep = "alpha";
        req.range = "-6:24:1";
    }
    if (req.test == "sensitivity")
    {
        if (!out.parameters.count(req.parameter))
            throw runtime_error("Select a coefficient for sensitivity");
        req.sweep = req.parameter;
        if (req.range.empty())
            req.range = "-10:10:2";
    }
    if (!req.range.empty() && !req.untrimmed &&
        (dynamicTest(req.test) || req.test == "trim" || req.test == "climb" || req.test == "envelope" ||
         req.test == "max-speed"))
    {
        for (string field : {"roll", "pitch", "yaw", "alpha", "beta", "p", "q", "r", "throttle"})
            if (req.sweep == field)
                throw runtime_error("Trim solves " + field + ". Use tunnel or Skip trim for a prescribed input.");
    }
    if (req.trace && ((!dynamicTest(req.test) && !runwayTest(req.test)) || !req.range.empty()))
        throw runtime_error("Time history needs one maneuver without a range");
    bool sensitivity = req.test == "sensitivity";
    auto points = req.range.empty() ? vector<double>{a.at("speed")} : rangeValues(req.range);
    if (!req.range.empty() && !sensitivity && !a.count(req.sweep))
        throw runtime_error("Unknown sweep " + req.sweep);
    if ((req.test == "max-speed" || req.test == "stall") && req.sweep == "speed" && !req.range.empty())
        throw runtime_error("Sweep altitude for maximum speed");
    out.x = req.trace              ? "Time_s"
            : sensitivity          ? "Change_pct"
            : req.range.empty()    ? "Speed_" + req.unit
            : req.sweep == "speed" ? "Speed_" + req.unit
                                   : req.sweep;
    if (req.range.empty() && (req.test == "stall" || req.test == "max-speed"))
        out.x = "altitude";
    out.y = req.trace                                       ? (req.test=="throttle-step" ? "G" : req.test == "roll-rate"  ? "Roll_dps"
                                                               : req.test == "yaw-rate" ? "Yaw_dps"
                                                                                        : "Pitch_dps")
            : dynamicTest(req.test) || sensitivity          ? "Peak_dps"
            : req.test == "polar"                           ? "CL"
            : req.test == "max-speed"                       ? "MaxSpeed"
            : req.test == "climb"                           ? "Climb_fpm"
            : req.test == "stall"                           ? "StallSpeed"
            : (req.test == "envelope" || req.test == "map") ? "SpecificExcessPower_mps"
            : req.test == "trim"                            ? "Throttle"
                                                            : "PropulsionX_N";
    if (runwayTest(req.test))
    {
        if (!req.range.empty() && (req.sweep=="speed" || req.sweep=="gear" || req.sweep=="alpha" ||
            req.sweep=="beta" || req.sweep=="p" || req.sweep=="q" || req.sweep=="r"))
            throw runtime_error("Runway tests start from rest on the gear");
        if (!req.trace && req.range.empty()) out.x="altitude";
        out.y=req.trace?"Ground_kt":req.test=="gear-roll"?"PeakYaw_dps":req.test=="taxi"?"PeakGround_kt":"Run_m";
    }
    vector<double> altitudes{a.at("altitude")};
    if (!req.altitudes.empty())
    {
        if (req.sweep != "speed" || req.range.empty() || req.trace || req.test == "max-speed")
            throw runtime_error("A grid requires a speed sweep");
        altitudes = rangeValues(req.altitudes);
        out.columns = points.size();
    }
    size_t total = points.size() * altitudes.size();
    if (total > 10000)
        throw runtime_error("Grid limit is 10000 conditions");
    vector<vector<Row>> rows(total);
    atomic_size_t next = 0;
    exception_ptr failure;
    mutex errors;
    auto worker = [&] {
        try
        {
            for (;;)
            {
                size_t slot = next++;
                if (slot >= total)
                    break;
                size_t i = slot % points.size();
                if (cancel && *cancel)
                    throw runtime_error("Cancelled");
                auto r = req;
                r.values["altitude"] = altitudes[slot / points.size()];
                Model trial = m;
                if (sensitivity)
                {
                    *legacy::flightParameters(trial.spec.aero).at(req.parameter) *= 1 + points[i] * .01;
                    legacy::applyFlightDynamics(
                        trial.spec.aero,
                        {{req.parameter, to_string(*legacy::flightParameters(trial.spec.aero).at(req.parameter))}});
                    r.test = req.parameter.starts_with("Pitch") ? "pitch-rate"
                             : req.parameter.starts_with("Yaw") ? "yaw-rate"
                                                                : "roll-rate";
                }
                else if (!req.range.empty())
                    r.values[req.sweep] = points[i];
                rows[slot] = experiment(trial, r, cancel);
                for (auto &row : rows[slot])
                {
                    if (!req.trace)
                        row[out.x] = req.range.empty() && (runwayTest(req.test) || req.test == "stall" || req.test == "max-speed")
                                         ? a.at("altitude")
                                         : points[i];
                    else if (!row.count("Time_s"))
                        throw runtime_error("Trim failed. Choose a different speed or use --untrimmed.");
                    if (!row.at("Valid"))
                        row.erase(out.y);
                    for (auto &[key, value] : row)
                        if (!isfinite(value))
                            throw runtime_error("Non-finite measurement " + key);
                }
            }
        }
        catch (...)
        {
            lock_guard guard(errors);
            if (!failure)
                failure = current_exception();
            next = total;
        }
    };
    int jobs = req.jobs > 0 ? req.jobs : int(thread::hardware_concurrency());
    vector<jthread> threads;
    for (int i = 1; i < clamp(jobs, 1, min(16, int(total))); i++)
        threads.emplace_back(worker);
    worker();
    threads.clear();
    if (failure)
        rethrow_exception(failure);
    for (auto &part : rows)
        for (auto &row : part)
            out.rows.push_back(move(row));
    out.ms = chrono::duration<double, milli>(chrono::steady_clock::now() - start).count();
    return out;
}
// Isolate one panel so the measured differences have a closed-form answer.
// Use private curves and leave the aircraft's shared tables untouched.
static void checkPanelLoads(const Model &model)
{
    Vehicle v(model.spec);
    auto it=find_if(v.spec.panels.begin(),v.spec.panels.end(),
        [](const Panel &p){ return p.polar && p.parent<0; });
    if (it==v.spec.panels.end()) throw runtime_error("No primary polar loaded");
    Panel p=*it;
    p.control=Panel::Fixed;
    p.arm=Y*2;
    p.normal=Z;
    p.span=Y;
    p.angle=0;
    p.incidence=pi/180;
    v.spec.panels={p};
    v.spec.aero.induced=0;
    v.spec.aero.liftScale=1;
    Environment env;
    auto sample=[&](PolarPoint end){
        v.spec.panels.front().polar=make_shared<Polar>(Polar{{0,0,0,0},end});
        v.body.velocity=X*50;
        v.body.force=v.body.torque={};
        v.applyForces({},env);
        return v.body;
    };
    auto zero=sample({2,0,0,0});
    auto mid=sample({2,1,.02,-.1});
    double qs=.5*env.atmosphere().density*2500*p.area;
    V force=V{-.01,0,.5}*qs;
    V moment=p.arm.cross(force)+Y*(.05*qs*p.chord);
    if (!((mid.force-zero.force-force).length()<1e-6 &&
          (mid.torque-zero.torque-moment).length()<1e-6))
        throw runtime_error("Polar interpolation or panel force application failed");
    v.body.L=X*(v.body.inertia.x*.2);
    if (!(sample({2,1,.02,-.1}).force.z<mid.force.z))
        throw runtime_error("Panel local rate failed");
    v.body.L={};
    v.wakes={{X*3+p.arm,X,1,500}};
    if (!(sample({2,1,.02,-.1}).force.z>mid.force.z))
        throw runtime_error("Panel slipstream failed");
}
// Hold attitude and controls fixed. Difference identical copies so panel,
// rotor and propulsion loads do not contaminate the body drag measurement.
void checkDrag(string id)
{
    auto folder=fs::path("vehicles")/id;
    auto m=definitions(folder).empty() && fs::is_directory(folder) ? fleet::load(folder) : model(id,true);
    bool rotor=m.native && !m.native->heli.hubs.empty();
    if (!rotor && m.spec.kind!=Kind::Rotor && m.spec.kind!=Kind::Wing)
        throw runtime_error("Expected an aircraft");
    Environment env{};
    auto area=rotor ? m.native->heli.dragArea.x : m.spec.area*m.spec.aero.drag;
    if (!(area>0)) throw runtime_error("Missing body drag area");
    cout<<"Aircraft,TAS_mps,BodyCdA_m2,BodyDrag_N,MidStrokeGear,MidStrokeDrag_N,GearDrag_N,BodyPitch_Nm,GearPitch_Nm\n";
    for (double speed : {40.,80.})
    {
        auto sample=[&](double gear,bool drag) {
            Vehicle v(m.spec);
            v.body.velocity=X*speed;
            Controls u{};
            u.gear=gear;
            if (m.native)
            {
                auto rig=*m.native;
                rig.startup(false,"",&v);
                if (rotor && !drag) rig.heli.dragArea={};
                auto a=rig.findAct(rig.gearName);
                if (a) a->value=a->target=lerp(a->open,a->shut,gear);
                Camera camera{};
                u=rig.evaluate({},v,camera,env,step);
                // A staged actuator can complete leg movement before the end of its stroke.
                if (!rotor && (!a || !(u.gear>=0 && u.gear<=1) ||
                               (gear!=.5 && abs(u.gear-gear)>1e-5)))
                    throw runtime_error("Gear actuator mismatch "+id+" "+to_string(u.gear));
            }
            if (!drag) v.spec.aero.drag=0;
            v.applyForces(u,env);
            return pair{v.body,u.gear};
        };
        auto clean=sample(0,true).first,off=sample(0,false).first,down=sample(1,true).first;
        auto [half,command]=sample(.5,true);
        double q=.5*env.atmosphere().density*speed*speed;
        double body=off.force.x-clean.force.x,gear=clean.force.x-down.force.x;
        double pitch=clean.torque.y-off.torque.y,gearPitch=down.torque.y-clean.torque.y;
        double partial=clean.force.x-half.force.x;
        cout<<id<<","<<speed<<","<<area<<","<<body<<","<<command<<","<<partial<<","<<gear<<","<<pitch<<","<<gearPitch<<"\n";
        if (!(abs(body-q*area)<.01 && abs(pitch)<.01 && abs(gearPitch)<.01 &&
              abs(partial-command*gear)<.01 && abs(half.torque.y-clean.torque.y)<.01 &&
              abs(gear-(m.native && !rotor ? .025*q*m.spec.area : 0))<.01))
            throw runtime_error("Drag isolation failed "+id);
    }
}
void checkAirbrake(string id)
{
    auto m=model(id,true);
    auto count=count_if(m.spec.panels.begin(),m.spec.panels.end(),[](auto &p){return p.brake;});
    if (!count) throw runtime_error("No airbrake panels");
    cout<<"Aircraft,Panels,TAS_mps,Alpha_deg,AddedDrag_N,DeltaPitch_Nm,RetractedDragDelta_N\n";
    for (double speed : {80.,160.})
        for (double alpha : {0.,3.})
        {
            Request req;
            req.unit="mps";
            req.values["altitude"]=0;
            req.values["speed"]=speed;
            req.values["alpha"]=alpha;
            req.values["gear"]=req.values["flaps"]=0;
            Bench clean(m,req),test(m,req);
            // Advance identical constrained runs so startup transients cancel.
            for (bool extend : {true,false})
            {
                test.rig.command("B","Airbrake");
                for (int i=0;i<int(6/step);++i)
                {
                    clean.evaluate(step);
                    test.evaluate(step);
                }
                clean.loads();
                test.loads();
                auto a=clean.sample(),b=test.sample();
                double drag=b.at("Drag_N")-a.at("Drag_N");
                double pitch=b.at("AirframePitch_Nm")-a.at("AirframePitch_Nm");
                if (extend) cout<<id<<","<<count<<","<<speed<<","<<alpha<<","<<drag<<","<<pitch;
                else cout<<","<<drag<<"\n";
                if (!isfinite(pitch) || !(extend ? drag>0 : abs(drag)<.01 && abs(pitch)<.01))
                    throw runtime_error("Airbrake force check failed");
                for (auto &p:test.v.spec.panels)
                    if (p.brake && (abs(p.angle)>.01)!=extend)
                        throw runtime_error("Airbrake panel travel mismatch");
            }
        }
}
void checkParity(string id)
{
    auto m = model(id, false);
    if (!m.spec.panels.empty()) checkPanelLoads(m);
    auto visual = loadNative(definition(id));
    Request request;
    request.vehicle = id;
    Bench lab(m, request), sim(visual, request);
    if(lab.v.spec.contacts.size()!=sim.v.spec.contacts.size() ||
       lab.rig.movingContacts.size()!=sim.rig.movingContacts.size())
        throw runtime_error("Contact count mismatch " + id);
    if (abs(m.spec.span - visual.spec.span) > 1e-5)
        throw runtime_error("Span mismatch " + id + " " + to_string(m.spec.span) + " vs " +
                            to_string(visual.spec.span));
    for (int i = 0; i < 480; i++)
    {
        lab.input.roll = sim.input.roll = .15;
        lab.input.pitch = sim.input.pitch = .03;
        lab.loads();
        lab.v.body.integrate(step);
        sim.evaluate(step);
        for(size_t k=0;k<lab.v.spec.contacts.size();k++)
            if((lab.v.spec.contacts[k].mount-sim.v.spec.contacts[k].mount).length()>1e-4)
                throw runtime_error("Contact position mismatch " + id);
        sim.v.tick(sim.cmd, sim.env, [](V) { return Ground{-100000}; });
        auto &a = lab.v.body;
        auto &b = sim.v.body;
        if (!((a.velocity - b.velocity).length() < 1e-7 && (a.L - b.L).length() < 1e-5 &&
              abs(lab.v.fuel - sim.v.fuel) < 1e-7))
            throw runtime_error("Simulation mismatch " + id);
    }
    cerr << id << " parity OK, 480 steps\n";
}
} // namespace lab
