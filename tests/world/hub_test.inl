// Walk the same portal and stair constraints used by the player.
if(b==Body::Moon && !w.local.empty()){
    Launch config;
    config.selectScenario("Copernicus.xml");
    pilot::Actor actor;
    actor.load("actors/Actor1.XML");
    pilot::Scene visit;
    visit.init(config,w,actor);
    visit.hours=191*24+15;
    auto &eye=visit.walker;
    auto &hub=visit.hub;
    auto capture=[&](string id,double yaw=0,double pitch=0){
        eye.yaw=yaw*rad;eye.pitch=pitch*rad;
        Camera c;
        visit.draw(c,g,w,false);
        site.draw(g,w,c,hub);
        g.render(target.Get(),c.frame(w,16.f/9,0));
        dump(g,target,"build/hub-"+id+".rgba");
        if(id=="lobby" || id=="panel" || id=="habitat"){
            XrView xrEye{XR_TYPE_VIEW};
            xrEye.pose.orientation.w=1;
            xrEye.fov={-.84f,.84f,.77f,-.77f};
            for(int sign:{-1,1}){
                xrEye.pose.position.x=sign*.032f;
                auto frame=XR::eyeFrame(c.frame(w,16.f/9,0,true),xrEye);
                g.render(target.Get(),frame);
                dump(g,target,"build/hub-"+id+(sign<0?"-left.rgba":"-right.rgba"));
            }
        }
    };
    auto walk=[&](double x,double y){
        for(int step=0;step<3000;step++){
            auto p=lunar::local(eye);
            double d=hypot(x-p.x,y-p.y);
            if(d<.01)return;
            Camera next=eye;
            next.translate((x-p.x)*min(1.,.12/d),(y-p.y)*min(1.,.12/d));
            if(!hub.walk(eye,next,visit.eyeHeight)){
                cout<<"Blocked "<<p.x<<" "<<p.y<<" "<<p.z<<" to "<<x<<" "<<y<<endl;
                throw runtime_error("Station walk boundary");
            }
            eye=next;
            visit.ground(w);
        }
        throw runtime_error("Walk did not converge");
    };
    bool pressureSound=false;
    auto cycle=[&](){
        if(!hub.operate(eye))throw runtime_error("Panel out of reach");
        for(int k=0;k<540;k++){
            hub.tick(1./60,eye,true);
            pressureSound|=hub.hiss>.5;
            if(hub.request==2 && k==240 && hub.hiss>0)capture("cycling",36,-4);
            if(hub.inner*hub.outer>0 || (hub.inner && hub.pressure<1) || (hub.outer && hub.pressure>0))
                throw runtime_error("Airlock interlock");
        }
    };
    visit.hours+=14*24;
    g.bloom=false;capture("night-control",0,11);
    g.bloom=true;capture("night",0,11);
    auto dark=readFile("build/hub-night-control.rgba"),lit=readFile("build/hub-night.rgba");
    int haloPixels=0;
    for(size_t i=0;i<dark.size();i+=4)
        haloPixels+=uint8_t(dark[i+1])<90 && uint8_t(lit[i+1])>uint8_t(dark[i+1])+6;
    cout<<"Night halo pixels "<<haloPixels<<endl;
    if(haloPixels<300)throw runtime_error("No station bloom");
    visit.hours-=14*24;
    capture("arrival",0,11);
    {
        lunar::Hub threshold;
        Camera gate=eye;
        gate.translate(0,-18-lunar::local(eye).y);
        threshold.outer=1;
        threshold.request=2;
        for(int i=0;i<300;i++)threshold.tick(.05,gate,true);
        if(threshold.outer!=1 || threshold.inner!=0 || threshold.pressure!=0)
            throw runtime_error("Airlock threshold obstruction");
    }
    // Exercise the stereo pass at the local runtime's recommended eye size.
    {
        auto desc=target->GetDesc();
        desc.Width=1648;desc.Height=1776;
        auto eyes=g.make(desc,D3D12_RESOURCE_STATE_COMMON);
        Camera c;
        visit.draw(c,g,w,true);
        site.draw(g,w,c,hub);
        double total=0;
        for(int i=0;i<8;i++)for(float offset:{-.032f,.032f}){
            XrView v{XR_TYPE_VIEW};v.pose.orientation.w=1;v.pose.position.x=offset;
            v.fov={-.81f+offset,.81f+offset,.84f,-.84f};
            double ms=g.render(eyes.Get(),XR::eyeFrame(c.frame(w,1,0,true),v),offset>0);
            if(i>=3)total+=ms;
        }
        cout<<"Station stereo 1648x1776 GPU pair "<<total/5<<" ms"<<endl;
    }
    walk(0,-39);capture("facade",0,12);walk(0,-28);
    walk(0,-20);
    capture("panel",20,-2);
    Camera closed=eye;closed.translate(0,1.98);
    if(hub.walk(eye,closed,visit.eyeHeight))throw runtime_error("Closed door");
    cycle();walk(0,-14);cycle();
    if(!pressureSound || hub.hiss!=0)throw runtime_error("Airlock sound envelope");
    capture("airlock",0,0);
    walk(0,-8);
    capture("lobby",0,4);
    walk(1,-3.35);capture("down",0,-28);walk(0,-4);
    auto flight=[&](int direction){
        walk(-direction,-4);walk(-direction,4);walk(direction,4);walk(direction,-4);
    };
    flight(-1);walk(5,-4);capture("habitat",33,0);
    walk(6,0);capture("junction",90,10);walk(19,0);capture("east",90,0);walk(40,0);
    walk(40,90);capture("comms",44,-4);walk(40,0);
    walk(85,0);capture("lab",45,-6);walk(85,45);capture("crew",50,-12);
    walk(85,-45);capture("farm",57,-7);walk(85,0);
    walk(6,0);walk(6,-4);walk(-6,-4);walk(-6,0);walk(-46,0);
    walk(-46,-150);walk(-90,-150);walk(-46,-150);walk(0,-150);walk(-46,-150);
    walk(-46,-190);walk(230,-190);walk(-46,-190);walk(-46,0);
    walk(-96,0);walk(-96,95);capture("bay",-90,0);walk(-138,95);
    Camera gate=eye;gate.translate(-1.9,0);
    if(hub.walk(eye,gate,visit.eyeHeight)||!hub.operate(eye))throw runtime_error("Hangar latch");
    hub.driveDoor(.5,false,true);
    if(hub.opening || hub.shutter!=1)throw runtime_error("Tunnel obstruction");
    hub.operate(eye);hub.driveDoor(2,false);
    if(hub.hangar!=0 || hub.shutter!=0)throw runtime_error("Tunnel isolation");
    hub.driveDoor(10,false);walk(-140.6,95);hub.opening=false;hub.driveDoor(1,true);
    if(hub.hangar!=1)throw runtime_error("Door obstruction");
    walk(-164,95);capture("open",90,9);
    auto save=eye;
    eye.translate(-42,-60);eye.alt+=61;capture("pads",-90,-60);eye=save;
    walk(-138,95);
    if(!hub.operate(eye))throw runtime_error("Hangar inside control");
    hub.driveDoor(10,false);if(hub.hangar!=0)throw runtime_error("Hangar closure");
    hub.driveDoor(2,false);
    walk(-96,95);capture("gantry",-45,12);walk(-96,0);walk(-6,0);walk(-6,-4);
    {
        Camera start;
        start.enter(placeIndex("cophangar"),w,visit.hours);
        fleet::Session test("Kestrel",start,w);
        array<bool,256> keys{};
        keys['S']=keys['P']=keys['1']=true;
        test.hangarOpening=1;
        for(int frame=0;frame<1020;frame++){
            test.carControls(1./60,&keys);test.advance(1./60,w);
            keys={};keys['A']=true;
            if(lunar::sitePoint(test.origin).x>-130)break;
        }
        auto end=lunar::sitePoint(test.origin);
        cout<<"Kestrel hangar crossing "<<end.x<<", "<<end.y<<endl;
        if(end.x<=-130 || abs(end.y-95)>8)throw runtime_error("Open hangar driving clearance");
    }
    cout<<"Station tunnels, eight interiors and hangar passed"<<endl;
    walk(0,-4);flight(-1);
    capture("utility",48,0);
    if(lunar::local(eye).z>-6)throw runtime_error("Underground floor");
    for(int j=0;j<5;j++)flight(1);
    walk(7,-4);walk(7,9);
    if(lunar::local(eye).z<13)throw runtime_error("Lookout floor");
    capture("lookout",53,-9);
    walk(0,9);walk(-7,9);capture("hangar",-52,-8);walk(7,9);
    walk(7,-4);walk(0,-4);
    for(int j=0;j<3;j++)flight(-1);
    walk(0,-10);if(hub.inner<1)cycle();walk(0,-16);cycle();walk(0,-25);
    walk(-4.6,-27.9);
    Camera view=eye;
    visit.interact(w,view);
    if(!visit.driver())throw runtime_error("Lunar EV boarding");
    visit.expedition.update(w,visit.driver(),visit.walker,.016,false);
    visit.expedition.visible=true;
    capture("nav");
    visit.expedition.visible=false;
    for(int i=0;i<90;i++)visit.driver()->advance(1./60,w);
    visit.interact(w,view);
    if(visit.driver())throw runtime_error("Lunar EV exit");
    cout<<"Station round trip, interlock, EV boarding and exit passed"<<endl;
}
