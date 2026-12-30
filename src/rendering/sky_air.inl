// One solar-relative view of the atmosphere shared by terrain, sky, clouds
// and reflections. The two halves in Z hold radiance and transmission.
Resource skyAir;
ComPtr<ID3D12PipelineState> skyAirPass;
static constexpr UINT airAzimuths=64, airElevations=160, airDistances=33;
void initSkyAir(){
    auto cs=readFile("build/csSkyAir.cso");
    D3D12_COMPUTE_PIPELINE_STATE_DESC desc{};
    desc.pRootSignature=root.Get();
    desc.CS={cs.data(),cs.size()};
    DX(dev->CreateComputePipelineState(&desc,IID_PPV_ARGS(&skyAirPass)));
    skyAir=make({D3D12_RESOURCE_DIMENSION_TEXTURE3D,0,airAzimuths,airElevations,
        2*airDistances,1,sceneFormat,{1,0},D3D12_TEXTURE_LAYOUT_UNKNOWN,
        D3D12_RESOURCE_FLAG_ALLOW_UNORDERED_ACCESS},D3D12_RESOURCE_STATE_ALL_SHADER_RESOURCE);
    dev->CreateShaderResourceView(skyAir.Get(),nullptr,irisSlot(environmentSlot+12));
    dev->CreateUnorderedAccessView(skyAir.Get(),nullptr,nullptr,irisSlot(environmentSlot+13));
}
void updateSkyAir(const Frame& f){
    barrier(skyAir.Get(),D3D12_RESOURCE_STATE_ALL_SHADER_RESOURCE,D3D12_RESOURCE_STATE_UNORDERED_ACCESS);
    list->SetComputeRootSignature(root.Get());
    list->SetComputeRootDescriptorTable(1,srv->GetGPUDescriptorHandleForHeapStart());
    list->SetComputeRoot32BitConstants(0,frameWords,&f,0);
    list->SetPipelineState(skyAirPass.Get());
    list->Dispatch(airAzimuths/8,airElevations/8,1);
    barrier(skyAir.Get(),D3D12_RESOURCE_STATE_UNORDERED_ACCESS,D3D12_RESOURCE_STATE_ALL_SHADER_RESOURCE);
}
