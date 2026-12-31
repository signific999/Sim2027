#pragma once
// Sparse 1/12-degree pages. Both CPU and GPU address the same page and
// bilinear footprint. Two DEM texels around each edge support normal sampling.
struct HawaiianIslands
{
    static constexpr int width=312, height=144, side=904;
    vector<short> index=vector<short>(width*height);
    int count=0;
    HawaiianIslands()
    {
        if (!filesystem::exists("data/hawaii/index.bin")) return;
        auto data=readFile("data/hawaii/index.bin");
        if (data.size()!=index.size()*2) throw runtime_error("Invalid Hawaiian page index");
        memcpy(index.data(),data.data(),data.size());
        for (auto id:index)
            if (id && id!=++count) throw runtime_error("Invalid Hawaiian page order");
        if (count<2 || count>2048)
            throw runtime_error("Invalid Hawaiian terrain");
    }
    std::span<const char> terrain() const
    {
        // Map and contact queries can use the page index without loading the entire DEM.
        if(planet::earth::shared){
            static const planet::MappedAsset asset("data/hawaii/terrain.bin");
            if(asset.size()!=size_t(count)*side*side*2)throw runtime_error("Invalid Hawaiian terrain");
            return {asset.data(),asset.size()};
        }
        static const auto dem=readFile("data/hawaii/terrain.bin");
        if(dem.size()!=size_t(count)*side*side*2)throw runtime_error("Invalid Hawaiian terrain");
        return dem;
    }
    static const HawaiianIslands &get()
    {
        static HawaiianIslands region;
        return region;
    }
    static int page(double lon,double lat)
    {
        if (lon<-180 || lon>=-154 || lat<=18 || lat>30) return 0;
        int x=int((lon+180)*12), y=int((30-lat)*12);
        return get().index[y*width+x];
    }
    static double elevation(double lon,double lat,double fallback)
    {
        int id=page(lon,lat);
        if (!id) return fallback;
        double u=(lon+180)*12,v=(30-lat)*12;
        auto start=reinterpret_cast<const short *>(get().terrain().data())+size_t(id-1)*side*side;
        double value=sample(start,side,side,((u-floor(u))*900+2)/side,((v-floor(v))*900+2)/side)/6;
        return value<0 ? min(value,fallback) : value;
    }
    void uploadTerrain(GPU &gpu) const{
        gpu.texture(12,width,height,index.data(),index.size()*2);
        auto dem=terrain();
        gpu.texture(13,side,side,dem.data(),dem.size(),false,1,false,false,count,DXGI_FORMAT_R16_SNORM);
    }
    void upload(GPU &gpu,int skip,bool imageryOnly=false) const
    {
        if(skip<0 || !count){
            // Replace all array descriptors as well as releasing the old allocations.
            vector<short> ocean(width*height);
            gpu.texture(12,width,height,ocean.data(),ocean.size()*2);
            short blank[7]{};
            gpu.texture(13,1,1,blank,sizeof(blank),false,1,false,false,2,DXGI_FORMAT_R16_SNORM);
            gpu.texture(14,1,1,blank,sizeof(blank),false,1,false,false,2);
            gpu.texture(15,1,1,blank,sizeof(blank),false,1,false,false,7);
            return;
        }
        if(!imageryOnly)uploadTerrain(gpu);
        gpu.earthImage(14,"data/hawaii/satellite.bc7",1024,1024,8,skip,true,count);
        if (filesystem::exists("data/hawaii/airports.bc7"))
            gpu.earthImage(15,"data/hawaii/airports.bc7",8192,8192,10,skip,true,7);
        else
        {
            vector<char> empty(2*4*4*7);
            gpu.texture(15,4,4,empty.data(),empty.size(),false,1,false,false,7);
        }
    }
};
