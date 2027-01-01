// Worker owns its command objects. Only completed batches may publish SRVs
// on the main thread, between frames (render() fences both eyes).
static constexpr size_t earthChunk=4u<<20;
Resource earthScratch,earthSpare;
ComPtr<ID3D12CommandAllocator> spareAllocator;
ComPtr<ID3D12GraphicsCommandList> spareList;
UINT64 spareFence=0;
std::function<void()> startGeometry;
// Submit one staging buffer while the worker fills the other. The final
// finish() drains both in queue order before this texture can be published.
void rotateEarthBuffer(){
    if(!earthSpare){
        earthSpare=buffer(earthChunk);
        DX(dev->CreateCommandAllocator(D3D12_COMMAND_LIST_TYPE_DIRECT,IID_PPV_ARGS(&spareAllocator)));
        DX(dev->CreateCommandList(0,D3D12_COMMAND_LIST_TYPE_DIRECT,spareAllocator.Get(),nullptr,IID_PPV_ARGS(&spareList)));
        DX(spareList->Close());
    }
    DX(list->Close());
    ID3D12CommandList* commands[]={list.Get()};
    queue->ExecuteCommandLists(1,commands);
    DX(queue->Signal(fence.Get(),++serial));
    if(fence->GetCompletedValue()<spareFence)
        DX(fence->SetEventOnCompletion(spareFence,nullptr));
    spareFence=serial;
    swap(earthScratch,earthSpare);
    swap(list,spareList);
    swap(allocator,spareAllocator);
}
bool earthWorker=false;
planet::earth::CancelFlag cancelEarth;
void checkEarthRequest()const{
    if(cancelEarth && cancelEarth->load(std::memory_order_relaxed))throw planet::earth::Cancelled{};
}
size_t earthBytes=0;
void openEarthWorker(ComPtr<ID3D12Device> device,ComPtr<ID3D12CommandQueue> prepared={}){
    dev=device;
    earthWorker=true;
    D3D12_COMMAND_QUEUE_DESC q={};
    if(prepared)queue=move(prepared);
    else DX(dev->CreateCommandQueue(&q,IID_PPV_ARGS(&queue)));
    DX(dev->CreateCommandAllocator(q.Type,IID_PPV_ARGS(&allocator)));
    DX(dev->CreateCommandList(0,q.Type,allocator.Get(),nullptr,IID_PPV_ARGS(&list)));
    DX(list->Close());
    DX(dev->CreateFence(0,D3D12_FENCE_FLAG_NONE,IID_PPV_ARGS(&fence)));
}
struct OpticalPage { int previous; const char* bytes; };
int pagesCopied=0,pagesUploaded=0;
void earthStrips(int slot,D3D12_RESOURCE_DESC d,const char* data,size_t size,size_t gap,int firstMip,
                 std::span<const OpticalPage> pages={},ID3D12Resource* previous=nullptr){
    checkEarthRequest();
    auto r=make(d,D3D12_RESOURCE_STATE_COPY_DEST);
    if(!earthScratch)earthScratch=buffer(earthChunk);
    const int total=int(d.MipLevels)*d.DepthOrArraySize;
    size_t offset=0,used=0;
    // Pack consecutive subresources into the same upload allocation.
    // A page with eight tiny mips should not take eight fence waits.
    D3D12_RANGE noRead{};
    char* dst;
    DX(earthScratch->Map(0,&noRead,(void**)&dst));
    begin();
    try{
        for(int i=0;i<total;++i){
            if(!pages.empty()){
                auto page=pages[i/d.MipLevels];
                if(page.previous>=0){
                    // Published optical arrays stay read-only on both direct queues.
                    D3D12_TEXTURE_COPY_LOCATION src={previous,D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX};
                    src.SubresourceIndex=page.previous*d.MipLevels+i%d.MipLevels;
                    D3D12_TEXTURE_COPY_LOCATION dstPage={r.Get(),D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX};
                    dstPage.SubresourceIndex=i;
                    list->CopyTextureRegion(&dstPage,0,0,0,&src,nullptr);
                    continue;
                }
                if(i%d.MipLevels==0){
                    data=page.bytes;
                    offset=0;
                }
            }
            if(i && i%d.MipLevels==0)offset+=gap;
            D3D12_PLACED_SUBRESOURCE_FOOTPRINT shape{};
            UINT rows;
            UINT64 bytes;
            dev->GetCopyableFootprints(&d,i,1,0,&shape,&rows,&bytes,nullptr);
            auto &f=shape.Footprint;
            const UINT pitch=f.RowPitch;
            const UINT lines=earthChunk/pitch;
            const UINT block=d.Format==DXGI_FORMAT_BC7_UNORM_SRGB?4:1;
            const UINT height=f.Height;
            if(!lines||offset>size||rows*bytes>size-offset)throw runtime_error("Invalid Earth upload footprint");
            if((slot==2 && i+firstMip==3)||(slot==3 && i+firstMip==7)){
                auto &mip=slot==2?globeTint:localTint;
                mip.width=int(f.Width);mip.height=int(height);
                auto src=reinterpret_cast<const unsigned char*>(data+offset);
                mip.pixels.assign(src,src+rows*bytes);
            }
            for(UINT y=0;y<rows;){
                if(used+pitch>earthChunk){
                    if(earthWorker){
                        earthScratch->Unmap(0,nullptr);
                        checkEarthRequest();
                        rotateEarthBuffer();
                        // Delay the large island DEM allocation until the
                        // satellite array has started transferring. This
                        // callback lives only on the private worker.
                        if(slot==14 && startGeometry && y>0)
                            std::exchange(startGeometry,{})();
                        DX(earthScratch->Map(0,&noRead,(void**)&dst));
                    }else finish();
                    begin();
                    used=0;
                }
                UINT n=min(UINT((earthChunk-used)/pitch),rows-y);
                if(bytes==pitch)memcpy(dst+used,data+offset+bytes*y,size_t(n)*pitch);
                else for(UINT k=0;k<n;++k)memcpy(dst+used+size_t(k)*pitch,data+offset+bytes*(y+k),bytes);
                shape.Offset=used;
                used=(used+size_t(n)*pitch+511)&~size_t(511);
                f.Height=min(n*block,height-y*block);
                D3D12_TEXTURE_COPY_LOCATION src={earthScratch.Get(),D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT};
                src.PlacedFootprint=shape;
                D3D12_TEXTURE_COPY_LOCATION target={r.Get(),D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX};
                target.SubresourceIndex=i;
                list->CopyTextureRegion(&target,0,y*block,0,&src,nullptr);
                y+=n;
            }
            offset+=rows*bytes;
        }
        earthScratch->Unmap(0,nullptr);
        auto readable=D3D12_RESOURCE_STATE_ALL_SHADER_RESOURCE;
        if(slot==73)readable|=D3D12_RESOURCE_STATE_COPY_SOURCE;
        barrier(r.Get(),D3D12_RESOURCE_STATE_COPY_DEST,readable);
        finish();
    }catch(...){
        // Even rejected assets may have queued a partial texture.
        if(earthWorker && fence->GetCompletedValue()<spareFence)
            fence->SetEventOnCompletion(spareFence,nullptr);
        throw;
    }
    earthBytes+=dev->GetResourceAllocationInfo(0,1,&d).SizeInBytes;
    textures[slot]=move(r);
    if(!earthWorker)bindEarth(slot);
}
void bindEarth(int i){
    auto slot=srv->GetCPUDescriptorHandleForHeapStart();
    slot.ptr+=i*dev->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV);
    dev->CreateShaderResourceView(textures[i].Get(),nullptr,slot);
}
void publishEarth(GPU& source,bool omitRoads=false){
    if(!omitRoads && source.textures[22])airfieldBatches=move(source.airfieldBatches);
    if(source.textures[roadSlot])roadFixtures=move(source.roadFixtures);
    if(source.textures[demSlot]){
        surveyBounds=source.surveyBounds;
        surveyWindow=source.surveyWindow;
        riverGrid=source.riverGrid;
        riverFlowRow=source.riverFlowRow;
    }
    if(source.textures[2])globeTint=move(source.globeTint);
    if(source.textures[3])localTint=move(source.localTint);
    for(int i=0;i<paints;++i)if(source.textures[i]){
        // Keep the active street directory, geometry, lights and masks as
        // one set when a more local road request supersedes this batch.
        if(omitRoads && (i==22 || i==49 || i==50 || (i>=53 && i<=55)))continue;
        swap(textures[i],source.textures[i]);
        bindEarth(i);
    }
}
// Inner world caching retains Earth layers for Moon/Mars round trips.
// An outer atlas invalidates that cache. Replace the Earth views with
// typed null descriptors before dropping the underlying allocations.
void releaseEarthLayers(GPU* retired=nullptr){
    if(!textures[74])return;
    riverGrid=surveyWindow=surveyBounds={};
    riverFlowRow=0;
    for(int i:{8,9,10,11,12,13,14,15,16,17,18,19,20,21,22,30,49,50,53,54,55,73,74,96,97,98,99,int(demSlot),int(basinSlot),int(regionSlot)}){
        if(!textures[i])continue;
        auto d=textures[i]->GetDesc();
        D3D12_SHADER_RESOURCE_VIEW_DESC view{};
        view.Format=d.Format;
        view.Shader4ComponentMapping=D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING;
        if(d.DepthOrArraySize>1){
            view.ViewDimension=D3D12_SRV_DIMENSION_TEXTURE2DARRAY;
            view.Texture2DArray.MipLevels=view.Texture2DArray.ArraySize=1;
        }else{
            view.ViewDimension=D3D12_SRV_DIMENSION_TEXTURE2D;
            view.Texture2D.MipLevels=1;
        }
        auto slot=srv->GetCPUDescriptorHandleForHeapStart();
        slot.ptr+=i*dev->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV);
        dev->CreateShaderResourceView(nullptr,&view,slot);
        if(retired)retired->textures[i]=move(textures[i]);
        else textures[i].Reset();
    }
    airfieldBatches.clear();
    roadFixtures.clear();
    poolMask=0;
    islandSkip=utahSkip=-1;
}
double earthBudget=0,earthUsage=0;
void measureEarth(){
    ComPtr<IDXGIAdapter3> adapter;
    DXGI_QUERY_VIDEO_MEMORY_INFO m{};
    if(SUCCEEDED(factory->EnumAdapterByLuid(dev->GetAdapterLuid(),IID_PPV_ARGS(&adapter))) &&
       SUCCEEDED(adapter->QueryVideoMemoryInfo(0,DXGI_MEMORY_SEGMENT_GROUP_LOCAL,&m)) && m.Budget){
        earthBudget=m.Budget/1048576.;
        earthUsage=m.CurrentUsage/1048576.;
    }else earthBudget=3072;
    if(planet::earth::limitMiB)earthBudget=min(earthBudget,double(planet::earth::limitMiB));
}

void uploadEarthTiles(const planet::earth::Selection& windows,
                      const planet::earth::Selection& active={},ID3D12Resource* previous=nullptr){
    using namespace planet::earth;
    vector<XMFLOAT4> table(3*(windows.size()+1));
    table[0].x=float(windows.size());
    int count=0;
    for(auto &w:windows)count+=w.width*w.height;
    if(count>144)throw runtime_error("Earth tile budget exceeded");
    vector<OpticalPage> pages;
    pages.reserve(max(2,count));
    pagesCopied=pagesUploaded=0;
    int slice=0,row=3;
    for(auto &w:windows){
        auto &l=tiles().layers.at(w.layer);
        table[row++]={float(l.west),float(l.north),float(l.columns*512/l.spanX),float(-l.rows*512/l.spanY)};
        table[row++]={float(w.x),float(w.y),float(w.width),float(w.height)};
        table[row++]={float(slice),float(l.airport),float(l.releaseHeight()),0};
        for(int y=w.y;y<w.y+w.height;++y){
            for(int x=w.x;x<w.x+w.width;++x){
                int old=previous?previousSlice(active,w.layer,x,y):-1;
                pages.push_back({old,l.asset->data()+52+size_t(y*l.columns+x)*tileBytes});
                if(old<0)++pagesUploaded;
                else ++pagesCopied;
                ++slice;
            }
        }
    }
    // Keep an array SRV for zero/one-page sets. The table excludes padding.
    if(pages.empty()){
        const unsigned blank[2]{};
        texture(73,1,1,blank,sizeof blank,true,1,false,false,2,DXGI_FORMAT_R8G8B8A8_UNORM_SRGB);
    }else{
        if(pages.size()==1)pages.push_back(pages.front());
        D3D12_RESOURCE_DESC d={D3D12_RESOURCE_DIMENSION_TEXTURE2D,0,tileWidth,tileWidth,
            UINT16(pages.size()),3,DXGI_FORMAT_R8G8B8A8_UNORM_SRGB,{1,0}};
        earthStrips(73,d,nullptr,tileBytes,0,0,pages,previous);
    }
    texture(74,3,int(table.size()/3),table.data(),table.size()*16,false,1,false,false,1,DXGI_FORMAT_R32G32B32A32_FLOAT);
}
