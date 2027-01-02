// Earth Shared uses the same shading and contact conventions as Classic.
// Workers own their inputs and never capture World, GPU or session pointers.
struct SurfaceBatch {
    shared_ptr<const BuildingIndex> buildings;
    unique_ptr<GPU> transfers,geometry;
    Patch elevation;
    int utah=-1,hawaii=-1;
    roads::Region roads=roads::Region::Utah;
    bool roadChange=false;
    planet::earth::Selection windows;
};
future<SurfaceBatch> detailWork,patchWork,tileWork;
// At most one optical job is active per world. Queue creation can stall
// an unrelated eye submission on the same device. Keep no retired pages.
// Reuse only the completed worker's queue. Each independent upload
// keeps a separate lane, with no retained allocator, texture or staging buffer.
ComPtr<ID3D12CommandQueue> preparedTileQueue,detailQueue,geometryQueue,patchQueue;
void prepareTileQueue(GPU& gpu){
    if(preparedTileQueue || visibleTiles.empty())return;
    D3D12_COMMAND_QUEUE_DESC desc{};
    DX(gpu.dev->CreateCommandQueue(&desc,IID_PPV_ARGS(&preparedTileQueue)));
}
planet::earth::CancelFlag detailCancel;
bool requestedUtah=false,requestedHawaii=false;
planet::earth::Selection visibleTiles;
future<void> retiring;
bool mayPublish(){
    if(!retiring.valid())return true;
    if(retiring.wait_for(chrono::seconds(0))!=future_status::ready)return false;
    retiring.get();
    return true;
}
void retire(SurfaceBatch&& old){
    // render() has fenced the previous frame. Release the old allocations
    // off the frame thread. Bound retirement to one batch at a time.
    retiring=async(launch::async,[batch=move(old)]()mutable{batch=SurfaceBatch{};});
}
planet::earth::Motion motion;
chrono::steady_clock::time_point lastSample{},lastBudget{};
int pressure=0,discarded=0,published=0;
double nextRaise=0;
static bool complete(future<SurfaceBatch>& task){
    return task.valid() && task.wait_for(chrono::seconds(0))==future_status::ready;
}
#include "road_stream.inl"
using Pavement=airfield::Catalog::Pavement;
Pavement pavement,wantedPavement,buildingPavement;
future<SurfaceBatch> pavementWork;
ComPtr<ID3D12CommandQueue> pavementQueue;
double pavementLon=1000,pavementLat=1000;
void streamPavement(GPU& gpu,double lon,double lat,bool settle=false){
    auto &catalog=airfield::catalog();
    // Hysteresis is several kilometres wider than this planning step.
    auto site=catalog.at(lon,lat);
    bool missing=site && !site->network.mask.empty() && !pavement.find(int(site-catalog.sites.data()));
    if(missing || abs(lat-pavementLat)>.005 || abs(lon-pavementLon)>.005){
        wantedPavement=catalog.select(lon,lat,pavement);
        pavementLon=lon;
        pavementLat=lat;
    }
    // A teleport onto a field must have matching taxi grades before the
    // first frame. Ordinary arrivals start uploading well outside the field.
    bool wait=missing || settle;
    for(;;){
        if(pavementWork.valid()){
            if(!wait && (!complete(pavementWork) || !mayPublish()))return;
            if(wait && retiring.valid())retiring.get();
            auto ready=pavementWork.get();
            pavementQueue=ready.transfers->queue;
            if(buildingPavement==wantedPavement){
                gpu.publishEarth(*ready.transfers);
                pavement=move(buildingPavement);
            }
            retire(move(ready));
        }
        if(wantedPavement==pavement)return;
        buildingPavement=wantedPavement;
        pavementWork=async(launch::async,[device=gpu.dev,queue=pavementQueue,detail=gpu.runwayDetail,plan=buildingPavement]{
            SurfaceBatch b;
            b.transfers=make_unique<GPU>();
            b.transfers->openEarthWorker(device,queue);
            airfield::catalog().uploadPavement(*b.transfers,detail,plan);
            return b;
        });
        if(!wait)return;
    }
}
static double patchDistance(const Patch& p,double lon,double lat){
    return max(abs(wrap(lon+180-p.x/240.)*240),abs(clamp((90-lat)*240,1024.,42176.)-p.y));
}
void streamShared(GPU& gpu,double lon,double lat,double altitude,double zoom){
    using namespace chrono;
    auto now=steady_clock::now();
    motion.observe(lon,lat,altitude,duration<double>(now-lastSample).count(),gpu.earthBudget);
    lastSample=now;
    if(body!=Body::Earth){
        // Moon and Mars use the same 240-post/degree windows, but keep
        // their own authored layers and have no Earth road or tile jobs.
        streamElevation(gpu,lon,lat,altitude,zoom,motion.planningHeight(zoom));
        return;
    }
    if(now-lastBudget>=milliseconds(500)){
        gpu.measureEarth();
        lastBudget=now;
        double t=duration<double>(now.time_since_epoch()).count();
        if(gpu.earthUsage>gpu.earthBudget*.90){
            pressure=min(3,pressure+1);
            nextRaise=t+10;
        }else if(gpu.earthUsage<gpu.earthBudget*.65 && pressure && t>nextRaise){
            --pressure;
            nextRaise=t+10;
        }
    }
    // A nadir orbital pass must not pull in an entire regional dataset.
    // Forecast the descent and account for optical magnification.
    const double h=motion.planningHeight(zoom);
    streamExtraRoads(gpu,lon,lat,h);
    // Avoid demoting a finer resident level midway through a descent
    // just because the vertical rate is easing off.
    const bool closing=motion.descending>=3 && !pressure;
    double lead=gpu.earthBudget>=12000?8:4;
    auto region=scenery::residency(lon,lat,gpu.utahSkip<5,gpu.islandSkip>=0);
    auto ahead=scenery::residency(motion.aheadX(lead),motion.aheadY(lead),false,false);
    // During a fast approach, start the final mip set directly instead
    // of queueing successive superseded copies of the same imagery.
    int skip=max(pressure,planet::earth::mip(gpu.imageryQuality,h,gpu.earthBudget));
    int ut=(region.utah||ahead.utah)?skip:5;
    int hi=(region.hawaii||ahead.hawaii) && h<120000 && HawaiianIslands::get().count?min(3,skip):-1;
    if(closing && region.utah && gpu.utahSkip>=0)ut=min(ut,gpu.utahSkip);
    if(closing && region.hawaii && gpu.islandSkip>=0)hi=hi<0?gpu.islandSkip:min(hi,gpu.islandSkip);
    using R=roads::Region;
    R road=residentRoads;
    if(h<35000){
        // A long fixed lookahead can skip over an island entirely on an
        // accelerated approach. Limit it to the remaining descent time.
        double roadLead=closing && motion.vz<0?clamp(altitude/-motion.vz,0.,lead):lead;
        auto intended=roads::regionAt(lon,lat,true,residentRoads);
        if(intended!=R::Utah || region.utah)road=intended;
        else if(hi>=0){
            auto aheadRoad=roads::regionAt(motion.aheadX(roadLead),motion.aheadY(roadLead),true,residentRoads);
            if(aheadRoad!=R::Utah)road=aheadRoad;
        }
    }
    const auto wanted=planet::earth::tiles().select(lon,lat,h,gpu.earthBudget,max(0,gpu.imageryQuality-pressure),visibleTiles);
    if(complete(tileWork) && mayPublish()){
        auto ready=tileWork.get();
        preparedTileQueue=ready.transfers->queue;
        if(ready.windows==wanted){
            gpu.publishEarth(*ready.transfers);
            visibleTiles=move(ready.windows);
            gpu.pagesCopied+=ready.transfers->pagesCopied;
            gpu.pagesUploaded+=ready.transfers->pagesUploaded;
            ++published;
        }else ++discarded;
        retire(move(ready));
    }
    if(!tileWork.valid() && wanted!=visibleTiles){
        tileWork=async(launch::async,[device=gpu.dev,prepared=preparedTileQueue,wanted,active=visibleTiles,previous=gpu.textures[73]]{
            SurfaceBatch b;
            b.windows=wanted;
            b.transfers=make_unique<GPU>();
            b.transfers->openEarthWorker(device,prepared);
            b.transfers->uploadEarthTiles(wanted,active,previous.Get());
            return b;
        });
    }
    if(detailWork.valid() && (requestedUtah!=(ut<5) || requestedHawaii!=(hi>=0)))
        detailCancel->store(true,memory_order_relaxed);
    if(complete(detailWork) && mayPublish()){
        SurfaceBatch ready;
        try{ready=detailWork.get();}
        catch(const planet::earth::Cancelled&){++discarded;}
        if(ready.transfers)detailQueue=ready.transfers->queue;
        if(ready.geometry)geometryQueue=ready.geometry->queue;
        // Obsolete work cannot replace the active region after a reversal.
        if(ready.transfers && (ready.utah<5)==(ut<5) && (ready.hawaii>=0)==(hi>=0)){
            const bool staleRoads=ready.roadChange && ready.roads!=road;
            gpu.publishEarth(*ready.transfers,staleRoads);
            if(ready.geometry)gpu.publishEarth(*ready.geometry,staleRoads);
            gpu.utahSkip=ready.utah;gpu.islandSkip=ready.hawaii;
            if(ready.roadChange && !staleRoads){
                residentRoads=ready.roads;
                buildings.swap(ready.buildings);
            }
            ++published;
        }else if(ready.transfers)++discarded;
        if(ready.transfers)retire(move(ready));
    }
    if(!detailWork.valid() && (gpu.utahSkip!=ut || gpu.islandSkip!=hi || road!=residentRoads)){
        bool retainDem=gpu.islandSkip>=0 && hi>=0;
        // A second bounded upload lane is reserved for arrivals where
        // geometry and imagery can be staged independently. They still
        // publish together and are discarded together on a reversal.
        bool parallel=gpu.earthBudget>=12000 && gpu.earthBudget-gpu.earthUsage>=6144 &&
                      !pressure && ((hi>=0 && !retainDem) || (ut<5 && road!=residentRoads));
        bool mainland=gpu.utahSkip!=ut,islands=gpu.islandSkip!=hi,roadsChanged=road!=residentRoads;
        detailCancel=make_shared<atomic_bool>(false);
        requestedUtah=ut<5;
        requestedHawaii=hi>=0;
        detailWork=async(launch::async,[=,device=gpu.dev,detail=gpu.roadDetail,cancel=detailCancel,
                                       primary=detailQueue,secondary=geometryQueue]{
            SurfaceBatch b;
            b.utah=ut;b.hawaii=hi;b.roads=road;b.roadChange=roadsChanged;
            b.transfers=make_unique<GPU>();
            auto &g=*b.transfers;
            g.openEarthWorker(device,primary);
            g.cancelEarth=cancel;
            auto geometry=[=,&b](GPU& target){
                target.cancelEarth=cancel;
                target.checkEarthRequest();
                if(islands && hi>=0 && !retainDem)HawaiianIslands::get().uploadTerrain(target);
                if(roadsChanged){
                    target.checkEarthRequest();
                    target.roadDetail=detail;
                    auto snapshot=make_unique<World>(Body::Earth);
                    // Projected roads can be outside the camera DEM patch.
                    // Build the lights against their own survey on entry.
                    auto &bounds=roads::layout(road);
                    double x=lon,y=lat;
                    if(!bounds.contains(x,y,.35)){
                        x=bounds.west+bounds.width/8192.;
                        y=bounds.south+bounds.height/8192.;
                    }
                    snapshot->patch=Patch::load(int((x+180)*240),clamp(int((90-y)*240),1024,42176));
                    snapshot->uploadRoads(target,road);
                    b.buildings=move(snapshot->buildings);
                }
            };
            future<unique_ptr<GPU>> auxiliary;
            auto launchGeometry=[&]{
                auxiliary=async(launch::async,[geometry,device,secondary]{
                    auto target=make_unique<GPU>();
                    target->openEarthWorker(device,secondary);
                    geometry(*target);
                    return target;
                });
            };
            if(parallel){
                if(hi==0 && islands && !retainDem)g.startGeometry=launchGeometry;
                else launchGeometry();
            }
            if(mainland){
                g.earthImage(3,"data/slc.rgba",12288,10240,10,ut);
                g.earthImage(5,"data/basin.rgba",4096,4096,10,ut);
                g.earthImage(6,"data/aerial.rgba",16384,11264,10,planet::earth::tiles().airport?max(2,ut):ut);
                g.earthImage(30,"data/provo.bc7",16384,11264,9,ut,true);
            }
            if(islands)HawaiianIslands::get().upload(g,hi,true);
            if(g.startGeometry)std::exchange(g.startGeometry,{})();
            if(parallel)b.geometry=auxiliary.get();
            else geometry(g);
            return b;
        });
    }
    streamElevation(gpu,lon,lat,altitude,zoom,h);
}
void streamElevation(GPU& gpu,double lon,double lat,double altitude,double zoom,double h){
    // A rapidly moving observer can outrun every pending DEM request.
    // Once outside its full footprint, the old patch must not reappear on
    // a later orbit just because no successor happened to finish in time.
    if(patch.active && patchDistance(patch,lon,lat)>=1024){
        patch.active=false;
        if(body==Body::Earth)gpu.poolMask=0;
    }
    // A prefetched survey may finish at different points in the dive.
    // Keep it fenced in the future until the real view reaches the
    // survey threshold. Drain obsolete work on a pull-up.
    const bool holdSurvey=h<250000 && !planet::earth::surveyVisible(altitude,zoom);
    if(!holdSurvey && complete(patchWork) && mayPublish()){
        auto ready=patchWork.get();
        patchQueue=ready.transfers->queue;
        if(patchDistance(ready.elevation,lon,lat)<800 && h<250000){
            auto &g=*ready.transfers;
            gpu.publishEarth(g);
            if(body==Body::Earth){
                gpu.poolMask=g.poolMask;
                copy_n(g.poolCeiling,4,gpu.poolCeiling);
            }
            swap(patch,ready.elevation);
            ++published;
        }else ++discarded;
        retire(move(ready));
    }
    if(!patchWork.valid() && h<250000 && (!patch.active || patchDistance(patch,lon,lat)>400 ||
            (body==Body::Earth && scenery::RegionalDEM::refresh(patch.x,patch.y,lon,lat)))){
        double x=motion.aheadX(.5),y=motion.aheadY(.5);
        if(max(abs(wrap(x-lon)),abs(y-lat))>1){x=lon;y=lat;}
        patchWork=async(launch::async,[device=gpu.dev,prepared=patchQueue,x,y,planetBody=body,weather=gpu.weather,wx=gpu.weatherLon,wy=gpu.weatherLat]{
            SurfaceBatch b;
            b.transfers=make_unique<GPU>();
            auto &g=*b.transfers;
            g.openEarthWorker(device,prepared);
            int col=int((180+x)*240),row=clamp(int((90-y)*240),1024,42176);
            if(planetBody==Body::Earth){
                g.weather=weather;g.weatherLon=wx;g.weatherLat=wy;
                auto snapshot=make_unique<World>(Body::Earth);
                snapshot->patch=Patch::load(col,row);
                snapshot->upload(g);
                b.elevation=move(snapshot->patch);
            }else{
                // Preserve BE240 grid posts and the same float conversion as
                // initial upload. Publish CPU and GPU survey data together.
                b.elevation=Patch::load(col,row,planetBody);
                World::uploadSurvey(g,4,2048,b.elevation.pixels.data());
            }
            return b;
        });
    }
}
