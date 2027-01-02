// Included in fleet. A component condition has no dependencies on AI,
// render state, aircraft identity or the source of the event.
struct ComponentCondition {
    string id;
    double integrity=1,function=1,fluid=1,heat=0;
    void impair(double severity){
        integrity=max(0.,integrity-severity);
        function=min(function,integrity);
    }
    // Normalized training model, not a calibrated temperature or oil capacity.
    void leak(double dt,double loss,double load){
        fluid=max(0.,fluid-dt*.31*loss);
        heat=clamp(heat+dt*(.68*loss*load-.15*heat),0.,1.);
    }
};

// First adapter: animated airframes and one or two propulsion assemblies.
// Counts and leak anchors retain the original range snapshot layout.
struct VehicleDamage {
    vector<ComponentCondition> components;
    bool bodyOnly=false;
    double root=0,aft=0,nose=0,bound=15;
    enum Zone { Port, Starboard, Tail, Motor, Center, Count };
    array<int,Count> hits{},cannonHits{};
    bool twin=false,jet=false;
    double nacelleRadius=0;
    struct Nacelle {
        V hub;
        int engine=-1,hits=0,cannonHits=0;
        double trouble=0;
    };
    array<Nacelle,2> sides{}; // port, starboard, resolved from prop hub geometry
    double trouble=0,smokeClock=0;
    struct Mark { int node; V point,normal; bool cannon=false,exit=false; };
    vector<Mark> marks;
    Mark leak{};
    array<Mark,2> engineLeaks{};
    struct Block {int node;unsigned first,end;V lo,hi;};
    vector<Block> blocks;
    // Geometry is shared across instances of a cooked mesh. Keep only positions
    // for contacts. Poses, component bindings, fragments and marks are per unit.
    using Positions=vector<array<float,3>>;
    shared_ptr<const Positions> vertices;
    #include "structure.inl"
    struct Pose : Rig::Pose {
        Rig::Flex flex;
        double centerRise=0;
        double bend=0,pivot=0;
        bool separated=false;
        V apply(V p)const{return Rig::Pose::apply(p+Z*(bend*(p.x-pivot)+flex.height(p.y)));}
        V normal(V n)const{return q.rotate((n-(X*bend+Y*flex.slope)*n.z).unit());}
    };
    vector<Pose> poses;
    Pose pose(int node)const{return node<0?Pose{}:poses[node];}
    void animate(const fleet::Rig &rig){
        if(poses.empty())return;
        for(size_t i=0;i<poses.size();i++){
            auto &n=rig.nodes[i];
            auto p=pose(n.parent);
            auto &out=poses[i];
            auto &motion=n.motionSource>=0?rig.nodes[n.motionSource]:n;
            out.q=p.q*motion.rotation;
            out.flex=n.flex;
            out.bend=n.bend;out.pivot=n.pivot.x;out.separated=n.separated;
            out.offset=p.apply(n.pivot+motion.shift)-out.q.rotate(n.pivot);
        }
        for(auto &f:surfaces)if(f.detached)
            poses[f.binding.node].centerRise=f.centerRise(rig);
    }

    Pose fragmentPose(const SurfaceState &part,int node)const{
        Pose p=pose(node);
        auto local=part.controlPose(node);
        p.q=local.q;
        auto c=part.binding.center;
        auto main=pose(part.binding.node);
        p.offset=local.offset-c-Z*(main.bend*(c.x-main.pivot)+main.centerRise);
        return p;
    }
    #include "internal_hit.inl"
    void bind(const Rig::DamageProfile &profile){
        if(profile.ids.empty())return;
        bodyOnly=profile.bodyOnly;
        root=profile.root;aft=profile.aft;nose=profile.nose;
        twin=profile.twin;jet=profile.jet;nacelleRadius=profile.nacelleRadius;
        surfaces.clear();
        for(auto &binding:profile.surfaces)surfaces.emplace_back().bind(binding);
        components.clear();
        for(auto &id:profile.ids)components.push_back({id});
        for(int i=0;i<2;i++){
            sides[i].engine=profile.mounts[i].engine;
            sides[i].hub=profile.mounts[i].hub;
        }
    }
    void bindExterior(const Rig &rig){
        if(!components.empty())return;
        for(auto &batch:rig.batches)if(batch.mesh<rig.bodyCount&&!batch.glass&&batch.count){
            bodyOnly=true;
            components.push_back({"body"});
            break;
        }
    }
    void enableMesh(const Rig &rig,shared_ptr<const Positions> shared={}){
        if(components.empty())throw runtime_error("Missing damage profile");
        if(!blocks.empty())return;
        poses.resize(rig.nodes.size());animate(rig);
        if(shared)vertices=move(shared);
        else{
            auto bytes=fleet::resource::read(rig.folder/"geometry.bin");
            using Vertex=fleet::legacy::Vertex;
            if(bytes.empty()||bytes.size()>128*1024*1024||bytes.size()%sizeof(Vertex))
                throw runtime_error("Invalid vehicle damage geometry");
            auto positions=make_shared<Positions>(bytes.size()/sizeof(Vertex));
            for(size_t i=0;i<positions->size();++i){
                Vertex vertex;
                memcpy(&vertex,bytes.data()+i*sizeof(Vertex),sizeof(Vertex));
                (*positions)[i]={vertex.x,vertex.y,vertex.z};
            }
            vertices=move(positions);
        }
        // Small contiguous triangle clusters in bind space. Rigid animated
        // batches use the same pivot hierarchy as the exterior renderer.
        for(auto &batch:rig.batches){
            if(batch.mesh>=rig.bodyCount||batch.glass)continue;
            if(batch.first>vertices->size()||batch.count>vertices->size()-batch.first||batch.count%3)
                throw runtime_error("Bad damage mesh span");
            for(unsigned i=batch.first;i<batch.first+batch.count;i+=192){
                unsigned end=min(i+192,batch.first+batch.count);
                V lo=point(i),hi=lo;
                for(unsigned j=i+1;j<end;j++){
                    V p=point(j);
                    lo={min(lo.x,p.x),min(lo.y,p.y),min(lo.z,p.z)};
                    hi={max(hi.x,p.x),max(hi.y,p.y),max(hi.z,p.z)};
                }
                V extent{max(abs(lo.x),abs(hi.x)),max(abs(lo.y),abs(hi.y)),max(abs(lo.z),abs(hi.z))};
                bound=max(bound,extent.length()+1.);
                blocks.push_back({batch.node,i,end,lo,hi});
            }
        }
        bindInternals(rig);
    }
    V point(unsigned i)const{auto &v=(*vertices)[i];return {v[0],v[1],v[2]};}
    bool intersect(V start,V step,double &first,Mark &mark,const SurfaceState *freePart=nullptr,double minFraction=0)const{
        if(start.length()>bound+step.length())return false;
        bool found=false;
        int last=-2;
        V origin,ray,hi,lo;
        for(auto &block:blocks){
            if(freePart?(!freePart->binding.owns(block.node)&&(freePart->binding.cap<0||block.node!=freePart->binding.cap)):block.node>=0&&poses[block.node].separated)continue;
            if(last!=block.node){
                last=block.node;
                auto p=freePart?fragmentPose(*freePart,last):pose(last);
                origin=p.q.inverse().rotate(start-p.offset);
                ray=p.q.inverse().rotate(step);
                origin.z-=p.bend*(origin.x-p.pivot)+p.flex.height(origin.y);
                ray.z-=p.bend*ray.x+p.flex.slope*ray.y;
                V end=origin+ray;
                hi={max(origin.x,end.x),max(origin.y,end.y),max(origin.z,end.z)};
                lo={min(origin.x,end.x),min(origin.y,end.y),min(origin.z,end.z)};
            }
            if(hi.x<block.lo.x||lo.x>block.hi.x||hi.y<block.lo.y||lo.y>block.hi.y||
               hi.z<block.lo.z||lo.z>block.hi.z)continue;
            for(unsigned i=block.first;i<block.end;i+=3){
                V a=point(i),e=point(i+1)-a,f=point(i+2)-a;
                V p=ray.cross(f),d=origin-a;
                double det=e.dot(p);
                if(abs(det)<1e-10)continue;
                double u=d.dot(p)/det;
                if(u<0||u>1)continue;
                V q=d.cross(e);
                double v=ray.dot(q)/det,t=f.dot(q)/det;
                if(v<0||u+v>1||t<minFraction||t>1||t>=first)continue;
                first=t;found=true;
                mark={last,origin+ray*t,e.cross(f).unit()*(det>0?1.:-1.)};
            }
        }
        return found;
    }
    int slotFor(Zone zone,int side=0)const{
        if(bodyOnly)return 0;
        if(zone==Motor)return 4+side;
        if(zone==Center)return 3;
        return int(zone);
    }
    bool engineDamaged(int i=0)const{
        return !bodyOnly&&components.size()>size_t(4+i)&&components[4+i].integrity<1;
    }
    int total()const{return hits[0]+hits[1]+hits[2]+hits[3]+hits[4];}

    // Shared service exposure by existing component slot. No extra scored hits.
    static void serviceHit(Rig::DamageSystems *systems,int slot,double severity){
        if(!systems)return;
        using S=Rig::DamageSystems;
        if(slot>=4){
            systems->hit(S::Cooling,severity);
            systems->hit(S::Fuel,.5*severity);
        }else{
            systems->hit(S::Hydraulic,slot==3?.6*severity:severity);
            systems->hit(slot<2?S::Fuel:S::Electrical,severity);
        }
    }
    void record(Zone zone,int side,Mark m,bool cannon,bool puncture=true,double transfer=1){
        m.cannon=cannon;
        auto &n=sides[side];
        components[slotFor(zone,side)].impair(transfer*(cannon?.44:.22));
        if(twin&&zone==Motor){
            engineLeaks[side]=m;
            ++n.hits;n.cannonHits+=cannon;
        }
        if(transfer>0&&(zone==Motor||!hits[Motor]))leak=m;
        ++hits[zone];cannonHits[zone]+=cannon;
        if(puncture&&marks.size()<128)marks.push_back(m);
    }

    // Dimensionless game response, normalized to the reference range.
    // A shallow strike still tears skin but transfers less normal load.
    static double impactScale(V relative,V normal){
        double v2=relative.dot(relative);
        double vn=relative.dot(normal);
        return clamp((.35*v2+.65*vn*vn)/(850.*850.),0.,1.4);
    }
    // Direct scripted faults retain unit severity. Live rounds supply the
    // response at the actual moving contact, in the same frame as normal.
    void strike(Mark m,bool cannon=false,double scale=1,Rig::DamageSystems *systems=nullptr){
        if(bodyOnly){record(Center,0,m,cannon);return;}
        for(auto &f:surfaces)if(f.binding.owns(m.node)&&!f.detached){
            using F=Rig::DamageProfile::Surface;
            // Nearby punctures weaken an existing tear more than scattered
            // holes. Use the bounded mark history in undeformed body metres.
            double overlap=0;
            double radius=clamp(.25*f.binding.chord,.08,.35);
            for(auto &prior:marks)if(!prior.exit&&f.binding.owns(prior.node)){
                V delta=prior.point-m.point;
                overlap=max(overlap,1-delta.dot(delta)/(radius*radius));
            }
            double response=scale*f.skinResponse;
            // A clipped slat or spoiler belongs to the wing for release,
            // but carries less of a local strike into the parent skin.
            if(f.binding.cap>=0&&any_of(f.binding.members.begin(),f.binding.members.end(),
                [&](auto &part){return part.first==m.node;}))response*=.35;
            f.damage=min(1.,f.damage+response*(cannon?.44:.22)*(1+.45*overlap));
            // A rotating mesh has a known owner even if it crosses another
            // zone. Damage to a hinge should not disable every tail control.
            auto role=f.binding.role;
            bool port=f.binding.center.y>0;
            Zone zone=role==F::Door?Center:role==F::Rudder||role==F::Elevator?Tail:port?Port:Starboard;
            if(role==F::Wing)serviceHit(systems,slotFor(zone),response*(cannon?.09:.045));
            record(zone,port?0:1,m,cannon,true,response*(role==F::Wing?.45:role==F::Flap?.15:0.));
            return;
        }
        V p=pose(m.node).apply(m.point);
        int side=!twin||p.y>0?0:1;
        auto &n=sides[side];
        bool motor=(jet?p.x<nose:p.x>nose)&&((twin||jet)?hypot(p.y-n.hub.y,p.z-n.hub.z)<=nacelleRadius:abs(p.y)<=root);

        Zone zone=motor?Motor:p.x<aft?Tail:abs(p.y)>root?(p.y>0?Port:Starboard):Center;
        serviceHit(systems,slotFor(zone,side),scale*(cannon?.14:.07));
        record(zone,side,m,cannon,true,scale);
    }
    void inject(const string &id,int amount){
        for(auto &f:surfaces)if(f.binding.id==id&&amount>=1&&amount<=5){
            f.damage=min(1.,f.damage+amount*.2);
            return;
        }
        auto it=find_if(components.begin(),components.end(),[&](auto &c){return c.id==id;});
        if(it==components.end()||amount<1||amount>5)throw runtime_error("Invalid component failure "+id);
        int slot=int(it-components.begin()),side=slot==5;
        Zone zone=bodyOnly?Center:slot>=4?Motor:slot==3?Center:Zone(slot);
        V at=zone==Motor?sides[side].hub:zone==Tail?V{aft,0,0}:
            zone==Center?V{}:V{0,zone==Port?root:-root,0};
        for(int i=0;i<amount;i++)record(zone,side,{-1,at,Z},false,false);
    }
    template<class Session> void tick(Session &s,Controls &commands,double dt){
        auto &v=s.vehicle;
        if(bodyOnly||!total())return;
        auto severity=[&](Zone z){return 1-components[slotFor(z)].integrity;};
        double left=severity(Port),right=severity(Starboard),tail=severity(Tail);
        commands.roll*=1-.9*max(left,right);
        commands.pitch*=1-tail;
        commands.yaw*=1-tail;
        v.spec.aero.drag=s.model.spec.aero.drag+.008*(left+right+tail)+.006*severity(Center);
        for(size_t i=0;i<v.spec.panels.size();i++)
            v.spec.panels[i].area=zoneArea(s.model.spec.panels[i]);
        if(v.spec.panels.empty()){
            // Aggregate lift acts toward the less damaged wing.
            auto &base=s.model.spec.aero;
            double fraction=1-.22*(left+right);
            v.spec.aero.zeroLift=base.zeroLift*fraction;
            v.spec.aero.liftSlope=base.liftSlope*fraction;
            v.spec.aero.maxLift=base.maxLift*fraction;
            v.spec.aero.liftArmY=.055*v.spec.span*(right-left);

        }
        auto engineStep=[&](int side,double loss,double &trouble){
            auto &c=components[4+side];
            auto &e=s.rig->engines[sides[side].engine];
            c.leak(dt,loss,e.enabled?clamp(commands.throttle+.3,.3,1.):0.);
            trouble=min(1.,trouble+dt*loss*(.32+.05*c.heat+.04*(1-c.fluid)));
            c.function=max(0.,1.-(jet?.3:.45)*loss-trouble);
            if(jet)e.jetHealth=c.function;
            else e.propHealth=c.function;
            if(c.function<=0){trouble=1;e.enabled=false;}
        };
        if(twin){
            for(int i=0;i<2;i++)if(components[4+i].integrity<1)
                engineStep(i,1-components[4+i].integrity,sides[i].trouble);
        }else if(severity(Motor)>0||(!jet&&severity(Center)>0)){
            engineStep(0,min(1.,severity(Motor)+(jet?0.:.296875*severity(Center))),trouble);
        }
    }
};
