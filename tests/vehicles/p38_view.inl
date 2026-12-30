Camera entry;
entry.enter(placeIndex("slc"),world,0);
auto session=make_unique<fleet::Session>("P38",entry,world,"",true);
auto &a=*session;
auto &rig=*a.rig;
rig.cockpit=true;
a.u.throttle=a.lever;
for(int i=0;i<120;i++)a.advance(1./60,world);
cout<<"P38 seat "<<rig.vrSeat.x<<" "<<rig.vrSeat.y<<" "<<rig.vrSeat.z<<" batches "<<rig.batches.size()
    <<" normal maps "<<rig.normalImages.size()<<" airspeed "<<a.vehicle.body.velocity.length()<<endl;
if(rig.engines.size()!=2 || !rig.optic.style ||
   none_of(rig.batches.begin(),rig.batches.end(),[](auto &d){return d.combiner;}))
    throw runtime_error("Missing P38 engine or gunsight");
struct Pose {const char *name;float yaw,pitch,width;};
for(auto &e:rig.engines)cout<<"throttle "<<e.throttle<<" rpm "<<e.rpm<<" manifold "<<e.prop.mp<<" pitch "<<e.prop.disks.front().pitch<<endl;
if(!(a.vehicle.body.velocity.length()>40 && a.vehicle.body.velocity.length()<250 &&
     a.model.spec.span>15 && a.model.spec.span<16.5))throw runtime_error("P38 trim or mesh scale");
auto hand=[&](string name,double target){
    for(auto &n:rig.nodes)if(n.name==name){
        auto z=n.rotation.rotate(dyn::Z);
        double angle=atan2(-z.y,z.z)*180/3.141592653589793;
        if(!(abs(remainder(angle-target,360))<1.0))
            throw runtime_error(name+" pointer angle "+to_string(angle)+" expected "+to_string(target));
        return;
    }
    throw runtime_error("Missing instrument "+name);
};
hand("asineedle",(a.vehicle.body.velocity-a.environment().wind).length()*.58*3600./1852.-145.);
hand("vsineedle",a.vehicle.body.velocity.z*60/.3048/40.-90.);
hand("prop_pitch_needle",rig.engines[0].prop.disks.front().pitch*4-120);
auto nominal=rig.vrSeat;
const Pose poses[]={{"forward",0,0,1.06f},{"panel",0,-.38f,.61f},{"left",-.64f,-.8f,.9f},
                    {"right",.64f,-.8f,.9f},{"aft",-2.4f,-.62f,1.f},{"wing",1.42f,-.25f,1.f},
                    {"sight",0,0,.21f},{"floor",0,-1.02f,.88f},{"aft-right",2.4f,-.62f,1.f},
                    {"lean-left",-.73f,-.81f,.75f},{"lean-right",.73f,-.81f,.75f},
                    {"night",0,-.38f,.61f},{"dark",0,-.38f,.61f}};
for(auto p:poses){
    if(string(p.name)=="night")a.origin.hour=fmod(a.origin.hour+12,24.);
    if(string(p.name)=="dark")rig.instrumentLight=0;
    rig.vrSeat=nominal;
    if(string(p.name).starts_with("lean"))rig.vrSeat.y+=p.yaw<0?.15:-.15;
    a.orbit=p.yaw;
    a.draw(camera,gpu,world,true);
    for(int side:{-1,1}){
        XrView eye{XR_TYPE_VIEW};
        eye.pose.position.x=.032f*side;
        eye.pose.orientation.x=sinf(p.pitch*.5f);
        eye.pose.orientation.w=cosf(p.pitch*.5f);
        float w=atanf(p.width),h=atanf(p.width*9/16);
        eye.fov={-w,w,h,-h};
        auto frame=XR::eyeFrame(camera.frame(world,16.f/9,2,true),eye);
        double ms=gpu.render(target.Get(),frame);
        string path=string("build/P38-")+p.name+"-"+to_string(side);
        dump(gpu,target,path+".rgba");
        if(string(p.name)=="panel" && side==1){
            auto strength=gpu.normalStrength;
            for(int i=0;i<30;i++)gpu.render(target.Get(),frame);
            for(int enabled:{0,1}){
                gpu.normalStrength=enabled?strength:0;
                vector<double> times;
                for(int i=0;i<14;i++){
                    ms=gpu.render(target.Get(),frame);
                    if(i>=4)times.push_back(ms);
                }
                sort(times.begin(),times.end());
                cout<<"panel normals "<<enabled<<" median render ms "<<times[5]<<endl;
                dump(gpu,target,path+(enabled?"-mapped.rgba":"-flat.rgba"));
            }
            gpu.normalStrength=strength;
        }
    }
}
if(rig.normalImages.empty())throw runtime_error("P38 cockpit normal maps missing");
auto section=[&](string name){
    for(auto &s:rig.sections)if(s.name==name)return s.value;
    throw runtime_error("Missing section "+name);
};
for(double left:{0.,.5,1.}){
    for(int i=0;i<2;i++){
        auto &p=rig.engines[i].prop;
        p.powerAxis=i?1-left:left;
        p.governorAxis=1-p.powerAxis;
        p.mixture=i?1:.8;
        if(p.disks.front().blades.size()!=3)throw runtime_error("Missing blade binding");
    }
    for(int n=0;n<45;n++)a.advance(1./60,world);
    for(int i=0;i<2;i++){
        auto &e=rig.engines[i];
        auto &p=e.prop;
        auto side=i?"R":"L";
        hand(i?"manneedle2.001":"manneedle1.001",clamp(4.5*p.mp-190.,-145.,150.));
        hand(i?"rpmneedle2":"rpmneedle1",clamp(.075*e.rpm-150.,-150.,150.));
        if(abs(e.throttle-p.powerAxis)>.001 || abs(p.disks.front().lever-p.governorAxis)>.001 ||
           abs(section(string("ThrottleLever")+side)+92*p.powerAxis)>.01 ||
           abs(section(string("prop-lever-")+side)+94*p.governorAxis)>.01 ||
           abs(section(string("mixture-")+side)+60*p.mixture)>.01 ||
           abs(section(i?"MP2":"MP1")-clamp(190.-4.5*p.mp,-150.,145.))>1.||
           abs(section(i?"RPM2":"RPM1")-clamp(150.-.075*e.rpm,-150.,150.))>1.)
            throw runtime_error("Incorrect P38 split controls or instruments");
        cout<<side<<" power "<<e.throttle<<" governor "<<p.disks.front().lever<<" rpm "<<e.rpm<<" manifold "<<p.mp<<endl;
    }
}
rig.engines.front().prop.mixture=0;
a.advance(1./30,world);
if(rig.engines.front().prop.mp!=0 || rig.engines.back().prop.mp<=0)
    throw runtime_error("P38 mixture cutoff");
// The aircraft wheel bake changes axes before scaling. Check the installed gear
// from an oblique angle so both the round sidewall and tread are visible.
entry.enter(placeIndex("runway"),world,0);
auto parked=make_unique<fleet::Session>("P38",entry,world);
parked->rig->cockpit=false;
auto &wheels=parked->vehicle.spec.wheels;
if(wheels.size()!=3 || parked->rig->amount("Gear")!=0)throw runtime_error("P38 gear down");
for(int j=0;j<180;j++)parked->advance(1./60,world);
double normalLoad=0;
for(int i=0;i<3;i++){
    auto &wheel=wheels[i];
    normalLoad+=wheel.load;
    cout<<"P38 ground "<<i<<" load N "<<wheel.load<<" travel mm "<<wheel.compression*1000<<endl;
    if(!(wheel.load>0 && wheel.compression>0 && wheel.compression<.23 &&
         abs(wheel.radius-(i?.4572:.3429))<.0001 && abs(parked->rig->width[i]-(i?.32512:.239268))<.0001))
        throw runtime_error("P38 tire size or ground contact");
    auto attitude=parked->vehicle.body.attitude;
    auto center=attitude.rotate(wheel.mount+dyn::Z*wheel.compression);
    auto eye=attitude.rotate(dyn::V{1.35,i==2?-2.25:2.25,.45});
    auto offset=center+eye;
    camera=parked->origin;
    camera.translate(offset.x,offset.y);
    camera.alt+=offset.z;
    camera.yaw=atan2(-eye.x,-eye.y);
    camera.pitch=-atan2(eye.z,hypot(eye.x,eye.y));
    gpu.beginObjects();
    gpu.lights.clear();
    parked->append(gpu,offset,false);
    auto &nodes=parked->rig->nodes;
    auto fork=find_if(nodes.begin(),nodes.end(),[&](auto &n){return n.suspensionWheel==i;});
    if(fork==nodes.end() || (fork->pose.apply(wheel.mount)+eye).length()>.0001)
        throw runtime_error("P38 suspension and hub separated");
    gpu.render(target.Get(),camera.frame(world,16.f/9,2));
    dump(gpu,target,"build/P38-gear-"+to_string(i)+".rgba");
}
auto weight=parked->vehicle.body.mass*9.81;
cout<<"P38 support fraction "<<normalLoad/weight<<" pitch deg "
    <<asin(parked->vehicle.body.attitude.rotate(dyn::X).z)*57.29578<<endl;
if(abs(normalLoad/weight-1)>.1)throw runtime_error("P38 suspension settling");
// Run the actual G command with rudder held. Each end must repeat, including
// the center lock, independently of frame rate and the pilot's pedal input.
rig.cockpit=false;
auto controls=a.u;
controls.yaw=1;
for(int cycle=0;cycle<2;cycle++){
    rig.gear();
    for(int j=0;j<480;j++){
        auto command=rig.evaluate(controls,a.vehicle,a.origin,a.environment(),1./60);
        if(command.gear<.84 && abs(rig.steering)>1.e-6)throw runtime_error("P38 fork not centered");
        if(j!=479 && !(cycle && j==240))continue;
        if(j==479 && (abs(command.gear-(1-cycle))>.001 || (!cycle && abs(rig.steering)>.01)))
            throw runtime_error("P38 gear or steering endpoint");
        if(!cycle && j==479){
            // The airborne extension has little steering authority. Settle at
            // zero groundspeed to check full lock before testing retraction.
            a.vehicle.body.velocity={};
            for(int k=0;k<240;k++) rig.evaluate(controls,a.vehicle,a.origin,a.environment(),1./60);
            cout<<"P38 stationary steering deg "<<rig.steering*180/acos(-1.)<<endl;
            if(abs(rig.steering-acos(.5))>.001)throw runtime_error("P38 taxi steering lock");
        }
        auto offset=a.vehicle.body.attitude.rotate(dyn::V{2.3,2.,-6.5});
        camera=a.origin;
        camera.translate(offset.x,offset.y);
        camera.alt+=offset.z;
        camera.yaw=atan2(-offset.x,-offset.y);
        camera.pitch=-atan2(offset.z,hypot(offset.x,offset.y));
        gpu.beginObjects();gpu.lights.clear();
        a.append(gpu,offset,false);
        gpu.render(target.Get(),camera.frame(world,16.f/9,2));
        string stage=!cycle?"extended":j==240?"moving":"stowed";
        dump(gpu,target,"build/P38-belly-"+stage+".rgba");
    }
}
return 0;
