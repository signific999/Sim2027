// Included inside GPU. Each grid cell can append at most one instance per
// bucket. The bounded storage never depends on the coverage of a biome.
array<int, 3> density{};
int surfaceDetail=2;
filesystem::path surfaceProfileFile="scenarios/surface-populations.txt";
surface_detail::Profiles surfaceProfiles=surface_detail::defaults();
float surfaceReach=1;
void updateSurfaceBudget(double dt){
    // Follow the existing whole-frame EMA once per stereo pair. Vary reach
    // continuously, never change the seed, near-tree identity or collisions.
    float step=float(clamp(dt,0.,.1));
    if(stars.average>.83)surfaceReach=max(.58f,surfaceReach-.32f*step);
    else if(stars.average<.65)surfaceReach=min(1.f,surfaceReach+.10f*step);
}
XMFLOAT4 surfaceWind{}, surfaceParams{};
void setSurfaceConstants(surface_detail::Profile p,bool earth){
    auto wind=windField.prevailing(sea::weather.velocity(),waterTime);
    surfaceWind={earth?float(wind.east):p.windEast,earth?float(wind.north):p.windNorth,float(waterTime),0};
    surfaceParams={float(p.material),p.abundance,p.size,surfaceReach};
    activeFlora=p.flora;
    treeMeshes=surfaceDetail && (diagnosticTreeMeshes || (activeFlora && (!earth || activeFlora==3)));
}
UINT activeFlora=0;
// The isolated profile comparison can still submit archived mesh samples.
// Normal Earth passes avoid even empty indirect mesh draws in both eyes.
bool treeMeshes=false, diagnosticTreeMeshes=false;
static constexpr UINT gridSide = 320, capacity = gridSide * gridSide;
enum Bucket : UINT
{
    Canopy,
    Distant,
    Buildings,
    Brush,
    TreeDepth,
    BuildingDepth,
    BrushDepth,
    Sage,
    Rocks,
    ReflectedTrees, ReflectedBuildings,
    NearTrees, Gravel, Fragments, Blocks,
    BucketCount
};
Resource instances, arguments, emptyArguments;
ComPtr<ID3D12CommandSignature> indirect;
ComPtr<ID3D12PipelineState> populate, clutter, clutterShadow, foliageDepth;
void initClutter()
{
    surfaceProfiles=surface_detail::load(surfaceProfileFile);
    auto atlas = foliageAtlas();
    texture(45, 1024, 512, atlas.data(), atlas.size(), true, 9);
    auto trees = readFile("scenarios/evergreens.rgba");
    texture(46, 768, 1024, trees.data(), trees.size(), true, 8);
    auto cs = readFile("build/csPopulate.cso");
    D3D12_COMPUTE_PIPELINE_STATE_DESC desc{};
    desc.pRootSignature = root.Get();
    desc.CS = {cs.data(), cs.size()};
    DX(dev->CreateComputePipelineState(&desc, IID_PPV_ARGS(&populate)));
    D3D12_INDIRECT_ARGUMENT_DESC command{D3D12_INDIRECT_ARGUMENT_TYPE_DRAW};
    D3D12_COMMAND_SIGNATURE_DESC signature{sizeof(D3D12_DRAW_ARGUMENTS), 1, &command};
    DX(dev->CreateCommandSignature(&signature, nullptr, IID_PPV_ARGS(&indirect)));
    D3D12_DRAW_ARGUMENTS initial[BucketCount] = {{6}, {6}, {60}, {18}, {18}, {60}, {18}, {120}, {54}, {6}, {60}, {576}, {45}, {90}, {168}};
    emptyArguments = buffer(sizeof(initial));
    void *data;
    DX(emptyArguments->Map(0, nullptr, &data));
    memcpy(data, initial, sizeof(initial));
    emptyArguments->Unmap(0, nullptr);
    auto d = emptyArguments->GetDesc();
    d.Flags = D3D12_RESOURCE_FLAG_ALLOW_UNORDERED_ACCESS;
    arguments = make(d, D3D12_RESOURCE_STATE_INDIRECT_ARGUMENT);
    // float4 position and shape, packed terrain color, coverage and season.
    constexpr UINT strideBytes = sizeof(XMFLOAT4) + 2 * sizeof(UINT);
    d.Width = capacity * BucketCount * strideBytes;
    instances = make(d, D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE);
    auto stride = dev->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV);
    auto handle = srv->GetCPUDescriptorHandleForHeapStart();
    handle.ptr += 44 * stride;
    D3D12_SHADER_RESOURCE_VIEW_DESC view{};
    view.Shader4ComponentMapping = D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING;
    view.ViewDimension = D3D12_SRV_DIMENSION_BUFFER;
    view.Buffer.NumElements = capacity * BucketCount;
    view.Buffer.StructureByteStride = strideBytes;
    dev->CreateShaderResourceView(instances.Get(), &view, handle);
    handle.ptr += (3 + 32 + 6) * stride;
    D3D12_UNORDERED_ACCESS_VIEW_DESC uav{};
    uav.ViewDimension = D3D12_UAV_DIMENSION_BUFFER;
    uav.Buffer.NumElements = capacity * BucketCount;
    uav.Buffer.StructureByteStride = strideBytes;
    dev->CreateUnorderedAccessView(instances.Get(), nullptr, &uav, handle);
    handle.ptr += stride;
    uav.Format = DXGI_FORMAT_R32_TYPELESS;
    uav.Buffer.NumElements = sizeof(initial) / 4;
    uav.Buffer.StructureByteStride = 0;
    uav.Buffer.Flags = D3D12_BUFFER_UAV_FLAG_RAW;
    dev->CreateUnorderedAccessView(arguments.Get(), nullptr, &uav, handle);
}
void populateClutter(Frame frame)
{
    barrier(arguments.Get(), D3D12_RESOURCE_STATE_INDIRECT_ARGUMENT, D3D12_RESOURCE_STATE_COPY_DEST);
    list->CopyResource(arguments.Get(), emptyArguments.Get());
    barrier(arguments.Get(), D3D12_RESOURCE_STATE_COPY_DEST, D3D12_RESOURCE_STATE_UNORDERED_ACCESS);
    barrier(instances.Get(), D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE, D3D12_RESOURCE_STATE_UNORDERED_ACCESS);
    list->SetComputeRootSignature(root.Get());
    list->SetPipelineState(populate.Get());
    list->SetComputeRootDescriptorTable(1, srv->GetGPUDescriptorHandleForHeapStart());
    constexpr float rates[] = {0, .32f, .67f, 1};
    frame.bodies[6].z=float(surfaceDetail);
    frame.bodies[6].w=float(activeFlora);
    frame.bodies[7]=surfaceWind;
    frame.bodies[2]=surfaceParams;
    frame.bodies[1].x=environmentReflections && focus.meshCount && !studio ? 1.f : 0.f;
    frame.bodies[0] = {rates[density[0]], rates[density[1]], rates[density[2]], float(gridSide)};
    list->SetComputeRoot32BitConstants(0, frameWords, &frame, 0);
    if(frame.patch.z==1)list->Dispatch(gridSide / 8, gridSide / 8, surfaceDetail && activeFlora && density[2] ? 5 : 4);
    else list->Dispatch(10,10,activeFlora?5:3);
    barrier(instances.Get(), D3D12_RESOURCE_STATE_UNORDERED_ACCESS, D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE);
    barrier(arguments.Get(), D3D12_RESOURCE_STATE_UNORDERED_ACCESS, D3D12_RESOURCE_STATE_INDIRECT_ARGUMENT);
}
void drawClutter(UINT cascade,bool reflection=false)
{
    list->SetPipelineState(cascade ? clutterShadow.Get() : clutter.Get());
    list->SetGraphicsRoot32BitConstants(0,4,&plantSource,offsetof(Frame,bodies)/4+20);
    float settings[]={float(surfaceDetail),float(activeFlora),surfaceWind.x,surfaceWind.y,surfaceWind.z};
    list->SetGraphicsRoot32BitConstants(0,5,settings,offsetof(Frame,bodies)/4+26);
    auto submit = [&](UINT group) {
        UINT info[] = {group, capacity};
        list->SetGraphicsRoot32BitConstants(0, 2, info, offsetof(Frame, bodies) / 4 + 24);
        list->ExecuteIndirect(indirect.Get(), 1, arguments.Get(), group * sizeof(D3D12_DRAW_ARGUMENTS), nullptr, 0);
    };
    if(surfaceDetail && density[2] && !reflection){
        if(surfaceParams.x>0 && !cascade)submit(Gravel);
        if(surfaceParams.x>0 && cascade<=1)submit(Fragments);
        if(cascade<=2)submit(Blocks);
    }
    if(reflection){
        if(density[1])submit(ReflectedBuildings);
        if(density[0]){
            list->SetPipelineState(foliageDepth.Get());
            submit(ReflectedTrees);
            list->SetPipelineState(clutter.Get());
            submit(ReflectedTrees);
        }
        return;
    }
    if (cascade)
    {
        if (density[0]){
            submit(TreeDepth);
            if(treeMeshes && cascade<=2)submit(NearTrees);
        }
        if (density[1])
            submit(BuildingDepth);
        if (density[2]){
            submit(BrushDepth);
            if(surfaceDetail && cascade==1)submit(Sage);
        }
        return;
    }
    if (density[1])
        submit(Buildings);
    if (density[2])
        submit(Rocks);
    // Atomic append order is unspecified. Resolve the closest covered surface
    // in each band before blending so overlaps cannot flash between frames.
    for (UINT group : {Distant, Canopy, Brush, Sage, NearTrees})
    {
        if ((group==NearTrees && !treeMeshes) || !density[(group <= Distant || group==NearTrees) ? 0 : 2])
            continue;
        list->SetPipelineState(foliageDepth.Get());
        submit(group);
        list->SetPipelineState(clutter.Get());
        submit(group);
    }
}

// Diagnostic readback only. Normal desktop and stereo rendering never read instance counts.
array<UINT, BucketCount> clutterCounts()
{
    auto copy = buffer(arguments->GetDesc().Width, true);
    begin();
    barrier(arguments.Get(), D3D12_RESOURCE_STATE_INDIRECT_ARGUMENT, D3D12_RESOURCE_STATE_COPY_SOURCE);
    list->CopyResource(copy.Get(), arguments.Get());
    barrier(arguments.Get(), D3D12_RESOURCE_STATE_COPY_SOURCE, D3D12_RESOURCE_STATE_INDIRECT_ARGUMENT);
    finish();
    void *bytes;
    DX(copy->Map(0, nullptr, &bytes));
    auto commands = static_cast<const D3D12_DRAW_ARGUMENTS *>(bytes);
    array<UINT, BucketCount> result{};
    for (UINT i = 0; i < BucketCount; ++i)
        result[i] = commands[i].InstanceCount;
    copy->Unmap(0, nullptr);
    return result;
}

// Read back a single compacted batch only for the canopy stability diagnostic.
struct ClutterSample
{
    XMFLOAT4 data;
    UINT ground;
    UINT fadeAndSeason; // Low 16 bits UNORM coverage, then snow/wet/dormancy (6/5/5).
};
vector<ClutterSample> sampleClutter(Bucket batch)
{
    static_assert(sizeof(ClutterSample) == 24);
    UINT count = clutterCounts()[batch];
    if (!count && batch==NearTrees) return {};
    if (!count || count > capacity)
        throw runtime_error("Unexpected canopy sample size");
    size_t bytes = count * sizeof(ClutterSample);
    auto copy = buffer(bytes, true);
    begin();
    barrier(instances.Get(), D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE, D3D12_RESOURCE_STATE_COPY_SOURCE);
    list->CopyBufferRegion(copy.Get(), 0, instances.Get(), size_t(batch) * capacity * sizeof(ClutterSample), bytes);
    barrier(instances.Get(), D3D12_RESOURCE_STATE_COPY_SOURCE, D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE);
    finish();
    void *ptr;
    DX(copy->Map(0, nullptr, &ptr));
    vector<ClutterSample> result(count);
    memcpy(result.data(), ptr, bytes);
    copy->Unmap(0, nullptr);
    return result;
}
