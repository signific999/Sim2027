// Bridge controls. Keep manual inputs separate from the pilot's servo commands.
struct BridgeOrders {
    bool course=false,speed=false,wipers=false,wet=false;
    double heading=0,knots=0,baseThrottle=0,integral=0,manual=0;
    int flagRange=1,range=1,light=0,dim=0,page=0;
    double refresh=-1;
    double brightness()const{return array<double,3>{1,.55,.25}[dim];}
    double rangeNM()const{return array<double,3>{2,8,24}[range];}
    double radarNM()const{return array<double,3>{.25,1,4}[range];}
} orders;
double trueHeading()const{
    V f=vehicle.body.attitude.rotate(X);
    return fmod(atan2(f.x,f.y)/rad+360.,360.);
}
double shipKnots()const{return hypot(vehicle.body.velocity.x,vehicle.body.velocity.y)*3600./1852;}
void bridgeKey(int key){
    auto &a=orders;
    a.refresh=-1;
    switch(key){
    case 'D':rig->deckDark=!rig->deckDark;break;
    case 'F':a.flagRange=(a.flagRange+1)%3;break;
    case 'G':
        a.course=!a.course;a.heading=trueHeading();
        if(a.course)holdYaw=false;
        break;
    case 'V':
        a.speed=!a.speed;a.knots=shipKnots();a.manual=a.baseThrottle=u.throttle;a.integral=0;
        if(a.speed)holdPower=false;
        break;
    case 'R':a.range=(a.range+1)%3;break;
    case 'L':a.light=(a.light+1)%3;break;
    case 'I':a.dim=(a.dim+1)%3;break;
    case 'W':a.wipers=!a.wipers;break;
    case 'M':a.wet=!a.wet;break;
    case 'N':a.page=1-a.page;break;
    case VK_OEM_4:case VK_OEM_6:
        if(a.course)a.heading=fmod(a.heading+360+(key==VK_OEM_4?-1:1),360.);
        break;
    case VK_OEM_COMMA:case VK_OEM_PERIOD:
        if(a.speed)a.knots=clamp(a.knots+(key==VK_OEM_COMMA?-.5:.5),0.,35.);
        break;
    }
}
Controls bridgeCommand(double dt){
    auto &a=orders;
    auto demand=u;
    if(holdYaw || abs(u.yaw)>.05)a.course=false;
    if(holdPower || abs(u.throttle-a.manual)>.025)a.speed=false;
    if(a.course){
        double error=remainder(a.heading-trueHeading(),360.);
        auto &b=vehicle.body;
        double rate=-b.omega(b.attitude,b.L).z/rad;
        demand.yaw=clamp(-.044*error+2.05*rate,-.8,.8);
    }
    if(a.speed){
        double error=a.knots-shipKnots();
        double power=a.baseThrottle+.048*error+a.integral;
        if((power<1 || error<0) && (power>0 || error>0))
            a.integral=clamp(a.integral+.0016*dt*error,-1.,1.);
        demand.throttle=clamp(power,0.,1.);
    }
    return demand;
}
static V navAt(double u,double v){
    double w=(u-.5)*.552;
    return {-9*3.87096+.14-sin(.66)*w,-9.14*3.87096-1.064-cos(.66)*w,10.4604*3.87096+1.312+(.5-v)*.345};
}
// The starboard display has two target rows and eight persistent soft keys.
static int bridgeHit(double u,double v){
    if(u<0 || u>=1 || v<0 || v>=1)return 0;
    if(v>=.86)return "NRGVLIWM"[int(u*8)];
    if(v>=.70 && v<.855)
        return array<int,4>{VK_OEM_4,VK_OEM_6,VK_OEM_COMMA,VK_OEM_PERIOD}[int(u*4)];
    return 0;
}
