if(renderScout){
    actor.load("actors/Actor1.XML");
    auto capture=[&](string label){
        for(int i=0;i<3;i++){
            scene.draw(camera,gpu,world,false);
            gpu.render(target.Get(),camera.frame(world,16.f/9,0));
        }
        dump(gpu,target,"build/Scout-"+label+".rgba");
    };
    auto place=[&](fleet::Session &h,dyn::V local,dyn::V aim){
        scene.mode="Normal";scene.occupied=scene.viewed=-1;
        auto &eye=scene.walker;eye=h.origin;auto q=h.vehicle.body.attitude;
        auto offset=q.rotate(local);eye.translate(offset.x,offset.y);eye.alt+=offset.z;
        auto ray=q.rotate(aim-local);eye.yaw=atan2(ray.x,ray.y);eye.pitch=atan2(ray.z,hypot(ray.x,ray.y));
    };
    auto advance=[&](int frames){
        for(int i=0;i<frames;++i)scene.update(pilot::Actions{},1./60,world,camera,false,0,0);
    };
    config.selectScenario("CargoExchange.xml");
    scene.init(config,world,actor);
    auto &base=*scene.units[0].sim;
    base.cargo.request=7;advance(1);base.cargo.request=7;advance(180);
    if(!base.cargo.detached)throw runtime_error("Freight release: "+base.cargo.notice);
    base.origin.alt+=9;
    place(base,{18,28,-4},{0,0,-8});capture("freight");
    place(*scene.standby,{11,17,1},{0,0,-2});capture("parked");
    config.selectScenario("ScoutEarth.xml");scene.init(config,world,actor);
    auto &carrier=*scene.units[0].sim;
    carrier.cargo.request=1;advance(800);
    if(!carrier.cargo.aboard||carrier.cargo.coupled)throw runtime_error("Lift deployment: "+carrier.cargo.status);
    place(carrier,{1.9,9,-2.1},{0,0,-2.72});capture("deck");
    scene.occupied=scene.viewed=0;carrier.cargo.request=3;advance(970);
    if(carrier.cargo.port<7)throw runtime_error("Roll out: "+carrier.cargo.guidance);
    place(carrier,{5.5,14,-.7},{0,6,-2.6});capture("rollout");
    scene.occupied=scene.viewed=1;scene.mode="Normal";scene.centerLook();
    scene.elevation=.03;
    capture("driver");
    cout<<"Scout scene render passed"<<endl;
    return 0;
}