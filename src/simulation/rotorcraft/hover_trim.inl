// Solve collective and neutral cyclic/pedal offsets against the loaded sections.
// Evaluate each trial at fixed shaft speed and zero body motion.
double trimHelicopter(Vehicle &v, const Camera &origin, const Environment &env, bool parked)
{
    if (parked)
    {
        if(!heli.shafts.empty() && env.atmosphere().density>.3){
            // Estimate neutral cyclic and pedal offsets without advancing the parked vehicle.
            auto probe=v;
            auto saved=heli;
            double agl=radarFeet;
            radarFeet=100;
            saved.trimCollective=trimHelicopter(probe,origin,env,false);
            saved.pitchTrim=heli.pitchTrim;
            saved.rollTrim=heli.rollTrim;
            saved.pedalTrim=heli.pedalTrim;
            heli=saved;
            radarFeet=agl;
        }
        heli.running = false;
        if(heli.beltClutch){
            heli.engaged=heli.locked=false;
            heli.crank=heli.tension=0;
        }
        heli.throttle = heli.rpm = v.rpm = 0;
        evaluate(Controls{}, v, origin, env, 0);
        return 0;
    }
    using Trial = array<double, 4>;
    Trial x{.36, 0, 0, .25};
    auto heading = v.body.attitude;
    auto initial = heli;
    auto trial = [&](Trial t) {
        heli = initial;
        Controls u{};
        u.throttle = t[0];
        u.pitch = t[1];
        u.roll = t[2];
        u.yaw = t[3];
        evaluate(u, v, origin, env, 0);
        // A trimmed airborne start has already reached the commanded incidence.
        if(heli.stabilator.mode)
            heli.stabilator.angle=heli.stabilator.target((v.body.velocity-env.wind).length()*3600/1852,
                                                        heli.hubs.front().collective,0);
        for (int j = 0; j < 180; j++)
        {
            v.body.force = v.body.torque = {};
            heli.tick(v, env, radarFeet * .3048, step);
            heli.rpm = heli.target;
        }
        auto moment = heading.inverse().rotate(v.body.torque);
        return Trial{v.body.force.length() - v.body.mass * env.gravity, moment.x, moment.y, moment.z};
    };
    for (int pass = 0; pass < 7; pass++)
    {
        auto residual = trial(x);
        double matrix[4][5]{};
        for (int j = 0; j < 4; j++)
        {
            auto shifted = x;
            shifted[j] += .0001;
            auto result = trial(shifted);
            for (int i = 0; i < 4; i++)
                matrix[i][j] = (result[i] - residual[i]) / .0001;
            matrix[j][4] = -residual[j];
        }
        for (int k = 0; k < 4; k++)
        {
            int pivot = k;
            for (int i = k + 1; i < 4; i++)
                if (abs(matrix[i][k]) > abs(matrix[pivot][k]))
                    pivot = i;
            if (abs(matrix[pivot][k]) < 1e-8)
                throw runtime_error("Helicopter controls cannot trim at this entry");
            swap(matrix[k], matrix[pivot]);
            double d = matrix[k][k];
            for (double &n : matrix[k])
                n /= d;
            for (int i = 0; i < 4; i++)
                if (i != k)
                {
                    double scale = matrix[i][k];
                    for (int j = k; j < 5; j++)
                        matrix[i][j] -= scale * matrix[k][j];
                }
        }
        for (int i = 0; i < 4; i++)
            x[i] = clamp(x[i] + matrix[i][4], i ? -0.99 : 0., .99);
        if (abs(residual[0]) + abs(residual[1]) + abs(residual[2]) + abs(residual[3]) < .001)
            break;
    }
    trial(x);
    {
        auto lift = v.body.force.unit();
        V axis = lift.cross(Z);
        v.body.attitude = Q::rotation(axis.unit() * atan2(axis.length(), lift.z)) * heading;
        heli.trimCollective=x[0];
        heli.pitchTrim = x[1];
        heli.rollTrim = x[2];
        heli.pedalTrim = x[3];
    }
    heli.throttle = clamp((heli.load + heli.loss()) / max(1., heli.available()), 0., 1.);
    for (auto &hub : heli.hubs)
        hub.turn = 0;
    v.body.force = v.body.torque = {};
    v.rpm = heli.target;
    return x[0];
}
