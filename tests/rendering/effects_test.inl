if(mode=="--effects-test"){
    using namespace dyn;
    auto check=[](bool v,const char *msg){if(!v)throw runtime_error(msg);};
    auto target=gpu.make({D3D12_RESOURCE_DIMENSION_TEXTURE2D,0,1440,900,1,1,gpu.format,{1,0},
                        D3D12_TEXTURE_LAYOUT_UNKNOWN,D3D12_RESOURCE_FLAG_ALLOW_RENDER_TARGET},
                        D3D12_RESOURCE_STATE_COMMON);
    config.selectLocation(placeIndex("runway"));
    config.effectDetail=3;
    auto &fx=scene.effects;
    auto start=[&](string name){
        config.vehicle=name;scene.init(config,world,actor);
        scene.elevation=.18;scene.azimuth=.47;scene.distanceScale=.85;
        scene.draw(camera,gpu,world,false);
        fx.update(scene.units,world,camera,0);
    };
    auto advance=[&](int n){
        for(int i=0;i<n;i++){
            scene.driver()->advance(1./60,world);
            fx.update(scene.units,world,camera,1./60);
        }
    };
    auto capture=[&](string name){
        scene.draw(camera,gpu,world,false);
        check(!gpu.sprites.empty(),"Missing instances");
        auto frame=camera.frame(world,1.6f,0);
        for(int i=0;i<4;i++)gpu.render(target.Get(),frame);
        dump(gpu,target,"build/fx-"+name+".rgba");
        if(name=="fire"||name=="F14B"){
            vector<double> times[2];
            auto saved=gpu.sprites;
            auto lights=gpu.lights;
            fx.detail=0;scene.draw(camera,gpu,world,false);
            auto baseLights=gpu.lights;
            fx.detail=3;
            for(int i=0;i<50;i++){
                if(i%2){gpu.sprites=saved;gpu.lights=lights;}
                else {gpu.sprites.clear();gpu.lights=baseLights;}
                double time=gpu.render(target.Get(),frame);
                if(i>=8)times[i%2].push_back(time);
            }
            for(auto &t:times){sort(t.begin(),t.end());cout<<t[t.size()/2]<<" ms ";}
        }
        cout<<name<<" "<<gpu.sprites.size()<<" instances"<<endl;
    };
    for(string name:{"F14B","F15D","Explorer"}){
        start(name);
        auto &s=*scene.driver();
        s.u.throttle=1;
        if(s.rig)for(auto &e:s.rig->engines)e.spool=1;
        advance(20);
        check(!fx.jets.empty()&&fx.jets[0].burn>.5,"No engine plume");
        capture(name);
        if(name=="F14B"){
            // Compare the same opaque scene with and without particles. Leave
            // the exhaust lights on so runway illumination cancels out.
            auto brightened=[&](string view){
                auto pixels=readFile("build/fx-"+view+".rgba");
                gpu.sprites.clear();
                gpu.render(target.Get(),camera.frame(world,1.6f,0));
                dump(gpu,target,"build/fx-base.rgba");
                auto base=readFile("build/fx-base.rgba");
                int count=0;
                for(size_t i=0;i<pixels.size();i+=4)
                    if(int(uint8_t(pixels[i]))-int(uint8_t(base[i]))>130)count++;
                return count;
            };
            check(brightened(name)>50,"Afterburners missing from rear view");
            scene.azimuth=pi+.16; scene.elevation=.078;scene.distanceScale=1.65;
            auto ao=gpu.ao;
            for(int level:{0,1}){
                gpu.ao=level;
                capture("front");
                check(brightened("front")<8,"Afterburners visible through F-14");
            }
            gpu.ao=ao;
        }
    }
    start("Bavaria");
    auto &s=*scene.driver();
    advance(60);
    fx.damage(0,s,{1.4,0,.55},1,true);
    advance(16);capture("impact");
    advance(140);capture("fire");
    for(int i=0;i<800;i++)fx.impact({0,0,0},{},1);
    check(fx.pool.size()==GPU::particleLimit,"Particle budget");
    fx.detail=0;advance(1);scene.draw(camera,gpu,world,false);
    check(gpu.sprites.empty()&&fx.pool.empty(),"Effect disable");
    config.effectDetail=1;
    config.selectScenario("Effects.xml");
    config.vehicle.clear();
    scene.init(config,world,actor);
    check(fx.sources.size()==1&&fx.sources[0].fire>0,"damage scenario");
    scene.draw(camera,gpu,world,false);
    for(int i=0;i<120;i++)fx.update(scene.units,world,camera,1./60);
    capture("scenario");
    auto &car=*scene.units[0].sim;
    fx.pool.clear();fx.sources[0].fire=0;
    auto &wheel=car.vehicle.spec.wheels.front();
    wheel.load=1000;wheel.slipSpeed=12;wheel.groundSpeed=15;
    for(auto surface:{Surface::Pavement,Surface::Dirt}){
        wheel.surface=surface;
        for(int i=0;i<60;i++)fx.update(scene.units,world,camera,1./60);
        check(!fx.pool.empty(),"wheel smoke and dust");fx.pool.clear();
    }
    wheel.load=0;
    car.immersion=.15;car.vehicle.body.velocity={0,0,-15};
    fx.update(scene.units,world,camera,1./60);
    check(!fx.pool.empty(),"water entry");
    car.immersion=0;car.vehicle.impactSpeed=17;
    fx.update(scene.units,world,camera,1./60);
    check(fx.sources[0].fire>0,"hard impact ignition");
    car.vehicle.impactSpeed=0;
    for(int i=0;i<600;i++)fx.update(scene.units,world,camera,.1);
    check(fx.pool.empty()&&fx.lamps.empty(),"effect expiry");
    fx.missile(camera,{},X,.18,1,.02);
    check(fx.jets.size()==1&&fx.jets.front().rocket,"projectile emitter");
    fx.hit(camera,{},1,true);
    check(!fx.pool.empty(),"impact event");
    return 0;
}
