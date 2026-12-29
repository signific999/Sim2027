if(mode=="--cabin-test"){
    GPU g;g.init();g.pipeline();g.autoExposure=false;
    auto target=g.make({D3D12_RESOURCE_DIMENSION_TEXTURE2D,0,1440,900,1,1,g.format,{1,0},
        D3D12_TEXTURE_LAYOUT_UNKNOWN,D3D12_RESOURCE_FLAG_ALLOW_RENDER_TARGET},D3D12_RESOURCE_STATE_COMMON);
    pilot::Actor actor;actor.load("actors/Actor1.XML");
    Launch opts;opts.selectLocation(placeIndex("runway"));opts.vehicle="Raceta";
    auto &p=places[opts.location];
    World w(p.body);w.init(g,p.lon,p.lat);
    pilot::Scene sim;sim.init(opts,w,actor);
    Camera view;
    auto &s=*sim.driver();
    sim.mode="Normal";sim.azimuth=0;sim.elevation=-.125;
    g.clouds=0;g.weather.presetAir(0);
    array<bool,256> keys{};
    auto read=[&](){s.cruiserControls(.016,0,0,true,0,false,&keys);};
    keys[VK_CONTROL]=keys['L']=true;read();
    if(!s.cabin.on||s.lockBusy())throw runtime_error("Lighting keyboard");
    keys={};read();input::value[input::ShipLights]=1;read();input::value[input::ShipLights]=0;read();
    if(s.cabin.on)throw runtime_error("Lighting USB");
    keys[VK_CONTROL]=keys['0']=true;read();keys={};read();
    if(s.pages[0]!=9)throw runtime_error("Lighting page");
    auto draw=[&](string name,int preset,int hour=7){
        s.cabin.select(preset);s.cabin.update(2);
        sim.draw(view,g,w,false);view.hour=hour;
        auto frame=view.frame(w,1.6f,0);
        g.render(target.Get(),frame);
        dump(g,target,"build/cab-"+name+".rgba");
        cout<<name<<" "<<g.cabin[4].x<<" sun "<<frame.sun.y<<endl;
    };
    s.panelAction({0,s.screenX(0,920),62});
    if(!s.cabin.on||s.cabin.preset!=3)throw runtime_error("Preset touch");
    s.panelAction({0,s.screenX(0,25),182});
    if(s.cabin.level[0]>.01 || s.cabin.level[1]<1)throw runtime_error("Zone isolation");
    draw("page",2);s.pages[0]=0;
    draw("pilot0",-1);draw("pilot1",2);draw("day",-1,13);
    double ground=s.origin.alt;
    s.origin.alt=350000;draw("orbit",-1,13);draw("eclipse",-1);
    s.origin.alt=ground;
    auto stereo=g.make({D3D12_RESOURCE_DIMENSION_TEXTURE2D,0,2160,2160,1,1,g.format,{1,0},
        D3D12_TEXTURE_LAYOUT_UNKNOWN,D3D12_RESOURCE_FLAG_ALLOW_RENDER_TARGET},D3D12_RESOURCE_STATE_COMMON);
    s.cabin.select(2);s.cabin.update(2);
    sim.draw(view,g,w,true);view.hour=7;
    auto base=view.frame(w,1.6f,0,true);
    vector<double> times[2];
    for(int i=0;i<28;i++)for(int enabled:{0,1}){
        g.cabin[0].w=float(enabled);double both=0;
        for(int eye=0;eye<2;eye++){
            XrView v{XR_TYPE_VIEW};v.pose.orientation.w=1;
            v.pose.position.x=eye?.032f:-.032f;v.fov={-.80f,.80f,.70f,-.70f};
            both+=g.render(stereo.Get(),XR::eyeFrame(base,v),eye!=0);
        }
        if(i>=6)times[enabled].push_back(both);
    }
    for(auto &a:times){sort(a.begin(),a.end());cout<<"Stereo ms "<<a[11]<<endl;}
    s.walking=true;sim.elevation=.33;
    s.rig->seat=s.rig->vrSeat={13.7,0,.15};sim.azimuth=dyn::pi;
    draw("deck0",-1);draw("deck1",2);draw("deck2",0);draw("deck3",4);
    s.rig->seat=s.rig->vrSeat={5,0,.15};
    draw("aft0",-1);draw("aft1",2);draw("aftday",2,13);
    s.rig->seat=s.rig->vrSeat={-11.98,.25,-.12};sim.azimuth=-dyn::pi*.5;sim.elevation=.28;
    draw("lock0",-1);draw("lock1",2);s.cycling=true;draw("lock2",2);
    s.cycling=false;s.inner=1;s.innerWanted=true;s.mechanisms(0);
    s.rig->seat=s.rig->vrSeat={-10.65,0,-.12};sim.azimuth=dyn::pi;sim.elevation=.59;
    draw("door0",-1);draw("door1",2);
    s.rig->seat=s.rig->vrSeat={-11.64,0,-.12};sim.elevation=1.28;
    s.inner=0;s.innerWanted=false;s.mechanisms(0);s.cycling=true;
    draw("ceiling",2);
    return 0;
}
