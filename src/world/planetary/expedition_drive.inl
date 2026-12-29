// Optional planetary conversion controls. Retain the vehicle's stock mode.
bool explorer() const {
    return origin.planet!=Body::Earth && vehicle.manualCar && rig && rig->car.electric;
}
int trailMode=0; // road, counter-steer crawl, parallel crab
double packC=20,cabinKW=0,solarHeight=.4,weatherClock=0;
void expeditionStep(double dt){
    auto &car=rig->car;
    auto &body=vehicle.body;
    double speed=body.velocity.length();
    bool moon=origin.planet==Body::Moon;
    // A lumped battery with an insulated housing and active thermal control.
    // This is a gameplay model, not telemetry from a flight-qualified pack.
    double sink=moon?-105+190*sqrt(clamp(solarHeight,0.,1.)):-80+78*max(0.,solarHeight);
    if(origin.planet==Body::Mercury)sink=-170+570*sqrt(max(0.,solarHeight));
    if(origin.planet==Body::Titan)sink=-179.5;
    if(origin.planet==Body::Europa)sink=-205+55*max(0.,solarHeight);
    if(origin.planet==Body::Enceladus)sink=-215+35*max(0.,solarHeight);
    double heater=clamp((9-packC)*.38,0.,5.);
    double cooler=clamp((packC-32)*.56,0.,9.);
    double hotel=vehicle.spec.wheels.front().coordinated?.42:1.35+.014*abs(21-sink);
    cabinKW=car.energy>0?hotel+heater+.46*cooler:0;
    packC+=dt*(abs(car.batteryKW)*.045+.019*(sink-packC)+(car.energy>0?heater-cooler:0))/860.;
    car.energy=max(0.,car.energy-dt*cabinKW/3600);
    double headroom=clamp((62-packC)/15,.2,1.);
    if(trailMode)headroom*=clamp(((trailMode==1?4.:2.5)-speed)/1.25,0.,1.);
    car.driveLimit=headroom;
    for(auto &wheel:vehicle.spec.wheels){
        if(wheel.coordinated){wheel.parallel=trailMode==2;continue;}
        wheel.rearRatio=wheel.steers?0:(trailMode==1?(abs(wheel.mount.x)<.1?.22:-.55):trailMode==2?1.:0.)*clamp((5-speed)/1.5,0.,1.);
    }
}
// Manual recovery aid for a stranded vehicle. Search for a clear, mild slope
// before placing it upright. Preserve charge, heading, route and vehicle rig.
bool rightVehicle(World &w){
    auto &body=vehicle.body;
    if(!explorer() || body.velocity.length()>.45 || body.attitude.rotate(Z).z>.58 ||
       abs(origin.alt-w.ground(origin.lon,origin.lat))>4)return false;
    for(int i=0;i<=32;i++){
        Camera c=origin;
        if(i)c.translate((5+3*((i-1)/8))*cos(i*pi/4),(5+3*((i-1)/8))*sin(i*pi/4));
        if(meridian::nearby(c)){
            bool occupied=false;
            for(auto &m:meridian::structures)occupied|=lunar::within(meridian::point(c),m,5);
            if(occupied)continue;
        }
        if(lunar::onSite(c)){
            V p=lunar::sitePoint(c);
            bool occupied=false;
            for(auto &m:lunar::modules)occupied|=abs(p.x-m.x)<m.a+5 && abs(p.y-m.y)<m.b+5;
            if(occupied)continue;
        }
        bool rock=false;
        w.rocks(c.lon,c.lat,4.5,[&](double,double,double,double r,double,double a){rock|=r*a>=.32;});
        auto ground=w.contact(c.lon,c.lat);
        if(rock || ground.normal.y<.982)continue;
        V n{ground.normal.x,ground.normal.z,ground.normal.y};
        V axis=Z.cross(n);
        auto q=Q::rotation(axis.unit()*atan2(axis.length(),n.z))*Q::rotation(Z*(pi/2-heading));
        double height=-1e9;
        for(auto &wheel:vehicle.spec.wheels){
            V arm=q.rotate(wheel.mount);
            Camera at=c;at.translate(arm.x,arm.y);
            height=max(height,w.ground(at.lon,at.lat)+wheel.radius/n.z-arm.z);
        }
        origin=c;origin.alt=height+.015;
        body.attitude=q;body.velocity=body.L=body.force=body.torque=body.position={};
        vehicle.gear=0;u={};u.brake=1;lever=0;rig->parking=true;
        for(auto &wheel:vehicle.spec.wheels)wheel.rate=wheel.load=wheel.compression=0;
        return true;
    }
    return false;
}

