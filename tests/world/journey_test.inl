if(mode=="--journey-test"){
    using Clock=chrono::steady_clock;
    auto ms=[](auto since){return chrono::duration<double,milli>(Clock::now()-since).count();};
    const string root=string("build-earth/journey/")+(planet::earth::shared?"shared-":"classic-")+
                      to_string(planet::earth::limitMiB)+(balancedJourney?"-balanced/":"/");
    filesystem::create_directories(root);
    ofstream log(root+"frames.csv");
    log<<"cycle,body,phase,step,alt_m,update_ms,stream_ms,gpu_ms,wall_ms,local_mib,private_mib,budget_mib,staged,ready,wait_ms,utah_skip,windows,patch\n";
    auto target=gpu.make({D3D12_RESOURCE_DIMENSION_TEXTURE2D,0,1280,768,1,1,gpu.format,{1,0},
        D3D12_TEXTURE_LAYOUT_UNKNOWN,D3D12_RESOURCE_FLAG_ALLOW_RENDER_TARGET},D3D12_RESOURCE_STATE_COMMON);
    int cycle=0;
    double t=0;
    camera.enter(placeIndex("slc"),world,19);
    auto draw=[&](const char* phase,int i,double dt){
        auto begin=Clock::now();
        Body before=world.body;
        if(flight.active){
            t+=dt;
            flight.step(camera,world,gpu,t,dt,false);
        }
        double update=ms(begin);
        flight.stream(camera,world,gpu);
        double stream=ms(begin)-update;
        bool sw=before!=world.body;
        auto f=camera.frame(world,1280.f/768,float(flight.active?t:0));
        if(planet::earth::shared && world.native && world.native->surface && camera.alt>=90000 && !f.backdropOnly)
            throw runtime_error("Journey orbital frame used a stale local chart");
        if(!isfinite(camera.alt)||camera.planet!=world.body)throw runtime_error("Bad journey camera");
        gpu.beginObjects();
        double cost=gpu.render(target.Get(),f);
        double elapsed=ms(begin);
        PROCESS_MEMORY_COUNTERS_EX info{sizeof(info)};
        if(!GetProcessMemoryInfo(GetCurrentProcess(),reinterpret_cast<PROCESS_MEMORY_COUNTERS*>(&info),sizeof(info)))
            throw runtime_error("Journey process measurement failed");
        gpu.measureEarth();
        log<<setprecision(10)<<cycle<<','<<bodyNames[int(world.body)]<<','<<(sw?"switch":phase)<<','<<i<<','
           <<camera.alt<<','<<update<<','<<stream<<','<<cost<<','<<elapsed<<','<<gpu.earthUsage<<','
           <<info.PrivateUsage/1048576.<<','<<gpu.earthBudget<<','<<flight.prefetched<<','<<flight.readyAtSwitch<<','
           <<flight.waitMs<<','<<gpu.utahSkip<<','<<world.visibleTiles.size()<<','<<world.patch.active<<'\n';
        if(sw)cout<<cycle<<" "<<bodyNames[int(world.body)]<<" switch "<<update<<" ms, staged "<<flight.prefetched
                  <<", ready "<<flight.readyAtSwitch<<", waited "<<flight.waitMs<<" ms"<<endl;
    };
    double firstGround=0;
    planet::earth::Selection firstWindows;
    int firstMip=0;
    auto visit=[&](const char* name){
        camera.enter(placeIndex(name),world,19);
        double ground=world.ground(camera.lon,camera.lat);
        camera.alt=ground+850;
        camera.pitch=-40*rad;
        for(int i=0;i<=100;i++){
            Sleep(8);
            camera.alt=ground+850+400000*pow(1-i/100.,4);
            draw("descent",i,0);
        }
        auto settle=Clock::now();
        int count=0;
        do{
            draw("settle",count++,0);
            if(ms(settle)>60000)throw runtime_error("Journey surface timeout");
        }while(world.roadWork.valid()||world.pavementWork.valid()||world.job.valid()||world.tileWork.valid()||world.patchWork.valid()||world.detailWork.valid()||
               (world.native&&world.native->pending.valid()&&count<30));
        for(int i=0;i<12;i++)draw("surface",i,0);
        if(world.body==Body::Earth){
            ground=world.ground(camera.lon,camera.lat);
            if(!cycle){firstGround=ground;firstWindows=world.visibleTiles;firstMip=gpu.utahSkip;}
            if(abs(firstGround-ground)>.01||firstWindows!=world.visibleTiles||firstMip!=gpu.utahSkip||
               !world.patch.active||gpu.atlasMaps||!gpu.textures[3]||!gpu.textures[8]||
               (planet::earth::shared && (!gpu.textures[73]||!gpu.textures[74])))
                throw runtime_error("Earth return detail mismatch");
        }
        if(outerWorld(world.body)&&(!world.native||!world.native->surface||!world.native->page))
            throw runtime_error("Missing atlas surface");
        dump(gpu,target,root+to_string(cycle)+"-"+name+".rgba");
        log.flush();
        cout<<"Visited "<<name<<" GPU MiB "<<gpu.earthUsage<<endl;
    };
    visit("slc");
    for(cycle=1;cycle<=3;++cycle){
        for(auto name:{"caloris","maxwell","jezero","huygens","slc"}){
            const auto& stop=places[placeIndex(name)];
            auto dest=stop.body;
            weak_ptr<const void> oldSurvey,oldRegions,oldBase=world.base.file;
            if(world.native){
                oldSurvey=world.native->survey;
                oldRegions=world.native->regionalStream.owner;
            }
            double low=camera.alt;
            for(int i=1;i<=30;i++){
                camera.alt=lerp(low,900000.,i/30.);
                draw("departure",i,0);
            }
            flight.start(camera,world,dest,t,false,0,stop.lon,stop.lat,true);
            if(!flight.active)throw runtime_error("Journey transfer rejected");
            for(int i=1;i<=288;i++){
                Sleep(8);
                draw("transit",i,.125);
            }
            if(flight.active||world.body!=dest||flight.arrival.valid())throw runtime_error("Journey arrival failed");
            if(flight.retiring.valid())flight.retiring.get();
            if(!oldSurvey.expired()||!oldRegions.expired()||!oldBase.expired())throw runtime_error("Retained world data");
            for(auto& r:flight.resident){
                if(r.world)throw runtime_error("Retained world");
                for(auto& m:r.maps)if(m)throw runtime_error("Retained map");
            }
            if(planet::earth::shared && dest!=Body::Earth)
                for(int slot:{8,9,10,11,12,13,14,15,30,49,50,73,74})
                    if(gpu.textures[slot])throw runtime_error("Retained Earth layer");
            visit(name);
        }
    }
    if(!log)throw runtime_error("Journey measurement failed");
    return 0;
}
