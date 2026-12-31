if(mode=="--mercury-transfer-test"){
    auto target=gpu.make({D3D12_RESOURCE_DIMENSION_TEXTURE2D,0,1280,768,1,1,gpu.format,{1,0},
        D3D12_TEXTURE_LAYOUT_UNKNOWN,D3D12_RESOURCE_FLAG_ALLOW_RENDER_TARGET},D3D12_RESOURCE_STATE_COMMON);
    flight.select(world,gpu,Body::Earth);
    camera.enter(placeIndex("runway"),world,7);
    camera.alt=9000000;
    flight.preload(world,gpu);
    double t=0;
    weak_ptr<roaming::Source> previous;
    weak_ptr<const void> regions;
    uint64_t first=0;
    for(Body dest:{Body::Mercury,Body::Titan,Body::Mercury,Body::Earth}){
        flight.start(camera,world,dest,t,false);
        if(!flight.active)throw runtime_error("Transfer start");
        for(int j=1;j<=72;j++){
            t+=.5;
            auto before=world.body;
            auto start=chrono::steady_clock::now();
            flight.step(camera,world,gpu,t,.5,false);
            if(before!=world.body)
                cout<<"World switch ms "<<chrono::duration<double,milli>(chrono::steady_clock::now()-start).count()<<endl;
            if(!isfinite(camera.alt))throw runtime_error("Transfer altitude");
            if(j%18==0)gpu.render(target.Get(),camera.frame(world,1280.f/768,float(t)));
        }
        if(flight.active||world.body!=dest||camera.planet!=dest||!previous.expired()||!regions.expired())throw runtime_error("Transfer ownership");
        for(auto &cached:flight.resident){
            if(cached.world)throw runtime_error("Retained inner world");
            for(auto &map:cached.maps)if(map)throw runtime_error("Retained inner texture");
        }
        uint64_t bytes=0;
        for(int i=23;i<=27;i++)if(gpu.textures[i]){
            auto d=gpu.textures[i]->GetDesc();
            bytes+=gpu.dev->GetResourceAllocationInfo(0,1,&d).SizeInBytes;
        }
        if(planet::earth::shared){
            for(int slot:{8,9,12,13,14,15,30,49,50,73,74}){
                if(bool(gpu.textures[slot])!=(dest==Body::Earth))
                    throw runtime_error("Incorrect Earth residency at transfer");
            }
        }
        if(dest==Body::Mercury){
            if(!world.native->mercurySurvey||!world.native->survey||!bytes||(first&&first!=bytes))
                throw runtime_error("Mercury survey residency");
            if(bytes>256ull*1024*1024)throw runtime_error("Mercury atlas exceeds 256 MiB");
            regions=world.native->regionalStream.owner;
            first=bytes;
            previous=world.native->survey;
        }
        cout<<"Arrived at "<<bodyNames[int(dest)]<<" atlas bytes "<<bytes<<endl;
    }
    return 0;
}
if(mode=="--space-test"){
    auto target=gpu.make({D3D12_RESOURCE_DIMENSION_TEXTURE2D,0,1440,900,1,1,gpu.format,{1,0},
        D3D12_TEXTURE_LAYOUT_UNKNOWN,D3D12_RESOURCE_FLAG_ALLOW_RENDER_TARGET},D3D12_RESOURCE_STATE_COMMON);
    auto capture=[&](string name,double t=0){
        auto f=camera.frame(world,1.6f,float(t));
        gpu.render(target.Get(),f);
        dump(gpu,target,"build/space-"+name+".rgba");
    };
    camera.enter(placeIndex("runway"),world,7);
    camera.yaw=0;camera.pitch=-90*rad;
    for(int h:{7200,45000,650000,9000000}){
        camera.alt=h;capture("city"+to_string(h));
        if(h==7200){
            auto pixels=readFile("build/space-city7200.rgba");
            int warm=0;
            for(size_t j=0;j<pixels.size();j+=4)
                if(uint8_t(pixels[j])>110 && uint8_t(pixels[j])>uint8_t(pixels[j+2])*1.25)warm++;
            if(warm<15000)throw runtime_error("Missing night light clusters");
        }
    }
    camera.yaw=1.83;camera.pitch=-.24;camera.alt=2500;
    capture("valley");
    flight.preload(world,gpu);
    auto portrait=[&](int id,string name){
        double phase=-2,best=0;
        for(int j=0;j<80;j++){
            camera.hour=12*j;
            auto sys=SpaceFlight::systemAt(camera,0);
            auto v=sys.center[id];
            double lit=v.unit().dot((v-sys.center[int(camera.planet)]).unit());
            if(lit>phase){phase=lit;best=camera.hour;}
        }
        camera.hour=best;
        auto f=camera.frame(world,1.6f,0);
        auto center=f.solar[id*5];
        camera.yaw=atan2(center.x,center.z);camera.pitch=asin(center.y);
        camera.viewZoom=.46/center.w;
        capture(name);
        auto pixels=readFile("build/space-"+name+".rgba");
        int low=255,high=0;
        for(int y=270;y<630;y+=3)for(int x=540;x<900;x+=3){
            int value=uint8_t(pixels[4*(1440*y+x)+1]);
            low=min(low,value);high=max(high,value);
        }
        if(high-low<30)throw runtime_error("Missing globe detail: "+name);
        camera.viewZoom=1;
    };
    camera.alt=9000000;
    portrait(1,"moon");
    double t=0;
    for(Body targetBody:{Body::Moon,Body::Mars,Body::Earth}){
        flight.start(camera,world,targetBody,t,false);
        if(!flight.active)throw runtime_error("Transfer start");
        for(int j=1;j<=72;j++){
            t+=.5;
            flight.step(camera,world,gpu,t,.5,false);
            if(camera.alt<100000 || !isfinite(camera.alt))throw runtime_error("Transfer altitude");
            if(j%6==0 || j==35 || j==37)capture(string(bodyNames[int(targetBody)])+to_string(j),t);
        }
        if(flight.active || world.body!=targetBody || abs(camera.alt-1.2*bodyRadius(targetBody))>1)
            throw runtime_error("Transfer arrival");
        cout<<"Arrived at "<<bodyNames[int(world.body)]<<endl;
        if(targetBody==Body::Moon)portrait(0,"earth");
    }
    return 0;
}
