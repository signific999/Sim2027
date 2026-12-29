// Static Earth, illumination and weather. Use the camera axes in the CSV
// to compare samples at identical world directions across a slow pan.
if(mode=="--cloud-pan"){
    constexpr UINT w=1440,h=900;
    auto target=gpu.make({D3D12_RESOURCE_DIMENSION_TEXTURE2D,0,w,h,1,1,gpu.format,{1,0},
        D3D12_TEXTURE_LAYOUT_UNKNOWN,D3D12_RESOURCE_FLAG_ALLOW_RENDER_TARGET},D3D12_RESOURCE_STATE_COMMON);
    camera.enter(placeIndex("runway"),world,19.5);
    gpu.cloudEast=gpu.cloudNorth=0;
    ofstream poses("build/cloud-pan.csv");
    poses.precision(10);
    for(int level:{1,2,3}){
        gpu.clouds=level;
        ofstream strip("build/pan"+to_string(level)+".rgba",ios::binary);
        for(int j=0;j<17;j++){
            camera.yaw=(44.6+.05*j)*rad;
            camera.pitch=(22+.018*j)*rad;
            auto f=camera.frame(world,float(w)/h,0);
            if(level==1){
                for(auto a:{f.right,f.up,f.forward})poses<<a.x<<','<<a.y<<','<<a.z<<',';
                poses<<f.frustum.y<<','<<f.frustum.w<<'\n';
            }
            gpu.render(target.Get(),f);
            dump(gpu,target,"",&strip,true);
        }
        if(!strip)throw runtime_error("Cloud pan capture failed");
    }
    return 0;
}

// Move at 240 m/s, then repeat with a 30 m/s climb. Fixed axes isolate
// translation from head motion. A 30 Hz capture includes the shallow horizon.
if(mode=="--cloud-flight"){
    constexpr UINT w=1280,h=720;
    auto target=gpu.make({D3D12_RESOURCE_DIMENSION_TEXTURE2D,0,w,h,1,1,gpu.format,{1,0},
        D3D12_TEXTURE_LAYOUT_UNKNOWN,D3D12_RESOURCE_FLAG_ALLOW_RENDER_TARGET},D3D12_RESOURCE_STATE_COMMON);
    gpu.cloudEast=gpu.cloudNorth=0;
    gpu.cloudCover=.60f;
    for(int level:{1,2,3}){
        gpu.clouds=level;
        ofstream frames("build/flight"+to_string(level)+".rgba",ios::binary);
        for(int climb:{0,1}){
            camera.enter(placeIndex("runway"),world,2.5);
            camera.alt=6200;
            for(int j=0;j<32;j++){
                camera.yaw=0;camera.pitch=-.12;
                gpu.render(target.Get(),camera.frame(world,float(w)/h,0));
                dump(gpu,target,"",&frames,true);
                camera.translate(0,8);
                camera.alt+=climb;
            }
        }
        if(!frames)throw runtime_error("Cloud flight capture failed");
    }
    return 0;
}

// 16 s approach with a fixed bank. Hold wind and lighting time fixed.
// Retain the full frames for comparisons against a denser march.
if(mode=="--cloud-shape" || mode=="--cloud-entry"){
    bool entry=mode=="--cloud-entry";
    constexpr UINT w=1050,h=780;
    auto target=gpu.make({D3D12_RESOURCE_DIMENSION_TEXTURE2D,0,w,h,1,1,gpu.format,{1,0},
        D3D12_TEXTURE_LAYOUT_UNKNOWN,D3D12_RESOURCE_FLAG_ALLOW_RENDER_TARGET},D3D12_RESOURCE_STATE_COMMON);
    gpu.cloudEast=gpu.cloudNorth=0;
    gpu.cloudCover=.52f;
    gpu.clouds=2;
    ofstream frames(entry?"build/cloud-entry.rgba":"build/cloud-shape.rgba",ios::binary);
    camera.enter(placeIndex("runway"),world,2.5);
    camera.alt=6200;
    if(entry){camera.alt=5200;gpu.cloudCover=.98f;}
    for(int j=0;j<=(entry?240:64);j++){
        camera.yaw=0;camera.pitch=-.15;
        auto f=camera.frame(world,float(w)/h,0);
        auto a=XMLoadFloat4(&f.right),b=XMLoadFloat4(&f.up);
        XMStoreFloat4(&f.right,a*cosf(.35f)+b*sinf(.35f));
        XMStoreFloat4(&f.up,b*cosf(.35f)-a*sinf(.35f));
        gpu.render(target.Get(),f);
        dump(gpu,target,"",&frames,true);
        camera.translate(0,entry?8:60);
        if(entry)camera.alt-=5;
    }
    if(!frames)throw runtime_error("Cloud shape capture failed");
    return 0;
}
