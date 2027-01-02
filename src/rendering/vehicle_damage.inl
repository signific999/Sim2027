// Scene presentation consumes vehicle condition independently of the pilot.
    void damageSmoke(Session &s,Effects &fx,double dt){
        auto &d=s.damage;
        if(!d.total()||!fx.detail||d.bodyOnly)return;
        bool motor=d.engineDamaged()||d.engineDamaged(1);
        if(!motor&&d.components[d.slotFor(d.Center)].integrity==1&&
           d.components[d.Port].integrity==1&&d.components[d.Starboard].integrity==1)return;
        d.smokeClock+=dt;
        bool dark=motor||d.trouble>.25;
        // Interpolate emissions along the flight path even on a long frame.
        double interval=(dark?.008:.013)*(fx.detail==1?1.7:1.);
        if(d.jet)interval*=.55;
        double radius=(dark?.55:.31)*(d.jet?1.65:1.);
        auto &b=s.vehicle.body;
        while(d.smokeClock>=interval){
            d.smokeClock-=interval;
            auto emit=[&](const fleet::VehicleDamage::Mark &source,double loss,int slot){
                // Age the new puff to the frame boundary using the same
                // inherited velocity as the subsequent particle simulation.
                if(d.pose(source.node).separated)return;
                V p=delta(fx.anchor,s.origin)+b.attitude.rotate(d.pose(source.node).apply(source.point))
                    -b.velocity*(.42*d.smokeClock);
                Effects::Particle puff{Effects::Cloud,p,b.velocity*.58+fx.jitter()*1.6,
                    dark?V{.052,.047,.043}:V{.54,.55,.56},radius,1.05+loss,
                    dark?.91:.55,dark?3.2:1.55,-.08,1.8};
                puff.age=.06+d.smokeClock;
                fx.spawn(puff);
                auto &c=d.components[slot];
                if(dark&&c.fluid>0&&c.fluid<1&&fx.random01()<.18)
                    fx.spawn({Effects::Drop,p,b.velocity*.75+fx.jitter(),{.45,.32,.15},.04,0,.88,.7,1,1.6});
            };
            if(motor){
                for(int i=0;i<(d.twin?2:1);i++)if(d.engineDamaged(i)){
                    fleet::VehicleDamage::Mark hub{-1,d.sides[i].hub,Z};
                    auto &source=d.twin?(d.sides[i].hits?d.engineLeaks[i]:hub):(d.hits[d.Motor]?d.leak:hub);
                    emit(source,d.twin?d.sides[i].trouble:d.trouble,4+i);
                }
            }else emit(d.leak,d.trouble,4);
        }
    }
    void wingRupture(Session &s,const fleet::VehicleDamage::SurfaceState &f,Effects &fx){
        if(!fx.detail||fx.anchor.planet!=s.origin.planet)return;
        auto &a=f.binding;
        auto &rig=*s.rig;
        V cut=a.center;
        cut.y=rig.nodes[a.node].pivot.y;
        double front=-1e6,back=1e6;
        for(auto &block:s.damage.blocks)if(block.node==a.cap){
            front=max(front,block.hi.x);
            back=min(back,block.lo.x);
        }
        if(front>back)cut.x=.5*(front+back);
        // The rib follows the parent sweep pivot after tip release.
        auto &pose=s.damage.poses;
        if(pose.empty())return;
        auto &root=pose[a.cap];
        V arm=s.vehicle.body.attitude.rotate(root.apply(cut));
        V center=delta(fx.anchor,s.origin)+arm;
        auto &body=s.vehicle.body;
        V velocity=body.velocity+body.omega(body.attitude,body.L).cross(arm);
        auto q=body.attitude*root.q;
        for(int i=fx.count(12+4*a.chord);i>0;i--){
            V p=center+q.rotate(X*((fx.random01()-.5)*a.chord*.65)+Z*((fx.random01()-.5)*.11));
            V v=velocity+q.rotate(fx.jitter()*6);
            double shade=.21+fx.random01()*.5;
            fx.spawn({Effects::SkinChip,p,v,{shade,shade*.96,shade*.88},.02+fx.random01()*.043,
                      0,.95,.44+fx.random01()*.65,1.,.48+fx.random01()*1.1});
        }
    }
    void damageDraw(const Session &s,GPU &gpu,const Camera &camera)const{
        auto &d=s.damage;
        V center=delta(camera,s.origin);
        if(camera.planet!=s.origin.planet)return;
        auto body=s.vehicle.body.attitude;
        for(auto &m:d.marks){
            auto p=d.pose(m.node);
            V at=center+body.rotate(p.apply(m.point));
            V normal=body.rotate(p.normal(m.normal));
            if(p.separated){
                auto &parts=d.surfaces;
                auto it=find_if(parts.begin(),parts.end(),[&](auto &f){return f.binding.owns(m.node);});
                if(it==parts.end()||it->retired)continue;
                auto q=it->body.attitude;
                auto local=d.fragmentPose(*it,m.node);
                at=delta(camera,it->location)+q.rotate(local.apply(m.point));
                normal=q.rotate(local.normal(m.normal));
            }
            if(at.length()>180*camera.viewZoom)continue;
            V u=normal.cross(abs(normal.z)<.85?Z:X).unit(),v=normal.cross(u);
            // Overlapping thin facets make a dark puncture with a metal lip.
            for(int layer=0;layer<2;layer++)for(int k=0;k<2;k++){
                double r=(layer?.026:.033)*(m.cannon?1.65:1.)*(m.exit?1.3:1.);
                V axis=k?(u+v)*.70710678:u;
                GPU::DrawPart part{};
                part.origin=SceneryArea::pack(at+normal*(.003+layer*.002));
                part.x=SceneryArea::pack(axis*r);
                part.y=SceneryArea::pack(normal.cross(axis)*r);
                part.z=SceneryArea::pack(normal*(m.exit&&!layer?.005:.001));
                part.color=layer?XMFLOAT4{.006f,.004f,.003f,1}:XMFLOAT4{.32f,.29f,.24f,1};
                gpu.parts.push_back(part);
            }
        }
    }
    // Reuse the original textured batches even after the parent leaves view.
    void drawSeparated(Session &s,GPU &gpu,const Camera &camera)const{
        auto &rig=*s.rig;
        for(auto &f:s.damage.surfaces){
            if(!f.detached||f.retired||camera.planet!=f.location.planet)continue;
            auto center=delta(camera,f.location);
            if(center.length()>2500*camera.viewZoom)continue;
            auto &model=rig.upload(gpu);
            auto attitude=f.body.attitude;
            auto node=f.binding.node;
            double bend=rig.nodes[node].bend;
            auto pack=[](V p){return SceneryArea::pack(p);};
            V origin=center-attitude.rotate(f.localCenter(rig));
            for(auto &b:rig.batches)if((f.binding.owns(b.node)||(f.binding.cap>=0&&b.node==f.binding.cap))&&b.mesh<rig.bodyCount){
                auto flex=rig.nodes[b.node].flex;
                auto pose=f.controlPose(b.node);
                auto q=attitude*pose.q;
                V offset=origin+attitude.rotate(pose.offset)+q.rotate(Z*(flex.offset-bend*rig.nodes[b.node].pivot.x));
                gpu.meshes.push_back({{pack(offset),pack(q.rotate(X+Z*bend)),pack(q.rotate(Y+Z*flex.slope)),
                    pack(q.rotate(Z)),{0,0,0,0}},b.first,b.count,b.glass});
                auto &m=gpu.meshes.back();
                m.paintCoat=rig.paintCoat;
                m.vertices={model.vertices->GetGPUVirtualAddress(),UINT(model.vertices->GetDesc().Width),48};
                if(flex.slope!=0)m.transform.x.w=-8192.f;
                m.transform.z.w=float(model.base);
            }
        }
    }
