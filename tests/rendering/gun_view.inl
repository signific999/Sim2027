if(mode=="--gun-view"){
    config.selectScenario("MustangRange.xml");
    config.effectDetail=3;
    actor.load("actors/Actor1.XML");
    scene.init(config,world,actor);
    scene.hours=12+7;
    auto target=gpu.make({D3D12_RESOURCE_DIMENSION_TEXTURE2D,0,1280,720,1,1,gpu.format,{1,0},
        D3D12_TEXTURE_LAYOUT_UNKNOWN,D3D12_RESOURCE_FLAG_ALLOW_RENDER_TARGET},D3D12_RESOURCE_STATE_COMMON);
    input::value[input::GunSafety]=input::value[input::GunTrigger]=1;
    camera=scene.driver()->origin;
    for(int i=0;i<46;i++)scene.update({},1./60,world,camera,false,0,0);
    cout<<scene.status(world)<<endl;
    for(string modeName:{"Follow","Normal"}){
        scene.mode=modeName;
        scene.draw(camera,gpu,world,false);
        if(gpu.sprites.empty())throw runtime_error("Missing gun effects");
        auto frame=camera.frame(world,16.f/9,0);
        for(int i=0;i<5;i++)gpu.render(target.Get(),frame);
        dump(gpu,target,"build/guns-"+modeName+".rgba");
    }
    scene.viewed=scene.drone.id;
    scene.mode="Follow";
    input::value[input::GunSafety]=input::value[input::GunTrigger]=0;
    scene.elevation=.53;scene.azimuth=.7;scene.distanceScale=.8;
    auto &d=scene.drone;
    for(int j=0;j<6;j++){
        pilot::Scene::AirTarget::Mark mark;
        double t=2;
        if(d.intersect({-.1+j*.11,2.+j*.17,3},{0,0,-6},t,mark))d.strike(mark);
    }
    for(int j=0;j<12;j++)scene.update({},1./60,world,camera,false,0,0);
    scene.draw(camera,gpu,world,false);
    for(int i=0;i<5;i++)gpu.render(target.Get(),camera.frame(world,16.f/9,0));
    dump(gpu,target,"build/guns-Target.rgba");
    pilot::Scene::AirTarget::Mark motor;
    double first=2;
    if(!d.intersect({2,0,3},{0,0,-6},first,motor))throw runtime_error("Missing engine skin");
    d.strike(motor);
    scene.azimuth=1.1;scene.elevation=.32;scene.distanceScale=1.4;
    for(int j=0;j<36;j++)scene.update({},1./60,world,camera,false,0,0);
    scene.draw(camera,gpu,world,false);
    for(int i=0;i<5;i++)gpu.render(target.Get(),camera.frame(world,16.f/9,0));
    dump(gpu,target,"build/guns-Smoke.rgba");
    config.selectScenario("LightningRange.xml");
    scene.init(config,world,actor);
    scene.hours=19;
    camera=scene.driver()->origin;
    auto captureTwin=[&](string file,int frames){
        for(int i=0;i<frames;i++)scene.update({},1./60,world,camera,false,0,0);
        scene.draw(camera,gpu,world,false);
        for(int i=0;i<5;i++)gpu.render(target.Get(),camera.frame(world,16.f/9,0));
        dump(gpu,target,"build/Lightning-"+file+".rgba");
        cout<<scene.status(world)<<endl;
    };
    scene.mode="Follow";scene.azimuth=2.3;scene.elevation=.24;
    input::value[input::GunSafety]=input::value[input::AllGunsTrigger]=1;
    captureTwin("guns",2);
    input::value[input::GunSafety]=input::value[input::AllGunsTrigger]=0;
    // Isolate the left engine failure from wing hits during the gun capture.
    scene.init(config,world,actor);
    scene.hours=19;
    scene.viewed=scene.drone.id;
    scene.azimuth=.95;scene.elevation=.42;
    auto &n=scene.drone.sides[0];
    first=2;
    if(!scene.drone.intersect({1,n.hub.y,3},{0,0,-6},first,motor))throw runtime_error("Missing nacelle skin");
    for(int i=0;i<3;i++)scene.drone.strike(motor,true);
    captureTwin("engine",205);
    for(string type:{"F14B","F15D","F16"}){
        config.selectScenario(type+"Range.xml");
        scene.init(config,world,actor);
        scene.hours=19;
        camera=scene.driver()->origin;
        input::value[input::GunSafety]=input::value[input::GunTrigger]=1;
        for(int i=0;i<21;i++)scene.update({},1./60,world,camera,false,0,0);
        auto shot=[&](string view){
            scene.draw(camera,gpu,world,false);
            if(view=="HUD"&&!any_of(gpu.meshes.begin(),gpu.meshes.end(),[](auto &m){
                return m.combiner&&m.optics[2].x==2&&m.optics[2].z>.99f;
            }))throw runtime_error(type+" missing HUD gun state");
            auto frame=camera.frame(world,16.f/9,0);
            for(int i=0;i<5;i++)gpu.render(target.Get(),frame);
            dump(gpu,target,"build/"+type+"-"+view+".rgba");
            cout<<type<<" "<<view<<scene.status(world)<<endl;
        };
        scene.mode="Normal";shot("HUD");
        scene.mode="Follow";scene.azimuth=type=="F15D"?-2.25:2.25;
        scene.elevation=.35;scene.distanceScale=.68;shot("gun");
        input::value[input::GunSafety]=input::value[input::GunTrigger]=0;
        for(int i=0;i<45;i++)scene.update({},1./60,world,camera,false,0,0);
        cout<<type<<" live burst "<<scene.status(world)<<endl;
        if(!scene.drone.total())throw runtime_error(type+" missed practice aircraft");
        scene.init(config,world,actor);
        scene.hours=19;
        auto &jet=scene.drone;
        auto hub=jet.sides[0].hub;
        first=2;
        if(!jet.intersect({hub.x+.5,hub.y,-4},{0,0,8},first,motor))
            throw runtime_error("Jet surface missing");
        for(int i=0;i<3;i++)jet.strike(motor,true);
        scene.viewed=jet.id;
        scene.azimuth=.82;scene.elevation=.42;scene.distanceScale=1.1;
        for(int i=0;i<195;i++)scene.update({},1./60,world,camera,false,0,0);
        if(scene.units[jet.id].sim->rig->engines[jet.sides[0].engine].enabled)
            throw runtime_error(type+" expected engine shutdown");
        shot("failure");
    }
    return 0;
}
