bool Rig::lightEnabled(const AircraftLight &f, double speed, bool running) const
{
    if(!damageSystems.powered())return false;
    using L = AircraftLight;
    const auto &bank = exteriorLights;
    if(f.circuit>=0)return cruiserLamps.gain[f.circuit]>0 &&
        (!f.period||fmod(cruiserLamps.clock+f.period-f.phase,f.period)<f.on) &&
        (f.node<0||!nodes[f.node].hidden);
    if (!bank.master && f.role != L::Approach) return false;
    if (f.node >= 0 && (nodes[f.node].hidden || nodes[f.node].separated)) return false;
    bool overrideSweep = false;
    if (f.gear || f.gearOverride)
    {
        const auto &a = actuators[bank.gearActuator];
        double travel = (a.value-a.shut)/(a.open-a.shut);
        if ((f.gear > 0 && travel > .01) || (f.gear < 0 && travel < .99)) return false;
        overrideSweep = f.gearOverride && travel <= .01;
    }
    // The sweep governor reports degrees of travel relative to the 20 degree stop.
    if (!overrideSweep && (sweep + 20 <= f.minSweep || sweep + 20 > f.maxSweep)) return false;
    if (f.section >= 0)
    {
        double value = sections[f.section].value;
        if (!(value >= f.low && value < f.high)) return false;
    }
    if (f.period > 0 && fmod(time + f.period - f.phase, f.period) >= f.on) return false;
    switch (f.role)
    {
    case L::Position: case L::Recognition: return bank.position;
    case L::AntiCollision: return bank.antiCollision && running;
    case L::Formation: return bank.formation;
    case L::Flood: return bank.flood;
    case L::Approach: return running;
    case L::Refuel: return f.section >= 0 || bank.refuel;
    case L::Landing: return bank.beam == AircraftLighting::LandingOnly ||
        (bank.beam == AircraftLighting::Automatic && (!bank.hasTaxi || speed >= 20));
    case L::Taxi: return bank.beam == AircraftLighting::TaxiOnly ||
        (bank.beam == AircraftLighting::Automatic && (!bank.hasLanding || speed < 20));
    }
    return false;
}

int Rig::drawAircraftLights(GPU &gpu, const Pose &body, double speed)
{
    using L = AircraftLight;
    auto pack = [](V v, double w) { return XMFLOAT4(float(v.x), float(v.z), float(v.y), float(w)); };
    auto color = [](V rgb, double w) { return XMFLOAT4(float(rgb.x), float(rgb.y), float(rgb.z), float(w)); };
    int coverLevels=0;
    XMFLOAT4 *emitters=nullptr;
    if(exteriorLights.physical && gpu.fixtureUsed<GPU::fixtureBanks){
        emitters=gpu.fixtureRGB+64*gpu.fixtureUsed;
        fill_n(emitters,64,XMFLOAT4{});
        coverLevels=int(++gpu.fixtureUsed)<<6;
    }
    bool running = any_of(engines.begin(), engines.end(), [](const auto &e){ return e.enabled; });
    for (const auto &f : exteriorLights.lights)
    {
        if (!lightEnabled(f, speed, running)) continue;
        if(f.circuit==ShipLamps::Ramp && (f.emitter>=0 ? f.node>=0 : f.at.x< -15) && cruiserLamps.status.y<.99)continue;
        const auto &pose = f.node < 0 ? body : nodes[f.node].pose;
        // Reproduce the skin shear in wing-local space before applying sweep.
        // Position lights use the deformed surface normal for their sector.
        Flex flex=f.node<0?Flex{}:nodes[f.node].flex;
        V p = pose.apply(f.at+Z*flex.height(f.at.y));
        V axis = pose.q.rotate(flex.slope==0?f.axis:(f.axis-Y*(flex.slope*f.axis.z)).unit());
        using S=ShipLamps;
        V colorValue=f.rgb;
        double gain=1;
        if(f.circuit>=0){
            gain=cruiserLamps.gain[f.circuit];
            if(f.circuit==S::Search)axis=body.q.rotate(cruiserLamps.search);
            if(f.circuit==S::Landing)axis=body.q.rotate(Q::rotation(Y*cruiserLamps.tilt).rotate(f.axis));
            if(f.circuit==S::Taxi||f.circuit==S::Corner)axis=body.q.rotate(Q::rotation(Z*cruiserLamps.steer).rotate(f.axis));
            if(f.circuit==S::Threshold){
                colorValue=cruiserLamps.status;
                if((f.emitter>=0 ? f.node>=0 : f.at.x< -12.8) && colorValue.y<.99)continue;
            }
        }
        V half = pose.q.rotate(f.end - f.at + Z*(flex.slope*(f.end.y-f.at.y))) * .5;
        V center = p + half;
        double distance = center.length();
        if (distance < .02 || distance >= 6500) continue;
        // Illuminate surfaces even when the observer is outside the lens sector.
        if (f.circuit!=S::Hull && f.range && gpu.lights.size() < GPU::maxLights && distance < f.range + 180)
        {
            bool flood = f.role == L::Flood || f.role == L::Refuel;
            gpu.lights.push_back({pack(p, f.range), pack(axis, f.beam), color(colorValue*(f.power*gain), 0),
                                  f.circuit>=0?1.f:flood ? 0.f : .2f, -1,
                                  float(f.circuit==S::Search?68:f.circuit==S::Landing?55:
                                       f.circuit==S::Taxi?9:f.circuit==S::Corner?4:
                                       f.circuit>=S::ForeLeft&&f.circuit<=S::AftRight?4:f.size)});
        }
        // Overflow keeps the opaque housings and beams, without orphaned glare.
        if(f.emitter>=0 && !emitters)continue;
        if(f.emitter>=0){
            double strength=f.circuit==S::Strobe?12.:f.circuit==S::Beacon?7.:
                f.circuit==S::Formation?.92:f.circuit==S::Threshold?1.6:
                f.circuit>=S::Main?3.8:f.circuit==S::Landing||f.circuit==S::Search?9.:
                f.circuit==S::Nav?3.5:2.6;
            emitters[f.emitter]=color(colorValue*(strength*gain),1);
            // The light guide itself carries the signal. Never draw a line through air.
            if(f.strip)continue;
        }
        if((f.circuit>=0 || f.aperture>0) && !f.strip){
            // Lens size is optical aperture, not the diameter of the old sprite.
            bool tip=f.circuit==S::Nav && abs(f.at.y)>13;
            bool beam=f.circuit==S::Landing||f.circuit==S::Search||f.circuit==S::Taxi||
                      (f.aperture>0 && (f.role==L::Landing || f.role==L::Taxi));
            bool flash=f.circuit==S::Strobe || (f.aperture>0 && f.role==L::AntiCollision);
            bool wingFlash=f.circuit==S::Strobe && abs(f.at.y)>13;
            // RGB drives the physical navigation diffuser, W its trailing strobe.
            // Both circuits can be active, independently of fixture order.
            auto &lens=gpu.wingLens[f.at.y>0?0:1];
            if(tip)lens=color(colorValue*gain,lens.w);
            if(wingFlash)lens.w=float(gain);
            const bool nav=tip || (f.aperture>0 && f.role==L::Position);
            const double energy=beam?95:flash?42:tip?14:f.range?2.5:f.aperture>0?14*f.power:f.power;
            double resolved=(tip||wingFlash)?.48:(emitters?f.diameter:0.);
            if (f.coverSlot>=0) {
                (f.node<0 ? coverLevels : nodes[f.node].coverLevels) |= 2 << (6+2*f.coverSlot);
                resolved=f.aperture;
            }
            if(f.lens && distance < 4000*f.aperture){
                // Use the opaque HDR part pass for the diffuser. Only hand over
                // to a resolved lens when its projected face is visible.
                V normal=pose.q.rotate(f.lensN);
                double facing=-normal.dot(center)/distance;
                double view=-axis.dot(center)/distance;
                double edge=f.sector<=-.99999 ? 1 : clamp((view-f.sector)/(.25*(1-f.sector)),0.,1.);
                if(facing>0 && edge>0){
                    resolved=f.aperture*facing;
                    GPU::DrawPart disc{};
                    disc.origin=pack(center,1);
                    disc.x=pack(pose.q.rotate(f.lensU),edge*edge*(3-2*edge)*energy);
                    disc.y=pack(normal*.0005,0);
                    disc.z=pack(pose.q.rotate(f.lensV),0);
                    disc.color=color(colorValue,1);
                    gpu.parts.push_back(disc);
                }
            }
            if(gpu.opticalSources.size()<256){
                GPU::DrawPart lamp{};
                lamp.origin=pack(center,2);
                double size=f.aperture>0 ? .5*f.aperture : f.size*(tip?.26:beam?.34:flash?.38:.52);
                lamp.x=color(colorValue*(energy*gain),size);
                lamp.y=beam?XMFLOAT4{1.35f,1.6f,1.15f,.075f}:
                    XMFLOAT4{flash?1.5f:1.05f,1.2f,nav?.95f:.67f,flash?.09f:.026f};
                lamp.z=pack(axis,beam && !f.aperture?max(.62,f.sector):f.sector);
                // The shader projects the visible aperture independently per eye.
                lamp.color={0,float(size),float(resolved),6500};
                gpu.opticalSources.push_back(lamp);
            }
            continue;
        }
        if (gpu.sprites.size() >= GPU::particleLimit || (f.strip && distance > 1000)) continue;
        double facing = -axis.dot(center) / distance;
        double edge = f.sector <= -.99999 ? 1 : clamp((facing-f.sector)/min(.1, (1-f.sector)*.5), 0., 1.);
        if (edge <= 0) continue;
        double intensity = f.range ? (f.role == L::Landing ? 5. : f.role == L::Taxi ? 3. : .4) : f.power;
        if (f.role == L::AntiCollision) intensity *= 2.4;
        if (f.role == L::Formation) intensity *= .52;
        intensity *= edge * clamp((6500-distance)/1800, 0., 1.);
        gpu.sprites.push_back({pack(center, f.size), pack(half, f.strip ? 9 : 8), color(colorValue, intensity*gain)});
    }
    return coverLevels;
}
