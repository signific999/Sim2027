// Exercise both sweep pivots at forward, intermediate and full travel.
// A zero-duration evaluation changes only the rig, isolating the release
// transform from subsequent aircraft and fragment motion.
for(int side:{1,-1}){
    Launch cfg;cfg.selectScenario("TomcatWingBreakup.xml");
    pilot::Scene scene;scene.init(cfg,w,actor);
    auto &s=*scene.driver();
    auto &r=*s.rig;
    auto &d=s.damage;
    auto &v=s.vehicle;
    auto tip=find_if(d.surfaces.begin(),d.surfaces.end(),[&](auto &f){
        return f.binding.sweepNode>=0&&side*f.binding.center.y>0;
    });
    check(tip!=d.surfaces.end(),"Missing swept tip");
    auto &a=tip->binding;
    check(a.spoiler>=0&&!a.members.empty()&&r.nodes[a.node].parent==a.sweepNode,"Sweep hierarchy");
    auto contact=find_if(r.movingContacts.begin(),r.movingContacts.end(),[&](auto &c){return c.node==a.sweepNode;});
    check(contact!=r.movingContacts.end()&&side*contact->rest.y>abs(r.nodes[a.node].pivot.y),"Missing sweep contact");
    for(auto &f:d.surfaces)f.damage=0;
    d.inject(a.id,4);
    auto sweepTo=[&](double degrees){
        r.sweep=degrees;
        r.evaluate(s.u,v,s.origin,s.environment(),0);
        d.animate(r);
    };
    tip->pose(r,v);
    double forward=0;
    int fold=a.folds+2;
    auto block=find_if(d.blocks.begin(),d.blocks.end(),[&](auto &b){return b.node==fold;});
    check(block!=d.blocks.end(),"Missing Tomcat fold geometry");
    for(double angle:{0.,24.,48.}){
        sweepTo(angle);
        auto parent=d.pose(a.sweepNode);
        auto pos=d.pose(a.node).apply(a.center);
        check((parent.apply(tip->localCenter(r))-pos).length()<1e-6,"Wing flex lost sweep pivot");
        auto mount=v.spec.contacts.at(contact->index).mount;
        check((mount-d.pose(a.node).apply(contact->rest)).length()<1e-6,"Swept contact left deformed skin");
        for(auto [member,source]:a.members){
            auto child=d.pose(member),original=d.pose(source);
            check(!child.separated&&(child.offset-original.offset).length()<1e-6&&
                  (child.q.rotate(dyn::Z)-original.q.rotate(dyn::Z)).length()<1e-6,"Split control lost pivot");
        }
        if(!angle)forward=pos.x;
        else check(pos.x<forward-1,"Swept tip failed to travel aft");
        auto skin=d.pose(fold);
        bool hit=false;
        for(unsigned i=block->first;i<block->end&&!hit;i+=3){
            auto x=skin.apply(d.point(i)),y=skin.apply(d.point(i+1)),z=skin.apply(d.point(i+2));
            auto n=(y-x).cross(z-x);
            if(n.length()<1e-8)continue;
            fleet::VehicleDamage::Mark m{};
            double t=2;
            hit=d.intersect((x+y+z)*(1./3)+n.unit()*.002,n.unit()*(-.004),t,m)&&m.node==fold;
        }
        check(hit,"Swept deformed skin missed");
    }
    d.inject(a.id,1);
    tip->pose(r,v);
    auto parent=d.pose(a.sweepNode);
    auto [piece,source]=a.members.front();
    auto &control=r.nodes[source];
    control.rotation=dyn::Q::rotation(dyn::Y*.27);
    control.shift={.04,0,-.05};
    d.animate(r);
    auto sample=r.nodes[piece].pivot+dyn::X*.33;
    auto attached=d.pose(piece).apply(sample);
    auto release=v.body.attitude.rotate(parent.apply(tip->localCenter(r)));
    auto axis=v.body.attitude.rotate(parent.q.rotate(dyn::X));
    d.stepSurfaces(r,v,s.origin,w,s.environment(),0,s.model.spec);
    check(tip->detached&&(fleet::delta(s.origin,tip->location)-release).length()<.02,"Incorrect swept release point");
    check(v.spec.panels[a.spoiler].area==0&&v.spec.panels[a.panel].area>0&&
          v.spec.panels[a.panel].area<s.model.spec.panels[a.panel].area,"Lost swept panel still produces lift");
    sweepTo(0);
    auto frozen=d.fragmentPose(*tip,piece).apply(sample);
    check((tip->body.attitude.rotate(frozen)+release-v.body.attitude.rotate(attached)).length()<1e-6,
          "Control changed its position on wing release");
    check(tip->failureRate({140,0,0},.35)<tip->failureRate({140,0,0},1.225)&&
          tip->failureRate({140,0,20},1.225)>tip->failureRate({140,0,0},1.225)&&
          tip->failureRate({},1.225)==0,"Structural airflow loading");
    recording::Archive saved;
    recording::structure(saved,s,false);
    tip->frozen.clear();
    saved.reading=true;
    recording::structure(saved,s,false);
    check((d.fragmentPose(*tip,piece).apply(sample)-frozen).length()<1e-6,"Released control pose lost on replay");
    auto edge=contact->rest;
    edge.y=r.nodes[a.node].pivot.y;
    check((d.pose(a.sweepNode).apply(edge)-v.spec.contacts[contact->index].mount).length()<1e-6,
          "Detached swept tip retained ground contact");
    check((tip->body.attitude.rotate(dyn::X)-axis).length()<1e-6,"Detached tip changed sweep");
    for(auto &m:a.members)check(d.pose(m.first).separated,"Outboard wing control remained attached");
    check(!d.pose(a.cap).separated&&d.pose(a.node).separated,"Tomcat fracture visibility");
    // Each rudder uses two pieces of skin on one hinge. Damaging the
    // secondary mesh should release both leaves and charge the mass once.
    auto rudder=[&](int sign)->fleet::VehicleDamage::SurfaceState&{
        for(auto &f:d.surfaces)if(f.binding.role==fleet::Rig::DamageProfile::Surface::Rudder&&
                                   f.binding.center.y*sign>0)return f;
        throw runtime_error("Missing Tomcat rudder");
    };
    auto &lost=rudder(side).binding;
    auto &kept=rudder(-side).binding;
    check(lost.members.size()==1&&kept.members.size()==1,"Missing second rudder skin");
    int member=lost.members.front().first;
    auto skin=find_if(d.blocks.begin(),d.blocks.end(),[&](auto &b){return b.node==member;});
    check(skin!=d.blocks.end(),"No rudder skin triangles");
    double dry=v.spec.dry;
    d.inject(lost.id,4);
    d.strike({member,d.point(skin->first),dyn::Y});
    d.stepSurfaces(r,v,s.origin,w,s.environment(),0,s.model.spec);
    d.animate(r);
    check(d.pose(lost.node).separated&&d.pose(member).separated&&
          !d.pose(kept.node).separated&&!d.pose(kept.members.front().first).separated,
          "Wrong Tomcat rudder skins released");
    check(abs(dry-v.spec.dry-lost.mass)<1e-6&&v.spec.panels[lost.panel].area==0&&
          v.spec.panels[kept.panel].area>0&&r.sections[kept.section].travel==1,
          "Incorrect Tomcat rudder mass or authority");
    cout<<"Tomcat sweep and rudder release passed on "<<(side>0?"port":"starboard")<<endl;
}
