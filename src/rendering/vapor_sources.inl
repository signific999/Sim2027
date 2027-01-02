// Body-space metres. IDs are fixed by side or by authored outlet order,
// independent of which engines and surfaces are currently producing vapor.
struct VaporSource {
    enum Kind { Tip, Flap, Wing, JetTrail, StoreSmoke } kind;
    int id;
    V p,end;
    double width,strength;
};
template<class Emit> static void vaporSources(const Session &s,bool force,Emit emit){
    using A=VaporSource;
    auto &v=s.vehicle;
    auto &spec=v.spec;
    if(s.rig){
        int id=0;
        for(auto &e:s.rig->engines)if(e.jet)for(auto &n:e.outlets){
            if(e.rpm>0 && e.force>0 && n.share>0 && n.diameter>0)
                emit(A{A::JetTrail,id,n.position-n.axis*n.visualOffset,{},n.diameter,
                       force?1.:clamp(e.spool,.15,1.)});
            ++id;
        }
    }else if(v.thrust>0 && (spec.engine==Engine::Turbojet || spec.engine==Engine::Turbofan)){
        // Compact propulsion has one aggregate engine and no outlet geometry.
        emit(A{A::JetTrail,0,X*(-.7*spec.bodyRadius),{},clamp(.06*spec.span,.25,2.),
               force?1.:clamp(v.spool,.15,1.)});
    }
    if(!(spec.nativeComponents?spec.wings:spec.kind==dyn::Kind::Wing) || spec.span<=0)return;
    for(int id:{0,1}){
        auto load=v.wingLoad[id];
        double g=2*abs(load.liftN)/max(1.,9.80665*v.body.mass);
        if(!force && g<.05)continue;
        double side=id?1.:-1.,half=.5*spec.span;
        double chord=clamp(spec.area/spec.span,.1,max(.1,spec.span));
        V center=Y*(side*.5*half);
        bool hasFlap=spec.panels.empty() && load.flap>0;
        const Panel *main=nullptr;
        for(auto &p:spec.panels){
            if(p.arm.y*side<=0 || p.area<=0 || p.parent>=0 || p.spoiler || p.brake ||
               p.normal.z<.7 || (p.control!=Panel::Fixed && p.control!=Panel::Flap))continue;
            hasFlap|=p.control==Panel::Flap;
            if(!main || p.area>main->area)main=&p;
        }
        if(main){
            center=main->arm;
            chord=main->chord;
        }
        V tip=center+Y*(side*half-center.y);
        if(main && abs(main->span.y)>.01)tip.z+=(tip.y-center.y)*main->span.z/main->span.y;
        // Where available use the authored outer panel to estimate the
        // quarter-chord line, the true span, and the moving sweep transform.
        if(s.rig)for(auto &wing:s.damage.surfaces){
            auto &a=wing.binding;
            if(a.role!=fleet::Rig::DamageProfile::Surface::Wing || a.center.y*side<=0)continue;
            auto &node=s.rig->nodes[a.node];
            double y=node.pivot.y+(wing.detached?0:side*a.span);
            if(abs(a.center.y-center.y)>.1)
                tip=center+(a.center-center)*clamp((y-center.y)/(a.center.y-center.y),-1.,3.);
            tip.y=y;
            if(!wing.detached)tip.z+=node.flex.height(y);
            if(a.sweepNode>=0){
                auto &pivot=s.rig->nodes[a.sweepNode];
                auto sweep=[&](V p){return pivot.pivot+pivot.shift+pivot.rotation.rotate(p-pivot.pivot);};
                tip=sweep(tip);
                center=sweep(center);
            }
            break;
        }
        V root=center+(center-tip)*.64;
        root.y=side*min(.16*half,.4*abs(tip.y));
        double strength=force?1.:clamp(g*.42,0.,1.);
        double width=clamp(chord*.058,.065,.30);
        emit(A{A::Tip,id,tip-X*(.18*chord),{},width,strength});
        if(hasFlap && (force || load.flap>.01)){
            // A structural flap supplies an explicit hinge and dimensions.
            // Otherwise estimate its outer edge from the loaded semispan.
            V edge=root+(tip-root)*.59-X*(.52*chord);
            if(s.rig)for(auto &part:s.damage.surfaces){
                auto &a=part.binding;
                if(a.role!=fleet::Rig::DamageProfile::Surface::Flap || a.center.y*side<=0)continue;
                auto &node=s.rig->nodes[a.node];
                V corner=a.center+Y*(side*.5*a.span)-X*(.5*a.chord);
                edge=node.pivot+node.shift+node.rotation.rotate(corner-node.pivot);
                hasFlap=!part.detached;
                break;
            }
            if(hasFlap)emit(A{A::Flap,id,edge,{},width*.78,force?1.:strength*load.flap});
        }
        if(force || load.liftN>0){
            V rise=Z*(chord*.09);
            emit(A{A::Wing,id,root+rise,tip+rise,chord,force?1.:clamp((g-.6)*.42,0.,1.)});
        }
    }
}
