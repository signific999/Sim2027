void draw(GPU &gpu,const Camera &camera){
    if(detail)treads.draw(gpu,camera);
    if(!detail|| (trails.empty()&&sheets.empty()&&pool.empty()&&jets.empty()&&lamps.empty()&&buildingScars.empty()))return;
    V offset=delta(camera,anchor);
    auto pack=[](V p,double w){return XMFLOAT4(float(p.x),float(p.z),float(p.y),float(w));};
    auto rgb=[](V c,double w){return XMFLOAT4(float(c.x),float(c.y),float(c.z),float(w));};
    auto sprite=[&](Kind kind,V p,V axis,double r,V color,double alpha,double phase=0){
        p=p+offset;
        double distance=p.length()/max(1.,camera.viewZoom);
        double coverage=(r+axis.length())*(detail==1?620:1450)/max(.01,distance);
        alpha*=clamp((coverage-.28)*1.5,0.,1.);
        if(alpha<.003||gpu.sprites.size()>=budget())return;
        gpu.sprites.push_back({pack(p,r),pack(axis,double(kind)+phase),rgb(color,alpha)});
    };
    int lights=0;
    for(auto &lamp:lamps){
        V p=lamp.p+offset;
        if(lights>=(detail==1?1:4)||p.length()>240||gpu.lights.size()>=GPU::maxLights)continue;
        gpu.lights.push_back({pack(p,lamp.radius),{0,0,0,-1},rgb(lamp.color,0)});
        ++lights;
    }
    for(auto &j:jets){
        double r=j.width*.5,k=j.burn;
        V p=j.p,d=j.dir;
        double flicker=.94+.06*sin(clock*94+p.z*.01);
        if(detail==3&&gpu.heatAllowed&&(p+offset).length()<130)
            sprite(Heat,p+d*(r*6),d*(r*4),r*1.55,{},.36+.5*j.power);
        sprite(Glow,p+d*(.15*r),{},r*1.55,{1,.28,.06},.07*j.power+.62*k);
        if(k<=.005)continue;
        V hot=j.rocket?V{.64,.78,1}:V{1,.52,.24};
        double length=r*(j.rocket?13:8)*(.4+.6*k)*flicker;
        sprite(Glow,p+d*(length*.46),d*(length*.49),r*1.84,hot,.52*k);
        sprite(Glow,p+d*(length*.18),d*(length*.22),r*1.2,{.52,.65,1},.64*k);
        if(detail>1)for(int i=0;i<5;i++){
            double u=(i+.5)/5.;
            sprite(Glow,p+d*(length*u),d*(length*.097),r*(1-.45*u),hot,.43*(1-u)*k);
        }
    }
    if(camera.planet==Body::Earth)for(auto &s:buildingScars){
        if(abs(camera.lat-s.lat)>.004||abs(camera.alt-s.alt)>400)continue;
        Camera at=camera;at.lon=s.lon;at.lat=s.lat;at.alt=s.alt;
        V p=delta(camera,at)-offset+s.normal*.024;
        double size=.115*sqrt(double(s.damage));
        sprite(Scar,p,s.normal,size*1.55,{.17,.136,.104},.8);
        sprite(Scar,p+s.normal*.004,s.normal,size,{.014,.011,.009},1.);
    }
    for(auto &p:pool){
        double t=p.age/p.life;
        V axis=p.kind==Fragment||p.kind==Glow?p.v*.012:p.kind==Flame?Z*.36:V{};
        // Stretch mist along the wake as drag slows it. Keep the
        // elongated axis low enough to meet the trailing contact patch.
        if(p.kind==Spray)axis=V{p.v.x,p.v.y,-.45}*min(.24,.092+.31*p.age);
        if(p.kind==Drop)axis=p.v*.005;
        if(p.kind==Ripple||p.kind==Scar||p.kind==Foam)axis=p.v;
        double a=p.alpha*(1-t*t);
        if(p.kind==Spray || p.kind==Drop)a*=1-t;
        if(p.kind==Cloud)a*=min(1.,t*14)*(1-t);
        double phase=(p.kind==Cloud||p.kind==Flame||p.kind==Spray)?fmod(p.life*.7123+p.radius*.027,1.)*.5:0.;
        if(p.kind==SkinChip){
            // Aircraft velocity carries the whole fragment. Its visible
            // length depends on sheet size and tumble, not ground speed.
            double phaseAngle=73*p.life+p.age*(15+22*p.drag);
            V edge{cos(phaseAngle),sin(phaseAngle),sin(phaseAngle*.73)};
            sprite(Fragment,p.p,edge*(p.radius*1.45),p.radius*.62,
                   p.color*(.58+.42*abs(cos(phaseAngle))),a);
            continue;
        }
        if(p.kind==Column){
            // Fast rise followed by collapse and spreading breakup.
            double h=t<.34?1-pow(1-t/.34,2):1-pow((t-.34)/.66,2);
            axis=p.v*(.5*h);
            sprite(Column,p.p+axis,axis,p.radius*(.74+t),p.color,a,min(.999,t));
            continue;
        }
        if(p.kind==Foam)phase=min(.999,t);
        sprite(p.kind,p.p,axis,p.radius+p.growth*p.age,p.color,a,phase);
    }
    size_t limit=min(budget(),gpu.sprites.size()+budget()/3);
    drawVapor([&](Kind kind,V p,V axis,double r,V color,double alpha,double phase){
        if(gpu.sprites.size()<limit)sprite(kind,p,axis,r,color,alpha,phase);
    });
    // Heat distorts only opaque background, then blend unlit and lit effects together.
    auto key=[](const GPU::Sprite &s){
        auto p=s.center;
        return s.axis.w==float(Heat)?1e30f:p.x*p.x+p.y*p.y+p.z*p.z;
    };
    stable_sort(gpu.sprites.begin(),gpu.sprites.end(),[&](auto &a,auto &b){return key(a)>key(b);});
}
