// Runs the actual water forces and bridge mount. Change the incident wave
// bearing at fixed course, keeping the spectrum and initial ship state equal.
auto &body=s.vehicle.body;
const auto initial=body;
const auto origin=s.origin;
auto &lens=s.rig->landingLights;
check(sea::swell.period>0 && lens.installed && lens.stabilized,"directional scenario and FLOLS");
const auto setup=sea::swell;
scene.mode="Normal";scene.viewed=0;scene.azimuth=0;scene.elevation=.28;
struct Motion {
    double roll=0,pitch=0,heave=0,ball=0;
};
auto runSea=[&](const char* label,int state,double bearing,double spread,bool decay=false){
    body=initial;s.origin=origin;world.waterTime=0;world.seaState=state;
    sea::swell=setup;
    sea::swell.from=bearing;sea::swell.spread=spread;
    if(decay){
        sea::swell.moderateHeight=0;
        body.attitude=body.attitude*Q::rotation(X*(3*rad));
    }
    double low[4]={999,999,999,999},high[4]={-999,-999,-999,-999};
    double previous=3,first=-1,period=0,firstPeak=0,rollLift=0;
    for(int i=0;i<60*(decay?55:155);i++){
        world.waterTime+=1./60;
        s.advance(1./60,world);
        auto q=body.attitude;
        auto bank=[](Q v){return atan2(v.rotate(Y).z,v.rotate(Z).z)/rad;};
        double roll=bank(q);
        if(decay){
            if(previous>0 && roll<=0){
                if(first<0)first=world.waterTime;
                else if(!period)period=world.waterTime-first;
            }
            if(first>0 && !period)firstPeak=max(firstPeak,roll);
            previous=roll;
            continue;
        }
        if(i<35*60 || i%6)continue;
        V aim=q.rotate(lens.target),axis=q.rotate(lens.forward);
        double theta=asin(q.rotate(X).z);
        double phi=roll*rad;
        double rollShift=cos(theta)*(lens.target.y*sin(phi)+lens.target.z*(cos(phi)-1));
        rollLift=max(rollLift,abs(rollShift));
        double predicted=lens.target.x*sin(theta)+lens.target.z*cos(theta)+rollShift;
        check(abs(aim.z-predicted)<1.e-6,"touchdown lever arms");
        V dir=V{axis.x,axis.y,0}.unit();
        V centered=aim-dir*340+Z*(lens.eyeHeight+340*tan(lens.slope));
        auto on=lens.sample(centered,q);
        check(on.visible && abs(on.ball)<1.e-6,"moving aim point");
        // Keep eye height fixed over mean sea level while the target moves.
        double dz=s.origin.alt+4+aim.z-lens.target.z;
        auto fixed=lens.sample(centered-Z*dz,q);
        double expected=(atan(tan(lens.slope)-dz/340)-lens.slope)/lens.cell;
        check(fixed.visible && abs(fixed.ball-clamp(expected,-2.,2.))<1.e-6,"FLOLS deck excursion");
        if(i%120==0){
            scene.draw(camera,gpu,world,true);
            check(camera.mounted && abs(bank(camera.mount)-roll)<1.e-6,"VR mount roll");
        }
        double samples[]={roll,asin(q.rotate(X).z)/rad,s.origin.alt,fixed.ball};
        for(int k=0;k<4;k++){
            check(isfinite(samples[k]),"finite deck response");
            low[k]=min(low[k],samples[k]);high[k]=max(high[k],samples[k]);
        }
    }
    if(decay){
        cout<<"Free decay period "<<period<<" s, next peak "<<firstPeak<<" deg"<<endl;
        check(period>14 && period<20 && firstPeak>0 && firstPeak<3,"roll decay");
        return Motion{};
    }
    Motion m{high[0]-low[0],high[1]-low[1],high[2]-low[2],high[3]-low[3]};
    cout<<label<<" peak-to-peak roll "<<m.roll<<" pitch "<<m.pitch<<" heave "<<m.heave<<" FLOLS cells "<<m.ball<<" max roll lift "<<rollLift<<endl;
    return m;
};
runSea("decay",1,0,0,true);
auto head=runSea("Head",1,90,0);
auto beam=runSea("Beam",1,0,0);
auto following=runSea("Following",1,270,0);
auto quarter=runSea("Quartering",1,315,0);
auto moderate=runSea("Oahu moderate",1,setup.from,setup.spread);
auto rough=runSea("Oahu rough",3,setup.from,setup.spread);
auto storm=runSea("Oahu storm",4,setup.from,setup.spread);
check(storm.roll>rough.roll && storm.roll<30 && storm.pitch<15,"bounded storm response");
check(beam.roll>5*head.roll && head.pitch>5*beam.pitch && following.pitch>beam.pitch,"directional response");
check(quarter.pitch>.001 && quarter.roll>.001 && moderate.ball>.01 && rough.roll>moderate.roll,"mixed sea response");
body=initial;s.origin=origin;sea::swell=setup;world.seaState=1;world.waterTime=0;
s.orders={};s.bridgeKey('G');s.bridgeKey('V');
s.orders.heading=95;s.orders.knots=16.5;
for(int i=1;i<=180*60;i++){
    world.waterTime+=1./60;s.advance(1./60,world);
    if(i%3600==0)cout<<"Pilot "<<i/60<<"s "<<s.trueHeading()<<" deg "<<s.shipKnots()<<" kn"<<endl;
}
check(abs(remainder(s.trueHeading()-95,360.))<.5 && abs(s.shipKnots()-16.5)<.5,"pilot tracking");
s.u.yaw=.15;s.u.throttle=s.orders.manual+.1;s.bridgeCommand(.01);
check(!s.orders.course&&!s.orders.speed,"manual pilot takeover");
