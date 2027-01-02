// Shared by the fixed-step dynamics loop and the non-simulating editor preview.
void clearPose()
{
    for (auto &n : nodes)
    {
        n.rotation = {};
        n.shift = n.uv = {};
        n.hidden = false;
        n.scaled = false;
        fill_n(n.stretch, 3, 0.);
    }
    for (auto &s : sections)
        s.input = 0;
}
void applyGroup(const Group &g, double value, bool rotorYaw = false)
{
    if (g.exponent != 1)
        value = copysign(pow(abs(value), g.exponent), value);
    for (auto &l : g.links)
    {
        auto &s = sections.at(l.section);
        // Only the rotor solver needs left-positive yaw. Keep visual links in legacy rudder coordinates.
        double command = rotorYaw && s.target == "Rotor" ? -value : value;
        s.input = (l.relative ? s.input : 0) + l.scale * command;
    }
}
bool applySection(Section &s, double speed, double dt, double &output)
{
    s.active = !s.range || (s.input >= s.from && s.input <= s.to);
    if (s.active && s.range && s.input == s.to)
        for (auto &other : sections)
            if (other.range && other.from == s.to && other.to > s.to && other.nodes == s.nodes && !s.nodes.empty())
                s.active = false;
    if (!s.active)
        return false;
    double target = s.squared ? s.input * abs(s.input) : s.input;
    if (s.speedScale != 1)
        target /= 1 + speed * 2.2369363 / s.speedScale;
    if (s.inertia > 0 && dt > 0)
    {
        s.velocity += (target - s.current) * dt / s.inertia;
        s.velocity *= 1 - s.damping * dt;
        s.current += s.velocity * dt;
        double out = s.current * s.gain + s.offset;
        if (out < s.low || out > s.high)
        {
            s.current = (clamp(out, s.low, s.high) - s.offset) / s.gain;
            if ((out > s.high && s.velocity > 0) || (out < s.low && s.velocity < 0))
                s.velocity *= .1;
        }
    }
    else
        s.current = target;
    double x = s.current + s.pre;
    double y = s.exponent == 1 ? x : copysign(pow(abs(x) / s.scale, s.exponent), x);
    s.value = clamp(y * s.gain + s.offset, s.low, s.high);
    double val = s.value*s.travel;
    if(damageSystems.active && s.target=="Airfoil"){
        using Role=Section::SurfaceRole;
        if(s.surface==Role::Aileron||s.surface==Role::Elevator||s.surface==Role::Rudder){
            double authority=damageSystems.controlAuthority();
            val*=hasProps?.85+.15*authority:authority;
        }
    }
    if (s.quantize > 0)
        val = floor(val * s.quantize) / s.quantize;
    if (s.steps > 0)
    {
        double scaled = abs(val) * s.steps, base = floor(scaled);
        double fraction = max(0., scaled - base - s.percent) / max(1e-9, 1 - s.percent);
        val = copysign((base + fraction) / s.steps, val);
    }
    // VisualMap calibrates the mesh separately from the section's physical effects.
    output = val * s.mult + s.bias;
    if (s.visualMap)
        val = s.visualMap->evaluate(s.input)*s.travel;
    for (auto id : s.nodes)
    {
        auto &n = nodes.at(id);
        auto axis = n.axis[s.axis];
        if (s.behavior == "Rotate")
            n.rotation = n.rotation * Q::rotation(axis * (-val * s.visualScale * rad));
        else if (s.behavior == "Scale")
        {
            // Low and high tape segments may contribute to one gauge.
            n.scaled = true;
            n.stretchAxis[s.axis] = true;
            n.stretch[s.axis] += val;
        }
        else if (s.behavior == "Translate")
            n.shift = n.shift + axis * (val * s.visualScale * .3048);
        else if (s.behavior == "UVOffsets")
            // PCFS offsets are already in texture space. Only the FBX base UV needs a V flip.
            n.uv = s.axis == 0 ? V{val, 0, 0} : V{0, val, 0};
        else if (s.behavior == "Visibility")
            n.hidden = !s.visible(val);
    }
    return true;
}
