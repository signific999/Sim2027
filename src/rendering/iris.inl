// Resource layout follows the ridge SRV/UAV in GPU::pipeline.
static constexpr DXGI_FORMAT sceneFormat=DXGI_FORMAT_R16G16B16A16_FLOAT;
Resource hdrImage,eyeAdaptation,valleyMap;
ComPtr<ID3D12PipelineState> tone,meter,valleyPass;
bool autoExposure=false,exposureLock=false,eyeValid=false,valleyValid=false;
float exposureBias=0,eyeSeconds=0;
// Negative values in the iris control's z channel bypass the meter.
enum class FixedTone { Clamp=-1, Simulator=-2, GlobeDemo=-3 };
FixedTone fixedTone=FixedTone::Clamp;
XMFLOAT4 valleyOrigin{},valleyPatch{};
D3D12_CPU_DESCRIPTOR_HANDLE irisSlot(UINT index){
    auto h=srv->GetCPUDescriptorHandleForHeapStart();
    h.ptr+=index*dev->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV);
    return h;
}
    Resource bloomImage[3];
    ComPtr<ID3D12PipelineState> bloomPass[3];
    bool bloom=true;
    void bloomSize(UINT w,UINT h){
        volumeImage=make({D3D12_RESOURCE_DIMENSION_TEXTURE2D,0,(w+1)/2,(h+1)/2,
            1,1,sceneFormat,{1,0},D3D12_TEXTURE_LAYOUT_UNKNOWN,D3D12_RESOURCE_FLAG_ALLOW_UNORDERED_ACCESS},
            D3D12_RESOURCE_STATE_ALL_SHADER_RESOURCE);
        dev->CreateShaderResourceView(volumeImage.Get(),nullptr,irisSlot(environmentSlot+7));
        dev->CreateUnorderedAccessView(volumeImage.Get(),nullptr,nullptr,irisSlot(environmentSlot+8));
        for(UINT i=0;i<3;i++){
            UINT scale=2u<<(2*i);
            bloomImage[i]=make({D3D12_RESOURCE_DIMENSION_TEXTURE2D,0,(w+scale-1)/scale,(h+scale-1)/scale,
                1,1,sceneFormat,{1,0},D3D12_TEXTURE_LAYOUT_UNKNOWN,D3D12_RESOURCE_FLAG_ALLOW_UNORDERED_ACCESS},
                D3D12_RESOURCE_STATE_ALL_SHADER_RESOURCE);
            dev->CreateShaderResourceView(bloomImage[i].Get(),nullptr,irisSlot(environmentSlot+1+i));
            dev->CreateUnorderedAccessView(bloomImage[i].Get(),nullptr,nullptr,irisSlot(environmentSlot+4+i));
        }
    }
    void bloomDraw(const Frame& f){
        list->SetComputeRootSignature(root.Get());
        list->SetComputeRootDescriptorTable(1,srv->GetGPUDescriptorHandleForHeapStart());
        list->SetComputeRoot32BitConstants(0,frameWords,&f,0);
        for(UINT i=0;i<3;i++){
            auto p=bloomImage[i].Get();
            auto d=p->GetDesc();
            barrier(p,D3D12_RESOURCE_STATE_ALL_SHADER_RESOURCE,D3D12_RESOURCE_STATE_UNORDERED_ACCESS);
            list->SetPipelineState(bloomPass[i].Get());
            list->Dispatch((UINT(d.Width)+7)/8,(d.Height+7)/8,1);
            barrier(p,D3D12_RESOURCE_STATE_UNORDERED_ACCESS,D3D12_RESOURCE_STATE_ALL_SHADER_RESOURCE);
        }
    }
Resource volumeImage;
ComPtr<ID3D12PipelineState> volumePass;
int volumeQuality=0;
void initIris(){
    {
        auto bytes=readFile("build/csVolume.cso");
        D3D12_COMPUTE_PIPELINE_STATE_DESC desc{};
        desc.pRootSignature=root.Get();desc.CS={bytes.data(),bytes.size()};
        DX(dev->CreateComputePipelineState(&desc,IID_PPV_ARGS(&volumePass)));
    }
    const char* names[]={"csHighlight","csScatter","csVeil"};
    for(int i=0;i<3;i++){
        auto bytes=readFile("build/"+string(names[i])+".cso");
        D3D12_COMPUTE_PIPELINE_STATE_DESC desc{};
        desc.pRootSignature=root.Get();desc.CS={bytes.data(),bytes.size()};
        DX(dev->CreateComputePipelineState(&desc,IID_PPV_ARGS(&bloomPass[i])));
    }
    auto setup=[&](auto& pass,Resource& image,string file,UINT side,DXGI_FORMAT type,UINT slot){
        auto cs=readFile("build/"+file+".cso");
        D3D12_COMPUTE_PIPELINE_STATE_DESC desc{};
        desc.pRootSignature=root.Get();
        desc.CS={cs.data(),cs.size()};
        DX(dev->CreateComputePipelineState(&desc,IID_PPV_ARGS(&pass)));
        image=make({D3D12_RESOURCE_DIMENSION_TEXTURE2D,0,side,side,1,1,type,{1,0},D3D12_TEXTURE_LAYOUT_UNKNOWN,
            D3D12_RESOURCE_FLAG_ALLOW_UNORDERED_ACCESS},D3D12_RESOURCE_STATE_ALL_SHADER_RESOURCE);
        dev->CreateShaderResourceView(image.Get(),nullptr,irisSlot(slot));
        dev->CreateUnorderedAccessView(image.Get(),nullptr,nullptr,irisSlot(slot+2));
    };
    setup(meter,eyeAdaptation,"csMeter",1,DXGI_FORMAT_R32_FLOAT,90);
    setup(valleyPass,valleyMap,"csValley",256,DXGI_FORMAT_R32G32_FLOAT,91);
}
void irisDispatch(const Frame& f,Resource& image,ID3D12PipelineState* pass,UINT size){
    barrier(image.Get(),D3D12_RESOURCE_STATE_ALL_SHADER_RESOURCE,D3D12_RESOURCE_STATE_UNORDERED_ACCESS);
    list->SetComputeRootSignature(root.Get());
    list->SetComputeRootDescriptorTable(1,srv->GetGPUDescriptorHandleForHeapStart());
    list->SetComputeRoot32BitConstants(0,frameWords,&f,0);
    list->SetPipelineState(pass);
    list->Dispatch(size,size,1);
    barrier(image.Get(),D3D12_RESOURCE_STATE_UNORDERED_ACCESS,D3D12_RESOURCE_STATE_ALL_SHADER_RESOURCE);
}
void prepareIris(const Frame& f,XMFLOAT4* data,bool secondEye){
    bool active=autoExposure && !studio && f.patch.z==1 && f.frustum.x<f.frustum.y;
    if(!active)eyeValid=false;
    data[0]={eyeSeconds,exposureBias,active?(eyeValid?0.f:1.f):float(fixedTone),exposureLock?1.f:0.f};
    data[1]=data[2]={};
    if(studio || f.patch.z!=1 || abs(f.geo.y)>86 || f.geo.w>12000 || !textures[4])return;
    double lon=f.geo.x+(f.cellFraction&65535)/1073741824.,lat=f.geo.y+(f.cellFraction>>16)/1073741824.;
    float x=float(remainder(lon-valleyOrigin.x,360.))/max(valleyOrigin.z,1.e-7f);
    float y=float(lat-valleyOrigin.y)/max(valleyOrigin.w,1.e-7f);
    if(!valleyValid || hypotf(x,y)>1200 || valleyPatch.x!=f.patch.x || valleyPatch.y!=f.patch.y){
        valleyOrigin={f.geo.x,f.geo.y,1/(111320.f*cosf(f.geo.y*.01745329252f)),1/111132.f};
        valleyPatch=f.patch;
        x=float(lon-f.geo.x)/valleyOrigin.z;y=float(lat-f.geo.y)/valleyOrigin.w;
        valleyValid=true;
        irisDispatch(f,valleyMap,valleyPass.Get(),32);
    }
    data[1]=valleyOrigin;
    data[2]={x,y,1,0};
}
void dispatchAir(const Frame& f){
    if(volumeQuality){
        auto d=hdrImage->GetDesc();
        UINT group=8*(5-volumeQuality);
        barrier(volumeImage.Get(),D3D12_RESOURCE_STATE_ALL_SHADER_RESOURCE,D3D12_RESOURCE_STATE_UNORDERED_ACCESS);
        list->SetComputeRootSignature(root.Get());
        list->SetComputeRootDescriptorTable(1,srv->GetGPUDescriptorHandleForHeapStart());
        list->SetComputeRoot32BitConstants(0,frameWords,&f,0);
        list->SetPipelineState(volumePass.Get());
        list->Dispatch((UINT(d.Width)+group-1)/group,(d.Height+group-1)/group,1);
        barrier(volumeImage.Get(),D3D12_RESOURCE_STATE_UNORDERED_ACCESS,D3D12_RESOURCE_STATE_ALL_SHADER_RESOURCE);
    }
}
void finishIris(const Frame& f,bool secondEye,D3D12_CPU_DESCRIPTOR_HANDLE output,bool airWithClouds){
    list->OMSetRenderTargets(0,nullptr,false,nullptr);
    barrier(hdrImage.Get(),D3D12_RESOURCE_STATE_RENDER_TARGET,D3D12_RESOURCE_STATE_ALL_SHADER_RESOURCE);
    if(autoExposure && !studio && f.patch.z==1 && f.frustum.x<f.frustum.y && (!secondEye || !eyeValid)){
        irisDispatch(f,eyeAdaptation,meter.Get(),1);
        eyeValid=true;
    }
    if(bloom && !studio && opticalGlare)bloomDraw(f);
    list->OMSetRenderTargets(1,&output,false,nullptr);
    list->SetGraphicsRoot32BitConstants(0,frameWords,&f,0);
    barrier(depth.Get(),D3D12_RESOURCE_STATE_DEPTH_WRITE,D3D12_RESOURCE_STATE_ALL_SHADER_RESOURCE);
    if(!airWithClouds)dispatchAir(f);
    list->SetPipelineState(tone.Get());
    list->DrawInstanced(3,1,0,0);
    barrier(depth.Get(),D3D12_RESOURCE_STATE_ALL_SHADER_RESOURCE,D3D12_RESOURCE_STATE_DEPTH_WRITE);
}
