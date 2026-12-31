if(mode=="--exterior-test"){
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
    using E=decltype(s.ext);
    auto &out=s.rig->cruiserLamps;
    cout<<"Fixtures "<<s.rig->exteriorLights.lights.size()<<endl;
    if(s.rig->exteriorLights.lights.size()<40)throw runtime_error("Cruiser lights missing");
    array<bool,256> keys{};
    auto read=[&](){s.cruiserControls(.016,0,0,true,0,false,&keys);};
    keys[VK_CONTROL]=keys[VK_SHIFT]=keys['0']=true;read();keys={};read();
    if(s.pages[0]!=9||s.ext.tab!=1)throw runtime_error("Exterior page shortcut");
    s.panelAction({0,s.screenX(0,1050),61});
    if(s.ext.scene!=E::Work)throw runtime_error("Exterior page touch");
    input::value[input::ShipExterior]=1;read();input::value[input::ShipExterior]=0;read();
    if(s.ext.master)throw runtime_error("Exterior master USB");
    s.ext.select(E::Auto);s.updateExterior(.01);
    if(s.ext.active!=E::Park)throw runtime_error("Auto park");
    s.ext.select(E::Flight);s.updateExterior(.1);
    auto flashes=[&](double time){
        out.clock=time;int n=0;
        for(auto &f:s.rig->exteriorLights.lights)
            if(f.circuit==fleet::Rig::ShipLamps::Strobe && s.rig->lightEnabled(f,0,false))n++;
        return n;
    };
    if(!flashes(.02)||flashes(.11)||!flashes(.17)||flashes(.3))throw runtime_error("Double flash timing");
    s.ext.point(E::Head);s.ext.head={.8,0,-.6};s.updateExterior(.01);
    if(abs(out.search.z+.6)>.001)throw runtime_error("Search head vector");
    s.ext.search=false;s.ext.aim=E::Forward;
    s.pages[0]=0;
    s.cabin.select(2);s.cabin.update(2);
    auto shot=[&](string name,int preset,double az,double el,double scale){
        s.ext.select(preset);s.updateExterior(0);
        sim.mode=scale?"Follow":"Normal";sim.azimuth=az;sim.elevation=el;sim.distanceScale=scale;
        sim.draw(view,g,w,false);view.hour=7;
        auto f=view.frame(w,1.6f,0);
        g.render(target.Get(),f);dump(g,target,"build/ext-"+name+".rgba");
        cout<<name<<" lights "<<g.lights.size()<<" sprites "<<g.sprites.size()<<endl;
    };
    auto stereo=g.make({D3D12_RESOURCE_DIMENSION_TEXTURE2D,0,2160,2160,1,1,g.format,{1,0},
        D3D12_TEXTURE_LAYOUT_UNKNOWN,D3D12_RESOURCE_FLAG_ALLOW_RENDER_TARGET},D3D12_RESOURCE_STATE_COMMON);
    sim.elevation=.14;
    // Warm both eye pipelines before comparing modes. Repeat Dark at the end
    // to expose GPU clock drift instead of charging startup to the baseline.
    for(int preset:{E::Park,E::Dark,E::Flight,E::Landing,E::Work,E::Dark}){
        s.ext.select(preset);s.updateExterior(.02);
        sim.draw(view,g,w,true);view.hour=7;
        auto base=view.frame(w,1.6f,0,true);
        vector<double> times;
        for(int i=0;i<46;i++){
            double both=0;
            for(int eye=0;eye<2;eye++){
                XrView v{XR_TYPE_VIEW};v.pose.orientation.w=1;
                v.pose.position.x=eye?.032f:-.032f;v.fov={-.80f,.80f,.70f,-.70f};
                both+=g.render(stereo.Get(),XR::eyeFrame(base,v),eye!=0);
            }
            if(i>=13)times.push_back(both);
        }
        sort(times.begin(),times.end());if(preset!=E::Park)cout<<"Stereo "<<E::scenes[preset]<<" "<<times[16]<<" ms"<<endl;
    }
    s.walking=true;
    auto closeUp=[&](string label,dyn::V eye,double yaw,double pitch,int preset,int hour){
        s.rig->seat=s.rig->vrSeat=eye;
        sim.mode="Normal";sim.azimuth=yaw;sim.elevation=.28+pitch;
        s.ext.select(preset);s.updateExterior(0);
        sim.draw(view,g,w,false);view.hour=hour;
        if(preset!=E::Dark && g.opticalSources.empty())throw runtime_error("Missing optical sources");
        g.render(target.Get(),view.frame(w,1.6f,0));
        dump(g,target,"build/ext-"+label+".rgba");
    };
    closeUp("port",{-8.6,16.25,3.2},dyn::pi/2,-.13,E::Park,7);
    auto portFrame=view.frame(w,1.6f,0);
    // With the unresolved fallback removed allow only sparse rounding noise in the resolved image.
    auto port=readFile("build/ext-port.rgba");
    erase_if(g.opticalSources,[](auto &lamp){return lamp.color.z>0;});
    g.render(target.Get(),portFrame);dump(g,target,"build/ext-resolved.rgba");
    auto resolved=readFile("build/ext-resolved.rgba");
    if(port.empty() || port.size()!=resolved.size())throw runtime_error("Invalid wingtip capture");
    size_t changed=0;
    for(size_t i=0;i<port.size();++i){
        int delta=abs(int((unsigned char)port[i])-int((unsigned char)resolved[i]));
        if(delta>2 || (delta && ++changed>128))throw runtime_error("Detached wingtip glare");
    }
    sim.draw(view,g,w,true);view.hour=7;
    for(int eye=0;eye<2;eye++){
        XrView v{XR_TYPE_VIEW};v.pose.orientation.w=1;v.pose.position.x=eye?.032f:-.032f;
        v.fov={-.80f,.80f,.70f,-.70f};
        g.render(stereo.Get(),XR::eyeFrame(view.frame(w,1.6f,0,true),v),eye!=0);
        dump(g,stereo,"build/ext-eye"+to_string(eye)+".rgba");
    }
    out.clock=.015;
    closeUp("flash",{-8.6,16.25,3.2},dyn::pi/2,-.13,E::Flight,7);
    out.clock=.45;
    closeUp("distant",{-8.6,175,3.2},dyn::pi/2,0,E::Park,7);
    closeUp("off",{-8.6,16.25,3.2},dyn::pi/2,-.13,E::Dark,7);
    closeUp("starboard",{-8.6,-16.25,3.2},-dyn::pi/2,-.13,E::Park,14);
    closeUp("fin",{-12,19,3.6},1.02,-.31,E::Park,7);
    closeUp("inboard",{-5,8.5,2.4},-2.17,-.17,E::Park,7);
    closeUp("wing",{-5,10,7},dyn::pi,-1.35,E::Park,7);
    s.walking=false;s.rig->selectView(0);
    shot("dark",E::Dark,.74,.27,.85);
    shot("park",E::Park,.74,.27,.85);
    shot("front",E::Taxi,2.65,.12,.92);
    shot("work",E::Work,.28,.2,.8);
    shot("taxi",E::Taxi,0,.25,0);
    s.pages[0]=9;s.ext.tab=1;shot("panel",E::Landing,0,-.14,0);
    s.ext.tab=2;shot("aim",E::Landing,0,-.14,0);
    s.innerWanted=s.outerWanted=true;s.mechanisms(11);s.mechanisms(11);
    shot("ramp",E::Park,.44,.12,.66);
    s.innerWanted=s.outerWanted=false;s.mechanisms(11);s.mechanisms(11);
    s.origin.alt+=35;s.clearanceM+=35;
    shot("landing",E::Landing,.69,.46,1.4);
    s.ext.point(E::Down);shot("down",E::Flight,.68,.41,1.4);
    s.ext.point(E::Forward);s.updateExterior(.01);s.ext.point(E::Track);s.acquireGround(w);
    if(!s.ext.tracking)throw runtime_error("Ground acquisition");
    shot("track",E::Flight,0,.10,0);
    g.weather.presetAir(5);g.weather.ceilingM=2150;g.weather.visibilityKm=.8;g.weather.confined=false;
    shot("fog",E::Landing,2.34,.1,1.35);g.weather.presetAir(0);
    s.origin.alt=350000;s.clearanceM=349000;s.ext.search=false;s.vehicle.spool=.9;
    shot("space",E::Space,.78,.32,.85);
    for(auto id:{"coprim","jezmesa","huygens"}){
        opts.selectLocation(placeIndex(id));auto &place=places[opts.location];
        World body(place.body);body.init(g,place.lon,place.lat);
        pilot::Scene other;other.init(opts,body,actor);auto &ship=*other.driver();
        ship.ext.select(E::Work);ship.cabin.select(2);ship.mechanisms(2);
        other.mode="Follow";other.azimuth=.56;other.elevation=.23;other.distanceScale=.83;
        other.draw(view,g,body,false);view.hour=7;
        g.render(target.Get(),view.frame(body,1.6f,0));
        if(g.lights.size()<6 || g.opticalSources.empty())throw runtime_error("Missing site lights");
        dump(g,target,string("build/ext-")+id+".rgba");cout<<id<<" exterior passed"<<endl;
    }
    return 0;
}
