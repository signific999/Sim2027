// Rolling R32 terrain textures keep their descriptors between page changes.
// render() fences its command allocator before returning, so one upload
// buffer is sufficient, including when two eyes share the same page.
Resource terrainStaging;
bool terrainQueued=false;
static constexpr UINT nearSide=512,farSide=1024;
static constexpr size_t nearBytes=nearSide*nearSide*sizeof(float),farBytes=farSide*farSide*sizeof(float);
void stageTerrain(const vector<float>& fine,const vector<float>& wide,bool first){
    if(fine.size()*sizeof(float)!=nearBytes || wide.size()*sizeof(float)!=farBytes)
        throw runtime_error("Invalid rolling terrain dimensions");
    if(first || !terrainStaging){
        texture(0,nearSide,nearSide,fine.data(),nearBytes,false,1,false,false,1,DXGI_FORMAT_R32_FLOAT);
        texture(1,farSide,farSide,wide.data(),farBytes,false,1,false,false,1,DXGI_FORMAT_R32_FLOAT);
        if(!terrainStaging)terrainStaging=buffer(nearBytes+farBytes);
        return;
    }
    D3D12_RANGE noReads{};
    void* dst;
    DX(terrainStaging->Map(0,&noReads,&dst));
    memcpy(dst,fine.data(),nearBytes);
    memcpy(static_cast<char*>(dst)+nearBytes,wide.data(),farBytes);
    terrainStaging->Unmap(0,nullptr);
    terrainQueued=true;
}
void copyTerrain(){
    if(!terrainQueued)return;
    // Both widths already have 256-byte row alignment and the second
    // footprint starts on a 512-byte boundary.
    for(int i=0;i<2;++i){
        auto dst=textures[i].Get();
        UINT side=i?farSide:nearSide;
        D3D12_TEXTURE_COPY_LOCATION to={dst,D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX};
        D3D12_TEXTURE_COPY_LOCATION from={terrainStaging.Get(),D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT};
        from.PlacedFootprint={i?nearBytes:0,{DXGI_FORMAT_R32_FLOAT,side,side,1,UINT(side*sizeof(float))}};
        barrier(dst,D3D12_RESOURCE_STATE_ALL_SHADER_RESOURCE,D3D12_RESOURCE_STATE_COPY_DEST);
        list->CopyTextureRegion(&to,0,0,0,&from,nullptr);
        barrier(dst,D3D12_RESOURCE_STATE_COPY_DEST,D3D12_RESOURCE_STATE_ALL_SHADER_RESOURCE);
    }
    terrainQueued=false;
}
