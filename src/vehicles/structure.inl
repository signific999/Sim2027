// Fixed-wing leaf assemblies only. Stored per vehicle in authored order.
struct SurfaceState {
    Rig::DamageProfile::Surface binding;
    double damage=0,age=0;
    double skinResponse=1;
    void bind(const Rig::DamageProfile::Surface &part){
        binding=part;
        // Gameplay proxy for the fraction of a load-carrying section
        // damaged by one puncture. Resolve once from authored dimensions.
        if(part.cap>=0)skinResponse=clamp(1./(1.+sqrt(part.span*part.chord)),.15,.65);
    }
    // Detached control geometry is stored relative to the released panel.
    vector<Rig::Pose> frozen;
    double releasedBend=.56;
    Rig::Flex releasedFlex;
    Rig::Pose controlPose(int node)const{
        for(size_t i=0;i<frozen.size();i++)if(binding.members[i].first==node)return frozen[i];
        return {};
    }
    bool detached=false,retired=false,impact=false,water=false,building=false,roof=false;
    bool rupture=false;
    Camera location;
    Rigid body;
    V normal=Z;
    V inertia()const{
        double span=binding.span,chord=binding.chord;
        V i=V{span*span,chord*chord,span*span+chord*chord}*(binding.mass/12);
        if(binding.vertical)swap(i.y,i.z);
        return i;
    }
    double bend()const{return binding.vertical||binding.cap>=0?0:detached?releasedBend:.56*damage;}
    // Continuous piecewise-linear displacement along the span. Plastic
    // creases develop near the break after the initial elastic deflection.
    void flexWing(Rig &rig)const{
        auto &wing=rig.nodes[binding.node];
        double cut=wing.pivot.y,side=copysign(1.,cut);
        double slope=.31*damage*damage;
        double buckle=.043*clamp((damage-.35)/.65,0.,1.);
        constexpr double ridge[]={0,.28,-.64,1.,-.38,.12,0};
        static_assert(size(ridge)==Rig::foldCount+1);
        double width=Rig::foldWidth;
        double length=binding.folds<0?0:width*Rig::foldCount;
        auto height=[&](int i){
            double y=i*width;
            return slope*y*y/(2*length)+buckle*ridge[i];
        };
        if(binding.folds>=0)for(int i=0;i<Rig::foldCount;i++){
            auto &strip=rig.nodes[binding.folds+i];
            double m=side*(height(i+1)-height(i))/width;
            strip.flex={m,height(i)-m*(cut+side*i*width)};
            strip.separated=detached;
        }
        wing.flex={side*slope,-slope*(abs(cut)+length*.5)};
        for(auto [member,source]:binding.members){
            auto &part=rig.nodes[member];
            part.flex=wing.flex;
            part.separated=detached;
        }
        if(binding.aileron>=0){
            auto &a=rig.nodes[binding.aileron];
            if(!a.separated)a.flex=detached?Rig::Flex{}:wing.flex;
        }
    }
    void pose(Rig &rig,Vehicle &v)const{
        auto &n=rig.nodes[binding.node];
        n.separated=detached;
        n.bend=bend();
        if(binding.cap>=0){
            rig.nodes[binding.cap].separated=!detached;
            flexWing(rig);
        }else{
            if(detached)n.flex=releasedFlex;
            for(auto [member,source]:binding.members)rig.nodes[member].separated=detached;
        }
        if(binding.section<0)return;
        rig.sections[binding.section].travel=detached?0:1-damage;
        if(detached&&binding.removesPanel())v.spec.panels[binding.panel].area=0;
    }
    void wingContacts(const Rig &rig,Vehicle &v,const Spec &base)const{
        if(binding.cap<0)return;
        double cut=rig.nodes[binding.node].pivot.y;
        for(size_t i=0;i<base.contacts.size();i++){
            double y=base.contacts[i].mount.y;
            if((y-cut)*cut>0)v.spec.contacts[i].mount.y=detached?cut:y;
        }
    }
    V localCenter(const Rig &rig)const{
        auto &n=rig.nodes[binding.node];
        return binding.center+Z*(n.bend*(binding.center.x-n.pivot.x)+n.flex.height(binding.center.y));
    }
    double centerRise(const Rig &rig)const{
        return rig.nodes[binding.node].flex.height(binding.center.y);
    }
    void release(Rig &rig,Vehicle &v,const Camera &origin){
        auto &n=rig.nodes[binding.node];
        releasedBend=n.bend;
        releasedFlex=n.flex;
        if(binding.cap>=0)for(auto [member,source]:binding.members){
            auto &control=rig.nodes[source];
            frozen.push_back({control.pivot+control.shift-control.rotation.rotate(control.pivot),control.rotation});
        }
        auto &parent=v.body;
        auto q=parent.attitude;
        V local=n.pivot+n.shift+n.rotation.rotate(localCenter(rig)-n.pivot);
        // Freeze the current sweep into the fragment frame, including
        // the point about which its mass and angular velocity act.
        Q orientation=n.rotation;
        if(binding.sweepNode>=0){
            auto &pivot=rig.nodes[binding.sweepNode];
            local=pivot.pivot+pivot.shift+pivot.rotation.rotate(local-pivot.pivot);
            orientation=pivot.rotation*orientation;
        }
        auto &s=v.spec;
        V oldCenter=v.massMoment*(1/parent.mass);
        V arm=q.rotate(local),omega=parent.omega(q,parent.L);
        location=origin;
        location.translate(arm.x,arm.y);location.alt+=arm.z;
        body.mass=binding.mass;body.inertia=inertia();
        body.attitude=q*orientation;
        body.velocity=parent.velocity+omega.cross(arm-q.rotate(oldCenter));
        auto momentum=[](const Rigid &b,V w){
            V rate=b.attitude.inverse().rotate(w);
            return b.attitude.rotate({rate.x*b.inertia.x,rate.y*b.inertia.y,rate.z*b.inertia.z});
        };
        body.L=momentum(body,omega);
        // The simulator uses diagonal body inertia. Preserve angular rate
        // across release and transfer the point velocity to the freed mesh.
        v.massMoment=v.massMoment-local*body.mass;
        s.dry-=body.mass;parent.mass-=body.mass;
        V center=v.massMoment*(1/parent.mass);
        parent.velocity=parent.velocity+omega.cross(q.rotate(center-oldCenter));
        auto parallel=[](V p,double m){return V{p.y*p.y+p.z*p.z,p.x*p.x+p.z*p.z,p.x*p.x+p.y*p.y}*m;};
        // Project the fragment's principal moments into the airframe axes.
        auto diagonal=[&](V axis,double value){
            V u=orientation.rotate(axis);
            return V{u.x*u.x,u.y*u.y,u.z*u.z}*value;
        };
        V transferred=diagonal(X,body.inertia.x)+diagonal(Y,body.inertia.y)+diagonal(Z,body.inertia.z);
        parent.inertia=parent.inertia-transferred-parallel(local,body.mass)
            +parallel(oldCenter,parent.mass+body.mass)-parallel(center,parent.mass);
        parent.L=momentum(parent,omega);
        detached=true;
        rupture=binding.cap>=0;
    }
    double failureRate(V flow,double density)const{
        // Equivalent airspeed tracks dynamic pressure. Cross-flow adds
        // bending load, including asymmetric incidence during a roll.
        double normal=flow.dot(binding.vertical?Y:Z);
        double eas=sqrt(max(0.,density/1.225)*(flow.dot(flow)+12*normal*normal));
        return .22*clamp((eas-15)/90,0.,2.);
    }
    void advance(World &w,const Environment &env,double dt){
        age+=dt;
        if(age>90||w.body!=location.planet){retired=true;return;}
        auto q=body.attitude;
        V spin=body.omega(q,body.L);
        V relative=body.velocity-env.wind;
        V face=q.rotate(binding.vertical?Y:Z);
        double speed=relative.length(),across=relative.dot(face);
        auto local=env;
        local.altitude=location.alt;
        double density=local.atmosphere().density;
        double area=binding.chord*binding.span;
        // Pressure acts slightly ahead of the centroid. As the plate turns,
        // the projected drag changes and the aerodynamic moment reverses.
        V force=face*(-.56*density*area*abs(across)*across);
        body.apply(force,q.rotate(X*(.09*binding.chord)));
        body.apply(relative*(-.036*density*area*speed)-Z*(body.mass*env.gravity));
        body.torque=body.torque-body.L*(.65+.10*spin.length());
        body.integrate(dt);
        auto step=body.position;body.position={};
        double first=1.000001;
        building=w.buildings&&w.buildings->intersect(location.lon,location.lat,location.alt,step,first,normal,roof);
        if(building)step=step*first;
        location.translate(step.x,step.y);location.alt+=step.z;
        auto col=w.water(location.lon,location.lat);
        if(location.alt<=col.level){
            location.alt=col.level;water=col.wet();building=false;normal=Z;
            if(!water){
                auto h=w.contact(location.lon,location.lat);
                normal={h.normal.x,h.normal.z,h.normal.y};
            }
        }else if(!building)return;
        impact=retired=true;
    }
};
vector<SurfaceState> surfaces;
#include "wing_lift.inl"
void stepSurfaces(Rig &rig,Vehicle &v,const Camera &at,World &w,const Environment &env,double dt,const Spec &base){
    using F=Rig::DamageProfile::Surface;
    for(auto &f:surfaces){
        if(!f.damage)continue;
        if(!f.detached){
            // A loose assembly under sustained airflow progresses to separation.
            if(f.damage>=.6){
                V flow=v.body.attitude.inverse().rotate(v.body.velocity-env.wind);
                V omega=v.body.attitude.inverse().rotate(v.body.omega(v.body.attitude,v.body.L));
                V point=f.localCenter(rig);
                if(f.binding.sweepNode>=0){
                    auto &pivot=rig.nodes[f.binding.sweepNode];
                    point=pivot.pivot+pivot.shift+pivot.rotation.rotate(point-pivot.pivot);
                }
                flow=flow+omega.cross(point);
                f.damage=min(1.,f.damage+dt*f.failureRate(flow,env.atmosphere().density));
            }
            f.pose(rig,v);
            if(f.damage>=1){
                if(f.binding.role==F::Wing)for(auto &child:surfaces){
                    if(child.detached||child.binding.role!=F::Aileron||child.binding.center.y*f.binding.center.y<=0)continue;
                    child.damage=1;
                    // Release at the bent hinge before clearing inherited flex.
                    child.release(rig,v,at);
                    child.pose(rig,v);
                }
                f.release(rig,v,at);
                f.wingContacts(rig,v,base);
            }
        }
        f.pose(rig,v);
    }
    updateWingLift(rig,v,base);
    // Advance newly freed controls and their wing on the same substep,
    // independent of the order in which the bindings were declared.
    for(auto &f:surfaces)if(f.detached&&!f.retired)f.advance(w,env,dt);
}
