// One explicitly authored, uncrewed practice target. No player
// or incidental traffic is registered for projectile collisions.
struct AirTarget {
    int id=-1;
    double root=0,aft=0,nose=0,speed=0,height=0,power=0,pitchBias=0;
    V course;
    double trimPitch=0;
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
    struct Mark { int node; V point,normal; };
    vector<Mark> marks;
    Mark leak{};
    array<Mark,2> engineLeaks{};
    struct Block {int node;unsigned first,end;V lo,hi;};
    vector<Block> blocks;
    vector<fleet::legacy::Vertex> vertices;
    using Pose=fleet::Rig::Pose;
    vector<Pose> poses;
    Pose pose(int node)const{return node<0?Pose{}:poses[node];}
    void animate(const fleet::Rig &rig){
        for(size_t i=0;i<poses.size();i++){
            auto &n=rig.nodes[i];
            auto p=pose(n.parent);
            auto &out=poses[i];
            out.q=p.q*n.rotation;
            out.offset=p.apply(n.pivot+n.shift)-out.q.rotate(n.pivot);
        }
    }
    void init(const Element &item,int index,Session &s){
        fleet::Attributes a{item.attrs};
        root=a.num("wingRoot");aft=a.num("tailStart");nose=a.num("engineStart");
        auto &b=s.vehicle.body;
        speed=b.velocity.length();height=s.origin.alt;power=s.lever;
        course=b.attitude.rotate(X);course.z=0;course=course.unit();
        auto propulsion=item.attr("propulsion","Propeller");
        jet=propulsion=="Jet";
        if(jet)trimPitch=b.attitude.rotate(X).z;
        if(id>=0||!s.rig||(!jet&&propulsion!="Propeller")||
           (jet?!s.rig->hasJets:!s.rig->hasProps)||
           s.vehicle.spec.kind!=Kind::Wing||s.origin.planet!=Body::Earth||
           !(root>0&&root<10&&aft<0&&aft>-20&&speed>0&&
             (jet?(nose<0&&nose>aft):(nose>0&&nose<10))))
            throw runtime_error("Invalid aerial practice target");
        auto &engines=s.rig->engines;
        twin=jet?engines.size()==2:item.attrs.contains("nacelleRadius");
        if(engines.size()!=(twin?2:1))throw runtime_error("Invalid target engine count");
        if(twin||jet){
            nacelleRadius=a.num("nacelleRadius");
            for(int i=0;i<int(engines.size());i++){
                auto &engine=engines[i];
                if(jet?(!engine.jet||engine.outlets.size()!=1):engine.prop.disks.size()!=1)
                    throw runtime_error("Target needs one nozzle or propeller per engine");
                V hub=jet?engine.outlets.front().position:engine.prop.disks.front().hub;
                auto &side=sides[!twin||hub.y>0?0:1];
                if(side.engine>=0||!(nacelleRadius>0&&nacelleRadius<(twin?abs(hub.y):root)&&
                    (jet?hub.x<nose:hub.x>nose)))
                    throw runtime_error("Invalid or overlapping practice target nacelles");
                side.hub=hub;side.engine=i;
            }
        }
        id=index;
        auto &rig=*s.rig;
        poses.resize(rig.nodes.size());animate(rig);
        auto bytes=fleet::resource::read(rig.folder/"geometry.bin");
        if(bytes.empty()||bytes.size()>128*1024*1024||bytes.size()%sizeof(vertices[0]))
            throw runtime_error("Invalid practice target geometry");
        vertices.resize(bytes.size()/sizeof(vertices[0]));
        memcpy(vertices.data(),bytes.data(),bytes.size());
        // Small contiguous triangle clusters in bind space. Rigid animated
        // batches use the same pivot hierarchy as the exterior renderer.
        for(auto &batch:rig.batches){
            if(batch.mesh>=rig.bodyCount||batch.glass)continue;
            for(unsigned i=batch.first;i<batch.first+batch.count;i+=192){
                unsigned end=min(i+192,batch.first+batch.count);
                V lo=point(i),hi=lo;
                for(unsigned j=i+1;j<end;j++){
                    V p=point(j);
                    lo={min(lo.x,p.x),min(lo.y,p.y),min(lo.z,p.z)};
                    hi={max(hi.x,p.x),max(hi.y,p.y),max(hi.z,p.z)};
                }
                blocks.push_back({batch.node,i,end,lo,hi});
            }
        }
    }
    V point(unsigned i)const{auto &v=vertices[i];return {v.x,v.y,v.z};}
    bool intersect(V start,V step,double &first,Mark &mark)const{
        if(start.length()>15+step.length())return false;
        bool found=false;
        int last=-2;
        V origin,ray,hi,lo;
        for(auto &block:blocks){
            if(last!=block.node){
                last=block.node;
                auto p=pose(last);
                origin=p.q.inverse().rotate(start-p.offset);
                ray=p.q.inverse().rotate(step);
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
                if(v<0||u+v>1||t<0||t>1||t>=first)continue;
                first=t;found=true;
                mark={last,origin+ray*t,e.cross(f).unit()*(det>0?1.:-1.)};
            }
        }
        return found;
    }
    int total()const{return hits[0]+hits[1]+hits[2]+hits[3]+hits[4];}
    void strike(Mark m,bool cannon=false){
        V p=pose(m.node).apply(m.point);
        int side=!twin||p.y>0?0:1;
        auto &n=sides[side];
        bool motor=(jet?p.x<nose:p.x>nose)&&((twin||jet)?hypot(p.y-n.hub.y,p.z-n.hub.z)<=nacelleRadius:abs(p.y)<=root);
        Zone zone=motor?Motor:p.x<aft?Tail:abs(p.y)>root?(p.y>0?Port:Starboard):Center;
        if(twin&&motor){
            engineLeaks[side]=m;
            ++n.hits;n.cannonHits+=cannon;
        }
        if(!total()||zone==Motor||(zone==Center&&!hits[Motor]))leak=m;
        ++hits[zone];cannonHits[zone]+=cannon;
        if(marks.size()<128)marks.push_back(m);
    }
    // Illustrative failure progression. The controller only requests normal
    // stick and throttle inputs. It cannot override a failed surface or engine.
    void fly(Session &s,double dt){
        auto &v=s.vehicle;
        auto &b=v.body;
        auto q=b.attitude;
        V rate=q.inverse().rotate(b.omega(q,b.L));
        double turn=b.velocity.dot(Z.cross(course));
        double bank=clamp(.08*turn,-.24,.24);
        double climb=clamp(.3*(height-s.origin.alt),-4.,4.)-b.velocity.z;
        double error=trimPitch+clamp(.02*climb,-.12,.12)-q.rotate(X).z;
        pitchBias=clamp(pitchBias+dt*error,-.45,.45);
        s.u.roll=clamp(3*(bank-q.rotate(Y).z)-rate.x,-1.,1.);
        s.u.pitch=clamp(3*error+.45*rate.y+pitchBias,-1.,1.);
        s.u.throttle=s.lever=clamp(power+.04*(speed-b.velocity.dot(course)),0.,1.);
        if(!total())return;
        auto severity=[&](Zone z){return min(1.,(hits[z]+cannonHits[z])*.22);};
        double left=severity(Port),right=severity(Starboard),tail=severity(Tail);
        s.u.roll*=1-.9*max(left,right);
        s.u.pitch*=1-tail;
        s.u.yaw*=1-tail;
        v.spec.aero.drag=s.model.spec.aero.drag+.008*(left+right+tail)+.006*severity(Center);
        for(size_t i=0;i<v.spec.panels.size();i++){
            auto &p=v.spec.panels[i];
            double loss=p.arm.x<aft?.65*tail:abs(p.arm.y)>root?.62*(p.arm.y>0?left:right):0;
            p.area=s.model.spec.panels[i].area*(1-loss);
        }
        if(v.spec.panels.empty()){
            // Aggregate lift acts toward the less damaged wing.
            auto &base=s.model.spec.aero;
            double fraction=1-.22*(left+right);
            v.spec.aero.zeroLift=base.zeroLift*fraction;
            v.spec.aero.liftSlope=base.liftSlope*fraction;
            v.spec.aero.maxLift=base.maxLift*fraction;
            v.spec.aero.liftArmY=.055*v.spec.span*(right-left);
        }
        auto degrade=[&](fleet::Rig::EngineData &engine,double damage,double loss){
            if(jet)engine.jetHealth=max(0.,1.-.3*damage-loss);
            else engine.prop.mixture=max(0.,1.-.45*damage-loss);
            if(loss>=1)engine.enabled=false;
        };
        if(twin){
            for(auto &n:sides)if(n.hits){
                auto &engine=s.rig->engines[n.engine];
                double damage=min(1.,(n.hits+n.cannonHits)*.22);
                n.trouble=min(1.,n.trouble+dt*.32*damage);
                degrade(engine,damage,n.trouble);
            }
            return;
        }
        trouble=min(1.,trouble+dt*(.32*severity(Motor)+(jet?0.:.095*severity(Center))));
        degrade(s.rig->engines.front(),severity(Motor),trouble);
    }
    void smoke(Session &s,Effects &fx,double dt){
        if(!total()||!fx.detail)return;
        smokeClock+=dt;
        bool dark=hits[Motor]||trouble>.25;
        // Interpolate emissions along the flight path even on a long frame.
        double interval=(dark?.008:.013)*(fx.detail==1?1.7:1.);
        if(jet)interval*=.55;
        double radius=(dark?.55:.31)*(jet?1.65:1.);
        auto &b=s.vehicle.body;
        while(smokeClock>=interval){
            smokeClock-=interval;
            auto emit=[&](const Mark &source,double loss){
                // Age the new puff to the frame boundary using the same
                // inherited velocity as the subsequent particle simulation.
                V p=delta(fx.anchor,s.origin)+b.attitude.rotate(pose(source.node).apply(source.point))
                    -b.velocity*(.42*smokeClock);
                Effects::Particle puff{Effects::Cloud,p,b.velocity*.58+fx.jitter()*1.6,
                    dark?V{.052,.047,.043}:V{.54,.55,.56},radius,1.05+loss,
                    dark?.91:.55,dark?3.2:1.55,-.08,1.8};
                puff.age=.06+smokeClock;
                fx.spawn(puff);
            };
            if(twin&&hits[Motor]){
                for(int i=0;i<2;i++)if(sides[i].hits)emit(engineLeaks[i],sides[i].trouble);
            }else emit(leak,trouble);
        }
    }
    void draw(const Session &s,GPU &gpu,const Camera &camera)const{
        V center=delta(camera,s.origin);
        if(center.length()>180*camera.viewZoom)return;
        auto body=s.vehicle.body.attitude;
        for(auto &m:marks){
            auto p=pose(m.node);
            V at=center+body.rotate(p.apply(m.point));
            V normal=body.rotate(p.q.rotate(m.normal));
            V u=normal.cross(abs(normal.z)<.85?Z:X).unit(),v=normal.cross(u);
            // Overlapping thin facets make a dark puncture with a metal lip.
            for(int layer=0;layer<2;layer++)for(int k=0;k<2;k++){
                double r=layer?.026:.033;
                V axis=k?(u+v)*.70710678:u;
                GPU::DrawPart part{};
                part.origin=SceneryArea::pack(at+normal*(.003+layer*.002));
                part.x=SceneryArea::pack(axis*r);
                part.y=SceneryArea::pack(normal.cross(axis)*r);
                part.z=SceneryArea::pack(normal*.001);
                part.color=layer?XMFLOAT4{.006f,.004f,.003f,1}:XMFLOAT4{.32f,.29f,.24f,1};
                gpu.parts.push_back(part);
            }
        }
    }
} drone;
