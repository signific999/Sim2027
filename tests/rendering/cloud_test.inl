if(mode=="--cloud-test"){
    const UINT side=cloudStress?3200:2160;
    auto target=gpu.make({D3D12_RESOURCE_DIMENSION_TEXTURE2D,0,side,side,1,1,gpu.format,{1,0},
        D3D12_TEXTURE_LAYOUT_UNKNOWN,D3D12_RESOURCE_FLAG_ALLOW_RENDER_TARGET},D3D12_RESOURCE_STATE_COMMON);
    if(argc==3 && string(argv[2])=="--iris"){
        gpu.autoExposure=true;gpu.eyeSeconds=.1f;
        gpu.clouds=0;
        gpu.beginObjects();
        Camera c;
        c.lon=-111.55;c.lat=40.43;c.alt=4800;c.pitch=-.55;c.yaw=-.35;
        auto shot=[&](string name,const Frame& frame,int frames=1){
            for(int i=0;i<frames;i++)gpu.render(target.Get(),frame);
            dump(gpu,target,"build/iris-"+name+".rgba");
            // Read back one R32_FLOAT texel. Keep the normal render path GPU only.
            gpu.begin();
            gpu.barrier(gpu.eyeAdaptation.Get(),D3D12_RESOURCE_STATE_ALL_SHADER_RESOURCE,D3D12_RESOURCE_STATE_COMMON);
            gpu.finish();
            ostringstream bytes;
            dump(gpu,gpu.eyeAdaptation,"",&bytes,true);
            gpu.begin();
            gpu.barrier(gpu.eyeAdaptation.Get(),D3D12_RESOURCE_STATE_COMMON,D3D12_RESOURCE_STATE_ALL_SHADER_RESOURCE);
            gpu.finish();
            float ev;memcpy(&ev,bytes.str().data(),sizeof(ev));
            cout<<name<<" EV "<<ev<<endl;
            if(!isfinite(ev) || abs(ev)>3.001)throw runtime_error("Exposure outside limits");
            return ev;
        };
        auto dawn=c.frame(world,1,0);
        dawn.sun={.99939f,.034899f,0,dawn.sun.w};
        shot("dawn",dawn);
        auto noon=dawn;noon.sun={.6f,.8f,0,noon.sun.w};
        gpu.eyeValid=false;
        shot("noon",noon);
        c.pitch=1.1;
        auto skyView=c.frame(world,1,0);skyView.sun=noon.sun;
        float bright=shot("sky",skyView,36);
        gpu.exposureLock=true;
        float held=shot("locked",dawn,4);
        if(held!=bright)throw runtime_error("Iris lock drifted");
        gpu.exposureLock=false;
        float dark=shot("adjusting",dawn,5);
        float adapted=shot("adapted",dawn,65);
        float back=shot("bright",skyView,5);
        if(!(dark>held && adapted>dark && back<adapted))throw runtime_error("Iris adaptation direction");
        gpu.exposureBias=1;
        gpu.exposureLock=true;
        shot("plus",skyView);
        gpu.exposureBias=0;gpu.exposureLock=false;
        scene.viewed=0;scene.setView("Normal",camera);
        scene.draw(camera,gpu,world,false);
        auto cockpit=camera.frame(world,1,0);
        gpu.clouds=2;gpu.eyeValid=false;
        cockpit.sun={0,.342f,.93969f,cockpit.sun.w};
        shot("cockpit",cockpit);
        gpu.clouds=0;gpu.eyeValid=false;
        cockpit.sun={0,-.5f,.866025f,cockpit.sun.w};
        shot("night",cockpit);
        // Same aircraft, sun and location throughout this head turn.
        gpu.eyeValid=false;
        float heading=atan2f(cockpit.forward.x,cockpit.forward.z);
        float bearing=heading+.82f;
        auto look=[&](float yaw,float pitch){
            yaw+=heading;
            Frame f=cockpit;
            f.right={cosf(yaw),0,-sinf(yaw),0};
            f.up={-sinf(yaw)*sinf(pitch),cosf(pitch),-cosf(yaw)*sinf(pitch),0};
            f.forward={sinf(yaw)*cosf(pitch),sinf(pitch),cosf(yaw)*cosf(pitch),0};
            f.sun={sinf(bearing)*cosf(.08f),sinf(.08f),cosf(bearing)*cosf(.08f),f.sun.w};
            return f;
        };
        auto panel=look(0,-.48f),open=look(0,.88f),disc=look(.82f,.08f);
        float initial=shot("panel",panel);
        float skyEV=shot("open",open,70);
        float glareEV=shot("sun",disc,16);
        float first=shot("return",panel);
        float later=shot("return3",panel,29);
        float settled=shot("return10",panel,70);
        if(abs(skyEV-initial)>.8f || skyEV-glareEV<1 || first>=later ||
           later>=settled || initial-later<.3f || abs(initial-settled)>.18f)
            throw runtime_error("Dawn cockpit iris response");
        return 0;
    }
    if(argc==3 && string(argv[2])=="--ridge"){
        gpu.clouds=0;
        gpu.autoExposure=true;gpu.eyeSeconds=1.f/90;
        gpu.beginObjects();
        for(int site=0;site<2;site++){
            Camera c;
            if(site){c.lon=-111.72;c.lat=40.24;}
            c.alt=4400;c.pitch=-.38;
            auto base=c.frame(world,1,0,false);
            base.sun={.992546f,.121869f,0,base.sun.w};
            for(int modeId=0;modeId<3;modeId++){
                gpu.terrainShadows=modeId!=0;gpu.eyeValid=false;
                vector<double> times;
                UINT start=gpu.ridgeUpdates;
                for(int i=-12;i<80;i++){
                    if(modeId==2)gpu.ridgeValid=false;
                    double ms=0;
                    for(int eye=0;eye<2;eye++){
                        XrView v{XR_TYPE_VIEW};
                        v.pose.orientation.w=1;
                        v.pose.position.x=eye?.032f:-.032f;
                        v.fov={-.8f,.8f,.8f,-.8f};
                        ms+=gpu.render(target.Get(),XR::eyeFrame(base,v),eye!=0);
                    }
                    if(i>=0)times.push_back(ms);
                }
                sort(times.begin(),times.end());
                cout<<"site "<<site<<" mode "<<modeId<<" median "<<times[40]<<" p95 "<<times[76]
                    <<" ms/pair updates "<<gpu.ridgeUpdates-start<<endl;
                if(gpu.ridgeUpdates-start!=(modeId==0?0:modeId==1?1:92))throw runtime_error("Ridge cache failure");
                dump(gpu,target,"build/ridge"+to_string(site)+to_string(modeId)+".rgba");
            }
        }
        // Walk across many camera grid cells under a fixed low sun. The
        // receiver must move continuously while the caster grid stays put.
        {
            Camera walk;
            walk.lat=40.24;
            gpu.ridgeValid=false;
            const UINT start=gpu.ridgeUpdates;
            // Inspect the final shader inputs, including any writes after
            // updateRidge. A fixed world point must retain its atlas address.
            cout<<"Earth renderer "<<(planet::earth::shared?"shared":"classic")<<endl;
            auto sample=gpu.buffer(sizeof(XMFLOAT4),true);
            double drift=0;
            auto step=[&](double east,double north=0.){
                walk.lon=-111.72+east/85000.;
                walk.lat=40.24+north/111050.;
                walk.alt=world.ground(walk.lon,walk.lat)+1.7;
                auto frame=walk.frame(world,1,0,false);
                frame.sun={.992546f,.121869f,0,frame.sun.w};
                double ms=gpu.render(target.Get(),frame);
                if(east<=60){
                    gpu.begin();
                    gpu.list->CopyBufferRegion(sample.Get(),0,gpu.lighting.Get(),
                        (gpu.mirrorBase+32)*sizeof(XMFLOAT4),sizeof(XMFLOAT4));
                    gpu.finish();
                    XMFLOAT4* uploaded;
                    DX(sample->Map(0,nullptr,(void**)&uploaded));
                    auto anchor=gpu.ridgeOrigin;
                    double ex=(walk.lon-anchor.x)/anchor.z-uploaded->x;
                    double nz=(walk.lat-anchor.y)/anchor.w-uploaded->y;
                    drift=max(drift,hypot(ex,nz));
                    sample->Unmap(0,nullptr);
                }
                return ms;
            };
            vector<double> costs;
            for(int i=0;i<=120;i++)costs.push_back(step(i*.5));
            sort(costs.begin(),costs.end());
            cout<<"Earth walk 60 m updates "<<gpu.ridgeUpdates-start<<" median GPU "<<costs[60]<<" ms"<<endl;
            for(int i=0;i<=60;i++)step(60,i);
            cout<<"Shadow registration max error (m) "<<drift<<endl;
            if(gpu.ridgeUpdates!=start+1)throw runtime_error("Walking moved the Earth shadow grid");
            if(drift>.002)throw runtime_error("Earth shadow receiver moved with camera");
            step(810);
            if(gpu.ridgeUpdates!=start+2)throw runtime_error("Earth shadow grid did not recenter");
        }
        // Move the same exterior aircraft through the Wasatch shadow.
        scene.viewed=0;
        scene.mode="Follow";
        scene.elevation=.32;
        auto& origin=scene.units.at(0).sim->origin;
        origin.lon=-111.67;origin.lat=40.24;
        for(int high=0;high<2;++high){
            origin.alt=high?4200:1650;
            scene.draw(camera,gpu,world,false);
            auto frame=camera.frame(world,1,0);
            frame.sun={.992546f,.121869f,0,frame.sun.w};
            for(int enabled=0;enabled<2;++enabled){
                gpu.terrainShadows=enabled!=0;
                gpu.render(target.Get(),frame);
                dump(gpu,target,"build/ridge-air"+to_string(high)+to_string(enabled)+".rgba");
            }
        }
        return 0;
    }
    scene.draw(camera,gpu,world,true);
    scene.hours=camera.hour=19.5;
    size_t triangles=0;
    for(auto& mesh:gpu.meshes)triangles+=mesh.count/3;
    cout<<"Aircraft "<<scene.units.size()<<" triangles "<<triangles<<endl;
    cout<<"Ramp mesh draws "<<gpu.meshes.size()<<" parts "<<gpu.parts.size()<<endl;
    if(scene.units.size()!=3 || triangles<100000)throw runtime_error("No aircraft meshes");
    ofstream log(cloudStress?"build/cloud-times-3200.csv":"build/cloud-times.csv");
    if(!log)throw runtime_error("Cannot create cloud timing log");
    cout<<side<<" square per eye, 40 warm-up + 240 measured pairs per case"<<endl;
    log<<"case,quality,frame,left_ms,right_ms,wall_ms\n";
    gpu.weatherEpoch=0;
    for(string name:{"ramp","cockpit","natural","inside","above","overcast","sparse"}){
        gpu.weather.mode=name=="natural"?2:1;
        bool vehicles=name=="ramp" || name=="cockpit" || name=="natural";
        if(name=="cockpit"){
            scene.viewed=0;
            scene.setView("Normal",camera);
            scene.draw(camera,gpu,world,true);
            if(!camera.mounted)throw runtime_error("Missing cockpit view");
        }
        if(!vehicles){
            camera=scene.walker;
            gpu.beginObjects();
            camera.alt=name=="inside"?3650:name=="above"?6300:1540;
            gpu.cloudCover=name=="inside"?.94f:name=="above"?.62f:name=="sparse"?.27f:1.f;
        }
        auto base=camera.frame(world,1,0,true);
        for(int quality=0;quality<=3;quality++){
            gpu.clouds=quality;
            vector<double> pairTimes,wall;
            double startup=0;
            for(int j=-40;j<240;j++){
                gpu.waterTime=(j+40)/90.;
                double elapsed[2];
                auto start=chrono::steady_clock::now();
                if(vehicles){
                    scene.update(pilot::Actions{},1./90,world,camera,true,0,0);
                    scene.draw(camera,gpu,world,true);
                    base=camera.frame(world,1,float(gpu.waterTime),true);
                }
                for(int eye=0;eye<2;eye++){
                    XrView v{XR_TYPE_VIEW};
                    float x=eye?.032f:-.032f;
                    XMFLOAT4 rot;
                    float pitch=name=="above"?-.64f:(name=="overcast" || name=="sparse")?.85f:.12f;
                    float yaw=.18f*sinf(.05f*j);
                    XMStoreFloat4(&rot,XMQuaternionRotationRollPitchYaw(pitch,yaw,0));
                    v.pose.orientation={rot.x,rot.y,rot.z,rot.w};
                    v.pose.position={x*cosf(yaw),0,-x*sinf(yaw)};
                    v.fov={-.8f+x,.8f+x,.8f,-.8f};
                    elapsed[eye]=gpu.render(target.Get(),XR::eyeFrame(base,v),eye!=0);
                    if(!(elapsed[eye]>0))throw runtime_error("Missing cloud GPU timestamps");
                }
                double ms=chrono::duration<double,milli>(chrono::steady_clock::now()-start).count();
                if(j==-1 && !cloudStress)dump(gpu,target,"build/cloud-"+name+to_string(quality)+".rgba");
                if(j<0)startup=max(startup,ms);
                if(j>=0){
                    pairTimes.push_back(elapsed[0]+elapsed[1]); wall.push_back(ms);
                }
                log<<name<<','<<quality<<','<<j<<','<<elapsed[0]<<','<<elapsed[1]<<','<<ms<<'\n';
            }
            sort(pairTimes.begin(),pairTimes.end());sort(wall.begin(),wall.end());
            cout<<name<<" "<<quality<<" pair GPU ms median "<<pairTimes[120]<<" p99 "<<pairTimes[237]
                <<" wall median "<<wall[120]<<" p99 "<<wall[237]<<" warm-up max "<<startup<<endl;
        }
    }
    if(cloudStress)return 0;
    // The quality switch must leave a clear frame unchanged for zero coverage.
    auto probe=camera.frame(world,1,0);
    gpu.weather.mode=0;
    gpu.seaState=0;
    auto capture=[&](int level,float coverage,double seconds){
        gpu.clouds=level;gpu.cloudCover=coverage;gpu.waterTime=seconds;
        gpu.render(target.Get(),probe);
        ostringstream data;
        dump(gpu,target,"",&data,true);
        return data.str();
    };
    auto clear=capture(0,.45f,0);
    if(clear!=capture(3,0,0))throw runtime_error("Zero coverage changed clear sky");
    auto still=capture(2,.45f,0);
    gpu.cloudEast=0;gpu.cloudNorth=0;
    auto calm=capture(2,.45f,120);
    gpu.cloudEast=8;
    if(still==clear || calm==capture(2,.45f,120))throw runtime_error("Cloud coverage or advection missing");
    cout<<"Clear bypass and wind checks passed"<<endl;
    gpu.clouds=2;
    gpu.weather.mode=1;
    gpu.cloudCover=.48f;
    camera.alt=1600;camera.yaw=4.8;camera.pitch=.20;
    for(string view:{"day","sunset","night","orbit"}){
        camera.hour=view=="night"?7:view=="sunset"?2.8:19;
        if(view=="orbit"){camera.alt=400000;camera.pitch=-1.25;}
        gpu.render(target.Get(),camera.frame(world,1,0));
        dump(gpu,target,"build/cloud-"+view+".rgba");
    }
    return 0;
}
