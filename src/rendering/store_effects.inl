// Camera-independent visual events. All points use the same ENU anchor
// and all secondary particles use the common detail and lifetime budgets.
void storeLaunch(const Camera &at,V velocity){
    if(!detail||at.planet!=anchor.planet)return;
    V p=delta(anchor,at);
    spawn({Glow,p,velocity*.32,{1.8,.87,.36},.8,3,1,.083,0,3});
    lamps.push_back({p,{6,2.7,.72},5});
    for(int i=count(9);i>0;--i)
        spawn({Cloud,p+jitter()*.15,velocity*.56+jitter()*2-Z*2,{.81,.82,.84},
               .23,1.5,.55,.47+.4*random01(),0,5});
}

void storeTrail(const Camera &at,V velocity,V forward,double dt,bool radar,size_t key=0){
    if(!detail||dt<=0||at.planet!=anchor.planet)return;
    // The FBX origins are at the mesh centers. Start the plume at the
    // rear face, leaving its aged smoke behind as the motor moves.
    V p=delta(anchor,at)-forward*(radar?1.83:1.515);
    double gas=clamp(air(Planet(at.planet),at.alt).density/1.225,0.,1.);
    plume(p,forward*(-1),velocity,radar?.29:.21,1,1,true,dt*.18,gas);
    auto wind=sea::weather.velocity();
    VaporSource source{VaporSource::StoreSmoke,int(radar),{}, {},radar?.84:.66,1};
    sampleTrail(key,source,p,{wind.east,wind.north,wind.up+.42},
                radar?5.6:4.8,.94,8+velocity.length()*dt*2);
}

void storeBurst(const Camera &at,V velocity,bool radar,bool water){
    if(!detail||at.planet!=anchor.planet)return;
    V p=delta(anchor,at);
    double k=radar?1.25:1.;
    V drift=velocity.unit()*min(11.,velocity.length()*.06);
    spawn({Glow,p,{}, {3,1.8,.85},5*k,12,1.65,.11,0,0});
    spawn({Glow,p,drift,{2,.57,.095},3*k,10,1.,.3,0,2});
    lamps.push_back({p,{55,21,5},30*k});
    if(water){
        // A tall central jet, radial crown, mist and a slow foam ring.
        p=p+Z*.08;
        V white{1.23,1.38,1.5};
        spawn({Column,p,Z*(15*k),white,2*k,0,1,2.35,0,0});
        spawn({Foam,p,Z,white,3*k,2.5*k,.98,6,0,0});
        spawn({Ripple,p,Z,white,2*k,9*k,.85,3,0,0});
        for(int i=count(76);i>0;--i){
            double angle=random01()*6.2831853;
            V dir{cos(angle),sin(angle),0};
            V v=(dir*(5+random01()*9)+Z*(5+random01()*12))*k;
            if(i%9==0)spawn({Column,p,v*.61,white,1.2*k,0,.85,1.6,0,0});
            if(i%2)spawn({Drop,p,v,white,.12*k,0,.96,2+random01(),1,.38});
            else spawn({Spray,p,v,white,.68*k,2.1,.84,2+random01(),.3,1.8});
        }
        return;
    }
    // Different motion and cooling times keep the hot core short-lived,
    // with broad rolling smoke and tumbling flecks surviving the flash.
    for(int i=count(17);i>0;--i){
        V d=jitter().unit();
        spawn({Flame,p+d*k,drift+d*(k*(5+13*random01())),{1,.85,.31},
               k*(1.2+random01()),4,.97,.24+.38*random01(),-.32,3.2});
    }
    for(int i=count(26);i>0;--i){
        V d=jitter().unit();
        double gray=.12+.23*random01();
        spawn({Cloud,p+d*k,drift+d*(k*(8+20*random01()))+Z*2,
               V{1,.95,.9}*gray,1.6*k,2.3*k,.92,3+random01()*3,-.31,2.4});
    }
    for(int i=count(68);i>0;--i){
        V v=drift+jitter().unit()*((14+random01()*46)*k);
        if(i%4)spawn({Glow,p,v,{3,1.16,.24},.108*k,0,1,.28+random01()*.64,1,1.35});
        else spawn({SkinChip,p,v,{.35,.34,.32},(.13+.23*random01())*k,0,1,1.5+random01(),1,.64});
    }
}
