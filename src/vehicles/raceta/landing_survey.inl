// Local terrain survey. Each cell is a fixed body coordinate, never a moving
// offset from the ship. The pilot explicitly designates a cell before guidance.
struct PadReport {
    double lon=0,lat=0,span=0,slope=0;
    enum State {Unknown,Level,Uneven,Excluded,Out,Masked,Recon} state=Unknown;
    double range=0,spot=0;
    bool eligible()const{return state==Level||state==Recon;}
};
struct PadSurvey {
    static constexpr int cols=11,rows=9,count=cols*rows;
    bool open=false,started=false,wide=false;
    double altitude=0,speed=0;
    int body=-1,done=0,selected=-1,pitchM=32;
    double lon=0,lat=0,start=0;
    array<PadReport,count> cells{};
} survey;
string siteName()const{
    return siteIndex==-3?"RECON LZ":siteIndex==-2?"PILOT LZ":siteIndex>=0&&siteIndex<int(marks.size())?marks[siteIndex].name:"SITE";
}
PadReport probePad(World &w,double lon,double lat,int spacing,int extent=16){
    PadReport report{lon,lat};
    report.state=PadReport::Excluded;
    Camera at=origin;at.lon=lon;at.lat=lat;at.alt=0;
    double lo=1e12,hi=-1e12,sx=0,sy=0,norm=0;
    for(int y=-extent;y<=extent;y+=spacing)for(int x=-extent;x<=extent;x+=spacing){
        Camera p=at;p.translate(x,y);
        double z=w.ground(p.lon,p.lat);
        if(!std::isfinite(z)||!w.traversable(p.lon,p.lat)||
           (origin.planet==Body::Earth&&(z<=.1||w.water(p.lon,p.lat).wet())))return report;
        p.alt=z+1;
        if(lunar::blocked(p)||meridian::solid(p))return report;
        lo=min(lo,z);hi=max(hi,z);
        sx+=x*z;sy+=y*z;norm+=x*x;
    }
    report.span=hi-lo;
    report.slope=atan(hypot(sx,sy)/norm)/rad;
    report.state=report.span<.75&&report.slope<=1.25?PadReport::Level:PadReport::Uneven;
    return report;
}
// Effective mapping radar. These are instrument assumptions, independent
// of the renderer. Arc length is measured on the body reference sphere.
static constexpr double radarReach=25000.,beamWidth=.001;
struct RadarRay {
    double range=0,spot=0;
    PadReport::State state=PadReport::Unknown;
};
template<class Height> RadarRay traceSurvey(double radius,double altitude,double east,double north,Height height)const{
    double arc=hypot(east,north),theta=arc/radius;
    if(arc>radarReach*1.01)return {0,0,PadReport::Out};
    double target=height(1.);
    if(!std::isfinite(target))return {0,0,PadReport::Excluded};
    double top=radius+altitude,bottom=radius+target;
    double along=bottom*sin(theta),down=top-bottom*cos(theta);
    double range=hypot(along,down);
    if(range>radarReach||down<range*.258819)return {range,0,PadReport::Out};
    double incidence=(top*cos(theta)-bottom)/max(range,.01);
    if(incidence<=0)return {range,0,PadReport::Masked};
    // Radius along the straight beam at each intermediate central angle.
    // Sample the final slope more closely, where masking is most likely.
    int count=clamp(int(ceil(arc/5)),1,96);
    for(int j=1;j<count;j++){
        double u=double(j)/count,f=u*(2-u);
        double ray=top*bottom*sin(theta)/(top*sin(f*theta)+bottom*sin((1-f)*theta))-radius;
        double z=height(f);
        if(!std::isfinite(z)||z>=ray)return {range,0,PadReport::Masked};
    }
    return {range,max(2.,range*beamWidth/incidence),PadReport::Unknown};
}
PadReport radarCell(World &w,int k){
    double x=survey.pitchM*(k%11-5),y=survey.pitchM*(4-k/11);
    Camera c=origin;c.lon=survey.lon;c.lat=survey.lat;c.alt=0;
    auto point=[&](double e,double n){Camera p=c;p.translate(e,n);return p;};
    auto ray=[&](double e,double n){
        return traceSurvey(bodyRadius(c.planet),survey.altitude,e,n,[&](double f){
            auto p=point(e*f,n*f);return w.ground(p.lon,p.lat);
        });
    };
    auto p=point(x,y);
    auto center=ray(x,y);
    PadReport result{p.lon,p.lat};
    result.range=center.range;result.spot=center.spot;
    if(center.state!=PadReport::Unknown){result.state=center.state;return result;}
    // At long range measure broad slope only. Never label a coarse
    // measurement as a verified landing footprint.
    int stepM=max(4,int(ceil(center.spot)));
    int half=4*stepM;
    for(int dy:{-half,0,half})for(int dx:{-half,0,half}){
        if(!dx&&!dy)continue;
        auto edge=ray(x+dx,y+dy);
        if(edge.state!=PadReport::Unknown){result.state=edge.state;return result;}
        result.spot=max(result.spot,edge.spot);
    }
    bool coarse=result.spot>2. || survey.speed>20;
    auto pad=probePad(w,p.lon,p.lat,stepM,half);
    if(coarse){
        if(pad.state!=PadReport::Excluded)
            pad.state=pad.slope<=2.5&&pad.span<half*.14?PadReport::Recon:PadReport::Uneven;
    }else if(pad.state==PadReport::Level)pad=probePad(w,p.lon,p.lat,2);
    pad.range=center.range;pad.spot=result.spot;
    return pad;
}
void startSurvey(bool wide=false){
    if(transfer||walking||flyingSite||nav::gas(int(origin.planet))||lockBusy()){
        announce("SURVEY UNAVAILABLE");return;
    }
    disarm();pages[focusPanel]=6;
    survey={};survey.open=true;survey.wide=wide;
    survey.altitude=origin.alt;survey.speed=vehicle.body.velocity.length();
    if(clearanceM<30||clearanceM>radarReach||survey.speed>150){
        announce("RADAR / CHECK SPEED AND AGL");return;
    }
    survey.pitchM=wide?clamp(int(clearanceM*.5),96,4000):clamp(int(clearanceM*.10),32,1800);
    survey.body=int(origin.planet);survey.lon=origin.lon;survey.lat=origin.lat;
    survey.start=avTime;survey.started=true;noticeUntil=-1;
}
bool validSurvey()const{
    if(!survey.started||survey.body!=int(origin.planet)||transfer||walking||flyingSite||
        clearanceM<30||clearanceM>radarReach||vehicle.body.velocity.length()>150||avTime<survey.start||avTime-survey.start>90)return false;
    double x=remainder(origin.lon-survey.lon,360.)*cos(origin.lat*rad);
    return hypot(x,origin.lat-survey.lat)*rad*bodyRadius(origin.planet)<max(90.,2.5*survey.pitchM)
        && abs(origin.alt-survey.altitude)<max(30.,.10*clearanceM);
}
void updateSurvey(World &w){
    if(!survey.open||!survey.started)return;
    if(!validSurvey()){survey.started=false;survey.selected=-1;return;}
    if(survey.done==PadSurvey::count)return;
    // Keep the workload out of the 240 Hz integrator and both eye draws.
    using Clock=chrono::steady_clock;
    auto stop=Clock::now()+chrono::microseconds(450);
    for(int n=0;n<4&&survey.done<PadSurvey::count;n++){
        int k=survey.done++;
        survey.cells[k]=radarCell(w,k);
        if(Clock::now()>=stop)break;
    }
}
void cyclePad(int step){
    for(int j=0,k=survey.selected<0?49-step:survey.selected;j<PadSurvey::count;j++){
        k=(k+step+PadSurvey::count)%PadSurvey::count;
        if(k<survey.done&&survey.cells[k].eligible()){survey.selected=k;return;}
    }
    announce("NO LEVEL CELL / MOVE AND RESCAN");
}
void designatePad(){
    if(!validSurvey()||survey.selected<0||survey.selected>=survey.done||lockBusy()){
        announce("SELECT A LEVEL CELL");return;
    }
    auto &p=survey.cells[survey.selected];
    if(!p.eligible()){announce("UNSUITABLE CELL");return;}
    bool recon=p.state==PadReport::Recon;
    if(!recon&&vehicle.body.velocity.length()>20){announce("SLOW BEFORE DESIGNATION");return;}
    disarm();siteBody=survey.body;siteIndex=recon?-3:-2;siteLat=p.lat;siteLon=p.lon;
    siteClear=false;diverted=false;landingShift=0;siteMode=recon?2:3;
    survey.open=false;pages[focusPanel]=4;announce(recon?"RECON / HOVER THEN RESCAN":"PILOT LZ / VERIFY AND ARM");
}
