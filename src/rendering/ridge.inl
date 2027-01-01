// Shared by both eyes. Only the receiver offset changes between refreshes.
Resource ridge;
ComPtr<ID3D12PipelineState> ridgePSO;
bool terrainShadows=true, ridgeValid=false;
XMFLOAT4 ridgeAxis{},ridgeOrigin{},ridgePatch{};
UINT ridgeUpdates=0;
void initRidge(){
    auto cs=readFile("build/csRidge.cso");
    D3D12_COMPUTE_PIPELINE_STATE_DESC desc{};
    desc.pRootSignature=root.Get();
    desc.CS={cs.data(),cs.size()};
    DX(dev->CreateComputePipelineState(&desc,IID_PPV_ARGS(&ridgePSO)));
    ridge=make({D3D12_RESOURCE_DIMENSION_TEXTURE2D,0,1024,3072,1,1,DXGI_FORMAT_R32G32_FLOAT,
        {1,0},D3D12_TEXTURE_LAYOUT_UNKNOWN,D3D12_RESOURCE_FLAG_ALLOW_UNORDERED_ACCESS},
        D3D12_RESOURCE_STATE_ALL_SHADER_RESOURCE);
    auto slot=srv->GetCPUDescriptorHandleForHeapStart();
    UINT size=dev->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV);
    slot.ptr+=87*size;
    dev->CreateShaderResourceView(ridge.Get(),nullptr,slot);
    slot.ptr+=size;
    dev->CreateUnorderedAccessView(ridge.Get(),nullptr,nullptr,slot);
}
bool localRidge=false;
void dispatchRidge(const Frame& f,UINT rows){
        barrier(ridge.Get(),D3D12_RESOURCE_STATE_ALL_SHADER_RESOURCE,D3D12_RESOURCE_STATE_UNORDERED_ACCESS);
        list->SetComputeRootSignature(root.Get());
        list->SetComputeRootDescriptorTable(1,srv->GetGPUDescriptorHandleForHeapStart());
        list->SetComputeRoot32BitConstants(0,frameWords,&f,0);
        list->SetPipelineState(ridgePSO.Get());
        list->Dispatch(rows,1,1);
        barrier(ridge.Get(),D3D12_RESOURCE_STATE_UNORDERED_ACCESS,D3D12_RESOURCE_STATE_ALL_SHADER_RESOURCE);
}
void updateRidge(const Frame& f,XMFLOAT4* params){
    params[0]={};
    float horizontal=hypotf(f.sun.x,f.sun.z);
    // Surface atlas sites use metre coordinates and a finite, flat DEM.
    bool local=f.solar[17].w==44;
    if(local!=localRidge){ridgeValid=false;localRidge=local;}
    if(local){
        if(f.backdropOnly || !terrainShadows || !shadowsEnabled || f.solar[13].w<0 || !textures[26] ||
           f.sun.y<=0 || f.sun.w<0 || horizontal<.01f)return;
        auto cam=f.solar[14];
        XMFLOAT4 axis{-f.sun.x/horizontal,-f.sun.z/horizontal,f.sun.y/horizontal,2};
        if(!ridgeValid || hypotf(cam.x-ridgeOrigin.x,cam.z-ridgeOrigin.y)>128 ||
           abs(axis.z-ridgeAxis.z)>.0002f || hypotf(axis.x-ridgeAxis.x,axis.y-ridgeAxis.y)>.0003f){
            ridgeOrigin={roundf(cam.x),roundf(cam.z),0,0};
            ridgeAxis=axis;
            ridgeValid=true;
            ++ridgeUpdates;
            dispatchRidge(f,2048);
        }
        params[0]=ridgeAxis;
        params[1]=ridgeOrigin;
        params[2]={};
        return;
    }
    if(!terrainShadows || !shadowsEnabled || (f.patch.z!=1 && f.patch.z!=2 && f.patch.z!=3) || f.sun.y<=0 || horizontal<.15f ||
       f.geo.z>30000 || abs(f.geo.y)>88 || !textures[4])return;
    const float planetRadius=f.patch.z==2?1737400.f:f.patch.z==3?3396190.f:6371000.f;
    XMFLOAT4 axis{-f.sun.x/horizontal,-f.sun.z/horizontal,f.sun.y/horizontal,1};
    // geo is snapped to a binary grid. Recover the true camera position.
    double lon=f.geo.x+(f.cellFraction&65535)/1073741824.;
    double lat=f.geo.y+(f.cellFraction>>16)/1073741824.;
    float east=float(remainder(lon-ridgeOrigin.x,360.))/max(1.e-7f,ridgeOrigin.z);
    float north=float(lat-ridgeOrigin.y)/max(1.e-7f,ridgeOrigin.w);
    // On Earth aerialOrigin is the observer's UV in the aerial photo.
    // Only Moon/Mars use it to locate a terrain survey. Keep a fixed
    // Earth caster grid while the receiver moves, even on sun updates.
    bool earth=f.patch.z==1;
    bool recenter=!ridgeValid || ridgePatch.z!=f.patch.z || hypotf(east,north)>750;
    bool changed=ridgePatch.x!=f.patch.x || ridgePatch.y!=f.patch.y ||
                 (!earth && ridgePatch.w!=f.aerialOrigin.x);
    if(recenter || changed || abs(axis.z-ridgeAxis.z)>.0002f ||
       hypotf(axis.x-ridgeAxis.x,axis.y-ridgeAxis.y)>.0003f){
        if(recenter || !earth){
            float c=cosf(f.geo.y*.01745329252f),q=sqrtf(1-.00669438f*(1-c*c));
            ridgeOrigin={f.geo.x,f.geo.y,q/(111319.49f*c),q*q*q/110574.28f};
            if(!earth){
                float deg=57.295779513f/planetRadius;
                ridgeOrigin={f.geo.x,f.geo.y,deg/c,deg};
            }
            east=float(lon-f.geo.x)/ridgeOrigin.z;
            north=float(lat-f.geo.y)/ridgeOrigin.w;
        }
        ridgeAxis=axis;
        ridgePatch=f.patch;
        ridgePatch.w=earth?0.f:f.aerialOrigin.x;
        ridgeValid=true;
        ++ridgeUpdates;
        dispatchRidge(f,3072);
    }
    params[0]=ridgeAxis;
    params[0].w=clamp((30000.f-f.geo.z)/5000.f,0.f,1.f)*clamp((horizontal-.15f)*10,0.f,1.f)
        *clamp((88.f-abs(f.geo.y))*.5f,0.f,1.f);
    params[1]=ridgeOrigin;
    params[2]={east,north,tanf(ridgeOrigin.y*.01745329252f)/planetRadius,0};
}
