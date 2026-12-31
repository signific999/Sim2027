#pragma once
#include "src/world/roaming.h"

namespace planet::d3d12 {
// Atlas scenes already reserve t23 for the active system and t25 for
// secondary imagery. The base and residuals stay separate from material LOD.
struct RegionStream {
    // Keep only the active backing store alive for the borrowed raster views.
    std::shared_ptr<const void> owner;
    double radius=venus::radius;
    RegionCache cache;
    void update(GPU& gpu,double lon,double lat){
        cache.stream(lon,lat,radius,[&](int row,auto values){
            constexpr UINT width=venus::atlasWidth;
            UINT rows=UINT((values.size()+width-1)/width);
            auto staging=gpu.buffer(size_t(rows)*width*2);
            void* ptr;
            DX(staging->Map(0,nullptr,&ptr));
            std::copy(values.begin(),values.end(),static_cast<std::int16_t*>(ptr));
            staging->Unmap(0,nullptr);
            auto target=gpu.textures[23].Get();
            gpu.begin();
            gpu.barrier(target,D3D12_RESOURCE_STATE_ALL_SHADER_RESOURCE,D3D12_RESOURCE_STATE_COPY_DEST);
            D3D12_TEXTURE_COPY_LOCATION dst={target,D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX};
            D3D12_TEXTURE_COPY_LOCATION src={staging.Get(),D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT};
            src.PlacedFootprint.Footprint={DXGI_FORMAT_R16_SNORM,width,rows,1,width*2};
            gpu.list->CopyTextureRegion(&dst,0,row,0,&src,nullptr);
            gpu.barrier(target,D3D12_RESOURCE_STATE_COPY_DEST,D3D12_RESOURCE_STATE_ALL_SHADER_RESOURCE);
            gpu.finish();
        });
    }
};
inline bool bindVenus(GPU& gpu,RegionStream& stream){
    auto storage=std::make_shared<roaming::VenusSurvey>();
    stream.owner=storage;
    auto& maps=*storage;
    bool survey=!roaming::legacyVenus() && std::filesystem::exists("data/orbit/Venus.global");
    if(survey){
        auto base=readFile("data/orbit/Venus.global");
        auto packed=maps.tiles.pack({reinterpret_cast<const unsigned char*>(base.data()),base.size()});
        maps.appendLayers(packed,stream.cache);
        gpu.texture(23,venus::atlasWidth,int(packed.size()/venus::atlasWidth),packed.data(),
                    packed.size()*sizeof(std::int16_t),false,1,false,false,1,DXGI_FORMAT_R16_SNORM);
    }
    const unsigned char fallback[]={126,128,24,static_cast<unsigned char>(survey?128:64)};
    auto data=maps.material.bytes;
    if(!data || !survey){
        gpu.texture(25,data?8192:1,data?4096:1,data?data:fallback,
                    data?maps.materialBytes:4,false,1,false,false,1,DXGI_FORMAT_R8G8B8A8_UNORM);
        return survey;
    }
    // All four channels are linear data. Never apply an sRGB transfer.
    constexpr int levels=8;
    std::vector<unsigned char> chain(maps.materialBytes*4/3);
    std::memcpy(chain.data(),data,maps.materialBytes);
    // Height now has its own lossless atlas. Use the old alpha byte for
    // provenance. Mid-gray means a pack predating the optional mask.
    std::vector<char> mask;
    if(std::filesystem::exists("data/orbit/Venus.coverage")){
        mask=readFile("data/orbit/Venus.coverage");
        if(mask.size()!=maps.materialBytes/32)throw std::runtime_error("Invalid Venus coverage mask");
    }
    for(size_t i=0;i<maps.materialBytes/4;++i)
        chain[i*4+3]=mask.empty()?128:(mask[i/8]&(1u<<(i%8)))?255:0;
    size_t start=0;
    int w=8192,h=4096;
    for(int m=1;m<levels;++m){
        auto src=chain.data()+start;
        start+=size_t(w)*h*4;
        auto dst=chain.data()+start;
        for(int y=0;y<h;y+=2){
            auto a=src+y*w*4,b=a+w*4;
            for(int x=0;x<w*4;x+=8)
                for(int c=0;c<4;++c)
                    *dst++=static_cast<unsigned char>((a[x+c]+a[x+c+4]+b[x+c]+b[x+c+4]+2)/4);
        }
        w/=2;h/=2;
    }
    gpu.texture(25,8192,4096,chain.data(),start+size_t(w)*h*4,true,levels,false,false,1,
                DXGI_FORMAT_R8G8B8A8_UNORM);
    return true;
}
// A single header row followed by the same REG1 directory and bounded
// slots used on Venus. No atlas belonging to the departing planet survives.
inline void bindMercury(GPU& gpu,RegionStream& stream,double radius,bool enabled){
    stream.radius=radius;
    std::vector<std::int16_t> packed(venus::atlasWidth);
    if(enabled && std::filesystem::exists("data/orbit/Mercury.regions")){
        auto bytes=std::make_shared<std::vector<char>>(readFile("data/orbit/Mercury.regions"));
        stream.owner=bytes;
        auto layers=regions({reinterpret_cast<const unsigned char*>(bytes->data()),bytes->size()});
        for(auto& layer:layers)if(layer.pixels.size()>4*1024*1024)
            throw std::invalid_argument("Mercury regional slot exceeds 4 Mi pixels");
        int first=appendRegions(packed,layers,stream.cache);
        packed[venus::atlasWidth-1]=std::int16_t(first);
    }
    gpu.texture(23,venus::atlasWidth,int(packed.size()/venus::atlasWidth),packed.data(),
                packed.size()*2,false,1,false,false,1,DXGI_FORMAT_R16_SNORM);
}
} // namespace planet::d3d12
