// Body directions are forward, left, up. Only the active front seat supplies a head pose.
using SL=Rig::ShipLamps;
struct Exterior {
    enum Scene {Auto,Park,Taxi,Flight,Landing,Space,Docking,Work,Dark};
    enum Aim {Forward,Head,Manual,Down,Track};
    int tab=0,scene=Auto,aim=Forward,active=Park;
    bool master=true,search=false,tracking=false;
    double brightness=1,tilt=0,pan=0,dip=18,heat=0;
    double jets[3]{};
    V head{1,0,0},xrHead{1,0,0};
    Camera target{};
    unsigned overrides=0,mask=0;
    static constexpr const char *scenes[]={"AUTO","PARK","TAXI","FLIGHT","LANDING","SPACE","DOCKING","WORK","DARK"};
    static constexpr const char *groups[]={"NAV","BEACON","STROBE","FORMATION","HULL","LANDING","TAXI","CORNER","FWD LEFT","FWD RIGHT","AFT LEFT","AFT RIGHT","RAMP","SEARCH","GEAR BAY"};
    static constexpr const char *aims[]={"FORWARD","HEAD","MANUAL","DOWN","TRACK"};
    void select(int j){scene=j;overrides=0;master=true;if(j==Dark)search=false;}
    void point(int j){aim=j;tracking=false;search=true;}
    void touch(double x,double y){
        if(y>=268){tab=clamp(int(x/400),0,2);return;}
        if(y<42)return;
        if(tab==1){
            if(y<86)select(clamp(int(x*9/1200),0,8));
            else if(y>=92&&y<203){
                int j=clamp(int(x/240),0,4)+5*int((y-92)/37);
                if(j==13)search=!search;else overrides^=1u<<j;
            }else if(y>=206){
                if(x<225)master=!master;
                else if(x<820)brightness=clamp((x-250)/530.,.05,1.);
                else tilt=clamp(tilt+(x<1010?-1:1),-3.,24.);
            }
        }else if(tab==2){
            if(y<98)point(clamp(int(x/240),0,4));
            else if(x<285)search=!search;
            else if(x>920)point(Track);
            else{point(Manual);pan=clamp((600-x)*.5,-150.,150.);dip=clamp((y-113)*.8,0.,90.);}
        }
    }
} ext;
void updateExterior(double dt){
    auto &out=rig->cruiserLamps;
    auto &b=vehicle.body;
    out.clock+=dt;
    using E=Exterior;
    int scene=ext.scene;
    if(scene==E::Auto)scene=assist==Assist::Dock?E::Docking:transfer||origin.alt>80000?E::Space:
        clearanceM<.15?(b.velocity.length()>.6?E::Taxi:E::Park):
        clearanceM<140 && (gearDown||wash>.01)?E::Landing:E::Flight;
    ext.active=scene;
    // Bit order follows the 15 soft keys. Ramp lights follow the moving door.
    unsigned m=1|16;
    if(scene==E::Taxi)m|=2|64|128;
    if(scene==E::Flight)m|=2|4|8;
    if(scene==E::Space)m|=8;
    if(scene==E::Docking)m|=8|64;
    if(scene==E::Landing)m|=2|32|128|0xf00;
    if(scene==E::Work)m|=0xf00|64|128|4096|16384;
    if(outerWanted||rear||extension)m|=4096;
    if(bays>0)m|=16384;
    if(scene==E::Dark)m=0;
    m^=ext.overrides;
    if(ext.search)m|=8192;
    ext.mask=m;
    for(int i=0;i<16;i++){
        int bit=i<=12?i:i-1;
        out.gain[i]=ext.master && (m&(1u<<bit))?ext.brightness:0;
    }
    out.gain[SL::Bay]*=bays;
    if(scene==E::Docking)out.gain[SL::Taxi]*=.14;
    if(scene==E::Park)out.gain[SL::Hull]*=.72;
    out.gain[SL::Threshold]*=max(rear,extension);
    out.status=rampReady()?V{.03,1,.36}:V{1,.28,.008}*(.6+.4*sin(out.clock*9));
    out.steer=clamp(yawInput*.48,-.48,.48);out.tilt=ext.tilt*rad;
    double drive=clamp(vehicle.spool,0.,1.);
    ext.heat=max(drive,ext.heat*exp(-dt/1.4));
    out.gain[SL::Main]=sqrt(drive)+.24*ext.heat;
    for(int j=0;j<4;j++)out.gain[SL::Jet0+j]=clamp(liftJets[j].z/max(1.,b.mass*3),0.,1.);
    for(int j=0;j<3;j++)out.gain[SL::Roll+j]=ext.jets[j];
    if(ext.tracking && ext.target.planet!=origin.planet){ext.tracking=false;ext.aim=E::Forward;ext.search=false;out.gain[SL::Search]=0;}
    if(ext.aim==E::Track && ext.tracking){
        auto v=b.attitude.inverse().rotate(delta(origin,ext.target))-searchMount();
        if(v.length()>.1)out.search=v.unit();
    }else if(ext.aim!=E::Track){
        double p=ext.pan*rad,d=ext.dip*rad;
        out.search=ext.aim==E::Down?b.attitude.inverse().rotate(Z*(-1)):ext.aim==E::Head?ext.head:
            ext.aim==E::Manual?V{cos(p)*cos(d),sin(p)*cos(d),-sin(d)}:V{.98480775,0,-.17364818};
    }
    // Limit to the ventral hemisphere so the search beam cannot cross the bridge.
    out.search.z=min(out.search.z,-.015);
    out.search=out.search.unit();
}
V searchMount()const{
    for(auto &lamp:rig->exteriorLights.lights)if(lamp.circuit==SL::Search)return lamp.node>=0 ? rig->nodes.at(lamp.node).pivot : lamp.at;
    return {};
}
void acquireGround(World &w){
    if(!ext.search||ext.aim!=Exterior::Track||ext.tracking)return;
    auto &q=vehicle.body.attitude;
    auto ray=q.rotate(rig->cruiserLamps.search),src=q.rotate(searchMount());
    for(int i=1;i<=190;i++){
        auto p=src+ray*(i*5.);
        auto at=origin;at.translate(p.x,p.y);
        at.alt=w.ground(at.lon,at.lat);
        if(origin.alt+p.z<=at.alt){ext.target=at;ext.tracking=true;return;}
    }
    ext.aim=Exterior::Manual;announce("SEARCH / NO GROUND HIT");
}
