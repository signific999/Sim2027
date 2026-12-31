// Body-fixed surface targets. Keep the global navigation target independent
// so the pilot can plan another transfer while inspecting the landing site.
int siteBody=-1,siteIndex=-1,siteMode=0,activeEntry=0;
double siteLon=0,siteLat=0,standOff=150,scanAt=0;
bool flyingSite=false,siteClear=false,diverted=false;
double commandedSink=0,commandedGround=0,landingShift=0;
double predictedContact()const{
    double vz=vehicle.body.velocity.z;
    return (vz+sqrt(vz*vz+2*environment().gravity*max(0.,clearanceM)))/max(.0001,environment().gravity);
}
const char* entryLabel()const{
    static constexpr const char* labels[]={"GUIDANCE","DEORBIT","APPROACH","AUTOLAND"};
    return labels[siteMode];
}
struct SiteMark { Body body; double lat,lon; string name; };
vector<SiteMark> marks;
#include "landmarks.inl"
void chooseSite(bool local){
    if(transfer||flyingSite)return;
    disarm();noticeUntil=-1;pages[focusPanel]=4;
    int body=local?int(origin.planet):targetBody;
    if(nav::gas(body)){announce("ORBIT ONLY");return;}
    if(siteBody!=body||siteIndex<0)siteIndex=-1;
    marks.clear();
    for(auto &p:places)if(int(p.body)==body&&!orbitEntry(p)&&abs(p.lat)<=90)
        marks.push_back({p.body,p.lat,p.lon,p.id});
    appendLandmarks(Body(body));
    ifstream custom("RacetaSites.txt");
    string name,world;double lat,lon;
    while(custom>>world>>lat>>lon>>name)if(world==bodyNames[body]&&abs(lat)<=90&&abs(lon)<=180)
        marks.push_back({Body(body),lat,lon,name});
    if(marks.empty()){announce("NO SURFACE LOCATIONS");return;}
    siteIndex++;
    if(siteIndex>=int(marks.size())){siteIndex=siteBody=-1;return;}
    auto &m=marks[siteIndex];siteBody=body;siteLat=m.lat;siteLon=m.lon;
    for(char &c:m.name)if(c>='a'&&c<='z')c-=32;
    siteClear=diverted=false;
}
V siteOffset()const{
    double a=origin.lat*rad,b=siteLat*rad,h=(siteLon-origin.lon)*rad;
    V v{cos(b)*sin(h),cos(a)*sin(b)-sin(a)*cos(b)*cos(h),0};
    double angle=atan2(v.length(),sin(a)*sin(b)+cos(a)*cos(b)*cos(h));
    return (v.length()<1e-12?X:v.unit())*(angle*(bodyRadius(origin.planet)+origin.alt));
}
void arriveSite(){
    if(siteBody!=int(origin.planet)||nav::gas(siteBody))return;
    pages[focusPanel]=4;
    if(siteIndex==-3&&siteMode==3){announce("RECON ONLY / RESCAN LOWER");return;}
    if(!siteMode){announce("SITE GUIDANCE / MANUAL");return;}
    if(clearanceM<30&&siteOffset().length()>2){
        announce("CLIMB ABOVE 30 M BEFORE APPROACH");return;
    }
    double g=surfaceGravity(origin.planet);
    if(lockBusy()||g>=liftMax-.2||model.spec.rating/vehicle.body.mass<=g||
        (vehicle.body.velocity.z<-.8&&stoppingHeight()+2>clearanceM)){
        announce("ENTRY REFUSED / CHECK MARGIN");return;
    }
    setAssist();clearAxes();commandedSink=commandedGround=0;activeEntry=siteMode;flyingSite=true;
    scanAt=0;siteClear=false;diverted=false;landingShift=0;
}
bool siteTraffic=false;
bool expedite=true;
double acceleratedSeconds=0;
int entryRate()const{
    if(!expedite||!flyingSite||activeEntry<2||recovering)return 1;
    return clearanceM>12000?24:clearanceM>3000?8:clearanceM>800?4:1;
}
// Run the ordinary fixed-step solver. Stop accelerating as soon as the
// pilot takes over, a warning occurs or the lower altitude band is reached.
double advanceEntry(World &w,double dt){
    double extra=0;
    for(int i=1;i<entryRate();i++){
        advance(dt,w);
        extra+=dt;
    }
    acceleratedSeconds+=extra;
    return extra;
}
#include "landing_survey.inl"
bool inspectPad(World &w,double lon,double lat){
    return !siteTraffic&&probePad(w,lon,lat,2).state==PadReport::Level;
}
V siteControl(World &w,V horizontal,double g,double limit,double &vertical){
    vertical=0;
    if(lockBusy()||siteBody!=int(origin.planet)||walking){
        setAssist();announce("ENTRY CANCELLED");return {};
    }
    V delta=siteOffset();double distance=delta.length(),speed=horizontal.length();
    double cap=min(.68*limit,32.);
    // Turn the ship before asking the main engines for a braking burn.
    double desired=min(900.,sqrt(2*cap*.78*distance));
    if(distance<300)desired=min(desired,sqrt(1.35*distance));
    desired=min(desired,distance*.35);
    if(speed>900&&horizontal.dot(delta.unit())>speed*.98)
        desired=min(speed,sqrt(2*cap*.78*max(0.,distance-12*speed)));
    bool glide=origin.planet==Body::Titan&&activeEntry>=2;
    if(glide&&distance>300){
        double seconds=max(1.,(clearanceM-standOff)/max(25.,-vehicle.body.velocity.z));
        desired=min(desired,1.28*distance/seconds);
    }
    commandedGround=desired;
    V error=delta.unit()*desired-horizontal;
    V h=error.unit()*min(error.length()*.85,speed<6&&distance<300?.85:cap);
    if(activeEntry==1&&speed<70){
        setAssist();announce("DEORBIT COMPLETE / HOVER BRAKE");return {};
    }
    if(activeEntry==3&&distance<120&&clearanceM<300&&avTime>=scanAt){
        scanAt=avTime+.5;
        siteClear=inspectPad(w,siteLon,siteLat);
        // A rejected landing retains the exact operator-selected coordinate.
        // No automatic diversion. Hold for a new site or manual control.
    }
    if(siteTraffic)siteClear=false;
    double floor=standOff;
    if(distance<1000&&distance>2&&clearanceM<600){
        // Check intermediate ground on the lateral leg to the pad.
        double here=w.ground(origin.lon,origin.lat);
        for(int i=1;i<=8;i++){
            Camera probe=origin;
            probe.translate(delta.x*i/8,delta.y*i/8);
            floor=max(floor,w.ground(probe.lon,probe.lat)-here+35);
        }
    }
    if(activeEntry==3&&siteClear&&distance<1&&speed<.45){
        gearDown=true;floor=gearReady()?0:40;
    }
    if((distance>150&&siteIndex!=-2)||speed>25)floor=max(floor,min(25000.,distance*.5+300));
    if(clearanceM<floor&&distance>150)
        vertical=min(35.,(floor-clearanceM)*.45);
    if(glide||(distance<5000&&speed<150)){
        double margin=max(.1,liftMax-g-.15);
        double drop=clearanceM-floor;
        double sink=min({sqrt(1.05*margin*max(0.,drop)),.36*max(0.,drop)+.10,
                         12.+max(0.,drop-80)*.025,1200.});
        if(origin.planet==Body::Venus)sink=min(sink,200.);
        if(glide)sink=min(sink,clamp(75.+(clearanceM-25000.)*.003,75.,760.));
        vertical=drop<0?min(20.,-drop*.45):-sink;
        if(floor==0&&drop<=.001&&speed<.25){
            setAssist();announce("TOUCHDOWN / PARK");return {};
        }
        if(floor>0&&!(activeEntry==3&&siteClear)&&distance<1&&speed<.3&&abs(drop)<.4&&abs(vehicle.body.velocity.z)<.3){
            setAssist();announce(activeEntry==3?"HOLD / LANDING SITE UNSAFE":"APPROACH COMPLETE");return {};
        }
    }
    commandedSink=vertical;
    return h;
}
