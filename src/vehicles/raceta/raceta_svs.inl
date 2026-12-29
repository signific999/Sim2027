// Session-local synthetic vision. Dynamics own the force budget. This is read-only guidance.
struct TerrainVision {
    int mode=0,previous=2,level=0;
    double gain=.68,next=0,conflict=0;
    bool warnings=true;
    V hazard{},accel{};
    int planet=-1;
    const char *name()const{
        static constexpr const char *labels[]={"OFF","OUTLINE","GRID","SYNTH"};
        return labels[mode];
    }
    void select(int n){mode=n;if(n)previous=n;next=0;}
    void toggle(){select(mode?0:previous);}
    void adjust(double amount){gain=clamp(gain+amount,.1,1.5);}
} svs;

double svsExtent(World &world)const{
    if(!world.native)return 85000;
    auto site=findSite(origin.planet,world.native->site);
    if(!site)return 0;
    // Match the four or eight concentric geometry rings. Beyond them the
    // backdrop has no measured depth and must not acquire a false skyline.
    return site->material>=1 && site->material<=4 ? 2020. : 31000.;
}
void predictTerrain(World &world,double range){
    auto &body=vehicle.body;
    if(!recovering && svs.planet==int(origin.planet)&&svs.next>avTime&&svs.next-avTime<.2)return;
    svs.next=avTime+.1;svs.planet=int(origin.planet);
    svs.level=0;svs.conflict=31;
    if(!svs.warnings || (clearanceM<.25&&body.velocity.z>=-.5))return;
    auto v=body.velocity;
    double g=environment().gravity;
    bool landing=(assist==Assist::Approach||assist==Assist::Land)&&hypot(v.x,v.y)<2.1 &&
        !recovering && stoppingHeight()<=clearanceM;
    double boost=recoveryMargin(), boostSeconds=max(0.,12-rescueTime);
    double reserve=liftMax*body.attitude.rotate(Z).z-g;
    double delay=max(0.,rescueMax-liftOutput)/18.;
    for(int j=1;j<=120;++j){
        double t=j*.25;
        V p=v*t+svs.accel*(.5*t*t);
        double distance=hypot(p.x,p.y);
        if(distance>range)break;
        double width=14+min(65.,distance*.012);
        V cross=Z.cross(p);cross=cross.length()>.01?cross.unit():body.attitude.rotate(Y);
        double peak=-1e12;
        for(int n=-1;n<=1;n++){
            V at=p+cross*(width*n);
            Camera c=origin;c.alt=0;c.translate(at.x,at.y);
            peak=max(peak,world.surfaceAt(c.lon,c.lat,origin.alt+p.z));
        }
        double gap=origin.alt+p.z-peak-3.9;
        double freeTime=max(0.,t-delay),burn=min(freeTime,boostSeconds);
        double climb=boost*burn*(freeTime-.5*burn)+.5*reserve*pow(freeTime-burn,2);
        double lag=min(t,delay);
        double loss=max(0.,g-liftOutput*body.attitude.rotate(Z).z);
        double best=origin.alt+v.z*t+climb-loss*lag*(t-.5*lag)-peak-3.9;
        int level=gap<150?1:0;
        if(gap<=0 && (t<=20 || best<0))level=t<=8 || best<0?3:2;
        if(landing && peak<=origin.alt-clearanceM-3.9+1)level=0;
        if(level>svs.level){svs.level=level;svs.hazard=p;svs.conflict=t;}
        if(level==3)break;
    }
    if(recovering && stoppingHeight()>clearanceM){svs.level=3;svs.conflict=0;svs.hazard={};}
}
void terrainHud(InstrumentList &d,World &world,V offset){
    auto &b=vehicle.body;
    double radius=bodyRadius(origin.planet),ceiling=min(50000.,radius*.06);
    double extent=svsExtent(world);
    if(!extent)return;
    if(world.native)ceiling=min(ceiling,origin.planet==Body::Venus?2250.:extent==2020?4400.:26000.);
    double fade=clamp((ceiling-clearanceM)/(.30*ceiling),0.,1.);
    if(!svs.mode || transfer || fade<=0)return;
    double range=min(85000.,sqrt(2*radius*(max(0.,clearanceM)+4500.)));
    predictTerrain(world,min(range,extent));
    // Reduce global chart coordinates in double precision before GPU upload.
    double lat=origin.lat*rad,lon=origin.lon*rad;
    double east=radius*lon,north=radius*asinh(tan(clamp(lat,-1.569,1.569)));
    double scale=1/max(.025,cos(lat));
    if(world.native){
        auto chart=world.native->chart();
        auto xy=chart.xy(origin.lon,origin.lat);
        east=xy.first+chart.shiftX;north=xy.second+chart.shiftZ;scale=1;
    }
    d.words[1].y=float(svs.mode);d.words[1].z=float(svs.gain*fade);d.words[1].w=float(range);
    d.words[5]={float(remainder(east+offset.x*scale,640000.)),float(remainder(north+offset.y*scale,640000.)),float(origin.alt+offset.z),float(radius)};
    d.words[6]={float(svs.hazard.x-offset.x),float(svs.hazard.y-offset.y),float(60+svs.hazard.length()*.045),float(svs.level)};
    d.words[7]={float(scale),float(extent),origin.planet==Body::Earth?1.f:origin.planet==Body::Titan&&world.native&&world.native->site==2?3.f:0.f,world.native?0.f:1.f};
    // Draw the curved projected track in the HUD's angular coordinate space.
    V last{};bool connected=false;
    for(int i=1;i<=60;i++){
        double t=.5*i;
        V pos=b.velocity*t+svs.accel*(.5*t*t);
        if(pos.length()>range || hypot(pos.x,pos.y)>extent)break;
        V dir=b.attitude.inverse().rotate(pos-offset);
        if(dir.x<3 || pos.length()<6){connected=false;continue;}
        double x=600-1270*atan2(dir.y,dir.x),y=340-1270*atan2(dir.z,hypot(dir.x,dir.y));
        if(x<12||x>1188||y<15||y>665){connected=false;continue;}
        if(connected)d.line(last.x,last.y,x,y,0xf092ff,1.45);
        if(i%10==0)d.ring(x,y,4,0xffaaff,1.6);
        last={x,y,0};connected=true;
    }
}
