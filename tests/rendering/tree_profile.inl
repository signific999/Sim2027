// Render exactly one production instance against an identical background.
// The shared-eye path preserves the supplied draw list. No diagnostic branch
// or readback is needed in the runtime shaders.
static int treeProfileTest()
{
    GPU gpu;
    gpu.density={3,0,0};
    gpu.init();
    gpu.pipeline();
    gpu.surfaceProfiles=surface_detail::defaults();
    gpu.surfaceDetail=2;
    World world(Body::Earth);
    Camera c;
    int entry=placeIndex("canyon");
    world.init(gpu,places[entry].lon,places[entry].lat,true);
    c.enter(entry,world,20);
    c.hour=19.0167;
    auto target=gpu.make({D3D12_RESOURCE_DIMENSION_TEXTURE2D,0,640,640,1,1,gpu.format,{1,0},
                          D3D12_TEXTURE_LAYOUT_UNKNOWN,D3D12_RESOURCE_FLAG_ALLOW_RENDER_TARGET},
                         D3D12_RESOURCE_STATE_COMMON);
    const string dir="build/tree-profile/";
    filesystem::create_directories(dir);
    gpu.beginObjects();
    gpu.clouds=0;
    // Turn off the highway toward the stand on its left. Compare against
    // the original card renderer in place, with shadows in both passes.
    c.yaw-=.97;
    c.pitch=.08;
    for(int step=0;step<=32;++step){
        c.alt=world.ground(c.lon,c.lat)+2.1;
        auto frame=c.frame(world,1,0);
        gpu.surfaceDetail=0;
        gpu.render(target.Get(),frame);
        dump(gpu,target,dir+"cards-"+to_string(step)+".rgba");
        gpu.surfaceDetail=2;
        gpu.render(target.Get(),frame);
        auto counts=gpu.clutterCounts();
        if(step%8==0)cout<<"Provo "<<step<<" m, close trees "<<counts[GPU::NearTrees]<<endl;
        dump(gpu,target,dir+"canyon-"+to_string(step)+".rgba");
        c.translate(sin(c.yaw),cos(c.yaw));
    }
    gpu.diagnosticTreeMeshes=true;
    gpu.shadowsEnabled=false;
    gpu.ao=0;
    gpu.surfaceWind={};
    c.alt=6200;
    c.pitch=0;
    c.yaw=0;
    Frame frame{};
    // Identical fixed light, packed terrain colour, root, scale and seed.
    // Include the full-density mesh on the near side of the normal handoff.
    using Draw=D3D12_DRAW_ARGUMENTS;
    array<Draw,GPU::BucketCount> args{};
    auto upload=gpu.buffer(sizeof(args)+sizeof(GPU::ClutterSample));
    auto capture=[&](string name,UINT group,UINT species,UINT seed,float distance,float angle){
        args.fill({});
        if(group<GPU::BucketCount)args[group]={group==GPU::Canopy?6u:576u,1,0,0};
        GPU::ClutterSample item={{distance*sinf(angle),-5.6f,distance*cosf(angle),
            float((species<<21)|(600u<<8)|seed)},0x304a37u,65535u};
        void *data;
        DX(upload->Map(0,nullptr,&data));
        memcpy(data,args.data(),sizeof(args));
        memcpy(static_cast<char*>(data)+sizeof(args),&item,sizeof(item));
        upload->Unmap(0,nullptr);
        gpu.begin();
        auto copy=[&](Resource &out,D3D12_RESOURCE_STATES state,size_t dst,size_t src,size_t bytes){
            gpu.barrier(out.Get(),state,D3D12_RESOURCE_STATE_COPY_DEST);
            gpu.list->CopyBufferRegion(out.Get(),dst,upload.Get(),src,bytes);
            gpu.barrier(out.Get(),D3D12_RESOURCE_STATE_COPY_DEST,state);
        };
        copy(gpu.arguments,D3D12_RESOURCE_STATE_INDIRECT_ARGUMENT,0,0,sizeof(args));
        if(group<GPU::BucketCount)
            copy(gpu.instances,D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE,
                 size_t(group)*GPU::capacity*sizeof(item),sizeof(args),sizeof(item));
        gpu.finish();
        gpu.render(target.Get(),frame,true);
        dump(gpu,target,dir+name+".rgba");
    };
    for(int view=0;view<5;view++){
        // Use a wider field of view for isolated boughs. Fit the whole
        // crown even from inside one tree height.
        c.viewZoom=view>=3?.45:1.;
        frame=c.frame(world,1,0);
        frame.sun={.36f,.8f,-.48f,frame.sun.w};
        float angle=view==1||view==4?1.17f:0.f;
        float distance=view>=3?7.9f:view==2?16.f:34.f;
        frame.right={cosf(angle),0,-sinf(angle),0};
        frame.forward={sinf(angle),0,cosf(angle),0};
        frame.up={0,1,0,0};
        string prefix=to_string(view)+"-";
        capture(prefix+"empty",GPU::BucketCount,0,0,distance,angle);
        for(UINT k=0;k<7;k++){
            UINT seed=60+25*k;
            auto stem=prefix+to_string(k);
            capture(stem+"-card",GPU::Canopy,k==6,seed,distance,angle);
            capture(stem+"-mesh",GPU::NearTrees,k==6,seed,distance,angle);
        }
    }
    cout<<"Tree profiles and canyon pass saved in "<<dir<<endl;
    return 0;
}

// Packed tree samples and camera bearings from the Wasatch approach review.
// Read back the real placement pass, including its per-cell LOD coverage.
static int evergreenTest()
{
    GPU gpu;
    gpu.density={1,0,2};
    gpu.init();
    gpu.pipeline();
    gpu.surfaceProfiles=surface_detail::defaults();
    gpu.surfaceDetail=2;
    World world(Body::Earth);
    Camera c;
    int entry=placeIndex("wasatch");
    world.init(gpu,places[entry].lon,places[entry].lat,true);
    c.enter(entry,world,20);
    c.hour=19.0167;
    c.alt=world.ground(c.lon,c.lat)+1.8;
    auto target=gpu.make({D3D12_RESOURCE_DIMENSION_TEXTURE2D,0,1600,1000,1,1,gpu.format,{1,0},
                          D3D12_TEXTURE_LAYOUT_UNKNOWN,D3D12_RESOURCE_FLAG_ALLOW_RENDER_TARGET},
                         D3D12_RESOURCE_STATE_COMMON);
    const string dir="build/evergreen/";
    filesystem::create_directories(dir);
    ofstream log(dir+"approach.csv");
    log<<"route,height_m,distance_m,mesh_fraction\n";
    gpu.beginObjects();
    gpu.clouds=0;
    struct Route { int route,density; UINT key; double bearing,east,north; };
    for(auto r:{Route{4,1,234509,112.5,-12.046,-26.677},Route{6,1,274570,112.5,-9.101,-27.295},
                Route{1,1,171789,292.5,-22.484,-.278},Route{0,2,231181,67.5,-38.429,83.019}}){
        gpu.density[0]=r.density;
        // Cards are frustum culled. Face the sample before reading its anchor.
        c.yaw=atan2(r.east,r.north);
        c.pitch=0;
        gpu.render(target.Get(),c.frame(world,1.6,0));
        auto trees=gpu.sampleClutter(GPU::NearTrees);
        auto farTrees=gpu.sampleClutter(GPU::Canopy);
        if(r.route==4){
            // Read the production compute output. Seasonal settings must
            // reach both sides of the handoff on the first rendered frame.
            auto checkSeason=[](const auto &batch,UINT expected){
                for(const auto &tree:batch)
                    if(((tree.fadeAndSeason>>16)&2047u)!=expected)
                        throw runtime_error("Unexpected tree snow/wetness");
            };
            checkSeason(trees,0);
            checkSeason(farTrees,0);
            auto saved=gpu.weather.ground;
            gpu.weather.ground.mode=2;
            gpu.weather.ground.line=0;
            gpu.weather.ground.wet=1;
            gpu.render(target.Get(),c.frame(world,1.6,0));
            checkSeason(gpu.sampleClutter(GPU::NearTrees),2047);
            checkSeason(gpu.sampleClutter(GPU::Canopy),2047);
            gpu.weather.ground=saved;
        }
        trees.insert(trees.end(),farTrees.begin(),farTrees.end());
        auto it=find_if(trees.begin(),trees.end(),[&](const auto &s){
            return UINT(s.data.w)==r.key && hypot(s.data.x-r.east,s.data.z-r.north)<.2;
        });
        if(it==trees.end())throw runtime_error("Missing Wasatch tree for route "+to_string(r.route));
        auto p=it->data;
        cout<<"Route "<<r.route<<" east "<<p.x<<" north "<<p.z<<endl;
        const double yaw=r.bearing*rad, dx=sin(yaw), dz=cos(yaw);
        const float height=(r.key>>8)*.02f;
        if(!gpu.sampleClutter(GPU::NearTrees).empty())throw runtime_error("Unexpected close tree mesh");
        for(int d:{49,44,42,40,38,36,34,31,28,25,22,19,16,13,10,7,4,2}){
            Camera eye=c;
            eye.translate(p.x-d*dx,p.z-d*dz);
            eye.alt=world.ground(eye.lon,eye.lat)+1.8;
            eye.yaw=yaw;
            eye.pitch=atan2(p.y+c.alt+height*.45-eye.alt,d);
            eye.viewZoom=1.22;
            gpu.render(target.Get(),eye.frame(world,1.6,0));
            auto cards=gpu.sampleClutter(GPU::Canopy);
            // Camera::translate advances on a sphere. The shader measures
            // the cell offset using WGS84 prime-vertical and meridian radii.
            const double s=sin(c.lat*rad), k=1-.00669438*s*s;
            const double prime=6378137/sqrt(k), altitude=p.y+c.alt;
            const double cameraRadius=bodyRadius(Body::Earth)+c.alt;
            const double east=p.x-(p.x-d*dx)*(prime+altitude)/cameraRadius;
            const double north=p.z-(p.z-d*dz)*(prime*.99330562/k+altitude)/cameraRadius;
            if(gpu.clutterCounts()[GPU::NearTrees] || none_of(cards.begin(),cards.end(),[&](auto s){
                return UINT(s.data.w)==r.key && hypot(s.data.x-east,s.data.z-north)<.04 && !(s.ground>>24);
            }))throw runtime_error("Missing photographic tree on route "+to_string(r.route)+" at "+to_string(d)+" m");
            log<<r.route<<','<<height<<','<<d<<','<<0<<'\n';
            dump(gpu,target,dir+"pine-"+to_string(r.route)+"-"+to_string(d)+".rgba");
        }

    }
    return 0;
}
