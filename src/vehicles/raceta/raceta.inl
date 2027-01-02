// Body axes forward, left, up. Local navigation frame is east, north, up.
enum class Assist { Normal, Atmosphere, Cruise, Dock, Ascent, Approach, Land, Attitude, Prograde, Retrograde, Altitude, Path };
Assist assist=Assist::Normal;
bool damp=true,throttleReady=false,toesReady=false;
double stickPitch=0,stickRoll=0,strafe=0,reverse=0,braking=0,lastThrottle=0;
V cruiseVelocity{};
V liftJets[4]{};
double rcsLoad=0,translationLoad=0;
// Specific thrust along the hull axes, in m/sÃƒÆ’Ã†â€™ÃƒÂ¢Ã¢â€šÂ¬Ã…Â¡ÃƒÆ’Ã¢â‚¬Å¡Ãƒâ€šÃ‚Â². Only the aft engines
// receive the .veh main-engine rating. No gravity scaling on other worlds.
static constexpr double standardG=9.80665, liftMax=1.15*standardG, rescueMax=1.35*standardG;
static constexpr double retroMax=.20*standardG, lateralMax=.12*standardG, downMax=.08*standardG;
static constexpr double precisionMax=.025*standardG;
double liftOutput=0, rescueTime=0, ascentPitch=0, touchdownSpeed=0;
bool orbitCoast=false, recovering=false;
double recoveryMargin()const{
    auto &b=vehicle.body;
    return (rescueTime<12?rescueMax:liftMax)*b.attitude.rotate(Z).z-environment().gravity;
}
double stoppingHeight()const{
    double sink=max(0.,-vehicle.body.velocity.z);
    if(!sink)return 0;
    double a=recoveryMargin();
    if(a<=0)return 1e12;
    // Include the time needed to slew the lift bank to recovery power.
    double delay=max(0.,rescueMax-liftOutput)/18.;
    double loss=max(0.,environment().gravity-liftOutput*vehicle.body.attitude.rotate(Z).z);
    double entry=sink+loss*delay;
    double boost=min(entry/a,max(0.,12-rescueTime));
    double residual=max(0.,entry-a*boost);
    double sustained=liftMax*vehicle.body.attitude.rotate(Z).z-environment().gravity;
    if(residual>.001 && sustained<=0)return 1e12;
    return sink*delay+.5*loss*delay*delay+entry*boost-.5*a*boost*boost+
        residual*residual/(2*max(.001,sustained));
}
bool fastTransition()const{
    auto v=vehicle.body.velocity;
    return hover && hypot(v.x,v.y)>40 && (assist==Assist::Normal||assist==Assist::Approach);
}
void requestDock(){
    if(vehicle.body.velocity.length()>40){announce("DOCK INHIBIT  /  BELOW 40 M/S");return;}
    setAssist(Assist::Dock);
}
const char *flightMode() const {
    if(flyingSite)return activeEntry==3?"AUTOLAND":activeEntry==2?"APPROACH":"DEORBIT";
    if(transfer)return transferSeconds>31?"ALIGN":"TRANSFER";
    if(circularize)return orbitCoast?"COAST":"INSERT";
    if(fastTransition())return lever?"DEPART":"BRAKING";
    if(assist==Assist::Attitude)return "ATT HOLD";
    if(assist==Assist::Prograde)return "PROGRADE";
    if(assist==Assist::Retrograde)return "RETRO";
    if(assist==Assist::Altitude)return "ALT HOLD";
    if(assist==Assist::Path)return "PATH";
    if(!hover)return damp?"RATE":"INERTIAL";
    switch(assist){
    case Assist::Atmosphere:return "ATM";
    case Assist::Cruise:return "CRUISE";
    case Assist::Dock:return "DOCK";
    case Assist::Ascent:return "ASCENT";
    case Assist::Approach:return "APPROACH";
    case Assist::Land:return "LAND";
    default:return clearanceM<.02&&!lever?"PARK":lift?"VTOL":"HOVER";
    }
}
void setAssist(Assist next=Assist::Normal){
    flyingSite=false;
    if((next==Assist::Approach||next==Assist::Land)&&nav::gas(int(origin.planet))){
        announce("ORBIT ONLY / NO SURFACE");return;
    }
    noticeUntil=-1;orbitCoast=false;orbitQueued=false;hover=damp=true;circularize=false;assist=next;lever=0;throttleReady=false;
    cruiseVelocity=vehicle.body.velocity;cruiseVelocity.z=0;
}
// Local ENU guidance. Pointing modes command only angular acceleration.
bool orbitQueued=false,orbitTap=false;
double altitudeTarget=0,pathSlope=0,noticeUntil=-1;
string notice;
Q targetAttitude;
void announce(string msg){
    notice=move(msg);noticeUntil=avTime+5;
}
double orbitError()const{
    V f=vehicle.body.attitude.rotate(X);f.z=0;
    if(f.length()<1e-4)f=vehicle.body.attitude.rotate(Y).cross(Z);
    double goal=sqrt(environment().gravity*(bodyRadius(origin.planet)+origin.alt));
    return (vehicle.body.velocity-f.unit()*goal).length();
}
void freeMode(Assist next=Assist::Normal,bool damping=false){
    setAssist(next);hover=false;damp=damping;
    targetAttitude=vehicle.body.attitude;
}
void toggleFree(){
    if(hover||circularize)freeMode();
    else setAssist();
}
#include "ascent.inl"
void orbitHold(){
    pages[focusPanel]=3;
    if(assist==Assist::Ascent&&origin.alt<climbTarget()){
        climbPeakQ=0;orbitQueued=true;announce("ORBIT ARMED  /  CLIMB + ACCEL");return;
    }
    if(origin.alt<100000){announce("ORBIT REQUIRES 100 KM");return;}
    setAssist();circularize=true;hover=false;
}
void holdVector(Assist next){
    auto v=vehicle.body.velocity;
    if(next==Assist::Altitude){
        setAssist(next);altitudeTarget=origin.alt;
    }else if(next==Assist::Path){
        if(hypot(v.x,v.y)<1){announce("PATH NEEDS HORIZONTAL SPEED");return;}
        setAssist(next);pathSlope=v.z/hypot(v.x,v.y);
    }else{
        if(next!=Assist::Attitude&&v.length()<1){announce("NEED VELOCITY ABOVE 1 M/S");return;}
        freeMode(next,true);
    }
}
void selectFlight(int index){
    switch(index){
        case 0:setAssist();break;
        case 1:setAssist(Assist::Atmosphere);break;
        case 2:setAssist(Assist::Cruise);break;
        case 3:requestDock();break;
        case 4:freeMode();break;
        case 5:freeMode(Assist::Normal,true);break;
        case 6:holdVector(Assist::Attitude);break;
        case 7:holdVector(Assist::Altitude);break;
        case 8:holdVector(Assist::Prograde);break;
        case 9:holdVector(Assist::Retrograde);break;
        case 10:holdVector(Assist::Path);break;
        case 11:setAssist(Assist::Ascent);break;
        case 12:orbitHold();break;
        case 13:pages[focusPanel]=4;break;
        case 14:setAssist(Assist::Approach);break;
        case 15:toggleGear();break;
    }
}
void clearAxes(){stickPitch=stickRoll=yawInput=lift=strafe=reverse=braking=0;}
bool walking=false, hover=true, circularize=false, transfer=false;
double lift=0, yawInput=0, clearanceM=0, wash=0;
#include "src/vehicles/instruments/instrument_list.inl"
unique_ptr<InstrumentList> instruments;
int pages[2]={0,1}, focusPanel=0,lastSeat=-1,hudMode=2,targetBody=1;
double displayGain=1,transferFraction=0,transferSeconds=0,avTime=0,terrainTimer=0;
bool boostDisplay=false;
enum class Layout { Forward, Compact, Wide };
Layout layout[2]={Layout::Forward,Layout::Forward};
static constexpr double forwardWidth=672;
static double forwardLeft(int panel){return panel?1200-forwardWidth-12:12;}
static double screenX(int panel,double logical){return forwardLeft(panel)+logical*forwardWidth/1200;}
void cycleLayout(int panel){
    layout[panel]=layout[panel]==Layout::Forward?Layout::Compact:
                  layout[panel]==Layout::Compact?Layout::Wide:Layout::Forward;
}
struct TrendPoint {
    double speed,vertical,clearance,load,lift,altitude,range,closure,drift;
};
array<TrendPoint,61> trend{};
size_t trendHead=0,trendSize=0;
double trendTime=-1;
int trendBody=-1,trendDestination=-1;
bool trendTransit=false;
int armedBody=-1,requestedBody=-1;
int mapMode=0,departureBody=-1;
double arrivalInclination=0;
int routeBends=0;
bool dayCapture=false;
double armedUntil=0,rangeRate=0,previousRange=0,previousTime=0;
int previousTarget=-1;
bool previousTransit=false;
void disarm(){armedBody=-1;armedUntil=0;}
struct ScreenPoint {int panel=-1;double x=0,y=0;};
ScreenPoint pointer;
V aimOffset{},aimDirection{};
bool aimValid=false,triggerHeld=false,panelPulse=false;
struct ScreenFace {legacy::Vertex v[3];};
vector<ScreenFace> screenFaces;
void readScreens(){
    auto in = fleet::resource::stream(rig->folder/"geometry.bin");
    vector<ScreenFace> block(512);
    while(in.read((char*)block.data(),block.size()*sizeof(ScreenFace))||in.gcount()){
        for(size_t i=0;i<size_t(in.gcount())/sizeof(ScreenFace);i++){
            float code=block[i].v[0].color[3];
            if(code>=-43 && code<=-40)screenFaces.push_back(block[i]);
        }
    }
    targetBody=origin.planet==Body::Moon?0:1;
}
// A controller ray or a fingertip swept along its normal can use this same
// body-space hit test. Every target is measured in the instrument's own units.
ScreenPoint screenHit(V eye,V ray,double range)const{
    ScreenPoint hit;
    auto point=[](const legacy::Vertex &a){return V{a.x,a.y,a.z};};
    for(auto &face:screenFaces){
        auto v=face.v;
        V a=point(v[0]),e=point(v[1])-a,f=point(v[2])-a,t=eye-a;
        V p=ray.cross(f),q=t.cross(e);
        double det=e.dot(p);
        if(abs(det)<1e-10)continue;
        double u=t.dot(p)/det,w=ray.dot(q)/det,d=f.dot(q)/det;
        if(u<0||w<0||u+w>1||d<0||d>=range)continue;
        range=d;
        int code=-int(v[0].color[3]);
        hit.panel=code==40?0:code==43?1:code==41?2:3;
        hit.x=(v[0].u*(1-u-w)+v[1].u*u+v[2].u*w)*(hit.panel==3?238:hit.panel==2?732:1200);
        hit.y=(v[0].v*(1-u-w)+v[1].v*u+v[2].v*w)*340;
    }
    return hit;
}
// Pressure is in kPa. The two sides can only communicate through a sealed
// chamber. Door and ramp coordinates are normalized over each active stroke.
bool innerWanted=false,outerWanted=false,cycling=false,toCabin=true;
double inner=0,rear=0,extension=0,chamber=101.3,cycleStart=0,cycleTime=0;
struct CabinLighting {
    bool on=false;
    int preset=2;
    double level[4]={1,1,1,1},actual[4]{},gain=1;
    const char *name()const{
        static const char *names[]={"NIGHT","CRUISE","NORMAL","WORK","EMERGENCY"};
        return on?names[preset]:"OFF";
    }
    void select(int p){
        static constexpr double scene[5][4]={{.018,.10,.12,.2},{.25,.57,.48,.65},{1,1,1,1},{1.65,1.65,1.65,1.65},{.12,.2,.25,.35}};
        on=p>=0;
        if(on){preset=p;gain=1;for(int j=0;j<4;j++)level[j]=scene[p][j];}
    }
    void update(double dt){
        for(int j=0;j<4;j++)actual[j]+=((on?level[j]*gain:0)-actual[j])*(-expm1(-dt*9));
    }
} cabin;
bool gearDown=true;
double bays=1,mains=1,noseFold=0;
double outsidePressure()const{return environment().atmosphere().pressure*.001;}
bool equal(double pressure)const{return abs(chamber-pressure)<.1;}
enum class PressureMode { Auto, Sealed, Equalize };
PressureMode pressureMode=PressureMode::Auto;
double cabinKpa=101.3,cabinRate=0;
bool chamberLinked=true;
bool breathableField()const{
    return origin.planet==Body::Earth && !transfer && clearanceM<=.15 && outsidePressure()>=70;
}
bool throughAccess()const{
    return pressureMode!=PressureMode::Sealed && breathableField() && !cycling &&
           equal(cabinKpa) && equal(outsidePressure()) && abs(cabinKpa-outsidePressure())<.1;
}
bool sealed()const{return !innerWanted&&!outerWanted&&!inner&&!rear&&!extension;}
bool rampReady()const{return outerWanted&&rear==1&&extension==1;}
bool lockBusy()const{return cycling||!sealed();}
bool gearReady()const{return gearDown&&mains==1&&noseFold==0&&bays==1;}
bool setPressure(PressureMode mode){
    if(lockBusy() || transfer)return false;
    if(mode==PressureMode::Equalize && (!breathableField()||!gearReady()||lever||vehicle.body.velocity.length()>=.5))return false;
    pressureMode=mode;
    return true;
}
void regulateCabin(double dt){
    const double nominal=rig->cruiserMotion.cabin;
    if(pressureMode==PressureMode::Equalize && (!breathableField()||lever||!gearReady()||vehicle.body.velocity.length()>=.5))
        pressureMode=PressureMode::Auto;
    double target=nominal;
    if(origin.planet==Body::Earth && !transfer && pressureMode!=PressureMode::Sealed && clearanceM<1500){
        // Blend field pressure into the space setpoint without following the
        // drop in static pressure as the ship climbs above the runway.
        auto field=environment();
        field.altitude-=max(0.,clearanceM);
        double local=field.atmosphere().pressure*.001;
        double t=clamp(clearanceM/1500.,0.,1.);
        if(local>=70)target=lerp(local,nominal,t*t*(3-2*t));
    }
    if((inner||innerWanted)&&(rear||outerWanted))target=outsidePressure();
    double step=clamp(target-cabinKpa,-.35*dt,.35*dt);
    cabinRate=dt>0?step/dt:0;
    cabinKpa+=step;
}
const char *gearLabel()const{return gearReady()?"DOWN":!gearDown&&!bays?"UP":gearDown?"EXTENDING":"RETRACTING";}
const char *lockLabel()const{
    if(cycling)return (toCabin?cabinKpa:outsidePressure())>=cycleStart?"FILLING":"VENTING";
    if(innerWanted && outerWanted)return inner==1 && rampReady()?"PASSAGE OPEN":"OPENING BOTH";
    if(innerWanted||inner)return inner==1?"INNER OPEN":"INNER MOVING";
    if(rampReady())return "RAMP READY";
    if(extension||rear||outerWanted)return extension?"RAMP MOVING":"DOOR MOVING";
    if(throughAccess())return "PRESSURE MATCH";
    return equal(cabinKpa)?"CABIN EQUAL":equal(outsidePressure())?"EXT EQUAL":"ISOLATED";
}
bool lockAction(char button){
    if(transfer||cycling||clearanceM>.15||vehicle.body.velocity.length()>=.5||lever||!gearReady())return false;
    double cabin=cabinKpa,out=outsidePressure();
    double x=walking?rig->seat.x:0;
    if(button=='B'){
        if(abs(x+11.45)<.22)return false;
        if(!innerWanted && (!equal(cabin)||((outerWanted||rear||extension)&&!throughAccess())))return false;
        chamberLinked=true;
        innerWanted=!innerWanted;
    }else if(button=='C'){
        if(x<-12.42)return false;
        if(!outerWanted && (!equal(out)||((innerWanted||inner)&&!throughAccess())))return false;
        chamberLinked=false;
        outerWanted=!outerWanted;
    }else if(button=='P'){
        if(!sealed()||(equal(cabin)&&equal(out)))return false;
        toCabin=!equal(cabin);
        cycleStart=chamber;cycleTime=0;cycling=true;
    }else return false;
    return true;
}
void cycleLock(){
    if(innerWanted||inner)lockAction('B');
    else if(outerWanted||rear)lockAction('C');
    else if(walking&&rig->seat.x<-11.45)
        lockAction(equal(outsidePressure())?'C':'P');
    else lockAction(equal(cabinKpa)?'B':'P');
}
void toggleGear(){
    if(cargo.inhibit()){announce("SECURE CARGO BAY");return;}
    if(!gearDown||clearanceM>1.5)gearDown=!gearDown;
}
#include "exterior.inl"
void mechanisms(double dt){
    cabin.update(dt);
    regulateCabin(dt);
    auto &cfg=rig->cruiserMotion;
    using M=Rig::CruiserMotion;
    auto stroke=[&](double &v,bool open,int channel){
        double target=open?1.:0.,step=cfg.rate[channel]*dt;
        v+=clamp(target-v,-step,step);
        if(abs(v-target)<1e-8)v=target;
    };
    stroke(inner,innerWanted,M::Inner);
    if(outerWanted||extension==0)stroke(rear,outerWanted,M::Rear);
    stroke(extension,outerWanted&&rear==1,M::Extension);
    if(cycling){
        cycleTime=min(cfg.seconds,cycleTime+dt);
        chamber=lerp(cycleStart,toCabin?cabinKpa:outsidePressure(),cycleTime/cfg.seconds);
        if(cycleTime>=cfg.seconds){cycling=false;chamberLinked=toCabin;}
    }else if(rear||outerWanted)chamber=outsidePressure();
    else if(inner||innerWanted||chamberLinked)chamber=cabinKpa;
    if(!cycling && !rear && !outerWanted && equal(cabinKpa))chamberLinked=true;
    if(gearDown||(!mains&&noseFold==1))stroke(bays,gearDown,M::Bays);
    if(bays==1){
        stroke(mains,gearDown,M::Mains);
        stroke(noseFold,!gearDown,M::Nose);
    }
    updateExterior(dt);
    const double command[]={inner,1-rear,extension,bays,mains,noseFold};
    for(auto &l:cfg.links){
        auto &n=rig->nodes[l.node];
        double v=command[l.channel]*l.gain;
        if(l.rotate)n.rotation=Q::rotation(n.axis[l.axis]*(-v*rad));
        else n.shift=n.axis[l.axis]*(v*.3048);
    }
}
#include "surface_guidance.inl"
void nextTarget(bool system=false){
    disarm();
    int home=int(origin.planet),p=nav::primary(targetBody);
    if(!system){
        for(int i=targetBody+1;i<worldCount;i++)
            if(i!=home&&nav::primary(i)==p){targetBody=i;return;}
    }
    for(int n=1;n<=worldCount;n++){
        int j=(p+n)%worldCount;
        if(nav::primary(j)!=j)continue;
        for(int i=0;i<worldCount;++i)
            if(i!=home&&nav::primary(i)==j){targetBody=i;return;}
    }
}
void navCommand(int command){
    if(transfer)return;
    pages[focusPanel]=4;
    if(command<2){if(flyingSite)return;siteBody=-1;nextTarget(command==0);return;}
    if(walking||rig->view>3||lockBusy()){announce("TRANSFER / CHECK STATION AND SEALS");return;}
    if(siteBody==int(origin.planet)){
        if(flyingSite){setAssist();announce("APPROACH CANCELLED");return;}
        noticeUntil=-1;
        if(armedBody==siteBody&&avTime<armedUntil){disarm();arriveSite();}
        else{armedBody=siteBody;armedUntil=avTime+4;}
        return;
    }
    if(origin.alt<100000){announce("TRANSFER / BELOW 100 KM");return;}
    noticeUntil=-1;
    if(armedBody==targetBody&&avTime<armedUntil){requestedBody=targetBody;disarm();}
    else{armedBody=targetBody;armedUntil=avTime+4;}
}
static constexpr int cargoPage=10;
int panelCount() const {return cargo.hasPage()?11:10;}
double tabWidth() const {return 1200./(cargo.hasPage()?9:8);}
static constexpr int cargoKeyWidth=200,cargoKeyTop=236;

void panelAction(ScreenPoint hit){
    if(hit.panel<0||transfer)return;

    if(hit.panel==3){
        if(hit.y>=132)lockAction(hit.y<194?'B':hit.y<256?'P':'C');
        return;
    }
    if(hit.panel>1)return;
    if(layout[hit.panel]==Layout::Forward){
        hit.x=(hit.x-forwardLeft(hit.panel))*1200/forwardWidth;
        if(hit.x<0||hit.x>=1200)return; // The inboard repeater has no controls.
    }
    focusPanel=hit.panel;
    int &p=pages[focusPanel];
    if(hit.y>=296){
        int tab=clamp(int(hit.x/tabWidth()),0,cargo.hasPage()?8:7);
        p=tab==8?cargoPage:tab;
        return;
    }
    if(hit.y<36){
        if(hit.x>1080)boostDisplay=!boostDisplay;
        else if(hit.x>920)hudMode=(hudMode+1)%4;
        else if(hit.x>=295&&hit.x<455)p=8;
        else p=(p+1)%panelCount();
        return;
    }
    if(p==cargoPage){
        if(cargo.detached&&cargo.exchangeable&&!cargo.changing&&hit.y>=236&&hit.y<292&&hit.x>=312&&hit.x<=888){
            cargo.request=8;return;
        }
        if(cargo.modular && hit.x>=900 && hit.y>=36 && hit.y<73){
            cargo.request=7;return;
        }
        if(cargo.detached||cargo.changing)return;
        // Queue a single touch. Stop always has priority over a second pointer event.
        if(cargo.installed&&hit.y>=cargoKeyTop&&hit.y<292&&hit.x>=0&&hit.x<1200){
            int command=1+int(hit.x/cargoKeyWidth);
            if(hit.x-(command-1)*cargoKeyWidth>=3&&command*cargoKeyWidth-hit.x>3&&
               (!cargo.request||command==5))cargo.request=command;
        }
        return;
    }
    if(p==5){
        // Only the instrument body scales vertically. The footer stays full size.
        auto style=layout[focusPanel];
        double scale=style==Layout::Forward?forwardWidth/1200:style==Layout::Compact?.75:1.;
        double x=style==Layout::Compact?(hit.x-150)/scale:hit.x;
        double y=38+(hit.y-38)/scale;
        if(y>=174 && y<228 && x>=310 && x<889){
            if(!setPressure(PressureMode(int((x-310)/193))))announce("PRESSURE MODE LOCKED");
            return;
        }
        if(y>228 && y<286 && x>=0 && x<300){p=9;return;}
    }
    if(p==9){
        if(ext.tab || hit.y>=268){ext.touch(hit.x,hit.y);return;}
        if(hit.y>=42&&hit.y<90)cabin.select(clamp(int(hit.x/200),0,5)-1);
        if(hit.y>=100&&hit.y<224){
            int j=clamp(int(hit.x/300),0,3);
            cabin.on=true;
            cabin.level[j]=1.65*clamp((hit.x-j*300-25)/250.,0.,1.);
        }
        if(hit.y>=236&&hit.y<290){
            if(hit.x<250)cabin.on=!cabin.on;
            else if(hit.x>950)p=5;
            else cabin.gain=clamp((hit.x-285)/520.,0.,1.25);
        }
        return;
    }
    if(walking||rig->view>3)return;
    if(lockBusy()&&p!=5)return;
    if(p==8){
        if(hit.y>=43&&hit.y<251&&hit.x>=0&&hit.x<1200)
            selectFlight(4*int((hit.y-43)/52)+int(hit.x/300));
        return;
    }
    if(p==6&&survey.open){
        if(hit.y>=246){
            if(hit.x<300)survey.open=false;
            else if(hit.x<590)startSurvey(!survey.wide);
            else if(hit.x<890)cyclePad(1);
            else designatePad();
        }else if(validSurvey()&&hit.x>=314&&hit.x<886&&hit.y>=42&&hit.y<240){
            int k=int((hit.y-42)/22)*11+int((hit.x-314)/52);
            if(k<survey.done)survey.selected=k;
        }
        return;
    }
    if(p==6&&!nav::gas(int(origin.planet))&&hit.y>=240&&hit.y<291&&hit.x>=600&&hit.x<890){startSurvey();return;}
    if(p==4&&hit.y>=40&&hit.y<238&&hit.x<300){chooseSite(hit.y>144);return;}
    if(p==4&&hit.y>=40&&hit.y<238&&hit.x>900&&!flyingSite){siteMode=(siteMode+1)%4;disarm();return;}
    if(p==4&&hit.y>=40&&hit.y<236&&hit.x>310&&hit.x<890){mapMode=(mapMode+1)%3;return;}
    if(hit.y<240||hit.y>290||hit.x<310||hit.x>890)return;
    if(p==2){
        if(circularize||assist==Assist::Path||assist==Assist::Ascent||assist==Assist::Cruise){
            announce("SELECT MANUAL MODE FIRST");return;
        }
        lever=clamp(lever+(hit.x<600?-.1:.1),0.,1.);
    }
    if(p==0)toggleFree();
    if(p==3)orbitHold();
    if(p==4){
        if(siteBody>=0){navCommand(2);return;}
        navCommand(hit.x<455?0:hit.x<600?1:2);
    }
    if(p==5)cycleLock();
    if(p==6&&!nav::gas(int(origin.planet)))setAssist();
    if(p==1)pages[focusPanel]=7;
    if(p==7){
        if(hit.x<425)pages[focusPanel]=1;
        else if(hit.x<620)svs.select((svs.mode+1)%4);
        else if(hit.x<700)svs.adjust(-.1);
        else if(hit.x<780)svs.adjust(.1);
        else {svs.warnings=!svs.warnings;svs.next=0;}
    }
}
array<bool,256> cruiserHeld{};
void cruiserControls(double dt,double look,double pitch,bool inside,double seatAdjust,bool vr,const array<bool,256>* testKeys=nullptr){
    auto key=[&](int k){return testKeys?(*testKeys)[k]:input::focused && (GetAsyncKeyState(k)&0x8000);};
    auto edge=[&](int k){bool old=cruiserHeld[k];return (cruiserHeld[k]=key(k))&&!old;};
    bool ctrl=key(VK_CONTROL);
    bool orbitKey=edge('O'),nKey=edge('N'),bKey=edge('B');
    bool requestOrbit=(orbitKey||orbitTap)&&!ctrl;
    orbitTap=false;
    int direct=-1;
    for(int j=0;j<3;j++)if(edge(VK_F9+j)&&ctrl)direct=j;
    if(int(rig->view)!=lastSeat){
        lastSeat=int(rig->view);
        if(lastSeat<2)focusPanel=lastSeat;
    }
    int shortcut=-1;
    for(int i=0;i<9;i++)if(edge('1'+i)){
        if(ctrl&&i==6){
            pages[focusPanel]=6;
            if(key(VK_SHIFT))startSurvey(survey.open&&!survey.wide);else survey.open=false;
        }else if(ctrl)pages[focusPanel]=cargo.hasPage()&&i==8&&key(VK_SHIFT)?cargoPage:i;
        else if(key(VK_SHIFT)&&i<5)shortcut=6+i;
    }
    if(ctrl){
        if(edge(VK_LEFT))focusPanel=0;
        if(edge(VK_RIGHT))focusPanel=1;
        if(key(VK_SHIFT))svs.adjust(dt*(key(VK_UP)-key(VK_DOWN)));
        else displayGain=clamp(displayGain+dt*(key(VK_UP)-key(VK_DOWN)),.15,2.);
        if(bKey)boostDisplay=!boostDisplay;
        if(edge(VK_OEM_2))mapMode=(mapMode+1)%3;
        if(nKey)navCommand(key(VK_SHIFT)?0:1);
    }else{

        cruiserHeld[VK_LEFT]=cruiserHeld[VK_RIGHT]=false;
    }

    if(!ctrl)cruiserHeld[VK_OEM_2]=false;
    if(direct>=0&&!transfer&&!flyingSite){
        siteBody=-1;
        pages[focusPanel]=4;disarm();
        if(lockBusy())announce("SEAL AIRLOCK");
        else if(walking||rig->view>3)announce("USE FLIGHT STATION");
        else if(origin.alt<100000)announce("TRANSFER NEEDS 100 KM");
        else if(direct==int(origin.planet))announce("ALREADY AT DESTINATION");
        else requestedBody=targetBody=direct;
    }
    if(edge('M')&&ctrl)cycleLayout(focusPanel);
    bool toggle=edge('H');
    if(ctrl&&toggle)hudMode=(hudMode+1)%4;
    if(edge('P')&&!walking)pages[focusPanel]=(pages[focusPanel]+(key(VK_SHIFT)?panelCount()-1:1))%panelCount();
    pointer={};
    bool click=edge(VK_LBUTTON),enter=edge(VK_RETURN);
    if(edge(VK_OEM_3)&&ctrl){expedite=!expedite;announce(expedite?"AUTO TIME ON":"REAL TIME");}
    bool siteKey=edge(VK_OEM_4),modeKey=edge(VK_OEM_6);
    if(edge(VK_OEM_5)&&ctrl)standOff=standOff==150?300:standOff==300?50:150;
    if(ctrl&&siteKey&&!transfer)chooseSite(key(VK_SHIFT));
    if(ctrl&&modeKey&&!transfer&&!flyingSite){siteMode=(siteMode+1)%4;disarm();pages[focusPanel]=4;}
    bool prevPad=edge(VK_OEM_COMMA),nextPad=edge(VK_OEM_PERIOD);
    if(ctrl&&survey.open&&pages[focusPanel]==6&&!walking&&rig->view<4){
        if(prevPad||nextPad)cyclePad(nextPad?1:-1);
        if(enter){designatePad();enter=false;}
    }
    if(ctrl&&enter){navCommand(2);enter=false;}
    bool trigger=vr&&(input::xrValues[5]>(triggerHeld?.30f:.68f)||input::xrValues[10]>.5f);
    if(inside && (walking||rig->view<4)){
        if(vr&&aimValid){
            auto rot=Q::rotation(Z*(-look))*Q::rotation(Y*(-pitch));
            pointer=screenHit(rig->vrSeat+Z*seatAdjust+rot.rotate(aimOffset),rot.rotate(aimDirection),1.95);
        }else if(!vr)
            pointer=screenHit(rig->seat+Z*seatAdjust,{cos(look)*cos(pitch),-sin(look)*cos(pitch),sin(pitch)},1.95);
    }
    if(pointer.panel>=0 && (click||enter||(trigger&&!triggerHeld))){
        panelAction(pointer);
        panelPulse=vr&&trigger;
    }
    triggerHeld=trigger;
    if(transfer){clearAxes();return;}
    if(edge('U') && inside && (!walking||rig->seat.x>-10)){
        walking=!walking;
        if(!walking){
            size_t nearest=0;
            for(size_t i=1;i<rig->views.size();++i)
                if((rig->views[i].eye-rig->seat).length()<(rig->views[nearest].eye-rig->seat).length())nearest=i;
            rig->selectView(nearest);
        }
    }
    if(edge(VK_SPACE)){
        if(rig->seat.x<-10)cycleLock();
        else if(rig->seat.x>13)pages[focusPanel]=(pages[focusPanel]+1)%panelCount();
    }
    bool lamp=edge('L'), usb=input::value[input::ShipLights]>.5, preset=input::value[input::ShipPreset]>.5;
    if(edge('0')&&ctrl){pages[focusPanel]=9;ext.tab=key(VK_SHIFT)?1:0;}
    auto lampButton=[&](input::Action a,int k){
        bool down=input::value[a]>.5, pulse=down&&!held[a];held[a]=down;
        return (edge(k)&&ctrl)||pulse;
    };
    if(lampButton(input::ShipExterior,VK_OEM_5))ext.master=!ext.master;
    if(lampButton(input::ShipScene,VK_OEM_6))ext.select((ext.scene+1)%9);
    if(lampButton(input::ShipSearch,VK_OEM_4))ext.search=!ext.search;
    if(lampButton(input::ShipAim,VK_OEM_1))ext.point((ext.aim+1)%5);
    if(inside&&!walking&&rig->view<2){
        auto rot=Q::rotation(Z*(-look))*Q::rotation(Y*(-pitch));
        ext.head=rot.rotate(vr?ext.xrHead:X);
    }
    if((lamp&&ctrl&&key(VK_SHIFT))||(preset&&!held[input::ShipPreset]))cabin.select(cabin.on?(cabin.preset+1)%5:0);
    else if((lamp&&ctrl)||(usb&&!held[input::ShipLights]))cabin.on=!cabin.on;
    else if(lamp)cycleLock();
    held[input::ShipLights]=usb;held[input::ShipPreset]=preset;
    clearAxes();
    if(requestOrbit&&(walking||rig->view>3||lockBusy())){
        announce(lockBusy()?"SEAL AIRLOCK":"USE FLIGHT STATION");
        pages[focusPanel]=3;
    }
    if(walking)return;
    if(edge('G')&&!ctrl)toggleGear();
    if(lockBusy()||rig->view>3)return;
    using namespace input;
    auto press=[&](Action a){
        bool down=value[a]>.5, first=down&&!held[a];held[a]=down;return first;
    };
    if(press(ShipSite))chooseSite(false);
    if(press(ShipLocal))chooseSite(true);
    if(press(ShipEntry)&&!transfer&&!flyingSite){siteMode=(siteMode+1)%4;disarm();pages[focusPanel]=4;}
    if(press(ShipSystem))navCommand(0);
    if(press(ShipTarget))navCommand(1);
    if(press(ShipExecute))navCommand(2);
    auto signedInput=[](double x){return clamp(x,-1.,1.);};
    // Read pedal axis directly. Legacy rudder keys Z/X conflict with roll and stop.
    double pedals=value[Rudder];
    for(auto a:{RudderLeft,RudderRight})for(auto &id:bindings[a])
        if(id.starts_with("joy"))pedals+=input::read(id,input::focused)*(a==RudderLeft?-1:1);
    yawInput=signedInput(key('A')-key('D')-pedals);
    stickRoll=signedInput(value[RollRight]-value[RollLeft]+key('C')-key('Z'));
    stickPitch=signedInput(value[NoseUp]-value[NoseDown]+key('S')-key('W'));
    lift=signedInput(value[ShipUp]-value[ShipDown]+value[ShipPos]-value[ShipNeg]+key('R')-key('F'));
    strafe=signedInput(value[ShipLeft]-value[ShipRight]+key('J')-key('K'));
    reverse=max(value[ShipReverse],double(key('I')));
    bool live=false;
    for(auto &id:bindings[Throttle])for(auto &j:sticks)if(j.live&&id.starts_with(j.prefix))live=true;
    double t=value[Throttle];
    if(!live){
        if(throttleReady&&lever>0)lever=0;
        throttleReady=false;
    }
    else if(!throttleReady && t<.025){throttleReady=true;lastThrottle=0;}
    bool moved=live&&throttleReady&&((t>=.025&&abs(t-lastThrottle)>.012)||(t<.025&&lastThrottle>0));
    double toe=max(value[LeftToe],value[RightToe]);
    if(!input::focused)toesReady=false;
    else if(toe<.06)toesReady=true;
    braking=toesReady?clamp((toe-.06)/.94,0.,1.):0;
    if(press(ShipFree)||(toggle&&!ctrl))toggleFree();
    if(press(ShipSas)||(!ctrl&&bKey)){
        if(!hover&&!circularize){
            if(assist!=Assist::Normal)freeMode(Assist::Normal,true);
            else damp=!damp;
        }
    }
    if(shortcut>=0)selectFlight(shortcut);
    if(press(ShipCruise)||edge('V'))setAssist(Assist::Cruise);
    if(press(ShipDock)||(nKey&&!ctrl))requestDock();
    bool terrainKey=edge('T');
    if(press(ShipTerrain)||(ctrl&&terrainKey&&key(VK_SHIFT)))svs.toggle();
    else if(ctrl&&terrainKey)svs.select((svs.mode+1)%4);
    if(press(ShipAtm)||(terrainKey&&!ctrl))setAssist(Assist::Atmosphere);
    if(press(ShipAscent)||(edge(VK_PRIOR)&&!ctrl))setAssist(Assist::Ascent);
    if(press(ShipLand)||(edge(VK_NEXT)&&!ctrl))setAssist(Assist::Approach);
    if(press(ShipOrbit)||requestOrbit)orbitHold();
    if(press(ShipLevel)||edge('Y'))setAssist(Assist::Cruise);
    if(value[ShipStop]>.5||key('X')){setAssist();clearAxes();return;}
    bool decrease=key('Q')&&!(ctrl&&key(VK_SHIFT));
    bool power=key('E')||decrease||(moved&&throttleReady);
    // Do not let residual axis noise abort a long burn or skew its heading.
    bool rotation=max({abs(yawInput),abs(stickPitch),abs(stickRoll)})>.14;
    bool translation=power||max({abs(lift),abs(strafe),reverse,braking})>.12;
    if(flyingSite&&(translation||rotation)){setAssist();announce("MANUAL / APPROACH OFF");}
    if(flyingSite){clearAxes();return;}
    if(circularize||assist==Assist::Ascent||assist==Assist::Approach||assist==Assist::Land){
        if(!translation&&!rotation){clearAxes();return;}
        if(circularize){
            freeMode(Assist::Normal,true);
            announce("ORBIT CANCELLED  /  MANUAL RATE");
        }else{
            announce("MANUAL INPUT  /  GUIDANCE OFF");
            assist=Assist::Normal;orbitQueued=false;
        }
    }
    if(assist==Assist::Altitude&&abs(lift)>.12)assist=Assist::Normal;
    if(assist==Assist::Altitude)lift=0;
    if(assist==Assist::Path&&translation)assist=Assist::Normal;
    if(assist==Assist::Path){lift=strafe=braking=reverse=0;}
    if(assist==Assist::Cruise&&(power||reverse||strafe||braking))assist=Assist::Normal;
    if(rotation&&(assist==Assist::Attitude||assist==Assist::Retrograde||assist==Assist::Prograde)){
        assist=Assist::Normal;damp=true;
    }
    if(moved&&throttleReady){lastThrottle=t;lever=t<.025?0:t;}
    lever=clamp(lever+dt*.5*(key('E')-decrease),0.,1.);
    if(braking||reverse){lever=0;throttleReady=false;}
}
void cruiserStep(World &w,double dt){
    if(cargo.changing || (cargo.inhibit() && clearanceM<.15)){
        lift=lever=reverse=strafe=0;
        vehicle.body.velocity=vehicle.body.L={};
        vehicle.thrust=vehicle.spool=wash=0;
        fill(begin(liftJets),end(liftJets),V{});
        mechanisms(dt);
        return;
    }
    auto &b=vehicle.body;
    vehicle.impactSpeed=0;
    auto env=environment();
    double radius=bodyRadius(origin.planet)+origin.alt;
    double g=env.gravity, limit=model.spec.rating/b.mass;
    const Q q=b.attitude;
    V nose=q.rotate(X);
    V f={nose.x,nose.y,0};
    f=f.length()>.0001?f.unit():q.rotate(Y).cross(Z).unit();
    V left=Z.cross(f),horizontal{b.velocity.x,b.velocity.y,0};
    double speed=horizontal.length(),curve=speed*speed/radius;
    bool dock=hover&&assist==Assist::Dock;
    double scale=dock?.15:1.;
    double vertical=lift*lerp(8.,40.,clamp(clearanceM/800.,0.,1.));
    double climbReserve=max(.25,liftMax-g);
    double previousPitch=ascentPitch;
    ascentPitch=0;
    if(dock)vertical=lift*1.5;
    bool atmospheric=hover&&assist==Assist::Atmosphere;
    if(atmospheric&&!lift)vertical=speed*nose.z/max(.5,hypot(nose.x,nose.y));
    bool landing=hover&&(assist==Assist::Approach||assist==Assist::Land);
    if(fastTransition()&&!lever)vertical=0; // Brake before accepting a hover climb.
    if(hover&&assist==Assist::Ascent){
        double remaining=climbTarget()-origin.alt;
        // Brake a climb by easing off thrust. Low gravity needs an earlier flare.
        double arrest=remaining>0?max(.4,.54*(g-curve+downMax)):.72*climbReserve;
        double approachLimit=min(1600.,sqrt(2*abs(remaining)*arrest));
        vertical=clamp(remaining*.9,-approachLimit,approachLimit);
        if(abs(remaining)<.05&&abs(b.velocity.z)<.05){
            bool insert=orbitQueued;setAssist();
            if(insert)orbitHold();
        }
    }
    if(assist==Assist::Altitude){
        double delta=altitudeTarget-origin.alt;
        double brake=delta>0?max(.1,g-curve+downMax):climbReserve;
        double safeSpeed=min(3500.,sqrt(abs(delta)*brake));
        vertical=clamp(delta*.7,-safeSpeed,safeSpeed);
    }
    if(assist==Assist::Path)vertical=speed*pathSlope;
    if(landing){
        gearDown=true;
        assist=clearanceM<30?Assist::Land:Assist::Approach;
        if(clearanceM<=.01&&speed<.1)setAssist();
    }
    if((lift<0&&hover&&!dock&&!fastTransition())||landing){
        double descent=min(sqrt(1.35*climbReserve*max(0.,clearanceM))+.22,.25+clearanceM*.65);
        double rate=landing?lerp(35.,1600.,clamp((clearanceM-1500.)/35000.,0.,1.)):35.;
        vertical=(landing?-1.:lift)*min(rate,descent);
        if(landing&&speed>2)vertical=0;
    }
    V surfaceCommand{};
    if(flyingSite)surfaceCommand=siteControl(w,horizontal,g,limit,vertical);
    double up=g-curve+(vertical-b.velocity.z)*1.8;
    recovering=hover && b.velocity.z<-.8 && stoppingHeight()+.5>clearanceM && !dock;
    if(recovering && rescueTime<12)up=max(up,rescueMax);
    if(clearanceM<.001&&vertical<=0&&!lever&&!speed)up=0;
    double rho=air(env.planet,origin.alt).density;
    double drag=.5*rho*dragArea*b.velocity.length()/b.mass;
    double ascentForward=0;
    if(orbitQueued){
        auto plan=climbGuidance(horizontal.dot(f),b.velocity.z,curve,g,limit,rho,drag/(1+drag*dt),radius);
        ascentPitch=previousPitch+clamp(ascentPitch-previousPitch,-.16*dt,.16*dt);
        up=plan.up;ascentForward=plan.forward;
    }else up=clamp(up,-downMax,limit);
    V command;
    if(hover||circularize){
        V h=f*(limit*lever*scale)+left*(strafe*lateralMax*scale)-f*(reverse*retroMax*scale);
        if(orbitQueued)h=f*ascentForward-(horizontal-f*horizontal.dot(f))*.6;
        else if(circularize)h=f*(sqrt(g*radius)-horizontal.dot(f))-(horizontal-f*horizontal.dot(f))*.6;
        else if(assist==Assist::Altitude||assist==Assist::Path){
            if(assist==Assist::Path)h=(cruiseVelocity-horizontal)*1.5;
        }
        else if(assist==Assist::Cruise)h=(cruiseVelocity-horizontal)*1.5;
        else if(dock)h=(f*((lever-reverse)*3)+left*(strafe*2)-horizontal)*2;
        else if(!lever&&!reverse)h=h-horizontal*1.2;
        if(atmospheric&&lever){
            double bankAngle=atan2(q.rotate(Y).z,q.rotate(Z).z);
            h=h-left*(g*tan(clamp(bankAngle,-.75,.75))*min(1.,speed/25.));
        }
        if(braking>0)h=horizontal.unit()*(-min(speed*2,braking*limit));
        if(flyingSite)h=surfaceCommand;
        if(h.length()>limit)h=h.unit()*limit;
        command=q.inverse().rotate(h+Z*up);
    }else{
        command={lever*limit-reverse*retroMax,strafe*lateralMax,lift*(lift>0?liftMax:downMax)};
        if(braking)command=command-q.inverse().rotate(b.velocity.unit())*min(b.velocity.length()*2,braking*limit);
        if(command.length()>limit)command=command.unit()*limit;
    }
    // The final allocator is shared by the pilot, brakes and all guidance.
    // Docking authority is incremental about the gravity-support vector.
    if(dock){
        V support=q.inverse().rotate(Z*(g-curve));
        V delta=command-support;
        if(delta.length()>precisionMax)command=support+delta.unit()*precisionMax;
    }
    if(circularize && !orbitCoast && orbitError()<.0005)orbitCoast=true;
    if(circularize && orbitCoast)command={};
    command.x=clamp(command.x,-retroMax,limit);
    command.y=clamp(command.y,-lateralMax,lateralMax);
    double cap=recovering && rescueTime<12?rescueMax:liftMax;
    double goal=clamp(command.z,-downMax,cap);
    liftOutput+=clamp(goal-liftOutput,-24*dt,18*dt);
    command.z=liftOutput;
    if(orbitQueued||circularize){
        double capAccel=min(limit,2.6*standardG);
        if(circularize){
            // Keep gravity support intact through the ascent handoff. Trimming
            // lift along with forward thrust accumulates a large radial drift.
            double room=sqrt(max(0.,capAccel*capAccel-command.z*command.z-command.y*command.y));
            command.x=clamp(command.x,-room,room);
        }else if(command.length()>capAccel)command=command.unit()*capAccel;
        liftOutput=command.z;
    }
    rescueTime=clamp(rescueTime+(liftOutput>liftMax?1.:recovering?0.:-.2)*dt,0.,12.);
    // Feedback requests body rates. Free flight without damping commands torque directly.
    V omega=q.inverse().rotate(b.omega(q,b.L));
    V rates={stickRoll*.85,-stickPitch*.65,yawInput*.65};
    rates=rates*scale;
    if(hover||circularize){
        V localUp=q.inverse().rotate(Z);
        double roll=atan2(localUp.y,localUp.z),pitch=asin(clamp(localUp.x,-1.,1.));
        rates.x=clamp((stickRoll*.70*scale-roll)*2.,-1.,1.);
        rates.y=clamp((pitch-ascentPitch-stickPitch*.52*scale)*2.,-.8,.8);
        if(assist==Assist::Atmosphere)rates.z-=g*tan(clamp(roll,-.75,.75))/max(25.,speed);
    }
    if(assist==Assist::Attitude){
        Q err=q.inverse()*targetAttitude;
        rates=err.v*(err.w<0?-3.:3.);
    }else if(assist==Assist::Prograde||assist==Assist::Retrograde){
        V aim=q.inverse().rotate(b.velocity.unit())*(assist==Assist::Prograde?1.:-1.);
        V axis=X.cross(aim);
        double angle=atan2(axis.length(),aim.x);
        if(aim.x<0&&axis.length()<1e-6)axis=Z;
        rates=b.velocity.length()<1?V{}:axis.unit()*min(.78,angle*1.7);
    }
    if(flyingSite&&surfaceCommand.length()>.65&&speed>6)
        rates.z=clamp(atan2(surfaceCommand.dot(left),surfaceCommand.dot(f))*1.5,-.65,.65);
    V alpha=(hover||circularize||damp)?(rates-omega)*5:rates*1.5;
    alpha.x=clamp(alpha.x,-.48,.48);
    alpha.y=clamp(alpha.y,-.24,.24);
    alpha.z=clamp(alpha.z,-.24,.24);
    V moment={b.inertia.x*alpha.x,b.inertia.y*alpha.y,b.inertia.z*alpha.z};
    auto fire=[&](V force,V arm){b.apply(q.rotate(force),q.rotate(arm));};
    // Axial jets and four vectoring lift units. The fore/aft split balances the
    // offset of the lift bank and counters the elevated main thrust line.
    double axial=max(0.,command.x)*b.mass;
    double verticalForce=max(0.,command.z)*b.mass;
    // Dorsal jets push down through the centre. Belly nozzles cannot pull.
    if(command.z<0)fire(Z*(command.z*b.mass),{});
    // Lowering the combined centre of mass lengthens the main thrust arm.
    moment.y-=(.28-cargo.cg)*axial;
    // Differential lift takes the first share of roll and pitch. RCS handles
    // residual torque, including in free flight with the lift bank shut down.
    double authority=abs(verticalForce)*.06;
    double differential=clamp(moment.x/12,-authority,authority);
    double pitchTrim=clamp(moment.y/14,-authority,authority);
    moment.x-=12*differential;moment.y-=14*pitchTrim;
    double trim=-pitchTrim;
    int jet=0;
    for(double side:{-1.,1.}){
        fire(X*(axial*.5),{-13.93,side*5.65,.28-cargo.cg});
        for(double x:{-6.,8.}){
            double force=(x<0?verticalForce*8/14-trim:verticalForce*6/14+trim)*.5+side*differential;
            liftJets[jet++]=Z*force;
            fire(Z*force,{x,side*3.,-1.7});
        }
    }
    // Paired reverse and lateral jets through the mass center, plus opposed
    // RCS couples. Each station's rotational thrust is limited to 6 kN.
    for(double side:{-1.,1.}){
        fire(X*(min(0.,command.x)*b.mass*.5),{10,side*3.,0});
        fire(Y*(command.y*b.mass*.5),{side*9.,0,0});
    }
    // Keep translation separate from the attitude controller's RCS display.
    translationLoad=clamp(max({-command.x/retroMax,abs(command.y)/lateralMax,-command.z/downMax}),0.,1.);
    int coupleIndex=0;rcsLoad=0;
    auto couple=[&](V arm,V axis,double torque){
        double force=clamp(torque/(2*arm.length()),-6000.,6000.);
        ext.jets[coupleIndex++]=abs(force)/6000.;
        rcsLoad+=abs(force)/18000.;
        fire(axis*force,arm);fire(axis*(-force),arm*(-1));
    };
    couple(Y*4,Z,moment.x);
    couple(X*10,Z,-moment.y);
    couple(X*10,Y,moment.z);
    wash=max(0.,command.z)/rescueMax;
    vehicle.spool=axial/model.spec.rating;
    vehicle.thrust=command.length()*b.mass;

    b.apply((Z*(curve-g)-horizontal*(b.velocity.z/radius)-b.velocity*(drag/(1+drag*dt)))*b.mass);
    svs.accel=b.force*(1./b.mass);
    b.integrate(dt);
    auto delta=b.position;b.position={};
    double old=origin.yaw;
    origin.translate(delta.x,delta.y);
    auto transport=Q::rotation(Z*(old-origin.yaw));
    b.attitude=transport*b.attitude;
    b.L=transport.rotate(b.L);
    if(assist==Assist::Attitude)targetAttitude=transport*targetAttitude;
    cruiseVelocity=transport.rotate(cruiseVelocity);
    b.velocity=transport.rotate(b.velocity);
    origin.alt+=delta.z;
    V roofNormal;
    double support=roofAt(w,origin,max(origin.alt,origin.alt-delta.z),w.ground(origin.lon,origin.lat),roofNormal);
    double surface=support+lerp(2.85,3.90,max(mains,1-noseFold));
    if(origin.alt<=surface){
        if(b.velocity.z< -2.5 && clearanceM>0){
            touchdownSpeed=-b.velocity.z;
            vehicle.impactSpeed=touchdownSpeed;
            announce("HARD LANDING  /  CHECK GEAR");
        }
        origin.alt=surface;b.velocity.z=max(0.,b.velocity.z);
        if(!lever&&!strafe&&!reverse&&speed<.1)b.velocity.x=b.velocity.y=0;
    }
    clearanceM=origin.alt-surface;
    acquireGround(w);
    mechanisms(dt);
}
// Display pages. Navigation data is geometric in the simulator's local frame.
double relief[25][25]{},mapRadius=0,horizonAngle[80]{},deckGrid[17][25]{}, forwardHeight[49]{}, terrainSpan=0, siteSlope=0;
void surveySite(World &w){
    V f=vehicle.body.attitude.rotate(X), right=f.cross(Z);
    double ground=origin.alt-clearanceM-3.9;
    auto terrain=[&](double along,double side){
        Camera at=origin;
        V offset=f*along+right*side;
        at.alt=ground;
        at.translate(offset.x,offset.y);
        return w.ground(at.lon,at.lat)-ground;
    };
    terrainSpan=clamp(1200+clearanceM*4,2000.,120000.);
    for(int j=0;j<17;j++)for(int i=0;i<25;i++)deckGrid[j][i]=terrain((8-j)*2,(i-12)*2);
    for(int i=0;i<49;i++)forwardHeight[i]=terrain(terrainSpan*i/48,0);
    siteSlope=atan(hypot((deckGrid[8][16]-deckGrid[8][8])/16,
                         (deckGrid[4][12]-deckGrid[12][12])/16))/rad;
    // Maximum angular terrain height along each sightline in the forward VDI.
    // Include planetary curvature. The radar profile below remains along heading.
    for(int i=0;i<80;i++){
        double a=(i-39.5)*.5*rad;
        horizonAngle[i]=-90;
        for(double distance=80;distance<35000;distance*=1.7){
            double h=terrain(distance*cos(a),distance*sin(a))-clearanceM-3.9;
            h-=distance*distance/(2*bodyRadius(origin.planet));
            horizonAngle[i]=max(horizonAngle[i],atan2(h,distance)/rad);
        }
    }
    mapRadius=clamp(1500.+clearanceM*2,1500.,60000.);
    for(int j=-12;j<=12;j++)for(int i=-12;i<=12;i++)
        if(i*i+j*j<=144)relief[j+12][i+12]=terrain(-j*mapRadius/12,i*mapRadius/12);
    terrainTimer=.35;
}
#include "raceta_svs.inl"
void bridge(GPU &gpu,V offset,bool hudVisible,World &world){
    if(!instruments)instruments=make_unique<InstrumentList>();
    auto &d=*instruments;
    auto &b=vehicle.body;
    V front=b.attitude.rotate(X), local=b.attitude.inverse().rotate(b.velocity);
    double hdg=fmod(atan2(front.x,front.y)/rad+360,360),speed=b.velocity.length(),vs=b.velocity.z;
    double horizontal=hypot(b.velocity.x,b.velocity.y);
    double pitch=asin(clamp(front.z,-1.,1.))/rad;
    double track=horizontal>.1?fmod(360+atan2(b.velocity.x,b.velocity.y)/rad,360):hdg;
    double slip=remainder(track-hdg,360.);
    double gamma=atan2(vs,max(.001,horizontal))/rad;
    bool space=origin.alt>=100000||transfer;
    auto env=environment();
    double r0=bodyRadius(origin.planet),r=r0+origin.alt,g=env.gravity,mu=g*r*r;
    double vc=sqrt(g*r),energy=speed*speed*.5-mu/r;
    double semilatus=horizontal*horizontal/g;
    double ecc=sqrt(max(0.,1+2*energy*semilatus/mu));
    double peri=semilatus/(1+ecc)-r0,apo=energy<0?-mu/energy-peri-2*r0:0;
    double period=energy<0?2*pi*sqrt(pow(-mu/(2*energy),3)/mu):0;
    double acc=model.spec.rating/b.mass;
    auto fmt=[](double x,int n=0){
        char buf[48];sprintf_s(buf,"%.*f",n,x);return string(buf);
    };
    auto deg=[&](double x){char buf[8];sprintf_s(buf,"%03d",(int(round(x))%360+360)%360);return string(buf);};
    auto lengthText=[&](double metres){
        double a=abs(metres);
        return a>=1e10?fmt(metres/1e9,2)+" GM":a>=1e6?fmt(metres/1000)+" KM":a>=10000?fmt(metres/1000,1)+" KM":fmt(metres)+" M";
    };

    static const auto names=[](){
        array<string,worldCount> out{};
        for(int i=0;i<worldCount;i++){out[i]=bodyNames[i];for(char &c:out[i])c=char(toupper((unsigned char)c));}
        return out;
    }();
    int home=int(origin.planet);
    if(!transfer&&targetBody==home)nextTarget();
    bool surfaceSite=siteBody>=0&&(siteBody==home||siteBody==targetBody);
    string mode=flightMode();
    double remainingDV=orbitError();
    string guidance;
    if(!transfer && recovering)guidance=stoppingHeight()>clearanceM?"PULL UP  /  SINK RATE":
        rescueTime>=12?"BOOST LIMIT  /  LEVEL SHIP":"LIFT BOOST";
    else if(avTime<noticeUntil)guidance=notice;
    else if(fastTransition()&&!lever)guidance="BRAKING  /  HOVER BELOW 40 M/S";
    else if(orbitQueued)guidance=string(climbPhase)+"   /   "+lengthText(climbTarget())+" ORBIT";
    else if(circularize)guidance=orbitCoast?"ORBIT STABLE  /  COAST":
        "INSERT  "+fmt(100*clamp(1-remainingDV/vc,0.,1.))+"%   DV "+fmt(remainingDV)+" M/S   EST "+fmt(remainingDV/acc)+" S";
    else if(assist==Assist::Altitude)guidance="ALT HOLD   "+lengthText(altitudeTarget);
    else if(assist==Assist::Path)guidance="FLIGHT PATH   "+fmt(atan(pathSlope)/rad,1)+" DEG";
    else if(assist==Assist::Ascent)guidance="ASCENT   /   O ARM ORBIT";
    else if(assist==Assist::Prograde||assist==Assist::Retrograde)
        guidance=speed<1?"NO VELOCITY VECTOR":mode+"   ERROR "+fmt(acos(clamp((assist==Assist::Prograde?1:-1)*local.x/speed,-1.,1.))/rad,1)+" DEG";
    else if(assist==Assist::Attitude)guidance="ATTITUDE HOLD   /   COAST";
    else guidance=mode+"   /   "+names[home];
    auto sys=nav::System(Astronomy_AddDays(Astronomy_MakeTime(2026,6,21,0,0,0),origin.hour/24+(avTime-acceleratedSeconds)/86400));
    V target{};
    {
        auto basis=sys.axes[home].horizon(origin.lon,origin.lat);
        V eye=sys.center[home]+basis.y*r;
        target=basis.local(sys.center[targetBody]-eye);
    }
    double bearing=fmod(360+atan2(target.x,target.z)/rad,360),tilt=asin(clamp(target.unit().y,-1.,1.))/rad;
    double aim=remainder(bearing-hdg,360.);
    // Sample line-of-sight range in the common ephemeris frame so a change
    // of planetary anchor does not reset the target range.
    if(previousTarget!=targetBody||previousTransit!=transfer||avTime<previousTime){
        previousRange=target.length();previousTime=avTime;rangeRate=0;
        previousTarget=targetBody;previousTransit=transfer;
    }else if(avTime-previousTime>=.16){
        rangeRate=(previousRange-target.length())/(avTime-previousTime);
        previousRange=target.length();previousTime=avTime;
    }
    auto rateText=[&](double rate){
        return abs(rate)>1e8?fmt(rate/1e9,2)+" GM/S":abs(rate)>1e4?fmt(rate/1000,1)+" KM/S":fmt(rate,1)+" M/S";
    };
    if(trendBody!=home || trendDestination!=targetBody || trendTransit!=transfer || avTime<trendTime || avTime-trendTime>1){
        trendSize=trendHead=0;trendTime=-1;
        trendBody=home;trendDestination=targetBody;trendTransit=transfer;
    }
    if(avTime-trendTime>=.5){
        trend[trendHead]={speed,vs,clearanceM,100*vehicle.thrust/model.spec.rating,
                          100*wash,origin.alt,target.length(),rangeRate,horizontal};
        trendHead=(trendHead+1)%trend.size();
        trendSize=min(trendSize+1,trend.size());
        trendTime=avTime;
    }
    bool armed=armedBody==targetBody&&avTime<armedUntil;
    bool terrainNeeded=false;
    for(int p:pages)terrainNeeded|=p==0||p==1||p==6||p==7;
    if(!nav::gas(home)&&terrainNeeded && terrainTimer<=0 && !transfer)surveySite(world);
    static constexpr unsigned cyan=0x55ecff,white=0xe2f4ff,green=0x4af3b8,gold=0xffc361,
        lilac=0xc5a3ff,blue=0x398aff,red=0xff5965,muted=0x87adc4,grid=0x24516a,navy=0x0c2135,black=0x050d19;
    auto txt=[&](double x,double y,string s,unsigned c=white,double sz=17,int align=0){d.text(x,y,s,c,sz,align);};
    auto mid=[&](double x,double y,string s,unsigned c=white,double sz=17){txt(x,y,s,c,sz,1);};
    auto row=[&](int x,int y,int width,string a,string v,unsigned col=white){
        txt(x,y,a,muted,16);txt(x+width,y,v,col,19,2);
    };
    auto polar=[&](double x,double y,double a,double s,double e,unsigned color,double width=2.){
        d.line(x+s*sin(a),y-s*cos(a),x+e*sin(a),y-e*cos(a),color,width);
    };
    auto gauge=[&](int x,int y,double pct,string name,unsigned color){
        d.ring(x,y,46,grid,1);
        for(int i=0;i<=32;i++)polar(x,y,(-130+i*260./32)*rad,i%4?51:47,58,
            i<=pct*32&&pct>.001?color:grid,4);
        mid(x,y-5,fmt(pct*100)+"%",white,25);mid(x,y+19,name,muted,14);
    };
    auto bug=[&](double x,double y,unsigned c){
        d.line(x-9,y,x,y-10,c,2.4);d.line(x,y-10,x+9,y,c,2.4);
        d.line(x-9,y,x,y+10,c,2.4);d.line(x,y+10,x+9,y,c,2.4);
    };
    auto compass=[&](double x,double y,double radius){
        d.ring(x,y,radius,grid,2);d.ring(x,y,radius*.65,grid,1);
        d.ring(x,y,radius*.32,grid,1);
        for(int i=0;i<72;i++){
            double a=(5*i-hdg)*rad;
            polar(x,y,a,radius-(i%6?4:10),radius,i%6?grid:muted,1.5);
            if(i%9==0)mid(x+(radius-20)*sin(a),y-(radius-20)*cos(a),
                i%18?deg(i*5):string(1,"NESW"[i/18]),cyan,14);
        }
        polar(x,y,slip*rad,0,radius*.78,green,2);
        polar(x,y,aim*rad,8,radius,lilac,2);
        bug(x+.78*radius*sin(aim*rad),y-.78*radius*cos(aim*rad),lilac);
        d.line(x-9,y+9,x,y-13,white,3);d.line(x+9,y+9,x,y-13,white,3);
        d.line(x-9,y+9,x+9,y+9,white,2);
    };
    d.begin();
    d.words[0]={float(front.x),float(front.y),float(hdg),float(boostDisplay?2.3:displayGain)};
    double bank=atan2(b.attitude.rotate(Y).z,b.attitude.rotate(Z).z);
    auto attitude=[&](bool hud){
        double cx=600,cy=hud?340:163,k=hud?1270*rad:5.75;
        double edge=hud?367:179,cap=hud?203:82;
        unsigned col=hud?0x67ffd6:white;
        if(!hud){
            // Local level remains at the horizon even over airless bodies.
            for(int i=0;i<12;i++){
                d.box(307,38+10.5*i,586,11,space?0x07152e+i*0x010206:0x0c325c+i*0x02060a);
                d.box(307,164+10.3*i,586,11,home==2?0x874126-i*0x050201:0x614839-i*0x040302);
            }
            if(!space&&abs(bank)<.08){
                for(int i=0;i<80;i++){
                    double y=clamp(cy+(pitch-horizonAngle[i])*k,77.,244.);
                    d.box(469+i*3.275,y,3.35,246-y,home==2?0x904228:0x443938);
                    if(y<242)d.line(469+i*3.275,y,472.3+i*3.275,y,0xfbc68a,1.2);
                }
            }
            d.box(307,39,586,33,black,.82);
            for(double sign:{-1.,1.})d.box(sign<0?315:732,79,153,167,black,.82);
        }
        int yHead=hud?95:63;
        double dx=hud?1270*rad:6.4;
        for(int i=-10;i<=10;i++){
            double h=round(hdg/5)*5+i*5,x=cx+(h-hdg)*dx;
            if(abs(x-cx)>(hud?563:268))continue;
            int major=int(h)%10==0;
            d.line(x,yHead,x,yHead+(major?10:5),col,hud?2:1.3);
            if(major&&abs(x-cx)>34)mid(x,yHead-11,deg(h),col,hud?26:15);
        }
        if(!hud)d.box(cx-31,yHead-22,62,28,black);
        mid(cx,yHead-8,deg(hdg),gold,hud?33:24);
        d.line(cx-6,yHead+2,cx,yHead+9,gold,2);d.line(cx+6,yHead+2,cx,yHead+9,gold,2);
        auto ladder=[&](double x,double y){
            return V{cx+x*cos(bank)+y*sin(bank),cy+y*cos(bank)-x*sin(bank),0};
        };
        for(int i=-18;i<=18;i++){
            double y=(pitch-i*5)*k;
            if(abs(y)>(hud?cap:66))continue;
            for(double s:{-1.,1.}){
                double len=i==0?edge-48:i%2?42:68;
                auto segment=[&](double x,double u,double v){
                    V a=ladder(s*x,y),b2=ladder(s*u,v);
                    double bound=hud?cap:80;
                    if(max(abs(a.y-cy),abs(b2.y-cy))<=bound)
                        d.line(a.x,a.y,b2.x,b2.y,i==0?cyan:col,i==0?2.4:1.5);
                };
                if(i<0)for(int j=16;j<len;j+=13)segment(j,j+7,y);
                else for(double j=16;j<len;j+=24)segment(j,min(j+24,len),y);
                if(i!=0){
                    segment(len,len,y+(i<0?-5:5));
                    auto t=ladder(s*(len+22),y);
                    if((i%2==0||hud)&&abs(t.y-cy)<(hud?cap:72))mid(t.x,t.y,fmt(i*5),col,hud?25:15);
                }
            }
        }
        for(int side:{-1,1}){
            double x=cx+side*edge,val=side<0?speed:origin.alt;
            double stepSize=side<0?(speed<150?5:speed<1500?50:250):(space?10000:origin.alt>5000?500:50);
            if(abs(val)>10000000)stepSize=1000000;
            double spacing=hud?41:18;
            for(int j=-5;j<=5;j++){
                double n=round(val/stepSize)+j,y=cy+(val/stepSize-n)*spacing;
                if(abs(y-cy)>cap||(!hud&&y<106)||abs(y-cy)<(hud?22:14)||(side<0&&n<0))continue;
                d.line(x,y,x+side*(int(n)%2?6:13),y,col,hud?2:1.3);
                if(int(n)%2==0)txt(x+side*19,y,fmt(n*stepSize/(space&&side>0?1000:1)),col,hud?22:14,side<0?2:0);
            }
            double center=x+side*(hud?86:38);
            if(!hud)d.box(center-63,cy-15,126,30,0x051424);
            mid(center,cy,fmt(val/(space&&side>0?1000:1),space&&side>0?1:0),hud?green:cyan,hud?34:24);
            mid(center,cy-cap+(hud?-16:9),side<0?"SPD M/S":space?"ALT KM":"ALT M",hud?cyan:muted,hud?22:14);
        }
        d.line(cx-41,cy,cx-17,cy,gold,3);d.line(cx+17,cy,cx+41,cy,gold,3);
        d.line(cx-17,cy,cx,cy+9,gold,3);d.line(cx+17,cy,cx,cy+9,gold,3);
        if(speed>.5){
            double x=cx+clamp(atan2(-local.y,local.x)/rad*k,-edge+25,edge-25);
            double y=cy+clamp(-asin(clamp(local.z/speed,-1.,1.))/rad*k,-cap+9,cap-9);
            d.ring(x,y,9,green,2.4);d.line(x-23,y,x-9,y,green,2);d.line(x+9,y,x+23,y,green,2);d.line(x,y-16,x,y-9,green,2);
        }
        if(hud&&space&&siteBody!=home)bug(cx+clamp(aim*k,-310.,310.),cy-clamp(tilt*k,-180.,180.),lilac);
        if(!hud)d.box(308,252,584,39,black,.92);
        double y=hud?554:272;
        mid(cx,y,"VS "+fmt(vs,1)+" M/S    "+(space?"CIRC "+fmt(vc)+" M/S":"AGL "+lengthText(clearanceM)),hud?green:white,hud?25:18);
    };
    const string titles[]={"FLIGHT","NAV","DRIVE","ORBIT","TRANSFER","SYSTEMS","LAND","TERRAIN","CONTROL","LIGHTING","CARGO"};
    const string hudNames[]={"OFF","MIN","VDI","LAND"};
    d.words[1]={float(hudMode),0,0,0};
    auto tape=[&](int x,int y,int w,double t,unsigned color){
        d.box(x,y,w,6,grid);d.box(x,y,w*clamp(t,0.,1.),6,color);
    };
    auto trace=[&](int x,int y,int width,int height){
        double low=0,high=10;
        double duration=terrainSpan/max(1.,horizontal),delta=clamp(duration*vs,-100000.,100000.);
        for(double h:forwardHeight){low=min(low,h);high=max(high,h);}
        high=max(high,clearanceM+3.9);high+=(high-low)*.1;
        auto sy=[&](double h){return y+height*(1-clamp((h-low)/(high-low),0.,1.));};
        for(int j=0;j<=4;j++)d.line(x,y+height*j/4,x+width,y+height*j/4,grid,1);
        for(int i=0;i<48;i++){
            double a=x+i*width/48.,b1=x+(i+1)*width/48.;
            double h=forwardHeight[i],h1=forwardHeight[i+1];
            bool danger=horizontal>1 && h1>=clearanceM+delta*(i+1)/48;
            d.box(a,sy(h),b1-a+.5,y+height-sy(h),danger?0x913843:0x18536a);
            d.line(a,sy(h),b1,sy(h1),danger?red:cyan,2);
        }
        if(horizontal>1)for(int j=0;j<24;j++){
            double a=j/24.,e=a+.026;
            d.line(x+width*a,sy(clearanceM+delta*a),x+width*e,sy(clearanceM+delta*e),lilac,2);
        }
    };
    bool narrow=false;
    double leftEdge=0;
    auto sx=[&](double x){return narrow?leftEdge+x*forwardWidth/1200:x;};
    auto sw=[&](double w){return narrow?w*forwardWidth/1200:w;};
    // Compact mode reserves the two outer columns for paired values, with
    // independent 30-second plots either side of the full-size action bar.
    auto graph=[&](int x,string name,double TrendPoint::*field,unsigned color,double minSpan){
        double l=sx(x),w=sw(299),start=l+9,end=l+w-9,dx=(end-start)/60;
        d.box(l,233,w,59,0x091a2c);
        auto at=[&](size_t ago){return trend[(trendHead+trend.size()-1-ago)%trend.size()].*field;};
        double lo=at(0),hi=lo;
        for(size_t i=1;i<trendSize;i++){lo=min(lo,at(i));hi=max(hi,at(i));}
        double span=max(hi-lo,minSpan),center=(hi+lo)*.5;
        auto y=[&](size_t j){return 271.-28.*(at(j)-center)/span;};
        for(int i=0;i<=6;i++)d.box(start+dx*10*i,256,1,30,grid,.62);
        d.box(start,271,end-start,1,grid);
        for(size_t i=1;i<trendSize;i++)d.line(end-dx*i,y(i),end-dx*(i-1),y(i-1),color,1.9);
        d.ring(end,y(0),3,color,0);
        txt(start,245,name,color,narrow?12:14);
        txt(end,245,narrow?"30S":"30S   AUTO",muted,13,2);
    };
    auto strip=[&](int side,int slot,string title,string value,unsigned col){
        if(narrow){
            double w=forwardWidth/8,x=leftEdge+(side*4+slot)*w;
            d.box(x+1,184,w-2,46,slot%2?0x0a1c2f:0x0d2235);
            d.box(x+6,184,w-12,1.5,col,.85);
            mid(x+w*.5,197,title,muted,min(12.,148./title.size()));
            mid(x+w*.5,216,value,col,min(16.,150./value.size()));
            return;
        }
        int x=side?1054:0,y=38+slot*48;
        d.box(x,y,146,46,slot%2?0x0a1c2f:0x0d2235);
        d.box(x+(side?0:144),y+5,2,36,col,.65);
        int left=x+15;
        txt(left,y+12,title,muted,13);
        txt(left,y+31,value,col,min(19.,239./max(1.,double(value.size()))));
    };
    auto extra=[&](int p){
        auto a=env.atmosphere();
        double available=recoveryMargin(),net=vehicle.thrust/b.mass;
        double stop=stoppingHeight();

        if(transfer||p==4){
            double radius=bodyRadius(Body(targetBody));
            double surfaceG=surfaceGravity(Body(targetBody));
            strip(0,0,"TARGET RADIUS",lengthText(radius),cyan);
            strip(0,1,nav::gas(targetBody)?"REFERENCE G":"SURFACE G",fmt(surfaceG,2)+" M/S2",white);
            strip(0,2,"ARRIVAL CIRC",rateText(nav::circular(targetBody)),green);
            strip(0,3,"LIMB DIAMETER",fmt(2*asin(min(1.,radius/max(1.,target.length())))/rad,3)+" DEG",lilac);
            strip(1,0,"DESTINATION",names[targetBody],lilac);
            strip(1,1,"TO ORBIT",lengthText(max(0.,target.length()-nav::capture(targetBody))),cyan);
            strip(1,2,"PROGRESS",fmt(transferFraction*100,1)+" %",green);
            strip(1,3,"GUIDANCE",transfer?"ACTIVE":armed?"ARMED":"STANDBY",armed?gold:green);
            graph(0,"RANGE  M",&TrendPoint::range,lilac,100);
            graph(901,"CLOSURE  M/S",&TrendPoint::closure,green,1);
        }else{
            if(p==3 || (space && p==0)){
                strip(0,0,"LOCAL RADIUS",lengthText(r),cyan);
                strip(0,1,"ORBIT ENERGY",fmt(energy/1e6,2)+" MJ/KG",white);
                strip(0,2,"FLIGHT PATH",fmt(gamma,2)+" DEG",green);
                strip(0,3,"CIRC FRACTION",fmt(horizontal/vc*100,1)+" %",lilac);
            }else if(p==2||p==5){
                strip(0,0,"AXIAL FORCE",fmt(vehicle.spool*model.spec.rating/1000,1)+" KN",cyan);
                strip(0,1,"LIFT FORCE",fmt(liftOutput*b.mass/1000,1)+" KN",green);
                strip(0,2,"THRUST / WT",fmt(net/g,2),white);
                strip(0,3,"LIFT MARGIN",fmt(liftMax*b.attitude.rotate(Z).z-g,2)+" M/S2",gold);
            }else{
                strip(0,0,"GROUND SPEED",rateText(horizontal),cyan);
                strip(0,1,"FORWARD",rateText(local.x),white);
                strip(0,2,"LATERAL  R+",rateText(-local.y),green);
                strip(0,3,"PATH ANGLE",speed>.1?fmt(gamma,1)+" DEG":"--",lilac);
            }
            if((p==6||p==7)&&nav::gas(home)){
                strip(1,0,"ORBIT",names[home],lilac);
                strip(1,1,"LOCAL G",fmt(g,3)+" M/S2",white);
                strip(1,2,"CIRC SPEED",rateText(vc),cyan);
                strip(1,3,"ENTRY","INHIBITED",gold);
            }else if(p==6||p==7){
                strip(1,0,"BRAKE MARGIN",lengthText(clearanceM-stop),stop>clearanceM?red:green);
                strip(1,1,"UP AUTHORITY",fmt(available,2)+" M/S2",cyan);
                strip(1,2,"GROUND MSL",lengthText(origin.alt-clearanceM-3.9),white);
                strip(1,3,"LIFT LOAD",fmt(wash*100,1)+" %",gold);
            }else if((p==1||p==3||space)){
                strip(1,0,"TARGET",names[targetBody],lilac);
                strip(1,1,"RANGE",lengthText(target.length()),white);
                strip(1,2,"CLOSING",rateText(rangeRate),green);
                strip(1,3,"REL BEARING",fmt(aim,1)+" DEG",cyan);
            }else{
                double tas=(b.velocity-env.wind).length();
                strip(1,0,"TRUE AIR",a.density>1e-8?rateText(tas):"VACUUM",cyan);
                strip(1,1,"DYNAMIC PRESS",a.density>1e-8?fmt(.0005*a.density*tas*tas,2)+" KPA":"--",white);
                strip(1,2,"LOCAL G",fmt(g,2)+" M/S2",green);
                strip(1,3,"MAX T / W",fmt(acc/g,2),gold);
            }
            if(p==2||p==5){
                graph(0,"LOAD  %",&TrendPoint::load,cyan,5);
                graph(901,"LIFT  %",&TrendPoint::lift,green,5);
            }else{
                if((p==6||p==7)&&nav::gas(home))graph(0,"ALTITUDE  M",&TrendPoint::altitude,cyan,2);
                else if(p==6||p==7)graph(0,"CLEARANCE  M",&TrendPoint::clearance,cyan,2);
                else if(p==3)graph(0,"ALTITUDE  M",&TrendPoint::altitude,lilac,5);
                else graph(0,"SPEED  M/S",&TrendPoint::speed,cyan,2);
                graph(901,"VERTICAL  M/S",&TrendPoint::vertical,green,2);
            }
        }
    };
    for(int panel=0;panel<2;panel++){
        d.panel=panel;
        int p=transfer?4:pages[panel];
        bool focused=focusPanel==panel;
        narrow=layout[panel]==Layout::Forward;
        leftEdge=forwardLeft(panel);
        if(narrow){
            // A shared visual cross-check inboard. All inputs remain ahead of the seat.
            double x=panel?10:694;
            d.box(x,2,496,336,0x081726);
            d.box(x,2,496,31,0x122b41);
            txt(x+16,17,panel?"FLIGHT   /   REPEATER":"NAV   /   REPEATER",cyan,16);
            txt(x+480,17,names[home]+"   /   "+mode,green,16,2);
            if(!panel){
                compass(x+125,168,106);
                mid(x+125,303,"HDG "+deg(hdg)+" DEG",white,21);
                row(int(x+253),69,218,"TRACK",deg(track),green);
                row(int(x+253),103,218,"LAT",fmt(origin.lat,5));
                row(int(x+253),137,218,"LON",fmt(origin.lon,5));
                d.box(x+252,160,221,1,grid);

                row(int(x+253),185,218,"TARGET",names[targetBody],lilac);
                row(int(x+253),219,218,"AZ",deg(bearing)+" DEG",lilac);
                row(int(x+253),253,218,"RANGE",lengthText(target.length()));
                row(int(x+253),287,218,"CLOSE",rateText(rangeRate),green);

            }else if(transfer){
                mid(x+248,93,names[targetBody],lilac,32);
                mid(x+248,148,lengthText(target.length()),white,33);
                tape(int(x+52),198,392,transferFraction,lilac);
                mid(x+248,255,"ARRIVAL  "+fmt(transferSeconds,1)+" S",green,22);
            }else{
                gauge(int(x+100),118,vehicle.spool,"AXIAL",cyan);
                gauge(int(x+246),118,wash,"LIFT",green);
                gauge(int(x+392),118,vehicle.thrust/model.spec.rating,"TOTAL",lilac);
                for(int j=0;j<4;j++){
                    double u=x+12+(j%2)*239,v=193+(j/2)*68;
                    d.box(u,v,233,62,navy);
                    txt(u+12,v+14,j==0?"SPEED":j==1?"ALTITUDE":j==2?"VERTICAL":"CLEARANCE",muted,15);
                    txt(u+12,v+39,j==0?rateText(speed):j==1?lengthText(origin.alt):j==2?rateText(vs):lengthText(clearanceM),j==2?green:white,24);
                }
            }
        }
        d.box(sx(0),0,sw(1200),34,0x0b2539);
        d.box(sx(0),33,sw(1200),2,focused?cyan:grid);
        txt(sx(18),17,narrow?(panel?"COPILOT":"CAPTAIN"):(panel?"02  /  COPILOT":"01  /  CAPTAIN"),focused?cyan:muted,narrow?14:18);
        txt(sx(288),17,names[home],white,narrow?12:17,2);d.box(sx(295),3,sw(160),28,0x104044);
        mid(sx(375),17,mode,green,narrow?14:18);
        mid(sx(600),17,narrow?titles[p]:"R A C E T A   /   "+titles[p],white,narrow?16:18);
        txt(sx(746),17,lockBusy()?lockLabel():"LOCK SEALED",lockBusy()?gold:muted,narrow?12:16);
        mid(sx(991),17,"HUD "+hudNames[hudMode],cyan,narrow?13:16);
        mid(sx(1130),17,boostDisplay?"SUN MAX":"BRT "+fmt(displayGain*100)+"%",gold,narrow?13:16);
        d.compact=layout[panel]!=Layout::Wide;
        d.compactScale=narrow?float(forwardWidth/1200):.75f;
        d.compactLeft=narrow?float(leftEdge):150.f;
        d.box(0,38,303,254,0x0a192a);d.box(897,38,303,254,0x0a192a);
        d.box(303,38,1,254,grid);d.box(896,38,1,254,grid);
        auto label=[&](int x,string name){txt(x,55,name,cyan,17);d.box(x,70,258,1,grid);};
        auto action=[&](string name){
            d.compact=false;
            d.box(sx(312),248,sw(576),40,0x102e47);d.box(sx(312),248,sw(576),2,blue);
            mid(sx(600),268,name,cyan,narrow?14:18);
        };
        if(p==cargoPage){
            if(cargo.installed&&!cargo.detached&&!cargo.changing){
#include "cargo_panel.inl"
            }else{
                d.compact=false;
                mid(sx(440),55,cargo.detached?(cargo.installed?"SCOUT POD  /  SURFACE":"FREIGHT POD  /  SURFACE"):"CARGO MODULE",cyan,18);
                if(cargo.changing){
                    mid(sx(600),146,cargo.pickup?"AUTO PICKUP":"LOWERING SUPPORTS",cyan,24);
                    d.box(sx(100),188,sw(1000*cargo.progress),8,green);
                }else if(cargo.detached){
                    mid(sx(600),104,"RANGE "+fmt(cargo.range,1)+" M    HEIGHT "+fmt(cargo.height,1)+" M",white,21);
                    mid(sx(600),151,string(cargo.along>=0?"FWD ":"AFT ")+fmt(abs(cargo.along),1)+(cargo.side>=0?" M   PORT ":" M   STBD ")+fmt(abs(cargo.side),1)+" M",cyan,20);
                    mid(sx(600),196,string("TURN ")+(cargo.angle>=0?"LEFT ":"RIGHT ")+fmt(abs(cargo.angle),1)+" DEG",white,18);
                    if(cargo.exchangeable)
                        action(cargo.installed?"TARGET FREIGHT POD":"TARGET SCOUT POD");
                    else action("HOVER 4-24 M   /   WITHIN 12 M   /   25 DEG");
                }else{
                    mid(sx(600),144,"STANDARD CARGO   /   LOCKED",green,20);
                    action("PARK LEVEL   /   THRUST OFF");
                }
            }
            if(cargo.modular){
                if(!cargo.notice.empty()){
                    d.box(sx(0),38,sw(894),32,navy);
                    mid(sx(447),54,cargo.notice,white,narrow?14:18);
                }
                d.box(sx(900),38,sw(298),33,cargo.confirm?0x8a361a:navy);
                mid(sx(1049),54,cargo.changing?"BUSY":cargo.confirm?"CONFIRM":cargo.detached?"RECONNECT":"RELEASE POD",cyan,narrow?14:18);
            }
        }else if(p==9){
            d.compact=false;
            auto lampKey=[&](double x,double y,double width,double height,const char* text,bool on){
                d.box(sx(x+2),y,sw(width-4),height-2,on?0x165b64:navy);
                mid(sx(x+width*.5),y+height*.5,text,on?green:white,narrow?13:16);
            };
            for(int j=0;j<3;j++)lampKey(j*400,268,400,26,j==0?"INTERIOR":j==1?"EXTERIOR":"SEARCH",j==ext.tab);
            if(ext.tab==1){
                for(int j=0;j<9;j++)lampKey(j*1200./9,42,1200./9,44,Exterior::scenes[j],j==ext.scene);
                for(int j=0;j<15;j++)lampKey((j%5)*240,92+(j/5)*37,240,37,Exterior::groups[j],ext.master&&(ext.mask&(1u<<j)));
                lampKey(0,206,225,43,ext.master?"MASTER ON":"MASTER OFF",ext.master);
                d.box(sx(250),222,sw(530),10,grid);d.box(sx(250),222,sw(530*min(1.,ext.brightness)),10,cyan);
                mid(sx(500),252,string(Exterior::scenes[ext.active])+"   /   "+fmt(ext.brightness*100)+"%",cyan,14);
                lampKey(820,206,190,43,"TILT -",false);lampKey(1010,206,190,43,"TILT +",false);
                mid(sx(1010),256,"LAND "+fmt(3.8+ext.tilt,1)+" DEG",gold,13);
            }else if(ext.tab==2){
                for(int j=0;j<5;j++)lampKey(j*240,42,240,55,Exterior::aims[j],j==ext.aim);
                lampKey(0,113,285,96,ext.search?"LIGHT ON":"LIGHT OFF",ext.search&&ext.master);
                lampKey(920,113,280,96,ext.tracking?"LOCKED":"LOCK POINT",ext.tracking);
                d.box(sx(300),113,sw(600),113,0x0b293a);
                auto v=rig->cruiserLamps.search;
                double x=600-clamp(atan2(v.y,v.x)/rad,-150.,150.)*2,y=113+asin(clamp(-v.z,0.,1.))/rad/.8;
                d.line(sx(300),y,sx(900),y,cyan);d.line(sx(x),113,sx(x),226,cyan);
                mid(sx(600),246,ext.master?"TOUCH TO AIM  /  LOCK TO TRACK":"EXTERIOR MASTER OFF",gold,15);
            }else{
            const char *presets[]={"OFF","NIGHT","CRUISE","NORMAL","WORK","EMERGENCY"};
            for(int j=0;j<6;j++){
                bool active=cabin.on?j==cabin.preset+1:j==0;
                d.box(sx(200*j+3),43,sw(194),44,active?0x185d64:navy);
                mid(sx(200*j+100),65,presets[j],active?green:white,narrow?14:17);
            }
            const char *zones[]={"FLIGHT DECK","MAIN CABIN","AFT CABIN","AIRLOCK"};
            for(int j=0;j<4;j++){
                double x=300*j;
                d.box(sx(x+4),99,sw(292),125,0x0b2539);
                mid(sx(x+150),122,zones[j],cyan,16);
                mid(sx(x+150),153,fmt(100*cabin.level[j])+"%",white,21);
                d.box(sx(x+25),180,sw(250),14,grid);
                d.box(sx(x+25),180,sw(250*cabin.level[j]/1.65),14,cabin.on?gold:muted);
                mid(sx(x+150),211,j==3?lockLabel():"-                  +",muted,13);
            }
            mid(sx(125),250,cabin.on?"MASTER ON":"MASTER OFF",green,15);
            d.box(sx(285),246,sw(650),10,grid);
            d.box(sx(285),246,sw(520*cabin.gain),10,cyan);
            mid(sx(605),233,"DIMMER "+fmt(100*cabin.gain)+"%",white,13);
            mid(sx(1075),250,"SYSTEMS",cyan,15);
            }
        }else if(p==8){
            d.compact=false;
            const char* buttons[]={"HOVER","ATM","CRUISE","DOCK","INERTIAL","RATE","ATT HOLD","ALT HOLD",
                "PROGRADE","RETRO","PATH","ASCENT","ORBIT","TRANSFER","APPROACH","GEAR"};
            const char* hints[]={"X   STOP","T   BANK","V   VELOCITY","N   PRECISION","FREE COAST","DAMP RATES",
                "SHIFT 1","SHIFT 2","SHIFT 3","SHIFT 4","SHIFT 5","PG UP   CLIMB","O   CIRCULARIZE","OPEN NAV","PG DN   LAND","G   TOGGLE"};
            for(int j=0;j<16;j++){
                int x=(j%4)*300,y=43+(j/4)*52;
                bool on=mode==buttons[j]||(j==12&&(circularize||orbitQueued))||
                    (j==0&&(mode=="PARK"||mode=="VTOL"))||(j==14&&mode=="LAND");
                unsigned accent=on?green:j<4?cyan:j<11?lilac:gold;
                d.box(sx(x+4),y,sw(292),48,on?0x11514c:navy);
                d.box(sx(x+4),y,sw(5),48,accent);
                mid(sx(x+150),y+15,j==15?string("GEAR ")+gearLabel():string(buttons[j]),on?green:white,narrow?17:20);
                mid(sx(x+150),y+34,j==12&&orbitQueued?"ARMED":hints[j],accent,narrow?13:15);
            }
            d.box(sx(4),255,sw(1192),36,0x102e47);
            mid(sx(600),273,guidance,avTime<noticeUntil?gold:cyan,narrow?15:19);
        }else if(p==0||p==2){
            label(18,"01   /   PROPULSION");
            gauge(86,147,vehicle.spool,"AXIAL",cyan);gauge(216,147,wash,"LIFT",green);
            row(18,227,264,"THRUST",fmt(vehicle.thrust/1000,1)+" KN");
            row(18,263,264,"COMMAND",fmt(lever*100)+" %",cyan);
            label(917,"02   /   VECTOR");
            compass(1045,163,84);
            row(918,270,257,"BANK",fmt(atan2(b.attitude.rotate(Y).z,b.attitude.rotate(Z).z)/rad,1)+" DEG",green);
            if(p==0){
                attitude(false);
                if(d.compact)action(hover||circularize?"H    SELECT INERTIAL":"H    SELECT HOVER");
            }
            else{
                mid(600,60,"RCS "+fmt(rcsLoad*100)+"%   /   "+mode+(throttleReady?"   /   AXIS LIVE":"   /   AXIS IDLE REQ"),cyan,16);
                int j=0;
                for(auto a:{pair<string,double>{"MAIN DRIVE",vehicle.spool},{"LIFT BANK",wash},
                    {"AXIAL FREE",1-vehicle.spool},{"BOOST TIME",1-rescueTime/12}}){
                    int y=98+j*39;
                    txt(335,y,a.first,white,17);tape(477,y-3,293,a.second,j==3?gold:green);
                    txt(869,y,fmt(a.second*100,1)+"%",cyan,18,2);++j;
                }
                action("- 10%                 DRIVE                 + 10%");
            }
        }else if(p==1||p==7){
            label(18,"01   /   POSITION");
            row(18,94,261,"LAT",fmt(origin.lat,5));row(18,126,261,"LON",fmt(origin.lon,5));
            row(18,158,261,"ALT",lengthText(origin.alt),cyan);row(18,190,261,"TRACK",deg(track));
            row(18,222,261,"SPEED",fmt(speed,1)+" M/S");row(18,254,261,"VS",fmt(vs,1)+" M/S",green);
            label(917,"02   /   SURFACE");
            row(917,94,260,"CLEAR",lengthText(clearanceM),green);
            row(917,128,260,"SLOPE",fmt(siteSlope,1)+" DEG",siteSlope>8?gold:green);
            row(917,161,260,"AHEAD",lengthText(terrainSpan));
            trace(919,190,252,76);
            if(p==1){
                if(!space){
                    for(int j=-12;j<=12;j++)for(int i=-12;i<=12;i++){
                        if(i*i+j*j>144)continue;
                        double h=relief[j+12][i+12];
                        double shade=clamp(.35+abs(h)/max(120.,mapRadius*.05),.35,.9);
                        unsigned tint=h>clearanceM+5?0x963d42:h>15?0x665537:h< -15?0x165180:0x15434a;
                        d.box(596+i*7.5,138+j*7.5,7.7,7.7,tint,shade);
                    }
                    txt(326,98,"R "+lengthText(mapRadius),muted,15);
                    txt(869,216,"RELIEF",muted,15,2);
                }
                compass(600,142,96);
                txt(326,67,"HDG "+deg(hdg),cyan,20);
                txt(326,195,"TRACK",green);txt(326,220,names[targetBody],lilac);
                txt(869,69,deg(bearing)+" DEG",lilac,20,2);
                txt(869,106,"EL "+fmt(tilt,1),white,17,2);
                action("OPEN TERRAIN PROFILE");
            }else{
                txt(330,59,"TERRAIN  /  HEADING "+deg(hdg),cyan);txt(865,59,lengthText(terrainSpan),white,18,2);
                trace(329,81,538,138);action("");
                mid(sx(368),269,"NAV",cyan,15);
                mid(sx(522),269,string("SVS ")+svs.name(),green,narrow?13:15);
                mid(sx(660),269,"-",white,19);mid(sx(740),269,"+",white,19);
                mid(sx(834),269,svs.warnings?"WARN":"MUTE",gold,13);
                mid(sx(600),234,"SVS GAIN "+fmt(100*svs.gain)+"%",cyan,13);
            }
        }else if(p==3){
            label(18,"01   /   TWO-BODY ESTIMATE");
            row(18,94,265,"APOAPSIS",energy>=0?"ESCAPE":lengthText(apo),lilac);
            row(18,126,265,"PERIAPSIS",lengthText(peri),peri<0?red:green);
            row(18,158,265,"ECC",fmt(ecc,4));row(18,190,265,"PERIOD",energy>=0?"OPEN":fmt(period/60,1)+" MIN");
            row(18,223,265,"TANGENT",fmt(horizontal)+" M/S");
            row(18,254,265,"RADIAL",fmt(vs)+" M/S");
            if(orbitQueued){
                label(917,"02   /   MANAGED ASCENT");
                row(917,95,257,"TARGET",lengthText(climbTarget()),cyan);
                row(917,128,257,"CIRC",fmt(climbCircular())+" M/S");
                row(917,161,257,"Q KPA",fmt(climbQ/1000,1)+" / "+fmt(climbLimit/1000,1),climbQ>climbLimit?red:green);
                row(917,194,257,"PEAK Q",fmt(climbPeakQ/1000,1)+" KPA");
                row(917,227,257,"PITCH CMD",fmt(ascentPitch/rad,1)+" DEG");
                mid(1045,266,climbPhase,gold,16);
            }else{
            label(917,"02   /   INSERTION");
            row(917,95,257,"CIRC",fmt(vc)+" M/S",cyan);
            row(917,128,257,"ESCAPE",fmt(vc*sqrt(2.))+" M/S");
            row(917,161,257,"DELTA V",fmt(remainingDV)+" M/S",gold);
            row(917,194,257,"GRAVITY",fmt(g,3)+" M/S2");
            row(917,227,257,"HEIGHT",lengthText(origin.alt));
            mid(1045,266,peri<0?"SURFACE INTERCEPT":"CLEAR OF DATUM",peri<0?red:green,16);
            }
            double extent=max(r,energy<0?min(4*r,r0+apo):r*2);
            double scale=88/extent;
            d.ring(600,143,r0*scale,home==2?0x753b31:0x153f6a,0);
            d.ring(600,143,r0*scale,cyan,1.5);
            double anomaly=atan2(vs*horizontal*r/mu,semilatus/r-1.);
            for(int j=0;j<144;j++){
                auto pos=[&](double a){
                    double radius=semilatus/max(1e-10,1+ecc*cos(anomaly+a));
                    return V{600+radius*scale*sin(a),143-radius*scale*cos(a),radius};
                };
                V a=pos(j*pi/72),z=pos((j+1)*pi/72);
                if(max(a.z,z.z)<=extent*1.04)d.line(a.x,a.y,z.x,z.y,a.z<r0?red:lilac,2);
            }
            bug(600,143-r*scale,gold);
            txt(327,62,names[home],cyan);txt(327,217,"LOCAL PLANE",muted,15);
            action(circularize||orbitQueued||avTime<noticeUntil||assist==Assist::Ascent?guidance:
                space?"O    COMMAND CIRCULAR SPEED":"ASCEND TO 100 KM");
            if(circularize)tape(int(sx(312)),287,int(sw(576)),1-remainingDV/vc,green);
        }else if(p==4){
            if(surfaceSite){
                bool here=siteBody==home&&!transfer;
                V delta=siteOffset();
                double brg=fmod(360+atan2(delta.x,delta.y)/rad,360.);
                double v=hypot(b.velocity.x,b.velocity.y);
                double brake=v*v/(2*min(.68*acc,32.))+12*v;
                double angle=nav::leadAngle(Body(siteBody),acc);
                label(18,"DEST SITE / LOCAL SITE");
                row(18,93,264,"BODY",names[siteBody],lilac);
                row(18,128,264,"SITE",siteName().substr(0,16),green);
                row(18,163,264,"LAT",fmt(siteLat,5));
                row(18,198,264,"LON",fmt(siteLon,5));
                row(18,233,264,"HOLD",lengthText(standOff));
                label(917,"TAP / ENTRY MODE");
                mid(1046,100,entryLabel(),cyan,22);
                row(918,139,257,"ORBIT",lengthText(nav::entryAltitude(Body(siteBody))));
                row(918,175,257,"LEAD",fmt(angle/rad,2)+" DEG");
                row(918,211,257,"LAND",siteClear?"CLEAR":"UNVERIFIED",siteClear?green:gold);
                mid(600,58,string(here?"GROUND TRACK":"ENTRY PROFILE")+
                    (flyingSite?"   /   "+to_string(entryRate())+"X":expedite?"   /   AUTO TIME":"   /   1X"),cyan,18);
                d.ring(448,155,75,grid,2);d.ring(448,155,44,grid,1);
                double az=here?(brg-hdg)*rad:angle;
                d.line(448,155,448+68*sin(az),155-68*cos(az),green,2);
                bug(448+68*sin(az),155-68*cos(az),gold);
                if(here){
                    row(565,95,300,"RANGE",lengthText(delta.length()));
                    row(565,127,300,"BEARING",deg(brg)+" DEG");
                    row(565,159,300,"BRAKE",lengthText(brake));
                    row(565,191,300,"AGL",lengthText(clearanceM));
                    row(565,223,300,"CROSS",rateText(delta.unit().cross(b.velocity).z));
                    row(18,267,264,"DIVERT","PILOT ONLY",cyan);
                    row(918,248,257,"SINK CMD",flyingSite?rateText(commandedSink):"--");
                    row(918,278,257,"SPD CMD",flyingSite?rateText(commandedGround):"--");
                }else{
                    row(565,95,300,"RANGE",lengthText(target.length()));
                    row(565,127,300,"CAPTURE",rateText(nav::entrySpeed(Body(siteBody))));
                    row(565,159,300,"INCLINATION",fmt(abs(siteLat),2)+" DEG");
                    row(565,191,300,"LIFT MARGIN",fmt(liftMax-surfaceGravity(Body(siteBody)),2));
                    row(565,223,300,"INSERT",transfer?fmt(transferSeconds,1)+" S":"36 S");
                    auto future=nav::System(Astronomy_AddDays(Astronomy_MakeTime(2026,6,21,0,0,0),
                        origin.hour/24+(avTime-acceleratedSeconds+(transfer?transferSeconds:36))/86400));
                    auto normal=future.axes[siteBody].horizon(siteLon,siteLat).y;
                    row(918,248,257,"SITE SUN",fmt(asin(clamp(-normal.dot(future.center[siteBody].unit()),-1.,1.))/rad,1)+" DEG");
                    row(918,278,257,"DEORBIT",siteMode?"AUTO":"MANUAL");
                }
                action(transfer?"GUIDED TRANSFER":flyingSite?"CANCEL APPROACH":avTime<noticeUntil?notice:
                    armedBody==siteBody&&avTime<armedUntil?"CONFIRM":here?"ARM LOCAL APPROACH":"ARM SITE TRANSFER");
            }else{
            label(18,"SITE   /   LOCAL SITE");
            row(18,95,264,"BODY",names[targetBody],lilac);
            row(18,128,264,"RANGE",lengthText(target.length()));
            row(18,161,264,"AZIMUTH",deg(bearing)+" DEG");
            row(18,194,264,"ELEV",fmt(tilt,1)+" DEG");
            row(18,227,264,"TURN",fmt(aim,1)+" DEG",gold);
            row(18,260,264,"CLOSURE",rateText(rangeRate),rangeRate>=0?green:gold);
            label(917,"ENTRY   /   "+string(entryLabel()));
            mid(1046,105,transfer?(transferSeconds>31?"ALIGNING":"IN TRANSIT"):space?"READY":"BELOW 100 KM",space?green:gold,21);
            tape(918,134,256,transferFraction,lilac);
            row(918,168,257,"REMAIN",transfer?fmt(transferSeconds,1)+" S":"--");
            row(918,203,257,"ARRIVAL",lengthText(nav::capture(targetBody)-bodyRadius(Body(targetBody))));
            mid(1046,245,transfer?"GUIDED ROUTE":"CTRL + ENTER",cyan);
            int parent=nav::primary(targetBody);
            bool family=false;
            for(int i=0;i<worldCount;i++)family|=i!=parent&&nav::primary(i)==parent;
            bool local=mapMode==0&&family;
            V center=local?sys.center[parent]:V{};
            V pole=local?sys.axes[parent].z:V{0,-.39778,.91748};
            V east=local?Z.cross(pole).unit():X,north=pole.cross(east);
            auto visible=[&](int i){return local?nav::primary(i)==parent&&i!=parent:nav::primary(i)==i;};
            double scale=1;
            for(int i=0;i<worldCount;i++)if(visible(i))scale=max(scale,(sys.center[i]-center).length());
            mid(600,54,mapMode==2?"INTERCEPT   /   ESTIMATE":local?names[parent]+"  /  MOONS":"SOLAR SYSTEM  /  LOG SCALE",muted,15);
            d.ring(462,155,6,gold,0);
            auto point=[&](int i){
                V a=sys.center[i]-center;
                double radius=80*log1p(100*a.length()/scale)/log(101.);
                auto dir=a.unit();
                return V{462+radius*dir.dot(east),155-radius*dir.dot(north),radius};
            };
            int mark=local?targetBody:parent;
            for(int i=0;i<worldCount;i++)if(visible(i))d.ring(462,155,point(i).z,grid,1);
            V goal=point(mark);
            if(!local||nav::primary(home)==parent){
                V start=point(local?home:nav::primary(home));
                d.line(start.x,start.y,goal.x,goal.y,lilac,1.5);
                d.ring(start.x,start.y,5,cyan,1);
            }
            for(int i=0;i<worldCount;i++)if(visible(i)){
                V a=point(i);d.ring(a.x,a.y,3,i==mark?green:white,0);
            }
            d.ring(goal.x,goal.y,8,green,1);
            double brake=pow(max(0.,rangeRate),2)/(2*max(.01,acc));
            V ray=(sys.center[targetBody]-sys.center[home]).unit();
            bool lit=transfer?dayCapture:ray.dot(sys.center[targetBody].unit())>=0;
            if(mapMode==2){
                auto future=nav::System(Astronomy_AddDays(Astronomy_MakeTime(2026,6,21,0,0,0),
                    origin.hour/24+(avTime-acceleratedSeconds+(transfer?transferSeconds:36))/86400));
                int from=transfer&&departureBody>=0?departureBody:home;
                V inbound=(future.center[targetBody]-future.center[from]).unit();
                V pole=future.axes[targetBody].z;
                V initial=sys.axes[home].horizon(origin.lon,origin.lat).y;
                V normal=initial.cross(inbound).unit();
                double inc=transfer?arrivalInclination:acos(clamp(normal.dot(pole),-1.,1.))/rad;
                V fixed=future.axes[targetBody].local(inbound*-1);
                double lat=asin(clamp(fixed.z,-1.,1.))/rad,lon=atan2(fixed.y,fixed.x)/rad;
                double distance=max(0.,target.length()-nav::capture(targetBody));
                double seconds=2*sqrt(distance/max(.01,acc));
                double orbitG=nav::circular(targetBody)*nav::circular(targetBody)/nav::capture(targetBody);
                row(575,89,300,"LAT / LON",fmt(lat,1)+" / "+fmt(lon,1),cyan);
                row(575,120,300,"INCLINATION",fmt(inc,1)+" DEG",white);
                row(575,151,300,"ORBIT G",fmt(orbitG,3)+" M/S2",green);
                row(575,182,300,"IDEAL BURN",fmt(seconds/3600,2)+" H",gold);
                row(575,213,300,"GUIDED ETA",fmt(transfer?transferSeconds:36,1)+" S",green);
            }else{
            string air=nav::gas(targetBody)?"ORBIT ONLY":Body(targetBody)==Body::Venus?"DENSE CO2":
                Body(targetBody)==Body::Titan?"N2 / CH4":Body(targetBody)==Body::Mars?"THIN CO2":
                Body(targetBody)==Body::Earth?"N2 / O2":"AIRLESS";
            row(575,89,300,"PRIMARY",names[parent],cyan);
            row(575,120,300,"ENTRY",air,gold);
            row(575,151,300,"CAPTURE",lit?"DAY":"NIGHT",white);
            row(575,182,300,"MAX ACC",fmt(acc,1)+" M/S2",white);
            auto profile=nav::giantColumn(Body(targetBody));
            if(profile.scale>0){
                double radius=bodyRadius(Body(targetBody));
                double GM=surfaceGravity(Body(targetBody))*radius*radius;
                double floorQ=profile.crossing(radius,GM,-GM/(2*nav::capture(targetBody)),maxQPa);
                row(575,213,300,"Q ALT EST",lengthText(floorQ),gold);
            }else row(575,213,300,"BRAKE EST",lengthText(brake),green);
            }
            if(transfer)action(string(routeBends?"DIVERSION   /   ":"GUIDED TRANSFER   /   ")+names[targetBody]);
            else if(avTime<noticeUntil&&notice.starts_with("TRANSFER"))action(notice);
            else{
                action("");
                mid(sx(380),269,"SYSTEM",cyan,narrow?14:17);
                mid(sx(528),269,"NEXT",cyan,narrow?14:17);
                d.line(sx(455),251,sx(455),285,grid,2);
                d.line(sx(600),251,sx(600),285,grid,2);
                mid(sx(741),269,!space?"LOCKED < 100 KM":armed?"CONFIRM "+names[targetBody]:"ARM "+names[targetBody],armed?gold:cyan,narrow?14:17);
            }
            }
        }else if(p==5){
            label(18,"01   /   VEHICLE");
            row(18,94,265,"MASS",fmt(b.mass)+" KG");row(18,126,265,"RATING",fmt(model.spec.rating/1000,1)+" KN");
            row(18,158,265,"MODE",mode,green);row(18,190,265,"THRUST",fmt(vehicle.thrust*.001,1)+" KN");
            row(18,222,265,"GEAR",gearLabel());row(18,254,265,"LIGHTING >",cabin.name(),cyan);
            label(917,"02   /   ENVIRONMENT");
            auto air=env.atmosphere();
            row(917,94,257,"PRESSURE",fmt(air.pressure/1000,2)+" KPA");
            row(917,126,257,"DENSITY",fmt(air.density,4));
            row(917,158,257,"TEMP",air.density>1e-8?fmt(air.temperature,1)+" K":"--");
            row(917,190,257,"GRAVITY",fmt(g,3)+" M/S2");
            row(917,224,257,"LOCK",lockLabel(),lockBusy()?gold:green);
            tape(919,253,251,chamber/rig->cruiserMotion.cabin,gold);
            row(330,62,535,"CABIN",fmt(cabinKpa,1)+" KPA",cyan);
            row(330,94,535,"DIFFERENTIAL",fmt(cabinKpa-outsidePressure(),1)+" KPA",throughAccess()?green:white);
            row(330,126,535,"RATE",fmt(cabinRate,2)+" KPA/S",white);
            mid(600,155,throughAccess()?"THROUGH ACCESS":lockLabel(),throughAccess()?green:gold,15);
            for(int j=0;j<3;j++){
                int x=310+j*193;
                bool active=int(pressureMode)==j;
                d.box(x,174,190,54,active?0x185d64:navy);
                mid(x+95,201,j==0?"AUTO":j==1?"SEALED":"EQUALIZE",active?green:white,16);
            }
            action("L    CYCLE AIRLOCK");
        }else if(nav::gas(home)){
#include "giant_panel.inl"
        }else if(p==6&&survey.open){
#include "landing_panel.inl"
        }else{
            label(18,"01   /   DESCENT");
            row(18,94,265,"CLEAR",lengthText(clearanceM),cyan);row(18,126,265,"VS",fmt(vs,1)+" M/S",vs< -3?gold:green);
            row(18,158,265,"DRIFT",fmt(horizontal,1)+" M/S");
            row(18,190,265,"SLOPE",fmt(siteSlope,1)+" DEG",siteSlope>8?red:green);
            row(18,222,265,"STOP DIST",lengthText(stoppingHeight()));
            row(18,254,265,"CONTACT",vs<-.1?fmt(clearanceM/(-vs),1)+" S":"--");
            label(917,"02   /   DRIFT  M/S");
            d.ring(1045,157,70,grid);d.ring(1045,157,35,grid);
            d.line(968,157,1122,157,muted);d.line(1045,80,1045,234,muted);
            double k=67/max(5.,horizontal);
            bug(1045-local.y*k,157-local.x*k,gold);
            mid(1045,262,"FWD "+fmt(local.x,1)+"   R "+fmt(-local.y,1),cyan);
            for(int j=0;j<17;j++)for(int i=0;i<25;i++){
                double h=deckGrid[j][i];
                unsigned c=h>clearanceM+.2?0x943248:h>1?0x99672f:h<-1?0x114375:0x116051;
                d.box(450+i*12,41+j*12,11,11,c);
            }
            d.line(600,48,600,239,white);d.line(524,180,676,180,white);
            for(int x:{558,642})d.ring(x,180,6,gold,3);
            d.ring(600,57,6,gold,3);
            txt(321,70,"48 X 32 M",cyan);txt(321,98,"NOSE UP",muted);
            txt(764,76,"HIGH",gold);txt(764,106,"LEVEL",green);txt(764,136,"LOW",cyan);
            action("");
            mid(sx(455),268,recovering?"PULL UP":"BRAKE / HOLD",recovering?red:cyan,narrow?14:17);
            mid(sx(744),268,"SURVEY LZ",green,narrow?14:17);
            d.line(sx(600),250,sx(600),287,grid,2);
        }
        d.compact=false;
        if(p<8&&layout[panel]!=Layout::Wide&&!(p==4&&surfaceSite)&&!(p==6&&survey.open))extra(p);
        for(int j=0;j<(cargo.hasPage()?9:8);j++){
            double width=tabWidth(),x=j*width;
            int page=j==8?cargoPage:j;
            bool on=p==page;
            d.box(sx(x)+1,296,sw(width)-2,44,on?0x144876:navy);
            d.box(sx(x)+1,296,sw(width)-2,on?3:1,on?cyan:grid);
            mid(sx(x+width*.5),318,j==8?titles[page]:to_string(j+1)+" "+titles[page],
                on?white:muted,narrow?(cargo.hasPage()?13:14):17);
        }
    }
    d.panel=2;
    d.box(0,0,732,42,navy);txt(38,22,"NAV   /   "+names[home],cyan,20);
    txt(688,22,mode,green,18,2);
    compass(166,183,121);
    row(325,78,365,"HEADING",deg(hdg)+" DEG",cyan);row(325,113,365,"GROUND TRACK",deg(track)+" DEG",green);
    row(325,148,365,"LATITUDE",fmt(origin.lat,5));row(325,183,365,"LONGITUDE",fmt(origin.lon,5));
    row(325,218,365,"HEIGHT",lengthText(origin.alt));row(325,253,365,"VELOCITY",fmt(speed,1)+" M/S");
    row(325,288,365,names[targetBody],lengthText(target.length()),lilac);
    d.panel=3;
    mid(119,18,"AIRLOCK  /  KPA",cyan,18);
    row(14,46,210,"CABIN",fmt(cabinKpa,1),green);
    row(14,69,210,"LOCK",fmt(chamber,1),white);
    row(14,92,210,"OUTSIDE",fmt(outsidePressure(),1),lilac);
    if(cycling)d.box(4,104,230,24,0xe3760b,.28+.2*sin(cycleTime*6));
    mid(119,116,lockLabel(),cycling?white:gold,16);
    for(int j=0;j<3;j++){
        d.box(10,133+j*62,218,57,navy);
        double fraction=j==0?inner:j==1?chamber/rig->cruiserMotion.cabin:(rear+extension)*.5;
        tape(15,181+j*62,208,fraction,j==1?green:cyan);
        mid(119,156+j*62,j==0?(innerWanted?"B   CLOSE INNER":"B   OPEN INNER"):
            j==1?(cycling?"EQUALIZING":"P   EQUALIZE"):(outerWanted?"C   CLOSE OUTER":"C   OPEN OUTER"),white,16);
    }
    if(pointer.panel>=0){
        d.panel=pointer.panel;
        d.ring(pointer.x,pointer.y,9,gold,2);d.ring(pointer.x,pointer.y,2,white,0);
    }
    if(hudVisible&&!walking&&rig->view<2&&hudMode){
        d.panel=4;
        if(!nav::gas(home))terrainHud(d,world,offset);
        if(d.words[1].y>0){
            mid(127,242,string("SVS ")+svs.name()+(svs.warnings?"":"  MUTE"),cyan,21);
            if(svs.level)mid(600,268,svs.level==3?"PULL UP":svs.level==2?"TERRAIN   "+fmt(svs.conflict,1)+" S":"LOW CLEARANCE",svs.level>=2?red:gold,25);
        }
        if(transfer){
            mid(600,160,"GUIDED TRANSFER",cyan,32);
            mid(600,212,names[targetBody]+"  /  "+lengthText(target.length()),lilac,30);
            tape(395,267,410,transferFraction,lilac);
            mid(600,319,"ARRIVAL  "+fmt(transferSeconds,1)+" S",green,28);
            bug(600+clamp(aim*22.,-365.,365.),340-clamp(tilt*22.,-170.,170.),lilac);
        }else if(hudMode>1)attitude(true);
        else{
            mid(600,98,deg(hdg)+" DEG     "+fmt(speed)+" M/S     "+lengthText(origin.alt),green,26);
            d.ring(600,340,7,cyan,2);
        }
        if(!transfer&&orbitQueued){
            mid(600,130,"TAN "+fmt(horizontal)+" / "+fmt(climbCircular())+" M/S   VS "+fmt(vs)+" M/S",cyan,20);
            mid(600,165,"PITCH CMD "+fmt(ascentPitch/rad)+" DEG   Q "+fmt(climbQ/1000,1)+" / "+fmt(climbLimit/1000,1)+" KPA",climbQ>climbLimit?red:gold,20);
        }else if(!transfer&&siteBody==home&&assist!=Assist::Ascent){
            V offset=siteOffset();
            double az=remainder(atan2(offset.x,offset.y)/rad-hdg,360.);
            double angle=offset.length()/r;
            double siteRadius=r0+world.ground(siteLon,siteLat);
            double el=atan2(siteRadius*cos(angle)-r,siteRadius*sin(angle))/rad-pitch;
            if(offset.length()<1)az=0;
            double x=600+clamp(az*22.,-390.,390.),y=340-clamp(el*22.,-180.,180.);
            bug(x,y,gold);
            if(clearanceM>0&&clearanceM<5000&&vs<-.5){
                V impact=offset-V{b.velocity.x,b.velocity.y,0}*predictedContact();
                mid(600,597,"BALLISTIC MISS "+lengthText(impact.length()),gold,19);
            }
            for(int j=1;j<=3;j++)d.ring(600+(x-600)*j/4,340+(y-340)*j/4,38-8*j,cyan,1);
            mid(600,130,siteName()+"  "+lengthText(offset.length())+"  "+entryLabel()+
                (flyingSite?"  "+to_string(entryRate())+"X":""),gold,24);
            mid(600,165,"AGL "+lengthText(clearanceM)+"  BRAKE "+lengthText(horizontal*horizontal/(2*min(.68*acc,32.))+12*horizontal),cyan,20);
        }
        if(!transfer&&hudMode==3){
            d.ring(600,340,107,green,2);
            double s=103/max(5.,horizontal);
            bug(600-local.y*s,340-local.x*s,gold);
            mid(600,512,"DRIFT "+fmt(horizontal,1)+" M/S",gold,24);
        }
        if(!transfer&&hudMode>1){
            bool feedback=recovering||fastTransition()||avTime<noticeUntil||circularize||orbitQueued||assist!=Assist::Normal;
            mid(600,43,feedback?guidance:space?mode+"   /   "+names[targetBody]+"   "+lengthText(target.length()):guidance,
                recovering?red:avTime<noticeUntil?gold:feedback?green:space?lilac:cyan,24);
        }
        auto pack=[](V v,float k=0){return XMFLOAT4(float(v.x),float(v.z),float(v.y),k);};
        d.words[2]=pack(front);
        d.words[3]=pack(b.attitude.rotate(Y)*(-1));
        d.words[4]=pack(b.attitude.rotate(Z));
        for(int i=-3;i<=3;i++){
            double a=i*.5;
            V center=b.attitude.rotate(rig->seat+V{cos(a),sin(a),0}*1.14)-offset;
            V right=b.attitude.rotate({sin(a),-cos(a),0});
            gpu.parts.push_back({pack(center,6),pack(right*(1.14*tan(.25))),pack(b.attitude.rotate(Z)*.42),{0,0,0,1},{1,1,1,1}});
        }
    }
    // Low-intensity panel spill reaches the physical console and cabin.
    if(offset.length()<22)for(double side:{-1.,1.}){
        if(gpu.lights.size()>=GPU::maxLights)break;
        V at=b.attitude.rotate({16.37,side*.72,-.09})-offset;
        float k=float(boostDisplay?1.8:displayGain);
        gpu.lights.push_back({{float(at.x),float(at.z),float(at.y),1.26f},
            {0,0,0,-1},{.003f*k,.016f*k,.030f*k,0}});
    }
    d.finish();
    gpu.bridgeScreen=d.words;
    auto packCab=[](V v,float w){return XMFLOAT4(float(v.x),float(v.z),float(v.y),w);};
    auto &cfg=rig->cruiserMotion;
    float airDepth=origin.planet==Body::Earth?10500.f:origin.planet==Body::Mars?11000.f:
        origin.planet==Body::Titan?36000.f:origin.planet==Body::Venus?16000.f:0.f;
    gpu.cabin[0]=packCab(offset*(-1),1);
    gpu.cabin[1]=packCab(front,float(r0));
    gpu.cabin[2]=packCab(b.attitude.rotate(Y),airDepth);
    gpu.cabin[3]=packCab(b.attitude.rotate(Z),1);
    auto level=[&](int j){return float(cabin.actual[j]*cfg.lightScale);};
    gpu.cabin[4]={level(0),level(1),level(2),level(3)};
    V tint=cabin.preset==4?V{1,.035,.008}:cabin.preset==0?V{1,.38,.11}:cfg.lightColor;
    V lockTint=cycling?V{1,.42,.06}:(rear>0||(!equal(cabinKpa)&&equal(outsidePressure())))?V{.52,.76,1}:tint;
    gpu.cabin[5]={float(tint.x),float(tint.y),float(tint.z),float(rig->cruiserLamps.gain[SL::Hull])};
    gpu.cabin[6]={float(lockTint.x),float(lockTint.y),float(lockTint.z),float(cycling?.65+.35*sin(cycleTime*6):0)};
}
