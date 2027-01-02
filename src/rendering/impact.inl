// Projectile events are independent of the view. All velocities are ENU m/s.
struct BuildingScar {
    double lon,lat,alt;
    V normal;
    unsigned damage;
};
vector<BuildingScar> buildingScars;
void buildingHit(const Camera &at,V normal,bool roof,bool cannon){
    unsigned severity=cannon?3:1;
    BuildingScar *previous=nullptr;
    for(auto &s:buildingScars){
        if(abs(s.alt-at.alt)>.19||abs(s.lat-at.lat)>.000002||normal.dot(s.normal)<.98)continue;
        Camera base=at;base.lon=s.lon;base.lat=s.lat;base.alt=s.alt;
        if(delta(base,at).length()<.19){previous=&s;break;}
    }
    if(previous)previous->damage=min(12u,previous->damage+severity);
    else{
        if(buildingScars.size()==256)buildingScars.erase(buildingScars.begin());
        buildingScars.push_back({at.lon,at.lat,at.alt,normal,severity});
    }
    if(!detail||anchor.planet!=at.planet)return;
    V p=delta(anchor,at)+normal*.04;
    V dust=roof?V{.29,.31,.32}:V{.63,.53,.41};
    double k=cannon?1.65:1.;
    spawn({Glow,p,normal,{2,1.34,.62},.21*k,0,.95,.055,0,0});
    for(int i=count(cannon?12:6);i>0;--i){
        V v=(normal*(3+random01()*4)+jitter()*2.5+Z)*k;
        bool spark=roof&&i%3==0;
        spawn({spark?Glow:Fragment,p,v,spark?V{3,1.41,.37}:dust*.6,
               .039*k,0,1,spark?.24:.68,1,1.3});
    }
    for(int i=count(cannon?5:3);i>0;--i)
        spawn({Cloud,p,(normal*2+jitter()*1.7)*k,dust,.19*k,.84*k,.86,1.25,.13,1.9});
}
void skinHit(const Camera &at,V normal,V velocity,bool cannon,double response=1){
    if(!detail||at.planet!=anchor.planet)return;
    V p=delta(anchor,at)+normal*.035;
    double scale=(cannon?1.65:1.)*sqrt(clamp(response,.12,1.4));
    spawn({Glow,p,velocity,{4,1.7,.42},.48*scale,1.5,1,.066,0,.1});
    spawn({Cloud,p,velocity*.91+normal*2,{.55,.55,.52},.15*scale,1.55,.67,.52,0,2});
    for(int i=count((cannon?13:7)*clamp(response,.15,1.4));i>0;--i){
        V out=(normal+jitter()*.86).unit();
        bool spark=i%3!=0;
        V v=velocity+out*((4+random01()*15)*scale);
        spawn({spark?Glow:Fragment,p,v,spark?V{3,1.25,.16}:V{.34,.37,.38},
               (spark?.024:.042)*scale,0,1,.13+.27*random01(),1,spark?2.6:1.2});
    }
}
void surfaceHit(const Camera &at,V normal,Surface surface,bool water,bool cannon,
                double snow=0,double wet=0,double sand=0,V incoming={}){
    if(!detail||at.planet!=anchor.planet)return;
    V p=delta(anchor,at)+normal*.045;
    double k=cannon?1.55:1.;
    bool hard=surface==Surface::Pavement||surface==Surface::Rock;
    bool powder=snow>.45||surface==Surface::Ice;
    bool grass=surface==Surface::Grass;
    V dust=powder?V{.85,.9,.96}:hard?V{.45,.43,.39}:grass?V{.25,.24,.095}:
        sand>.2?V{.71,.54,.32}:V{.36,.24,.14};
    // Reserve room for fresh impacts during sustained bursts.
    if(water){
        V direction=incoming.length()>.001?incoming.unit():normal*(-1.);
        double steep=clamp(-direction.dot(normal),0.,1.);
        V forward=direction-normal*direction.dot(normal);
        // Artistic peak dimensions in metres. Glancing impacts throw a low
        // fan along the flight path while steep entries raise a narrow jet.
        V peak=(normal*(.84+1.63*steep)+forward*(1.54*(1-steep)))*k;
        V white{1.28,1.43,1.52};
        spawn({Column,p,peak*(.91+.18*random01()),white,.31*k,0,1,cannon?.81:.61,0,0});
        // Thin secondary effects first during overlapping bursts.
        double load=double(pool.size())/budget();
        if(load<.9)spawn({Foam,p,normal,{.89,1.04,1.12},.43*k,.26*k,.92,cannon?3.:2.,0,0});
        if(load<.8)spawn({Ripple,p,normal,{.78,.92,1},.12,k*1.95,.68,1.5,0,0});
        int n=count((cannon?16:10)*clamp((.9-load)*2.5,0.,1.));
        double start=random01()*6.2831853;
        for(int i=0;i<n;i++){
            double angle=start+6.2831853*i/n;
            V radial{cos(angle),sin(angle),0};
            bool drop=i%3!=0;
            V v=radial*(1.3+random01()*2.3)+forward*(5.6*(1-steep));
            v=v+normal*((drop?4.2:2.7)+steep*2+random01()*3);
            spawn({drop?Drop:Spray,p,v*sqrt(k),white,(drop?.043:.21)*k,
                   drop?0.:.85,.94,(drop?1.17:.91)*sqrt(k),drop?1.:.24,drop?.54:3.1});
        }
        return;
    }else if(pool.size()<budget()/2){
        spawn({Scar,p,normal,dust*.17,.19*k,.001,.94,12,0,0});
    }
    if(wet>.35){
        double size=k*.38;
        for(int i=count(4);i>0;--i){
            bool drop=i%2==0;
            V v=normal*((drop?6.:3.)+random01()*4)+jitter()*(drop?2.7:1.1);
            spawn({drop?Drop:Spray,p,v*size,{.78,.9,.98},(drop?.037:.18)*size,
                   drop?0.:.68,.92,(drop?1.1:.75)*size,1,drop?.68:1.9});
        }
    }
    for(int i=count(cannon?9:5);i>0;--i){
        V v=(normal*(2+random01()*4)+jitter()*2.6)*k;
        bool spark=hard&&!powder&&i%3==0;
        spawn({spark?Glow:Fragment,p,v,spark?V{2,.86,.17}:dust*.58,
            .043*k,0,1,.34+random01()*.47,1,.6});
    }
    for(int i=count((hard?2:4)*(1-.7*wet));i>0;--i)
        spawn({Cloud,p,(normal*1.8+jitter()*1.35)*k,dust,.23*k,.87*k,
            .67,hard?.72:1.6,-.04,1.4});
}
