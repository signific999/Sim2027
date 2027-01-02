inline void expertCourseTest(){
    Launch cfg;
    cfg.selectScenario("ExpertCourse.xml");
    cfg.today();
    World w;
    pilot::Scene scene;
    scene.init(cfg,w,pilot::Actor{});
    for(auto &unit:scene.units){
        auto &s=*unit.sim;
        require(!unit.parked && s.expert && s.hold.enabled);
        auto start=s.origin;
        double impact=0,peak=0;
        for(int i=1;i<=60*(s.canHold()?170:30);++i){
            s.advance(1./60,w);
            peak=max(peak,s.origin.alt-start.alt);
            if(s.vehicle.impactSpeed>impact+.05){
                auto at=s.vehicle.impactPoint;
                cout<<"Contact "<<s.type<<" t "<<i/60.<<" speed "<<s.vehicle.impactSpeed
                    <<" vz "<<s.vehicle.body.velocity.z<<" nose "<<s.vehicle.body.attitude.rotate(dyn::X).z
                    <<" mount "<<at.x<<" "<<at.y<<" "<<at.z<<endl;
            }
            impact=max(impact,s.vehicle.impactSpeed);
            if(i%3600==0){
                auto d=fleet::delta(start,s.origin);
                cout<<"Course "<<s.type<<" t "<<i/60<<" offset "<<d.x<<" "<<d.y<<" "<<d.z
                    <<" speed "<<s.vehicle.body.velocity.length()<<" power "<<s.lever<<" next "<<s.expert->next
                    <<" impact "<<impact<<" agl "<<s.rig->radarFeet*.3048<<endl;
            }
        }
        cout<<"Result "<<s.type<<" peak "<<peak<<" impact "<<impact<<" speed "<<s.vehicle.body.velocity.length()
            <<" up "<<s.vehicle.body.attitude.rotate(dyn::Z).z<<" rollout "<<s.expert->rollout<<endl;
        auto &p=*s.expert;
        require(s.vehicle.body.attitude.rotate(dyn::Z).z>.95 && impact<3.);
        if(!s.canHold()){
            require(p.next==1 && s.vehicle.body.velocity.length()<.1 &&
                    fleet::delta(s.origin,p.route.back().position).length()<2.1);
        }else if(p.land){
            require(p.touched && s.vehicle.body.velocity.length()<.1);
            auto error=fleet::delta(s.origin,p.route.back().position);
            if(s.vehicle.spec.kind==dyn::Kind::Rotor)
                require(peak>10 && p.next==1 && hypot(error.x,error.y)<8);
            else require(abs(error.x*cos(start.yaw)-error.y*sin(start.yaw))<22 && hypot(error.x,error.y)<3100);
        }else require(!p.departing && p.next==2 && peak>100 && abs(p.last.speed-p.speed)<2);
    }
}
inline void expertPilotTest(){
    expertCourseTest();
    Launch cfg;
    cfg.selectScenario("ExpertPilot.xml");
    cfg.today();
    World w;
    pilot::Scene scene;
    scene.init(cfg,w,pilot::Actor{});
    auto &wing=*scene.units.at(1).sim;
    require(!scene.driver()->expert && wing.expert && wing.hold.enabled);
    Camera eye=scene.driver()->origin;
    for(int frame=0;frame<2400;frame++)scene.update({},1./60,w,eye,false,0,0);
    auto sample=wing.expert->last;
    cout<<"Expert scenario TAS "<<sample.speed<<" heading "<<sample.heading/rad
        <<" altitude "<<sample.altitude<<endl;
    require(abs(sample.speed-122)<2 && abs(sample.heading/rad-5)<2 && abs(sample.altitude-3510)<3);
    auto power=wing.lever;
    wing.damage.inject("engine",1);
    for(int frame=0;frame<600;frame++)wing.advance(1./60,w);
    cout<<"Degraded P51 power "<<power<<" to "<<wing.lever<<" TAS "<<wing.expert->last.speed
        <<" altitude "<<wing.origin.alt<<endl;
    require(wing.lever>power+.05 && wing.expert->last.speed>110 && abs(wing.origin.alt-3510)<5);
    bool rejected=false;
    try{
        fleet::FlightHold h;
        fleet::ExpertPilot{}.configure({{"airspeed","-1"}},h);
    }catch(const runtime_error &){rejected=true;}
    require(rejected);
    {
        pilot::Element plan;
        plan.attrs={{"groundSpeed","5"}};
        pilot::Element point;
        point.tag="waypoint";
        point.attrs={{"east","50"},{"north","0"},{"radius","0"}};
        plan.children.push_back(point);
        fleet::FlightHold h;
        rejected=false;
        try{fleet::ExpertPilot{}.plan(plan,dyn::Kind::Car,true,eye,h);}
        catch(const runtime_error &){rejected=true;}
        require(rejected);
        plan.children.front().attrs["radius"]="2";
        auto start=eye;
        start.lon=179.99999;
        fleet::ExpertPilot course;
        course.plan(plan,dyn::Kind::Car,true,start,h);
        auto d=fleet::delta(start,course.route.front().position);
        require(abs(d.x-50)<.01 && abs(d.y)<.01);
    }
    {
        fleet::FlightHold h;
        fleet::ExpertPilot controller;
        controller.configure({{"airspeed","250"},{"heading","1"},{"altitude","3500"}},h);
        h.targetAltitude=*h.altitude;
        h.targetHeading=h.heading*rad;
        auto cmd=controller.fly({120,3500,0,359*rad,0,0,{}},h,1,dyn::step);
        require(cmd.roll>0 && cmd.roll<.2 && cmd.pitch==0 && cmd.throttle==1);
    }
    // Repeatable trim and step-response measurements using independent rigs.
    for(string type:{"P51","F16"}){
        auto entry=wing.origin;
        entry.yaw=0;
        fleet::Session ai(type,entry,w,"",true),manual(type,entry,w,"",true);
        for(auto s:{&ai,&manual}){
            s->hold.read({});
            s->initializeHold(true);
        }
        manual.hold.enabled=false;
        auto &pilot=ai.expert.emplace();
        double initial=(ai.vehicle.body.velocity-ai.environment().wind).length();
        pilot.speed=initial+2;
        ai.hold.targetAltitude+=10;
        ai.hold.targetHeading+=5*rad;
        cout<<"Pilot trim "<<type<<" TAS "<<initial<<" throttle "<<ai.lever<<" nose "<<ai.hold.trimPitch<<endl;
        struct Sample {
            fleet::ExpertPilot::Command controls;
            dyn::V velocity, momentum, nose, side;
        };
        vector<Sample> tape;
        auto &a=ai.vehicle.body;
        auto &b=manual.vehicle.body;
        for(int i=0;i<40*240;i++){
            ai.advance(dyn::step,w);
            auto c=pilot.command;
            require(abs(c.roll)<=1 && abs(c.pitch)<=1 && abs(c.yaw)<=1 && c.throttle>=0 && c.throttle<=1);
            tape.push_back({c,a.velocity,a.L,a.attitude.rotate(dyn::X),a.attitude.rotate(dyn::Y)});
            if((i+1)%2400==0)
                cout<<"Pilot "<<type<<" seconds "<<(i+1)/240<<" TAS "<<pilot.last.speed
                    <<" heading "<<pilot.last.heading/rad<<" altitude "<<pilot.last.altitude<<" power "<<c.throttle<<endl;
        }
        for(auto &record:tape){
            auto c=record.controls;
            manual.u.pitch=c.pitch;
            manual.u.roll=c.roll;
            manual.u.yaw=c.yaw;
            manual.u.throttle=manual.lever=c.throttle;
            manual.advance(dyn::step,w);
            require((record.velocity-b.velocity).length()<1e-7 && (record.momentum-b.L).length()<1e-6 &&
                    (record.nose-b.attitude.rotate(dyn::X)).length()<1e-8 &&
                    (record.side-b.attitude.rotate(dyn::Y)).length()<1e-8);
        }
        require(fleet::delta(ai.origin,manual.origin).length()<1e-6);
        require(abs(pilot.last.speed-pilot.speed)<2 && abs(pilot.last.altitude-ai.hold.targetAltitude)<3 &&
                abs(remainder(pilot.last.heading-ai.hold.targetHeading,2*dyn::pi))<2*rad);
    }
}
