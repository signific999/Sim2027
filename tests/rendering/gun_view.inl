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
    auto &d=scene.targetDamage();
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
    for(int i=0;i<40;i++)scene.update({},1./60,world,camera,false,0,0);
    scene.viewed=scene.drone.id;scene.azimuth=.75;scene.elevation=.4;
    captureTwin("live-impact",8);
    if(!scene.targetDamage().total())throw runtime_error("Lightning live burst missed");
    input::value[input::GunSafety]=input::value[input::AllGunsTrigger]=0;
    // Isolate the left engine failure from wing hits during the gun capture.
    scene.init(config,world,actor);
    scene.hours=19;
    scene.viewed=scene.drone.id;
    scene.azimuth=.95;scene.elevation=.42;
    auto &n=scene.targetDamage().sides[0];
    first=2;
    if(!scene.targetDamage().intersect({1,n.hub.y,3},{0,0,-6},first,motor))throw runtime_error("Missing nacelle skin");
    for(int i=0;i<3;i++)scene.targetDamage().strike(motor,true);
    captureTwin("engine",205);
    for(string name:{"Mustang","Lightning"}){
        config.selectScenario(name+"Breakup.xml");
        scene.init(config,world,actor);
        scene.hours=19;scene.mode="Follow";
        camera=scene.driver()->origin;
        scene.azimuth=name=="Mustang"?.45:-.45;scene.elevation=.66;scene.distanceScale=.8;
        auto &surface=scene.driver()->damage.surfaces.at(name=="Mustang"?0:1);
        auto capture=[&](string state){
            scene.draw(camera,gpu,world,false);
            for(int j=0;j<5;j++)gpu.render(target.Get(),camera.frame(world,16.f/9,0));
            dump(gpu,target,"build/"+name+"-"+state+".rgba");
        };
        for(int i=0;i<240&&!surface.detached;i++){
            scene.update({},1./60,world,camera,false,0,0);
            if(i==40)capture("bent");
        }
        if(!surface.detached)throw runtime_error("No separation");
        for(int i=0;i<12;i++)scene.update({},1./60,world,camera,false,0,0);
        capture("separated");
        config.selectScenario(name+"WingBreakup.xml");
        scene.init(config,world,actor);
        camera=scene.driver()->origin;
        scene.azimuth=name=="Mustang"?.45:-.45;scene.elevation=.4;scene.distanceScale=.8;
        for(int i=0;i<240;i++){
            scene.update({},1./60,world,camera,false,0,0);
            if(i==58)capture("buckle");
            auto &parts=scene.driver()->damage.surfaces;
            if(any_of(parts.begin(),parts.end(),[](auto &f){return f.binding.cap>=0&&f.age>.39;}))break;
        }
        capture("wing");
        scene.azimuth=name=="Mustang"?1.28:-1.28;
        scene.elevation=.12;scene.distanceScale=.55;
        for(int j=0;j<8;j++)scene.update({},1./60,world,camera,false,0,0);
        capture("fracture");
        scene.azimuth=name=="Mustang"?1.55:-1.55;
        scene.elevation=name=="Mustang"?-.16:-.085;
        scene.zoom=name=="Mustang"?1.45:2.05;
        scene.update({},1./60,world,camera,false,0,0);
        capture("spars");
        scene.zoom=1;
    }
    {
        config.selectScenario("F14BRange.xml");
        scene.init(config,world,actor);
        camera=scene.driver()->origin;
        scene.mode="Follow";scene.azimuth=1.6;scene.elevation=-.17;scene.distanceScale=.54;
        auto captureStores=[&](string suffix){
            scene.draw(camera,gpu,world,false);
            auto frame=camera.frame(world,16.f/9,0);
            for(int i=0;i<5;++i)gpu.render(target.Get(),frame);
            dump(gpu,target,"build/stores-"+suffix+".rgba");
        };
        scene.update({},1./60,world,camera,false,0,0);
        captureStores("loaded");
        auto &s=*scene.driver();
        s.gunsArmed=true;
        for(bool radar:{false,true}){
            auto &stores=s.rig->stores;
            auto it=find_if(stores.begin(),stores.end(),[&](auto &p){return p.radar==radar;});
            if(it==stores.end()||!s.releaseStore(int(it-stores.begin())))throw runtime_error("Missing preview store");
            for(int i=0;i<10;++i)scene.update({},1./60,world,camera,false,0,0);
        }
        for(int i=0;i<13;++i)scene.update({},1./60,world,camera,false,0,0);
        captureStores("release");
        scene.azimuth=-1.81;scene.elevation=-.48;scene.distanceScale=.67;
        captureStores("opposite");
    }
    for(string jet:{"F14B","F15D","F16"})for(int family:{0,1}){
        if(jet=="F16"&&family)continue;
        config.selectScenario(jet+"Range.xml");
        scene.init(config,world,actor);
        scene.hours=19;
        camera=scene.driver()->origin;
        scene.mode="Follow";scene.azimuth=1.03;scene.elevation=.22;scene.distanceScale=1.12;
        auto tick=[&](){scene.update({},1./60,world,camera,false,0,0);};
        auto press=[&](int action){
            input::value[action]=1;tick();
            input::value[action]=0;tick();
        };
        auto prefix=string("build/stores-")+(jet=="F14B"?string{}:jet+"-");
        auto capture=[&](string stage){
            scene.draw(camera,gpu,world,false);
            if(stage=="HUD"&&!any_of(gpu.meshes.begin(),gpu.meshes.end(),[&](auto &m){
                return m.combiner&&m.optics[2].x==-2&&m.optics[2].z==family+1&&m.optics[1].z>0;
            }))throw runtime_error(jet+" missing armed missile HUD cue");
            auto frame=camera.frame(world,16.f/9,0);
            for(int i=0;i<5;++i)gpu.render(target.Get(),frame);
            dump(gpu,target,prefix+(stage=="loaded"?string{}:family?"AIM7-":"AIM9-")+stage+".rgba");
        };
        auto &radar=*scene.driver()->rig->radar;
        if(radar.mode!=fleet::Awg9::Standby)radar.command(2);
        press(input::StoreSelect);
        if(family){
            press(input::StoreSelect);
            radar.command(2);
            radar.command(14);
            for(int i=0;i<4;++i)tick();
        }
        press(input::GunSafety);
        if(jet!="F14B"){
            scene.mode="Normal";
            scene.azimuth=0;scene.elevation=.28;
            if(jet=="F16"){
                for(int j=0;j<5&&scene.driver()->rig->flcs.page[1]!=4;++j)
                    scene.driver()->falconKeys([](int key){return key==input::FalconRight;});
                if(scene.driver()->rig->flcs.page[1]!=4)throw runtime_error("Missing SMS page");
            }
            capture("HUD");
            scene.mode="Follow";
            if(!family){
                scene.azimuth=1.95;scene.elevation=-.52;scene.distanceScale=.73;
                capture("loaded");
            }
            scene.azimuth=1.03;scene.elevation=.22;scene.distanceScale=1.12;
        }
        press(input::StoreRelease);
        if(scene.driver()->flights.empty())throw runtime_error("Missing live missile launch");
        for(int i=0;i<41;++i)tick();
        capture("trail");
        scene.viewed=scene.drone.id;scene.azimuth=1.98;scene.elevation=.34;scene.distanceScale=1.08;
        for(int i=0;i<360&&!scene.storeHits[family];++i)tick();
        if(!scene.storeHits[family]||!scene.targetDamage().total())
            throw runtime_error("Missing live missile damage");
        capture("flash");
        for(int i=0;i<6;++i)tick();
        capture("burst");
        for(int i=0;i<5;++i)tick();
        capture("aftermath");
    }
    for(string name:{"Tomcat","Eagle","Falcon"}){
        config.selectScenario(name+"WingBreakup.xml");
        scene.init(config,world,actor);
        camera=scene.driver()->origin;
        scene.mode="Follow";scene.azimuth=.4;scene.elevation=.61;scene.distanceScale=.83;
        auto captureJet=[&](string stage){
            scene.draw(camera,gpu,world,false);
            for(int j=0;j<5;j++)gpu.render(target.Get(),camera.frame(world,16.f/9,0));
            dump(gpu,target,"build/"+name+"-"+stage+".rgba");
        };
        auto &parts=scene.driver()->damage.surfaces;
        auto wing=find_if(parts.begin(),parts.end(),[](auto &f){return f.binding.cap>=0&&f.damage>0;});
        if(wing==parts.end())throw runtime_error("Missing damaged wing");
        for(int i=0;i<180&&wing->age<(name=="Tomcat"?.24:.38);i++){
            scene.update({},1./60,world,camera,false,0,0);
            if(i==40)captureJet("buckle");
        }
        if(!wing->detached)throw runtime_error("Jet wing did not separate");
        captureJet("wing");
    }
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
        if(!scene.targetDamage().total())throw runtime_error(type+" missed practice aircraft");
        scene.init(config,world,actor);
        scene.hours=19;
        auto &jet=scene.targetDamage();
        auto hub=jet.sides[0].hub;
        first=2;
        if(!jet.intersect({hub.x+.5,hub.y,-4},{0,0,8},first,motor))
            throw runtime_error("Jet surface missing");
        for(int i=0;i<3;i++)jet.strike(motor,true);
        scene.viewed=scene.drone.id;
        scene.azimuth=.82;scene.elevation=.42;scene.distanceScale=1.1;
        for(int i=0;i<195;i++)scene.update({},1./60,world,camera,false,0,0);
        if(scene.units[scene.drone.id].sim->rig->engines[jet.sides[0].engine].enabled)
            throw runtime_error(type+" expected engine shutdown");
        shot("failure");
    }
    if(world.buildings){
        // Aim at the middle of a broad city facade, several metres below the eave.
        auto &index=*world.buildings;
        for(auto &b:index.blocks){
            if(b.begin==b.end||b.altitude<1200||b.altitude>1600)continue;
            auto &f=index.faces[b.begin];
            if(f.roof||f.c.z> -17||f.c.z< -100)continue;
            dyn::V edge{f.b.x-f.a.x,f.b.y-f.a.y,0};
            if(edge.length()<24)continue;
            dyn::V outward{edge.y,-edge.x,0};
            outward=outward.unit();
            if(outward.y>-.65)continue;
            pilot::Scene sample;
            Camera at;
            at.lon=b.lon+(f.a.x+f.b.x)*.5/b.east;
            at.lat=b.lat+(f.a.y+f.b.y)*.5/b.north;
            at.alt=b.altitude-4;
            at.yaw=atan2(-outward.x,-outward.y);at.pitch=0;
            sample.hours=19;sample.walker=at;
            sample.walker.translate(outward.x*8,outward.y*8);
            sample.effects.anchor=at;
            for(int j=0;j<35;j++){
                if(j%6==0){
                    Camera p=at;
                    auto d=edge.unit()*((j-15)*.16)+outward*2;
                    p.translate(d.x,d.y);p.alt+=.5*sin(j*.4);
                    double t=2;bool roof=false;dyn::V n;
                    if(index.intersect(p.lon,p.lat,p.alt,outward*(-5),t,n,roof)){
                        p.translate(-5*t*outward.x,-5*t*outward.y);
                        sample.effects.buildingHit(p,n,roof,j>=18);
                    }
                }
                sample.effects.update(sample.units,world,at,1./60);
            }
            sample.draw(camera,gpu,world,false);
            for(int j=0;j<5;j++)gpu.render(target.Get(),camera.frame(world,16.f/9,0));
            dump(gpu,target,"build/hits-building.rgba");
            break;
        }
    }
    for(bool wet:{true,false}){
        pilot::Scene sample;
        Camera at;
        at.enter(placeIndex("runway"),world,19);
        if(wet){at.lon=-112.45;at.lat=41.1;}
        auto column=world.water(at.lon,at.lat);
        if(column.wet()!=wet)throw runtime_error("Bad surface fixture");
        at.alt=column.level;
        sample.hours=19;sample.walker=at;
        sample.walker.translate(0,-12);sample.walker.alt+=4;sample.walker.yaw=0;sample.walker.pitch=wet?-.19:-.23;
        sample.effects.anchor=at;
        sample.effects.detail=3;
        // Left to right, steep then shallow, .50 and 20 mm in each pair.
        if(wet)for(int i=0;i<4;i++){
            auto p=at;p.translate((i-1.5)*3.4-.5,0);
            sample.effects.surfaceHit(p,dyn::Z,dyn::Surface::Dirt,true,i%2,0,0,0,
                i<2?dyn::V{0,0,-500}:dyn::V{500,0,-90});
        }
        for(int j=0;j<(wet?14:26);j++){
            if(!wet&&j%5==0){
                auto p=at;p.translate((j-13)*.26,0);
                sample.effects.surfaceHit(p,dyn::Z,dyn::Surface::Pavement,wet,true);
            }
            sample.effects.update(sample.units,world,at,1./60);
        }
        sample.draw(camera,gpu,world,false);
        for(int j=0;j<5;j++)gpu.render(target.Get(),camera.frame(world,16.f/9,0));
        dump(gpu,target,wet?"build/hits-water.rgba":"build/hits-runway.rgba");
        if(wet){
            for(int j=0;j<46;j++)sample.effects.update(sample.units,world,at,1./60);
            sample.draw(camera,gpu,world,false);
            for(int j=0;j<5;j++)gpu.render(target.Get(),camera.frame(world,16.f/9,0));
            dump(gpu,target,"build/hits-foam.rgba");
        }
    }
    return 0;
}
