if(mode=="--effects-test"||mode=="--vapor-test"){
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
        if(name=="fire"||name=="F14B"||name=="vapor"){
            vector<double> times[2];
            auto saved=gpu.sprites;
            auto lights=gpu.lights;
            fx.detail=0;scene.draw(camera,gpu,world,false);
            auto baseLights=gpu.lights;
            fx.detail=3;
            for(int i=0;i<50;i++){
                if(i%2){gpu.sprites=saved;gpu.lights=lights;}
                else if(name=="vapor"){
                    gpu.sprites=saved;
                    erase_if(gpu.sprites,[](auto &v){return v.axis.w>=16;});
                    gpu.lights=lights;
                }else {gpu.sprites.clear();gpu.lights=baseLights;}
                double time=gpu.render(target.Get(),frame);
                if(i>=8)times[i%2].push_back(time);
            }
            for(auto &t:times){sort(t.begin(),t.end());cout<<t[t.size()/2]<<" ms ";}
        }
        cout<<name<<" "<<gpu.sprites.size()<<" instances"<<endl;
    };
    if(mode=="--vapor-test"){
#include "vapor_test.inl"
        return 0;
    }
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
    start("F15D");
    {
        auto &jet=*scene.driver();
        auto &v=jet.vehicle;
        auto saved=gpu.weather.ground;
        auto &g=gpu.weather.ground;
        g={};g.airport.enabled=true;g.airport.runway.water=4;
        auto oldWorld=world.roadWeather;world.roadWeather=g;
        advance(90);
        v.body.velocity=v.body.attitude.rotate(X)*62;
        for(auto &w:v.spec.wheels)if(w.load>0){
            w.groundSpeed=62;w.slipSpeed=9;
        }
        fx.pool.clear();fx.detail=2;
        for(int i=0;i<36;i++){
            jet.origin.translate(v.body.velocity.x/60,v.body.velocity.y/60);
            fx.update(scene.units,world,camera,1./60);
        }
        check(any_of(fx.pool.begin(),fx.pool.end(),[&](auto &p){return p.kind==fx.Spray && p.growth>1;}),
              "Missing fast aircraft spray");
        capture("runway-spray");
        auto sprites=gpu.sprites;
        auto selectGround=[&](int on){if(on)gpu.sprites=sprites;else gpu.sprites.clear();};
        const char *groundLabel="Aircraft wet rollout particles";
#include "tests/rendering/ground_benchmark.inl"
        g=saved;world.roadWeather=oldWorld;fx.pool.clear();
    }
    start("Bavaria");
    auto &s=*scene.driver();
    advance(60);
    {
        auto &v=s.vehicle;
        auto savedOrigin=s.origin;
        auto savedVelocity=v.body.velocity;
        auto savedWheels=v.spec.wheels;
        auto savedWeather=gpu.weather.ground;
        auto &g=gpu.weather.ground;
        g.mode=2;g.snow=0;g.wet=1;g.radius=0;
        v.body.velocity=v.body.attitude.rotate(X)*26;
        fx.pool.clear();fx.detail=2;
        for(auto &wheel:v.spec.wheels){
            wheel.load=v.body.mass*9.81/v.spec.wheels.size();
            wheel.surface=Surface::Pavement;wheel.groundSpeed=26;wheel.slipSpeed=0;
            wheel.tireSurface={1,0};
        }
        for(int i=0;i<36;i++){
            s.origin.translate(v.body.velocity.x/60,v.body.velocity.y/60);
            fx.update(scene.units,world,camera,1./60);
        }
        check(!fx.pool.empty() && fx.pool.size()<=fx.budget()/2,"Rolling spray count");
        for(auto &p:fx.pool)check((p.kind==fx.Spray||p.kind==fx.Drop) && p.gravity>0,"Rolling smoke");
        capture("spray");
        auto sprites=gpu.sprites;
        gpu.sprites.clear();
        auto frame=camera.frame(world,1.6f,0);
        gpu.render(target.Get(),frame);
        dump(gpu,target,"build/fx-no-spray.rgba");
        check(readFile("build/fx-spray.rgba")!=readFile("build/fx-no-spray.rgba"),"Invisible tire spray");
        auto selectGround=[&](int on){if(on)gpu.sprites=sprites;else gpu.sprites.clear();};
        const char *groundLabel="Tire spray vs no particles";
#include "tests/rendering/ground_benchmark.inl"
        s.origin=savedOrigin;v.body.velocity=savedVelocity;v.spec.wheels=savedWheels;
        g=savedWeather;fx.pool.clear();fx.detail=3;
        scene.draw(camera,gpu,world,false);
    }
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
    wheel.surface=Surface::Pavement;
    wheel.tireSurface={1,0};
    for(int i=0;i<60;i++)fx.update(scene.units,world,camera,1./60);
    check(!fx.pool.empty() && all_of(fx.pool.begin(),fx.pool.end(),[&](auto &p){return p.kind==fx.Spray;}),
          "Wet skid produced smoke");
    fx.pool.clear();
    wheel.tireSurface={1,1};
    for(int i=0;i<60;i++)fx.update(scene.units,world,camera,1./60);
    check(!fx.pool.empty() && all_of(fx.pool.begin(),fx.pool.end(),[&](auto &p){return p.kind==fx.Fragment;}),
          "Slush displacement");
    fx.pool.clear();wheel.tireSurface={0,1};
    for(int i=0;i<60;i++)fx.update(scene.units,world,camera,1./60);
    check(!fx.pool.empty() && fx.pool.front().gravity>0,"Snow displacement");
    fx.pool.clear();
    wheel.tireSurface={1,0};wheel.groundSpeed=0;
    fx.update(scene.units,world,camera,.1);
    check(fx.pool.empty(),"Parked tire spray");
    wheel.load=0;wheel.groundSpeed=25;
    fx.update(scene.units,world,camera,.1);
    check(fx.pool.empty(),"Unloaded tire spray");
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
    {
        pilot::Effects test;
        vector<pilot::Unit> empty;
        test.moisture.condensation=0;
        test.update(empty,world,camera,0);
        test.storeLaunch(camera,X*100);
        check(!test.pool.empty()&&!test.lamps.empty(),"Store launch flash");
        auto pos=camera;
        for(int i=0;i<90;++i){
            pos.translate(2,0);
            test.update(empty,world,pos,1./60);
            test.storeTrail(pos,X*120,X,1./60,false,1);
            test.storeTrail(pos,X*120,X,1./60,false,2);
        }
        check(test.trails.size()==2 && test.trails[0].points.size()>4 &&
              test.trails[0].points.size()<=68 && test.trails[0].points.front().p.x<-100,
              "Moving anchor or shared store trails");
        test.update(empty,world,pos,.1);
        check(test.jets.empty()&&!test.trails.empty(),"Smoke should outlive motor");
        test.storeBurst(pos,X*100,false,false);
        auto has=[&](auto kind){return any_of(test.pool.begin(),test.pool.end(),
                                              [&](auto &p){return p.kind==kind;});};
        check(has(test.Flame)&&has(test.Cloud)&&has(test.SkinChip)&&has(test.Glow),"Air burst layers");
        test.storeBurst(pos,{},true,true);
        check(has(test.Column)&&has(test.Foam)&&has(test.Ripple)&&has(test.Drop),"Water burst layers");
        for(int i=0;i<70;++i)test.update(empty,world,pos,.1);
        check(test.trails.empty()&&test.pool.empty(),"Store effect expiry");
        test.detail=0;
        test.storeLaunch(pos,{});
        test.storeTrail(pos,X*120,X,1./60,true,3);
        test.storeBurst(pos,{},true,false);
        check(test.trails.empty()&&test.pool.empty()&&test.lamps.empty()&&test.jets.empty(),"Store effects off");
    }
    return 0;
}
