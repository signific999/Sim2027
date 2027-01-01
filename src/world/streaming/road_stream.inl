// The four SRVs are swapped as a unit. A geographic key selects a compact
// directory, local street pages and the cell-aligned lamp grid. The base
// atlas remains untouched so its bridge and cut references stay valid.
vector<int> roadTiles,wantedRoadTiles,buildingRoadTiles;
future<SurfaceBatch> roadWork;
ComPtr<ID3D12CommandQueue> roadQueue;
double roadLon=1000,roadLat=1000;
int lastRoadBudget=-1;
static int roadBudget(const GPU& gpu,int pressure){
    int level=gpu.earthBudget<5000?0:gpu.earthBudget<8000?1:gpu.earthBudget<16000?2:3;
    level=min(level,gpu.roadDetail==0?0:gpu.roadDetail==1?1:3);
    return 64<<max(0,level-pressure);
}
static void uploadExtraRoads(GPU &gpu,const vector<int>& active){
    auto &regions=roads::extensions();
    auto &base=roads::layout(roads::Region::Utah);
    vector<unsigned> index(128*128),street,lamps;
    vector<float> records;
    int ox=INT_MAX,oy=INT_MAX;
    for(int id:active){
        auto &t=regions.tiles[id];
        ox=min(ox,int(floor(t.x*base.eastScale/320./8))*8);
        oy=min(oy,int(floor(t.y*base.northScale/320./8))*8);
    }
    if(!active.empty()){
        lamps.resize(2+512*512);
        lamps[0]=unsigned(ox);
        lamps[1]=unsigned(oy);
    }
    for(int id:active){
        auto &t=regions.tiles[id];
        unsigned start=unsigned(index.size()),offset=unsigned(records.size()/4);
        index[roads::RoadRegions::key(t.x,t.y)]=start;
        auto dir=t.directory();
        index.resize(start+t.words+2);
        for(int i=0;i<t.words;++i)if(dir[i])index[start+i]=offset+dir[i];
        auto p=t.records();
        records.insert(records.end(),p,p+(t.roads->size()/4-t.words));
        if(t.streets){
            index[start+t.words]=unsigned(street.size()/2)+1;
            auto q=reinterpret_cast<const unsigned*>(t.streets->data());
            street.insert(street.end(),q,q+t.streets->size()/4);
        }
        if(t.lamps){
            auto q=reinterpret_cast<const unsigned*>(t.lamps->data());
            for(size_t i=0;i<t.lamps->size()/4;i+=2){
                // Snap all tiles to the same global 40 m lamp cell grid.
                double mx=t.x*base.eastScale/8+((q[i]&0xfffff)+.5)*.3125;
                double my=t.y*base.northScale/8+((q[i+1]&0xffffff)+.5)*.3125;
                if(airfield::catalog().at(base.west+mx/base.eastScale,base.south+my/base.northScale))continue;
                int u=int(floor(mx/.3125))-ox*128,v=int(floor(my/.3125))-oy*128;
                if(unsigned(u)>=4096*128 || unsigned(v)>=4096*128)throw runtime_error("Road lamp extent");
                auto slot=2+(v>>10)*512+(u>>10);
                if(!lamps[slot]){
                    lamps[slot]=unsigned(lamps.size());
                    lamps.resize(lamps.size()+64);
                }
                lamps[lamps[slot]+((v>>7)&7)*8+((u>>7)&7)]=(q[i]&0xfff00000)|
                    ((q[i+1]>>24)<<14)|((v&127)<<7)|(u&127);
                index[start+t.words+1]=1;
            }
        }
    }
    gpu.roadFixtures.clear();
    for(int id:active)for(auto &b:regions.tiles[id].blocks){
        if(b.vertices.empty())continue;
        unsigned first=unsigned(records.size()/4);
        float lon=float(base.west+(b.x+.5)*512/base.eastScale);
        float lat=float(base.south+(b.y+.5)*512/base.northScale);
        gpu.roadFixtures.push_back({lon,lat,first|0x80000000u,b.railVertices/3,UINT(b.vertices.size()/3)});
        records.resize(records.size()+b.vertices.size()*4);
        memcpy(records.data()+first*4,b.vertices.data(),b.vertices.size()*16);
    }
    auto send=[&](int slot,int width,int channels,auto& data,DXGI_FORMAT format){
        size_t stride=width*channels;
        size_t height=max(size_t(1),(data.size()+stride-1)/stride);
        if(height>16384)throw runtime_error("Road texture limit");
        data.resize(height*stride);
        gpu.texture(GPU::roadSlot+slot,width,int(height),data.data(),data.size()*4,false,1,false,false,1,format);
    };
    send(0,1024,1,index,DXGI_FORMAT_R32_UINT);
    send(1,4096,4,records,DXGI_FORMAT_R32G32B32A32_FLOAT);
    send(2,1024,2,street,DXGI_FORMAT_R32G32_UINT);
    send(3,1024,1,lamps,DXGI_FORMAT_R32_UINT);
}
void streamExtraRoads(GPU &gpu,double lon,double lat,double h,bool initial=false){
    auto &regions=roads::extensions();
    if(regions.tiles.empty())return;
    int budget=h>35000?0:roadBudget(gpu,pressure);
    if(initial || abs(lon-roadLon)>.003 || abs(lat-roadLat)>.003 || lastRoadBudget!=budget){
        wantedRoadTiles=budget?regions.select(lon,lat,budget,roadTiles):vector<int>{};
        lastRoadBudget=budget;
        roadLon=lon;roadLat=lat;
    }
    if(initial){
        roadTiles=wantedRoadTiles;
        uploadExtraRoads(gpu,roadTiles);
        return;
    }
    // Only a jump directly onto a nonresident tile waits for the new
    // contact grid. Continuous driving requests it well before the edge.
    auto &base=roads::layout(roads::Region::Utah);
    auto here=regions.at(int(floor((lon-base.west)*8)),int(floor((lat-base.south)*8)));
    bool wait=here && h<5000 && find(roadTiles.begin(),roadTiles.end(),int(here-regions.tiles.data()))==roadTiles.end();
    for(;;){
        if(roadWork.valid()){
            if(!wait && (!complete(roadWork)||!mayPublish()))return;
            if(wait && retiring.valid())retiring.get();
            auto ready=roadWork.get();
            roadQueue=ready.transfers->queue;
            if(buildingRoadTiles==wantedRoadTiles){
                gpu.publishEarth(*ready.transfers);
                roadTiles=move(buildingRoadTiles);
                ++published;
            }else ++discarded;
            retire(move(ready));
        }
        if(roadTiles==wantedRoadTiles)return;
        buildingRoadTiles=wantedRoadTiles;
        roadWork=async(launch::async,[device=gpu.dev,queue=roadQueue,selection=buildingRoadTiles]{
            SurfaceBatch b;
            b.transfers=make_unique<GPU>();
            b.transfers->openEarthWorker(device,queue);
            uploadExtraRoads(*b.transfers,selection);
            return b;
        });
        if(!wait)return;
    }
}
