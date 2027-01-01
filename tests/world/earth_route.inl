if(mode=="--earth-route"){
    if(argc!=3 && !phaseRoute && !qualificationRoute)throw runtime_error("--earth-route requires a replay file");
    ifstream input(argv[2]);
    if(!input)throw runtime_error("Missing Earth replay");
    string root=string("build-earth/")+(planet::earth::shared?"shared/":"classic/");
    if(phaseRoute)root=string("build-earth/phase1/")+argv[3]+"/"+(planet::earth::shared?"shared/":"classic/");
    const bool roadReplay=qualificationRoute && argc==5;
    const bool hawaiiReplay=roadReplay && string_view(argv[4])=="hawaii-roads";
    if(qualificationRoute)root=string(roadReplay && string_view(argv[4])=="swiss"?"build-earth/swiss/":hawaiiReplay?"build-earth/hawaii-roads/":roadReplay?"build-earth/road-regions/":"build-earth/phase5/")+argv[3]+"/"+(planet::earth::shared?"shared/":"classic/");
    filesystem::create_directories(root);
    auto target=gpu.make({D3D12_RESOURCE_DIMENSION_TEXTURE2D,0,1280,720,1,1,gpu.format,{1,0},
        D3D12_TEXTURE_LAYOUT_UNKNOWN,D3D12_RESOURCE_FLAG_ALLOW_RENDER_TARGET},D3D12_RESOURCE_STATE_COMMON);
    ComPtr<IDXGIAdapter3> adapter;
    DX(gpu.factory->EnumAdapterByLuid(gpu.dev->GetAdapterLuid(),IID_PPV_ARGS(&adapter)));
    gpu.earthTiming=true;
    ofstream log(root+"frames.csv");
    log<<"frame,case,lon,lat,alt,zoom,stream_ms,frame_ms,gpu_ms,local_mib,budget_mib,utah_skip,island_skip,ground,wet,capture,settle_ms,published,discarded,windows,policy_mib,pressure,patch_x,patch_y,patch_active,pages_uploaded,pages_copied,camera_ms,record_ms,submit_ms,completion_ms,forecast_m,regional_job,optical_job,dem_job,road_region,private_mib";
    if(roadReplay)log<<",road_tiles,road_job";
    log<<'\n';
    using Clock=chrono::steady_clock;
    auto ms=[](auto from){return chrono::duration<double,milli>(Clock::now()-from).count();};
    camera.enter(placeIndex("slc"),world,12);
    string line,name;
    int j=0;
    while(getline(input,line)){
        if(line.empty()||line.front()=='#')continue;
        istringstream row(line);
        double yaw,pitch,zoom,seconds;
        int capture;
        if(!(row>>name>>camera.lon>>camera.lat>>camera.alt>>yaw>>pitch>>camera.hour>>zoom>>seconds>>capture)
           || abs(camera.lon)>180 || abs(camera.lat)>90 || zoom<1 || zoom>128)
            throw runtime_error("Bad Earth replay row "+to_string(j));
        int pace=0;
        if(row>>pace && (pace<0 || pace>1000))throw runtime_error("Invalid replay pacing");
        if(pace)Sleep(pace);
        camera.yaw=yaw*rad;camera.pitch=pitch*rad;camera.viewZoom=zoom;
        double settle=0;
        if(capture==2){
            // Separately time a stationary readiness checkpoint. Do not
            // fold the wait into interactive streaming percentiles.
            auto hold=Clock::now();
            world.motion={};
            for(;;){
                world.stream(gpu,camera.lon,camera.lat,camera.alt,false,zoom);
                if(!world.roadWork.valid()&&!world.pavementWork.valid()&&!world.job.valid()&&!world.patchWork.valid()&&!world.detailWork.valid()&&!world.tileWork.valid())break;
                if(ms(hold)>60000)throw runtime_error("Earth detail did not settle");
                Sleep(2);
            }
            settle=ms(hold);
        }
        const bool hadSurvey=world.patch.active;
        auto start=Clock::now();
        world.stream(gpu,camera.lon,camera.lat,camera.alt,false,zoom);
        double stream=ms(start);
        auto frame=camera.frame(world,1280.f/720,float(seconds),false,false);
        if(planet::earth::shared){
            if(!hadSurvey && world.patch.active && !planet::earth::surveyVisible(camera.alt,zoom))
                throw runtime_error("Predicted survey published above its visibility threshold");
            if(world.patch.active && World::patchDistance(world.patch,camera.lon,camera.lat)>=1024)
                throw runtime_error("Out-of-coverage Earth patch");
            if(!world.patch.active && frame.patch.y<100)
                throw runtime_error("Retired patch still visible to GPU");
            if(capture==2 && camera.alt<50000 && !world.patch.active)
                throw runtime_error("Missing settled Earth patch");
            if(capture==2 && camera.alt<35000 && roads::region(camera.lon,camera.lat) &&
               world.residentRoads!=roads::regionAt(camera.lon,camera.lat,true,world.residentRoads))
                throw runtime_error("Wrong resident roads at settled approach");
        }
        gpu.beginObjects();
        auto recording=Clock::now();
        double cost=gpu.render(target.Get(),frame);
        auto done=Clock::now();
        auto spanMs=[](auto a,auto b){return chrono::duration<double,milli>(b-a).count();};
        double elapsed=spanMs(start,done);
        DXGI_QUERY_VIDEO_MEMORY_INFO usage{};
        DX(adapter->QueryVideoMemoryInfo(0,DXGI_MEMORY_SEGMENT_GROUP_LOCAL,&usage));
        PROCESS_MEMORY_COUNTERS_EX info{sizeof(info)};
        if(qualificationRoute){
            if(!j)cout<<"Earth first frame"<<endl;
            if(!GetProcessMemoryInfo(GetCurrentProcess(),reinterpret_cast<PROCESS_MEMORY_COUNTERS*>(&info),sizeof(info)))
                throw runtime_error("Route process measurement failed");
        }
        auto water=world.water(camera.lon,camera.lat);
        log<<setprecision(12)<<j<<','<<name<<','<<camera.lon<<','<<camera.lat<<','<<camera.alt<<','<<zoom<<','
           <<stream<<','<<elapsed<<','<<cost<<','<<usage.CurrentUsage/1048576.<<','<<usage.Budget/1048576.
           <<','<<gpu.utahSkip<<','<<gpu.islandSkip<<','<<water.level<<','<<water.wet()<<','<<capture<<','<<settle<<','<<world.published<<','<<world.discarded<<','<<world.visibleTiles.size()
           <<','<<gpu.earthBudget<<','<<world.pressure<<','<<world.patch.x<<','<<world.patch.y
           <<','<<world.patch.active<<','<<gpu.pagesUploaded<<','<<gpu.pagesCopied
           <<','<<spanMs(start,recording)-stream<<','<<spanMs(recording,gpu.drawReady)
           <<','<<spanMs(gpu.drawReady,gpu.earthSubmitted)<<','<<spanMs(gpu.earthSubmitted,done)
           <<','<<world.motion.planningHeight(zoom)<<','<<world.detailWork.valid()
           <<','<<world.tileWork.valid()<<','<<world.patchWork.valid()<<','<<int(world.residentRoads)<<','<<info.PrivateUsage/1048576.;
        if(roadReplay)log<<','<<world.roadTiles.size()<<','<<world.roadWork.valid();
        log<<'\n';
        if(capture){dump(gpu,target,root+to_string(j)+".rgba");log.flush();}
        ++j;
    }
    if(!j || !log)throw runtime_error("Empty Earth route or failed log");
    cout<<"Earth route "<<j<<" frames "<<root<<endl;
    return 0;
}
