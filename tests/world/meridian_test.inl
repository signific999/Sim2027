// Walk Meridian using the real scenario, pressure controller and camera clearance.
if(b==Body::Mars && !w.local.empty()){
    Launch config;
    config.selectScenario("Jezero.xml");
    pilot::Actor actor;
    actor.load("actors/Actor1.XML");
    pilot::Scene visit;
    visit.init(config,w,actor);
    visit.hours=185*24+23;
    auto &eye=visit.walker;
    auto &lock=visit.hub;
    auto capture=[&](string id,double yaw,double pitch=0,bool stereo=false){
        eye.yaw=yaw*rad;eye.pitch=pitch*rad;
        Camera c;
        visit.draw(c,g,w,false);
        site.draw(g,w,c,lock);
        g.render(target.Get(),c.frame(w,16.f/9,0));
        dump(g,target,"build/meridian-"+id+".rgba");
        if(stereo){
            XrView xrEye{XR_TYPE_VIEW};
            xrEye.pose.orientation.w=1;
            if(id=="rock" || id=="lounge"){
                auto desc=target->GetDesc();
                desc.Width=1648;desc.Height=1776;
                auto images=g.make(desc,D3D12_RESOURCE_STATE_COMMON);
                double total=0;
                for(int j=0;j<7;j++)for(float offset:{-.032f,.032f}){
                    xrEye.pose.position.x=offset;
                    xrEye.fov={-.81f+offset,.81f+offset,.84f,-.84f};
                    double ms=g.render(images.Get(),XR::eyeFrame(c.frame(w,1,0,true),xrEye),offset>0);
                    if(j>=3)total+=ms;
                }
                cout<<"Jezero "<<id<<" stereo GPU pair "<<total/4<<" ms"<<endl;
            }

            xrEye.fov={-.84f,.84f,.77f,-.77f};
            for(int sign:{-1,1}){
                xrEye.pose.position.x=sign*.032f;
                auto frame=XR::eyeFrame(c.frame(w,16.f/9,0,true),xrEye);
                g.render(target.Get(),frame);
                dump(g,target,"build/meridian-"+id+(sign<0?"-left.rgba":"-right.rgba"));
            }
        }
    };
    auto go=[&](double x,double y){
        for(int i=0;i<2200;i++){
            auto p=meridian::point(eye);
            double d=hypot(x-p.x,y-p.y);
            if(d<.01)return;
            auto c=eye;
            c.translate((x-p.x)*min(1.,.086/d),(y-p.y)*min(1.,.086/d));
            if(!visit.clearOfHulls(c)||!lock.walk(eye,c,visit.eyeHeight)){
                cout<<"Meridian obstruction "<<p.x<<" "<<p.y<<" "<<p.z<<" toward "<<x<<" "<<y<<endl;
                throw runtime_error("Mars navigation");
            }
            eye=c;visit.ground(w);
        }
        throw runtime_error("Jezero route length");
    };
    auto cycle=[&](){
        if(!lock.operate(eye))throw runtime_error("Mars lock control "+to_string(meridian::point(eye).x));
        for(int j=0;j<540;j++){
            lock.tick(1./60,eye,true);
            if(lock.inner>0 && lock.outer>0)throw runtime_error("Mars pressure interlock");
        }
    };
    auto arrival=eye;
    capture("arrival",90,9);
    eye.translate(1,-47);eye.alt+=8;capture("exterior",39,-4);
    eye=arrival;eye.translate(44,-73);eye.alt+=43;capture("district",-5,-27);
    eye=arrival;
    go(-23,7);
    auto blocked=eye;blocked.translate(2,0);
    if(lock.walk(eye,blocked,visit.eyeHeight))throw runtime_error("Mars closed airlock");
    cycle();go(-17,7);capture("lock",90);cycle();
    go(-11,7);capture("commons",90,8,true);
    go(0,7);go(0,13.6);go(12,13.6);capture("stairs",180,18);
    go(12,1.5);go(3,1.5);capture("lounge",201,-3,true);
    capture("panorama",151,-5);
    visit.hours+=12;capture("supper",197,-4);visit.hours-=12;
    go(2.95,-6);go(0,-6);go(0,-12);capture("view",157,-2);
    if(meridian::point(eye).z<6)throw runtime_error("Jezero mezzanine");
    go(0,-6);go(2.95,-6);go(2.95,1.5);go(12,1.5);go(12,13.6);go(0,13.6);
    capture("descent",0,-12);
    go(0,45);
    if(meridian::point(eye).z>-4.8)throw runtime_error("Jezero tunnel depth");
    go(13,45);capture("rock",90,1,true);
    go(72,45);go(72,-12);capture("court",180,1);
    go(72,-14.57);go(78,-14.57);capture("home",93,-5,true);
    go(72,-14.57);go(72,-38);capture("terrace",229,-4);
    go(72,45);go(-72,45);go(-72,-12);capture("orchard",180,5,true);
    go(-72,-40);capture("lab",63,-9);
    go(-72,45);go(0,45);go(0,7);go(-12.6,7);
    visit.hours+=12;capture("evening",104,5);visit.hours-=12;
    if(lock.inner<1)cycle();
    go(-19,7);cycle();go(-26,7);
    // Approach the north side of the rover from the pedestrian forecourt.
    go(-41.2,7);go(-41.2,.56);
    Camera driverView=eye;
    visit.interact(w,driverView);
    if(!visit.driver())throw runtime_error("Jezero Kestrel boarding");
    visit.interact(w,driverView);
    if(visit.driver())throw runtime_error("Jezero Kestrel dismount");
    cout<<"Meridian airlock, elevated lounge, rock galleries, apartments, orchard and return passed"<<endl;
}
