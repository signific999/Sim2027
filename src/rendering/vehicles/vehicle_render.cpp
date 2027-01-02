#include "src/vehicles/pcfs.h"
#include "src/simulation/aerodynamics/air_data.h"
namespace fleet
{
#include "spin_render.inl"
#include "ship_visibility.inl"
#include "aircraft_lights.inl"
void Rig::illuminate(GPU &gpu,const Vehicle &v,size_t first,double altitudeM,V wind)
{
    if(!optic.style || !damageSystems.powered())return;
    auto &b=v.body;
    Q local=b.attitude.inverse();
    V vel=local.rotate(b.velocity), up=local.rotate(Z);
    V cue=optic.cue.value_or(V{});
    double radius=.012;
    if(optic.style==OpticalDisplay::Gyro){
        // Steady tracking approximation. The gyro measures line-of-sight
        // rotation, with manual ranging and no target state or radar input.
        double range=.9144*optic.rangeYd, t=range/optic.muzzleMps;
        V rates=local.rotate(b.omega(b.attitude,b.L));
        cue=X-rates.cross(X)*t-up*(4.903325*t*t/range);
        radius=.1524*optic.spanFt/range;
    }
    for(size_t j=first;j<gpu.meshes.size();++j){
        auto &m=gpu.meshes[j];
        if(!m.combiner)continue;
        auto &p=m.transform;
        p.color={float(-vel.y/max(1.,vel.x)),float(vel.z/max(1.,vel.x)),
                 float(vel.x>5),float(1+optic.style)};
        if(optic.style!=OpticalDisplay::Gyro){
            auto atmosphere=dyn::air(dyn::Planet::Earth,altitudeM);
            // Keep the flight-path marker ground-relative, but show pitot speed and air Mach.
            double tas=(b.velocity-wind).length();
            p.origin.w=float(dyn::airdata::indicated(tas,atmosphere));
            // Magnitude carries Mach, sign retains the forward flight marker gate.
            double m=tas/sqrt(401.87*atmosphere.temperature);
            p.color.z=float(vel.x>5?m:-m);
        }
        if(flcs.installed && optic.style==OpticalDisplay::Digital){
            p.color.w=5;
            p.x.w=float(flcs.waypointIndex);
            p.y.w=float(flcs.bearing);
            radius=radarFeet;
            cue=flcs.waypointBody;
        }
        p.z.w=float(altitudeM/.3048);
        m.optics[0]={float(-up.y),float(up.z),float(up.x),float(radius)};
        m.optics[1]={float(-cue.y/max(.001,cue.x)),float(cue.z/max(.001,cue.x)),float(cue.x>0),float(gLoad)};
        if(p.color.w==5)m.optics[1].z=float(copysign(cue.length()/1852.,cue.x));
    }
}
void Rig::draw(GPU &gpu, Vehicle &v, V offset, bool vr, double magnification, bool showWheels, Q localOrientation)
{
    refreshCluster(); // Parked vehicles skip dynamics while the signal clock advances.
    auto &model = upload(gpu);
    Pose body{offset * (-1), v.body.attitude * localOrientation};
    if(exteriorLights.searchIndex>=0){
        auto &lamp=exteriorLights.lights[exteriorLights.searchIndex];
        nodes[lamp.node].rotation=cruiserLamps.aim(lamp.restAxis);
    }
    for (auto &n : nodes)
    {
        n.coverLevels=0;
        bool podRoot=mountPod.detached && (n.mesh==bay.mesh || int(&n-nodes.data())==mountPod.node);
        Pose p = podRoot && (n.parent<0 || int(&n-nodes.data())==mountPod.node) ? mountPod.pose :
            n.parent < 0 ? body : nodes.at(n.parent).pose;
        auto &motion=n.motionSource>=0?nodes[n.motionSource]:n;
        n.pose.q = p.q * motion.rotation;
        n.pose.offset = p.apply(n.pivot + motion.shift) - n.pose.q.rotate(n.pivot);
        if (n.suspensionWheel >= 0)
        {
            // Follow the axle through steering and oleo travel, without tire spin.
            auto &w = v.spec.wheels.at(n.suspensionWheel);
            double turn = w.coordinated || w.rearRatio != 0 ? w.roadAngle : w.steers ? steering : 0.;
            n.pose.q = p.q * Q::rotation(Z * turn);
            n.pose.offset = p.apply(w.steeredMount(turn) + Z * w.compression) - n.pose.q.rotate(w.mount);
        }
        if (n.parent >= 0)
            n.hidden |= nodes.at(n.parent).hidden;
    }
    int lamps=0;
    if (!mountPod.only && !exteriorLights.lights.empty() && offset.dot(offset) < 6500.*6500.)
        lamps=drawAircraftLights(gpu, body, v.body.velocity.length());
    auto pack = [](V v) { return XMFLOAT4(float(v.x), float(v.z), float(v.y), 0); };
    if(hangarGrid && (!gpu.hangarGrid || offset.length()<gpu.hangarPose[0].w)){
        gpu.hangarGrid=hangarGrid;
        gpu.hangarPose[0]=pack(body.offset);
        gpu.hangarPose[0].w=float(max(.001,offset.length()));
        gpu.hangarPose[1]=pack(body.q.rotate(X));
        gpu.hangarPose[2]=pack(body.q.rotate(Y));
        gpu.hangarPose[3]=pack(body.q.rotate(Z));
        gpu.hangarPose[4]=hangarTint;
    }
    auto &lod=shipDetail;
    int tier=lod.masks.empty()?0:lod.choose(offset.length()/max(.01,magnification));
    auto observer=body.q.inverse().rotate(offset);
    auto &visibility=lod.visibility;
    bool compartments=isolatedLevel<0 && !visibility.batchGroups.empty() && visibility.enabled;
    if(compartments)visibility.update(observer,vr,magnification);
    bool aboard=abs(observer.y)<45 && observer.x> -188 && observer.x<220;
    bool below=aboard && observer.z<23 && abs(observer.y)<22 && observer.x> -145 && observer.x<106;
    bool above=aboard && observer.z>25.3 && observer.z<60;
    if(landingLights.installed){
        auto &a=landingLights;
        auto signal=a.sample(offset,body.q);
        if(signal.visible){
            auto lamp=[&](double across,double up,V color,double power){
                if(power<=0 || gpu.sprites.size()>=GPU::particleLimit)return;
                V at=body.apply(a.center+Y*across+Z*up);
                auto p=pack(at);p.w=.43f;
                gpu.sprites.push_back({p,{0,0,0,7},
                    {float(color.x),float(color.y),float(color.z),float(power)}});
            };
            V green{.012,1.5,.07},amber{2.3,.83,.012},red{2.3,.012,.004};
            for(int side:{-1,1}){
                for(int i=0;i<6;i++)lamp(side*(1.68+i*.43),0,green,1.);
                if(a.mode==LandingLights::Cut)
                    for(int i=0;i<2;i++)lamp(side*(.58+i*.43),.88,green,1.8);
                if(a.mode==LandingLights::WaveOff && fmod(time,.5)<.29)
                    for(int i=-2;i<=2;i++)lamp(side*.92,i*.41,red,2.);
            }
            for(int i=-2;i<=2;i++)
                lamp(0,i*.42,i==-2?red:amber,2.*max(0.,1-abs(signal.ball-i)));
        }
    }
    // Shared by both eyes. Running light bearings are clockwise from the bow.
    if(!below && !shipLamps.empty() && offset.length()<6500){
        for(auto &lamp:shipLamps){
            if(lamp.flight && deckDark)continue;
            if(gpu.sprites.size()>=GPU::particleLimit)break;
            V d=observer-lamp.at;
            if(lamp.halfSector<pi && abs(remainder(atan2(-d.y,d.x)-lamp.azimuth,2*pi))>lamp.halfSector)continue;
            auto p=pack(body.apply(lamp.at));
            XMFLOAT4 c(float(lamp.rgb.x),float(lamp.rgb.y),float(lamp.rgb.z),1);
            p.w=float(lamp.size);
            c.w=float(clamp((6300.-d.length())/2200.,0.,1.));
            if(c.w>0)gpu.sprites.push_back({p,{0,0,0,6},c});
        }
    }
    // Six camera bits followed by eight two-bit lens levels, exactly representable in a float.

    using LightInput=Automobile::LightInput;
    bool braking=!car.fixtures.empty() && any_of(sections.begin(),sections.end(),[](const auto &s){
        return s.target=="MainBrakes" && s.value>.02;
    });
    auto powered=[&](const LightInput &source){
        return car.lightPower(source,braking,v.gear<0);
    };
    for(const auto &f:car.fixtures){
        if(!powered(f.source) || (f.requiresOn.kind && !powered(f.requiresOn)) ||
           (f.unlessOn.kind && powered(f.unlessOn)))continue;
        if(f.lens>=0){
            int shift=6+2*f.lens;
            if(((lamps>>shift)&3)<f.level)lamps=(lamps & ~(3<<shift)) | (f.level<<shift);
        }else if(gpu.lights.size()<GPU::maxLights && offset.length()<f.range+300){
            V relative=body.apply(f.at);
            if(f.source.kind==LightInput::Always && relative.length()>f.range+22)continue;
            auto p=pack(relative),axis=pack(body.q.rotate(f.axis));
            p.w=float(f.range);axis.w=float(f.cone);
            gpu.lights.push_back({p,axis,{float(f.rgb.x),float(f.rgb.y),float(f.rgb.z),float(f.size)},
                                  float(f.dayScale),float(f.glowCone),float(f.softRadius),
                                  {float(f.bloom),float(f.spread),float(f.glare),float(f.diffraction)}});
        }
    }
    bool castsShadow=true;
    auto submit = [&](const Batch &d, Pose p, V scale, V uv) {
        auto basis = [&](V axis) { return p.q.rotate(axis); };
        V x = X * scale.x, y = Y * scale.y, z = Z * scale.z;
        if (d.node >= 0 && nodes.at(d.node).scaled)
        {
            auto &n = nodes.at(d.node);
            auto stretch = [&](V v) {
                for (int j = 0; j < 3; j++)
                    if (n.stretchAxis[j])
                        v = v + n.axis[j] * (n.axis[j].dot(v) * (max(.0001, n.stretch[j]) - 1));
                return v;
            };
            p.offset = p.offset + basis(n.pivot - stretch(n.pivot));
            x = stretch(x);
            y = stretch(y);
            z = stretch(z);
        }
        if(d.node>=0&&(nodes[d.node].bend!=0||nodes[d.node].flex.slope!=0||nodes[d.node].flex.offset!=0)){
            auto &n=nodes[d.node];
            x=x+Z*n.bend;
            y=y+Z*n.flex.slope;
            p.offset=p.offset+basis(Z)*(n.flex.offset-n.bend*n.pivot.x);
        }
        gpu.meshes.push_back({{pack(p.offset),
                               pack(basis(x)),
                               pack(basis(y)),
                               pack(basis(z)),
                               {float(uv.x), float(uv.y), d.mesh == 1 ? exteriorBump : 0.f,
                                d.glass ? (d.combiner ? .035f : .009f) : 0.f}},
                              d.first,
                              d.count,
                              d.glass});
        gpu.meshes.back().combiner=d.combiner;
        gpu.meshes.back().paintCoat=paintCoat;
        gpu.meshes.back().castsShadow=castsShadow;
        if(compartments){
            auto &stats=visibility.stats;
            ++stats.batches;
            stats.triangles+=d.count/3;
            if(castsShadow && !d.glass){++stats.casters;stats.shadowTriangles+=d.count/3;}
        }
        gpu.meshes.back().vertices = {model.vertices->GetGPUVirtualAddress(), UINT(model.vertices->GetDesc().Width),
                                      48};
        if (gpu.studio) gpu.meshes.back().node = d.node;
        auto &params = gpu.meshes.back().transform;
        if(d.node>=0&&nodes[d.node].flex.slope!=0)params.x.w=-8192.f;
        params.z.w = float(model.base);
        params.origin.w = car.active() ? float(car.brightness) : instrumentLight;
        if(damageSystems.active)
            params.origin.w *= damageSystems.powered() ? float(damageSystems.voltage) : 0.f;
        params.y.w = float(!exteriorLights.physical && d.node>=0 && !exteriorLights.lights.empty() ? nodes[d.node].coverLevels : lamps);
    };
    struct Exposure {double mix, arc; bool drawn=false;};
    vector<Exposure> exposure;
    auto &layout=*model.spin;
    for (auto &d:layout.discs)
    {
        double rpm=d.motor<0 ? heli.rpm*heli.hubs.at(d.shaft).ratio :
            engines.at(d.motor).rpm*engines.at(d.motor).prop.disks.at(d.shaft).ratio;
        double arc=abs(rpm)*d.blades/(60*40.);
        double mix=clamp((arc-.025)/.13,0.,1.);
        exposure.push_back({mix*mix*(3-2*mix),min(1.,arc)});
    }
    auto blur=[&](const Batch &batch,const Node &node,size_t index)
    {
        if (layout.slices.empty()) return false;
        auto slice=layout.slices[index];
        if (slice.disc<0) return false;
        auto &e=exposure[slice.disc];
        if (e.mix<=0) return false;
        auto &d=layout.discs[slice.disc];
        Batch part=batch;
        if (slice.hub)
        {
            part.count=slice.hub;
            submit(part,node.pose,{1,1,1},node.uv);
        }
        if (slice.hub==batch.count) return true;
        if (e.mix<1)
        {
            part.first=batch.first+slice.hub;
            part.count=batch.count-slice.hub;
            part.glass=true;
            submit(part,node.pose,{1,1,1},node.uv);
            gpu.meshes.back().transform.color.w=-float(1-e.mix);
        }
        if (e.drawn) return true;
        e.drawn=true;
        Pose pose=d.frame>=0?nodes.at(d.frame).pose:body;
        V radial=d.radial;
        if (d.frame<0)
            radial=Q::rotation(d.axis*(engines.at(d.motor).prop.disks.at(d.shaft).turn*2*pi)).rotate(radial);
        V paint=d.samples?d.paint*(1./d.samples):V{.06,.065,.07};
        V tip=d.tips?d.tip*(1./d.tips):paint;
        V span=pose.q.rotate(radial), chord=pose.q.rotate(d.axis.cross(radial));
        XMFLOAT4 rotor{};
        if(d.motor<0){
            auto &hub=heli.hubs.at(d.shaft);
            Q frame=body.q*hub.frame;
            // Express cyclic in the rotating mesh basis. Tilt the plane by
            // the same first harmonics used for the solver's thrust vector.
            V cyclic=frame.rotate({hub.lat,-hub.lon,0});
            double sign=pose.q.rotate(d.axis).dot(frame.rotate(Z))<0?-1.:1.;
            rotor={float(cyclic.dot(span)/5),float(cyclic.dot(chord)/5),
                   float(sign*tan(clamp(hub.coning,-.25,.25))),float(clamp(hub.e,0.,.95))};
            Q flap=frame*Q::rotation(Y*clamp(hub.bc,-.3,.3))*Q::rotation(X*clamp(-hub.bs,-.3,.3))*frame.inverse();
            span=flap.rotate(span);
            chord=flap.rotate(chord);
        }
        GPU::DrawPart fan{pack(pose.apply(d.center)),pack(span*d.radius),
                         pack(chord*d.radius),{float(tip.x),float(tip.y),float(tip.z),0},
                         {float(paint.x),float(paint.y),float(paint.z),0}};
        fan.origin.w=4;
        // Store signed pitch in turns beside the integer blade count.
        // Shader recovers the count by rounding. No extra draw constants.
        double pitch=0;
        if(d.motor<0) pitch=heli.hubs.at(d.shaft).collective;
        else {
            auto &disk=engines.at(d.motor).prop.disks.at(d.shaft);
            pitch=disk.pitch*(disk.ratio<0?-1:1);
        }
        fan.x.w=float(d.blades+clamp(pitch,-90.,90.)/360.);
        fan.y.w=float(d.chord);
        fan.z.w=float(e.arc);
        fan.color.w=float(e.mix*.999);
        double distance=pose.apply(d.center).length()/max(.001,magnification);
        double detail=clamp((40-distance/d.radius)/16.,0.,1.);
        if(d.volume && detail>0){
            double angle=d.motor<0?pitch:engines.at(d.motor).prop.disks.at(d.shaft).pitch;
            double row=clamp((angle+90)/5.,0.,36.);
            int lo=min(35,int(row));
            double bound=lerp(d.bounds[lo],d.bounds[lo+1],row-lo);
            if(d.motor<0){
                double swing=hypot(rotor.x,rotor.y);
                for(int k=max(0,int(floor(row-swing)));k<=min(36,int(ceil(row+swing)));++k)
                    bound=max(bound,d.bounds[k]);
                bound+=abs(rotor.z)*(1-rotor.w);
                fan.rotor=rotor;
                double scale=min(1.,min(row,36-row)/max(1e-8,swing))/(layout.discs.size()*37);
                fan.rotor.x*=float(scale);
                fan.rotor.y*=float(scale);
            }
            fan.volume={float(model.base+128),float((slice.disc*37+row+.5)/(layout.discs.size()*37)),
                        float(bound+.002),float(detail*detail*(3-2*detail))};
        }
        gpu.parts.push_back(fan);
        return true;
    };
    const double viewDistance = offset.length();
    for (auto &d : batches)
    {
        if(isolatedLevel>=0){
            if(!levels.at(isolatedLevel).owns(d.node))continue;
        }else if(!lod.masks.empty() && !(lod.masks.at(&d-batches.data()) & (1u<<tier)))continue;
        castsShadow=true;
        if(compartments){
            if(!visibility.include(size_t(&d-batches.data()),castsShadow))continue;
        }else if(isolatedLevel<0 && visibility.batchGroups.empty() && !lod.zones.empty()){
            auto zone=lod.zones[&d-batches.data()];
            if(zone>=12 && zone<=18){
                static constexpr double floors[]={-15.169,-12.15,-9.13,-6.08,-2.72,0,2.66};
                if(abs(observer.z-41.7-floors[zone-12])>3.6 && zone<16)continue;
                if(zone>=16 && (below || (aboard && observer.z<35)))continue;
            }
            if((above && zone==1) || (below && zone==2))continue;
        }
        bool separate=mountPod.detached && (d.mesh==bay.mesh || (mountPod.node>=0&&d.node==mountPod.node));
        if(mountPod.only&&!separate)continue;
        if (!d.inRange(separate?mountPod.pose.offset.length():viewDistance, magnification))
            continue;
        if (d.mesh >= bodyCount)
        {
            if (!showWheels)
                continue;
            for (size_t i = 0; i < parent.size(); i++)
            {
                if (d.mesh != wheelMesh[i])
                    continue;
                auto &wheel = v.spec.wheels.at(i);
                Pose p = parent[i] < 0 ? body : nodes.at(parent[i]).pose;
                double steer=wheel.coordinated?wheel.roadAngle:steering;
                p.offset = p.apply(wheel.steeredMount(steer) + Z * wheel.compression);
                p.q = p.q * Q::rotation(Z * (wheel.coordinated || wheel.steers ? steer : wheel.rearRatio!=0 ? wheel.roadAngle : 0)) * wheel.alignment;
                if (d.node != -2) p.q = p.q * Q::rotation(Y * wheel.angle);
                // The shared sedan wheel has its rim facing local +Y.
                double widthScale = wheelRimsOutward && wheel.mount.y < 0 ? -width[i] : width[i];
                submit(d, p, {wheel.radius, widthScale, wheel.radius}, {});
            }
        }
        else if (d.node < 0)
            submit(d, separate?mountPod.pose:body, {1, 1, 1}, {});
        else
        {
            auto &n = nodes.at(d.node);
            if (!n.hidden && !n.separated && !blur(d,n,size_t(&d-batches.data())))
                submit(d, n.pose, {1, 1, 1}, n.uv);
        }
    }
    // Fixed stations follow the fuselage, including on variable-sweep aircraft.
    // Stores have independent caches and share their bind pose after release.
    if(!gpu.studio && !mountPod.only)
        for(auto &store:stores)if(store.attached && store.model)
            store.model->draw(gpu,v,offset-body.q.rotate(store.position),vr,magnification,false,store.orientation);
    if(compartments && gpu.trace){
        auto &out=gpu.trace->ships;
        const auto &c=visibility.stats;
        out<<gpu.trace->frame<<','<<tier<<','<<observer.x<<','<<observer.y<<','<<observer.z
           <<','<<c.batches<<','<<c.triangles<<','<<c.casters<<','<<c.shadowTriangles
           <<','<<c.culled<<','<<c.reduced<<','<<popcount(c.visible)<<',';
        for(auto bits=c.visible;bits;bits&=bits-1)out<<visibility.names[countr_zero(bits)]<<' ';
        out<<'\n';
    }
}
} // namespace fleet
