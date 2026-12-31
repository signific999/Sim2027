if(earthFlight){
    const bool stereo=string(argv[3])!="desktop";
    const UINT width=stereo?1648:1920,height=stereo?1776:1080;
    ComPtr<ID3D12Resource> target;
    if(!vr)target=gpu.make({D3D12_RESOURCE_DIMENSION_TEXTURE2D,0,width,height,1,1,gpu.format,{1,0},
        D3D12_TEXTURE_LAYOUT_UNKNOWN,D3D12_RESOURCE_FLAG_ALLOW_RENDER_TARGET},D3D12_RESOURCE_STATE_COMMON);
    ComPtr<IDXGIAdapter3> adapter;
    DX(gpu.factory->EnumAdapterByLuid(gpu.dev->GetAdapterLuid(),IID_PPV_ARGS(&adapter)));
    pilot::Scene test;
    pilot::Actor pilotActor;
    test.init(config,world,pilotActor);
    Camera start=test.walker;
    // Initial conditions only. No camera or aircraft corrections after release.
    const bool phaseFlight=exercise!="slc" && exercise!="oahu";
    double glide=0;
    if(!phaseFlight){
        start.alt=exercise=="slc"?2850:1700;
        start.yaw=(exercise=="slc"?285:290)*rad;
    }else if(exercise=="downtown"){
        start.alt=1640;
        start.yaw=15*rad;
    }else if(exercise=="wasatch"){
        start.alt=3800;
        start.yaw=260*rad;
    }else if(exercise=="coast"){
        start.lon=-157.897;start.lat=21.298;
        start.alt=310;start.yaw=118*rad;
    }else if(exercise=="deck"){
        start.alt=2880;start.yaw=285*rad;glide=6*rad;
    }else{
        start.translate(-sin(start.yaw)*2200,-cos(start.yaw)*2200);
        start.alt=1510;glide=-3*rad;
    }
    auto jet=make_shared<fleet::Session>("F15D",start,world,"",true);
    if(glide){
        auto &body=jet->vehicle.body;
        auto tilt=dyn::Q::rotation(dyn::V{cos(start.yaw),-sin(start.yaw),0}*glide);
        body.velocity=tilt.rotate(body.velocity);
        body.attitude=tilt*body.attitude;
    }
    test.units.push_back({"F15D",jet,false});
    test.occupied=test.viewed=0;
    test.mode="Normal";
    test.hours=!phaseFlight?12:exercise=="kslc34r"?7:exercise=="coast"?22:19;
    if(phaseFlight)gpu.weatherEpoch=test.hours;
    input::focused=false;
    test.draw(camera,gpu,world,stereo);
    warmEarthView(gpu,camera,world,vr?xr->sizes[0].recommendedImageRectWidth:width,
                  vr?xr->sizes[0].recommendedImageRectHeight:height,stereo);
    filesystem::create_directories("build-earth/flight");
    string path=string("build-earth/flight/")+(planet::earth::shared?"shared-":"classic-")+argv[2]+"-"+argv[3]+
        (argc==6?string("-")+argv[5]:"")+
        (planet::earth::shared && stereo && planet::earth::balancedStereoClouds?"-balanced":"")+
        (planet::earth::shared && planet::earth::prewarm?"-warm":"")+(trace?"-profile":"")+".csv";
    if(hardwareFlight){
        path=(filesystem::path(argv[6])/filesystem::path(path).filename()).string();
    }else if(phaseFlight){
        auto dir=string("build-earth/phase1/")+(argc==6 && string(argv[5])=="low"?"low/":"normal/")+
                 (planet::earth::shared?"shared/":"classic/");
        filesystem::create_directories(dir);
        path=dir+filesystem::path(path).filename().string();
    }
    ofstream log(path);
    if(!log)throw runtime_error("Failed to open Earth flight CSV");
    log<<"frame,time_s,lon,lat,alt_m,agl_m,speed_mps,update_ms,scene_ms,stream_ms,gpu_ms,frame_ms,local_mib,policy_mib,utah_skip,island_skip,windows,published,discarded,uploaded,xr_period_ms,xr_missed,sun_y,cloud_quality,wet\n";
    using Clock=chrono::steady_clock;
    auto ms=[](auto a,auto b){return chrono::duration<double,milli>(b-a).count();};
    auto last=Clock::now();
    double t=0;
    int n=0;
    while(t+1e-7<flightSeconds){
        const double dt=vr && xr->period>0?min(.1,xr->period*.001):1./(stereo?90:60);
        auto begin=Clock::now();
        if(trace)trace->begin(begin,argv[2],t+1e-7>=2);
        world.waterTime+=dt;
        test.update({},dt,world,camera,stereo,0,0);
        auto updated=Clock::now();
        test.draw(camera,gpu,world,stereo);
        auto drawn=Clock::now();
        world.stream(gpu,camera.lon,camera.lat,camera.alt,false,camera.viewZoom);
        auto streamed=Clock::now();
        auto base=camera.frame(world,float(width)/height,float(t+dt),stereo);
        double cost=0;
        if(vr){
            const auto count=xr->submitted;
            while(xr->submitted==count){
                if(!xr->draw(gpu,base,cost) || ms(last,Clock::now())>15000){
                    cout<<"OpenXR stopped or timed out after "<<xr->submitted<<" submissions"<<endl;
                    return 2;
                }
            }
        }else if(stereo){
            for(int i=0;i<2;++i){
                XrView v{XR_TYPE_VIEW};
                float yaw=.18f*sin(.018f*n),offset=i?.032f:-.032f;
                v.pose.orientation={0,sin(yaw),0,cos(yaw)};
                v.pose.position={offset*cos(2*yaw),0,-offset*sin(2*yaw)};
                v.fov={i?-.74f:-.86f,i?.86f:.74f,.8f,-.8f};
                cost+=gpu.render(target.Get(),XR::eyeFrame(base,v),i==1);
            }
        }else cost=gpu.render(target.Get(),base);
        last=Clock::now();
        if(trace){
            trace->updateEnd=drawn;
            trace->streamEnd=streamed;
            trace->end();
        }
        t+=dt;
        DXGI_QUERY_VIDEO_MEMORY_INFO usage{};
        DX(adapter->QueryVideoMemoryInfo(0,DXGI_MEMORY_SEGMENT_GROUP_LOCAL,&usage));
        const double speed=jet->vehicle.body.velocity.length();
        double agl=camera.alt-world.water(camera.lon,camera.lat).level;
        log<<setprecision(12)<<n++<<','<<t<<','<<camera.lon<<','<<camera.lat<<','<<camera.alt<<','<<agl<<','<<speed
           <<','<<ms(begin,updated)<<','<<ms(updated,drawn)<<','<<ms(drawn,streamed)<<','<<cost<<','<<ms(begin,last)
           <<','<<usage.CurrentUsage/1048576.<<','<<gpu.earthBudget<<','<<gpu.utahSkip<<','<<gpu.islandSkip
           <<','<<world.visibleTiles.size()<<','<<world.published<<','<<world.discarded<<','<<gpu.pagesUploaded
           <<','<<(vr?xr->period:0)<<','<<(vr?xr->missed:0)<<','<<base.sun.y<<','<<gpu.clouds<<','<<world.water(camera.lon,camera.lat).wet()<<'\n';
        if(!(agl>0 && speed>100 && isfinite(speed) && isfinite(agl)))
            throw runtime_error("Earth flight lost speed or clearance");
    }
    // Last right-eye or desktop image, outside the timed simulation.
    if(phaseFlight && !hardwareFlight && !vr)dump(gpu,target,path+".rgba");
    if(trace && !vr)dump(gpu,target,(trace->dir/"final.rgba").string());
    log.flush();
    if(!log || hypot(camera.lon-start.lon,camera.lat-start.lat)*111000<100*t)
        throw runtime_error("Earth flight log or motion failed");
    cout<<"F15D "<<n<<" frames in "<<t<<" simulated seconds, "<<path<<endl;
    return 0;
}
