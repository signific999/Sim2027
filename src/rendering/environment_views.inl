// World-aligned Direct3D cube. Empty pixels leave the analytic sky and clouds intact.
// The six RTVs use slots 10..15. DSV 11 is reused for every face.
if (captureEnvironment && !reuseStereoShadows)
{
    constexpr UINT side=256;
    auto stride=dev->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_RTV);
    auto faceRT=color, faceZ=z;
    faceRT.ptr+=10*stride;
    faceZ.ptr+=11*dev->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_DSV);
    if(!environmentCube){
        D3D12_RESOURCE_DESC desc={D3D12_RESOURCE_DIMENSION_TEXTURE2D,0,side,side,6,1,sceneFormat,
                               {1,0},D3D12_TEXTURE_LAYOUT_UNKNOWN,D3D12_RESOURCE_FLAG_ALLOW_RENDER_TARGET};
        environmentCube=make(desc,D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE);
        D3D12_SHADER_RESOURCE_VIEW_DESC cube{};
        cube.Format=sceneFormat;
        cube.ViewDimension=D3D12_SRV_DIMENSION_TEXTURECUBE;
        cube.Shader4ComponentMapping=D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING;
        cube.TextureCube.MipLevels=1;
        dev->CreateShaderResourceView(environmentCube.Get(),&cube,irisSlot(environmentSlot));
        for(UINT i=0;i<6;i++){
            D3D12_RENDER_TARGET_VIEW_DESC rt={sceneFormat,D3D12_RTV_DIMENSION_TEXTURE2DARRAY};
            rt.Texture2DArray={0,i,1,0};
            auto h=faceRT;
            h.ptr+=i*stride;
            dev->CreateRenderTargetView(environmentCube.Get(),&rt,h);
        }
        desc.DepthOrArraySize=1;
        desc.Format=DXGI_FORMAT_D32_FLOAT;
        desc.Flags=D3D12_RESOURCE_FLAG_ALLOW_DEPTH_STENCIL;
        environmentDepth=make(desc,D3D12_RESOURCE_STATE_DEPTH_WRITE);
        dev->CreateDepthStencilView(environmentDepth.Get(),nullptr,faceZ);
    }
    const XMFLOAT4 axes[6][3]={
        {{0,0,-1,0},{0,1,0,0},{1,0,0,0}},{{0,0,1,0},{0,1,0,0},{-1,0,0,0}},
        {{1,0,0,0},{0,0,-1,0},{0,1,0,0}},{{1,0,0,0},{0,0,1,0},{0,-1,0,0}},
        {{1,0,0,0},{0,1,0,0},{0,0,1,0}},{{-1,0,0,0},{0,1,0,0},{0,0,-1,0}}
    };
    D3D12_VIEWPORT area{0,0,float(side),float(side),0,1};
    D3D12_RECT clipRect{0,0,side,side};
    list->RSSetViewports(1,&area);
    list->RSSetScissorRects(1,&clipRect);
    barrier(environmentCube.Get(),D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE,D3D12_RESOURCE_STATE_RENDER_TARGET);
    // Refresh immediately after a jump or lighting change. Amortize normal motion.
    bool reset=!environmentValid || abs(frame.geo.x-lastEnvironmentGeo.x)>.005f ||
               abs(frame.geo.y-lastEnvironmentGeo.y)>.005f || abs(frame.geo.z-lastEnvironmentGeo.z)>300 ||
               abs(frame.sun.y-lastEnvironmentSun.y)>.08f || abs(frame.sun.x-lastEnvironmentSun.x)>.12f ||
               abs(frame.sun.z-lastEnvironmentSun.z)>.12f;
    for(UINT j=0;j<(reset?6u:1u);j++){
        UINT i=environmentFace;
        environmentFace=(i+1)%6;
        auto h=faceRT;
        h.ptr+=i*stride;
        list->OMSetRenderTargets(1,&h,false,&faceZ);
        const float clear[4]={};
        list->ClearRenderTargetView(h,clear,0,nullptr);
        list->ClearDepthStencilView(faceZ,D3D12_CLEAR_FLAG_DEPTH,0,0,0,nullptr);
        Frame face=frame;
        face.right=axes[i][0]; face.up=axes[i][1]; face.forward=axes[i][2];
        face.right.w=focus.centerRadius.x;
        face.up.w=focus.centerRadius.y;
        face.forward.w=focus.centerRadius.z;
        face.frustum={-1,1,-1,1};
        list->SetGraphicsRoot32BitConstants(0,frameWords,&face,0);
        drawWorld(true,face,float(side),float(side),true);
    }
    lastEnvironmentGeo=frame.geo;
    lastEnvironmentSun=frame.sun;
    environmentValid=true;
    barrier(environmentCube.Get(),D3D12_RESOURCE_STATE_RENDER_TARGET,D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE);
    // Separate seat-centred probe. Only opaque meshes belonging to this
    // vehicle are visible. No terrain, runway, sky, windows or other vehicles.
    // Render to a scratch face so the mesh shader never samples a bound RTV.
    if(captureInterior){
        auto rt=color;
        rt.ptr+=17*stride;
        if(!interiorCube){
            auto desc=environmentCube->GetDesc();
            desc.Flags=D3D12_RESOURCE_FLAG_NONE;
            interiorCube=make(desc,D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE);
            D3D12_SHADER_RESOURCE_VIEW_DESC cube{};
            cube.Format=sceneFormat;
            cube.ViewDimension=D3D12_SRV_DIMENSION_TEXTURECUBE;
            cube.Shader4ComponentMapping=D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING;
            cube.TextureCube.MipLevels=1;
            dev->CreateShaderResourceView(interiorCube.Get(),&cube,irisSlot(environmentSlot+11));
            desc.DepthOrArraySize=1;
            desc.Flags=D3D12_RESOURCE_FLAG_ALLOW_RENDER_TARGET;
            interiorFaceRT=make(desc,D3D12_RESOURCE_STATE_RENDER_TARGET);
            dev->CreateRenderTargetView(interiorFaceRT.Get(),nullptr,rt);
        }
        auto owner=find_if(meshes.begin(),meshes.end(),[](const MeshDraw &m){return m.cabinPane;})->vertices.BufferLocation;
        auto c=focus.centerRadius;
        auto moved=[](float a,float b){return abs(a-b)>.35f;};
        bool refresh=reset || !interiorValid || owner!=interiorOwner ||
            moved(c.x,interiorCenter.x)||moved(c.y,interiorCenter.y)||moved(c.z,interiorCenter.z);
        interiorOwner=owner;interiorCenter=c;
        list->SetPipelineState(meshPSO.Get());
        for(UINT j=0;j<(refresh?6u:1u);++j){
            UINT i=interiorFace;
            interiorFace=(i+1)%6;
            list->OMSetRenderTargets(1,&rt,false,&faceZ);
            const float clear[4]={};
            list->ClearRenderTargetView(rt,clear,0,nullptr);
            list->ClearDepthStencilView(faceZ,D3D12_CLEAR_FLAG_DEPTH,0,0,0,nullptr);
            Frame face=frame;
            face.right=axes[i][0];face.up=axes[i][1];face.forward=axes[i][2];
            face.frustum={-1,1,-1,1};
            face.bodies[7].w=0;
            list->SetGraphicsRoot32BitConstants(0,frameWords,&face,0);
            for(auto &m:meshes)if(m.focused && !m.glass)submitMesh(m);
            barrier(interiorFaceRT.Get(),D3D12_RESOURCE_STATE_RENDER_TARGET,D3D12_RESOURCE_STATE_COPY_SOURCE);
            barrier(interiorCube.Get(),D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE,D3D12_RESOURCE_STATE_COPY_DEST);
            D3D12_TEXTURE_COPY_LOCATION dst{interiorCube.Get(),D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX};
            D3D12_TEXTURE_COPY_LOCATION src{interiorFaceRT.Get(),D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX};
            dst.SubresourceIndex=i;
            list->CopyTextureRegion(&dst,0,0,0,&src,nullptr);
            barrier(interiorCube.Get(),D3D12_RESOURCE_STATE_COPY_DEST,D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE);
            barrier(interiorFaceRT.Get(),D3D12_RESOURCE_STATE_COPY_SOURCE,D3D12_RESOURCE_STATE_RENDER_TARGET);
        }
        interiorValid=true;
    }
    list->OMSetRenderTargets(1,&color,false,&z);
    list->RSSetViewports(1,&vp);
    list->RSSetScissorRects(1,&rect);
    list->SetGraphicsRoot32BitConstants(0,frameWords,&frame,0);
}
