#pragma once
#include "src/planetary/earth.h"
#include "src/planetary/mapped_asset.h"
#include "src/planetary/earth_tiles.h"
#include "src/environment/weather.h"
#include "src/environment/mars_wind.h"
#include "src/world/scenery/foliage.h"
#include "src/world/airports/fixture_range.h"
#include "src/world/scenery/surface_profiles.h"
#include "src/environment/ocean/waves.h"
#include "src/environment/ocean/water_state.h"
#include <DirectXMath.h>
#include <algorithm>
#include <chrono>
#include <d3d12.h>
#include <dxgi1_6.h>
#include <filesystem>
#include <fstream>
#include <future>
#include <iostream>
#include <map>
#include <openxr/openxr.h>
#include <openxr/openxr_platform.h>
#include <stdexcept>
#include <string>
#include <vector>
#include <windows.h>
#include <wrl/client.h>
using namespace DirectX;
using Microsoft::WRL::ComPtr;
using namespace std;
using Resource = ComPtr<ID3D12Resource>;
#define DX(call)                                                                                                       \
    do                                                                                                                 \
    {                                                                                                                  \
        HRESULT hr = (call);                                                                                           \
        if (FAILED(hr))                                                                                                \
            throw runtime_error(#call " HRESULT " + to_string(hr));                                                    \
    } while (0)
namespace fleet { struct SpinLayout; }
struct Frame
{
    XMFLOAT4 right, up, forward, frustum, geo, sun, patch, bodies[8];
    XMFLOAT2 aerialOrigin;
    UINT cellFraction;
    // Keep the ephemeris out of the root constants. Shared with both eyes.
    XMFLOAT4 solar[18]{},siteSphere{};
    int surfaceBody=-1; // Native atlas body ID, separate from patch.z
    bool backdropOnly=false; // CPU only, outside the root constants
    bool stereoEye=false; // CPU only, set by XR::eyeFrame
    float opticalZoom=1; // Per-view zoom, independent of the eye frustum.
};
inline constexpr UINT frameWords=offsetof(Frame,solar)/4;
static_assert(frameWords + 1 <= 64, "D3D12 root signature budget exceeded");
inline vector<char> readFile(string name)
{
    if(name.starts_with("build/") && name.ends_with(".cso")){
        string key="SHADER_"+name.substr(6,name.size()-10);
        auto resource=FindResourceA(nullptr,key.c_str(),MAKEINTRESOURCEA(10));
        auto bytes=resource?SizeofResource(nullptr,resource):0;
        auto data=bytes?static_cast<const char*>(LockResource(LoadResource(nullptr,resource))):nullptr;
        if(!data)throw runtime_error("Missing embedded shader "+name);
        return vector<char>(data,data+bytes);
    }
    ifstream f(name, ios::binary | ios::ate);
    if (!f)
        throw runtime_error("Missing " + name);
    vector<char> b(size_t(f.tellg()));
    f.seekg(0);
    if (!f.read(b.data(), b.size()))
        throw runtime_error(name);
    return b;
}
#include "src/core/diagnostics/performance.h"
struct GPU
{
    simperf::Trace *trace = nullptr;
    int imageryQuality=3; // 0..3, one octave per step
    int utahSkip=-1, islandSkip=-1;
    ComPtr<IDXGIFactory6> factory;
    ComPtr<ID3D12Device> dev;
    ComPtr<ID3D12CommandQueue> queue;
    ComPtr<ID3D12CommandAllocator> allocator;
    ComPtr<ID3D12GraphicsCommandList> list;
    ComPtr<ID3D12Fence> fence;
    ComPtr<ID3D12RootSignature> root;
    ComPtr<ID3D12PipelineState> terrain, riverSurface, sky, starPSO, part, field, fieldOpaque, fieldShadow;
    enum class BuildingDetail { Automatic, Basic, Full };
    BuildingDetail buildingDetail=BuildingDetail::Automatic;
    bool showBuildingDetails() const{
        return density[1]>0 && (buildingDetail==BuildingDetail::Full ||
            (buildingDetail==BuildingDetail::Automatic && density[1]>=2));
    }
    struct FieldBatch {
        XMFLOAT4 bounds;
        UINT buildings,first,signs,count;
        bool city=false,road=false,detail=false;
        UINT boards=0,taxi=0;
        float east=0,bottom=0,top=0;
        float rangeSquared(const XMFLOAT4 &geo) const{
            return airfield::rangeSquared(bounds,east,bottom,top,geo.x,geo.y,geo.z);
        }
    };
    vector<FieldBatch> airfieldBatches;
    struct ExtraFixture {
        float lon,lat;
        UINT first,rails,total;
    };
    vector<ExtraFixture> roadFixtures;
    // origin.w selects a box (0), cylinder (1), light disc (2), HUD (3), boulder (5)
    // or textured box (-1-slot). Axis w values carry emission, ribs and bump.
    struct DrawPart
    {
        XMFLOAT4 origin, x, y, z, color;
        XMFLOAT4 rotor{}; // cyclic pitch in LUT rows, coning slope, hinge radius
        XMFLOAT4 volume{}; // profile texture, pitch row, axial bound / radius, detail
    };
    vector<DrawPart> parts;
    // Independent of the 64 surface lights. Same optics and depth test as headlights.
    vector<DrawPart> opticalSources;
    XMFLOAT4 wingLens[2]{};
    // A bank is allocated per visible equipped ship. Low six draw bits remain camera enables.
    static constexpr UINT fixtureBanks=8, fixtureCount=64*fixtureBanks;
    XMFLOAT4 fixtureRGB[fixtureCount]{};
    UINT fixtureUsed=0;
    struct MeshDraw
    {
        DrawPart transform;
        UINT first, count;
        bool glass;
        bool focused = false;
        D3D12_VERTEX_BUFFER_VIEW vertices{};
        int node = -1;
        bool combiner=false;
        bool cabinPane=false;
        bool castsShadow=true;
        XMFLOAT4 optics[3]{}; // final xyz are gun status, count and rotor speed
        XMFLOAT4 paintCoat{};
    };
    vector<MeshDraw> meshes;
    // Actual mesh draw calls for the last rendered eye, including cascades.
    unsigned meshCalls=0,shadowCalls=0;
    double waterTime=0;
    // Keep cloud drift and weather evolution running in a still ocean preview.
    bool freezeWaves=false;
    double waveTime() const { return freezeWaves ? 0. : waterTime; }
    int seaState=1, waterDetail=1, runwayDetail=2, roadDetail=2;
    bool whitecaps=true;
    int ao = 1;
    float normalStrength = 1;
    bool directional = true;
    ComPtr<ID3D12PipelineState> occlusion, filterAO;
    Resource rawAO, cloudVolume, runwayRadiance;
    ComPtr<ID3D12PipelineState> cloudMarch, cloudBlend;
    bool editorClearAir=false,editorCloudLayer=false;
    int orbitalAirMode=1; // Previous, Earth scattering, GlobeDemo
    bool orbitalOzone=true;
    int clouds=0;
    SkyWeather weather;
    unsigned poolMask=0;
    float poolCeiling[4]{};
    double surfaceClockOffset=0; // simulated hours from the starting date, including time controls
    double weatherLon=0,weatherLat=0,weatherEpoch=0;
    bool planetaryWeather=false;
    void loadWeather(){
        if(textures[75])return;
        auto climate=readFile("data/climate.r8");
        auto mosaic=readFile("data/clouds.r8");
        if(climate.size()!=3110400 || mosaic.size()!=11184810)
            throw runtime_error("Invalid cloud pack. Run weather_data.py.");
        texture(76,720,360,climate.data(),climate.size(),false,1,true,false,12,DXGI_FORMAT_R8_UNORM);
        texture(75,4096,2048,mosaic.data(),mosaic.size(),false,12,true);
    }
    float cloudBase=3000, cloudTop=5000, cloudCover=.45f, cloudDensity=1, cloudEast=8, cloudNorth=2;
    // Keep the phase continuous across live wind edits. These offsets are
    // updated once per simulation change, never per view or stereo eye.
    EarthWind cloudOrigin{},rippleOrigin{};
    EarthWind cloudTravel(const sea::Weather &source,const WindField &field=windField) const {
        if(field.count)return field.prevailing(field.layers[field.count-1].wind,waterTime,true);
        if(source.wind<0)return {waterTime*cloudEast,waterTime*cloudNorth};
        auto displacement=field.prevailing(source.velocity(),waterTime,true);
        // Use the upper limit of the surface profile for the whole cloud field.
        double speed=field.mode==WindField::Uniform?1.:1.3;
        return {speed*displacement.east,speed*displacement.north};
    }
    static EarthWind rippleVelocity(const sea::Weather &source){
        auto v=source.velocity();
        double scale=min(.22,12./max(1.,hypot(v.east,v.north)));
        return {v.east*scale,v.north*scale};
    }
    void windChanged(const sea::Weather &previous,const WindField &previousField=windField){
        auto rebase=[&](EarthWind &offset,EarthWind before,EarthWind after){
            offset.east+=waveTime()*(before.east-after.east);
            offset.north+=waveTime()*(before.north-after.north);
        };
        auto before=cloudTravel(previous,previousField),after=cloudTravel(sea::weather);
        cloudOrigin.east+=before.east-after.east;
        cloudOrigin.north+=before.north-after.north;
        rebase(rippleOrigin,rippleVelocity(previous),rippleVelocity(sea::weather));
    }
    // Timeline-driven clouds must seek to the same place on editor scrub,
    // launch and resume. Integrate the authored wind by fixed quadrature per key.
    EarthWind timelineTravel{};
    void updateWeather(const SkyWeather &source,double lon,double lat,double height,double hour,double elapsed,float cover){
        constexpr double rad=DynamicWeather::deg;
        auto &d=source.dynamic;
        // Resolve from the current authored inputs, even after a live edit.
        weather.thermal=source.thermal;weather.dynamic=d;
        if(!d.enabled && !source.thermal.mode)return;
        auto s=source.sample(lon,lat,height,hour,elapsed,cover,cloudBase,cloudTop);
        if(source.windKts<0 && !(d.enabled && d.count) && sea::weather.wind>=0)s.speed=sea::weather.wind;
        weather.resolveFrame(s,elapsed,cloudCover);
        if(!d.enabled || !d.count)return;
        sea::weather.wind=float(s.speed);
        sea::weather.east=float(sin(rad*s.from));sea::weather.north=float(cos(rad*s.from));
        timelineTravel={};
        double t=max(0.,elapsed);
        if(windField.count){
            timelineTravel=windField.prevailing(windField.layers[windField.count-1].wind,t*3600,true);
            return;
        }
        double begin=0;
        for(int i=0;i<=d.count && begin<t;i++){
            double end=i==d.count?t:min(t,double(d.keys[i].hour));
            if(end<=begin)continue;
            for(int j=0;j<8;j++){
                auto k=d.at(begin+(j+.5)*(end-begin)/8.);
                double distance=(windField.mode==WindField::Uniform?1.:1.3)*k.speed*1852*(end-begin)/8.;
                timelineTravel.east-=sin(k.from*rad)*distance;
                timelineTravel.north-=cos(k.from*rad)*distance;
            }
            begin=end;
        }
    }
    EarthWind cloudDrift() const {
        if(!weather.motion)return {};
        if(weather.dynamic.enabled && weather.dynamic.count)return timelineTravel;
        auto v=cloudTravel(sea::weather);
        return {cloudOrigin.east+v.east,cloudOrigin.north+v.north};
    }
    static constexpr UINT cloudSlot=77;
    // Adjacent Z slices packed into RG. One bilinear lookup per noise octave.
    void cloudNoise(){
        vector<unsigned char> noise(256*256*2);
        unsigned seed=18319;
        for(int i=0;i<65536;i++){
            seed=1664525u*seed+1013904223u;
            noise[i*2]=static_cast<unsigned char>(seed>>24);
        }
        for(int y=0;y<256;y++)for(int x=0;x<256;x++)
            noise[2*(256*y+x)+1]=noise[2*(256*((y+17)&255)+((x+37)&255))];
        texture(cloudSlot,256,256,noise.data(),noise.size(),false,1,false,false,1,DXGI_FORMAT_R8G8_UNORM);
    }
    bool shadowsEnabled = true;
    bool detailedVehicleShadows = true;
    struct FocusCaster
    {
        XMFLOAT4 centerRadius{};
        size_t beginPart = 0, endPart = 0, meshCount = 0;
        bool cockpit = false;
    } focus;
    struct Feed
    {
        XMFLOAT4 right, up, forward, frustum;
        UINT width = 0, height = 0;
        bool mirrorVR = false;

        // The seated eye is the origin. Bisect the incident and outgoing
        // directions so the configured aim still hits the mirror center.
        void reflectEye(const Frame &frame, XMFLOAT4 *projection)
        {
            auto center = XMVectorSet(right.w, up.w, forward.w, 0);
            auto eye = XMVectorSet(frame.right.w, frame.up.w, frame.forward.w, 0);
            auto axis = [](const XMFLOAT4 &a) { return XMVectorSet(a.x,a.y,a.z,0); };
            auto n = XMVector3Normalize(XMVectorSubtract(XMVector3Normalize(center), axis(forward)));
            auto toCenter = XMVector3Reflect(XMVectorSubtract(center, eye), n);
            auto origin = XMVectorSubtract(center, toCenter);
            right.w = XMVectorGetX(origin);
            up.w = XMVectorGetY(origin);
            forward.w = XMVectorGetZ(origin);

            // Follow the glass with an off-axis crop. Reflect the basis too
            // so the pixel shader can project the actual eye-to-glass ray.
            auto tangent = [&](const XMFLOAT4 &a) { return XMVectorGetX(XMVector3Dot(toCenter, axis(a))); };
            float z = max(.05f, tangent(forward));
            float x = tangent(right)/z, y = tangent(up)/z;
            float w = max(.22f, frustum.y), h = max(.13f, frustum.w);
            frustum = {x-w,x+w,y-h,y+h};
            XMStoreFloat4(projection, XMVector3Reflect(axis(right), n));
            XMStoreFloat4(projection+1, XMVector3Reflect(axis(up), n));
            XMStoreFloat4(projection+2, XMVector3Reflect(axis(forward), n));
            projection[3] = {x,y,.5f/w,-.5f/h};
        }
    };
    static constexpr UINT mirrorBase = 237 + 3*4096 + 33;
    static constexpr UINT treadBase=mirrorBase+37;
    XMFLOAT4 trackOffset{},plantSource{};
    vector<unsigned> trackPage,surveyScreen;
    static constexpr UINT surveyBase=treadBase+1+4096;
    static constexpr UINT bridgeBase=surveyBase+512*320/4+16, bridgeCount=768*544;
    vector<XMFLOAT4> bridgeScreen;
    XMFLOAT4 cabin[7]{};
    static constexpr UINT cabinBase=bridgeBase+bridgeCount/4, cabinSize=128*40*20+4*64*32;
    // Pose and a ship-local grid of incident light moments. See hangarLight in world.hlsl.
    static constexpr UINT hangarBase=cabinBase+cabinSize+7, hangarSize=133*27*9+31*32*39;
    static constexpr UINT navBase=hangarBase+5+hangarSize+19,navPixels=640*400;
    static constexpr UINT hullBase=navBase+5*navPixels/4,hullCells=192*144*36/4;
    static constexpr UINT seasonBase=hullBase+hullCells+2+fixtureCount;
    static constexpr UINT stormBase=seasonBase+7+3*SkyWeather::Ground::Airport::capacity;
    static_assert(stormBase==913123);
    static constexpr UINT thermalBase=stormBase+2+12*3;
    static constexpr UINT heatSide=9,heatStride=2*heatSide*heatSide+1;
    static constexpr UINT weatherEnd=thermalBase+2+12*heatStride;
    vector<XMFLOAT4> thermalGrid;
    // One bounded tile for both eyes. Near the camera samples are 1/16
    // degree apart. The outer rows extend the approximation to 4 degrees.
    // Profile interpolation leaves the vertical snow transition continuous.
    template<class Survey> void prepareClimate(const Survey &world,double lon,double lat){
        auto &ground=weather.ground;
        const auto &track=ground.track;
        auto &m=track.model;
        auto &h=ground.history;
        if(!h.active || !m.mode){thermalGrid.clear();return;}
        thermalGrid.resize(2+heatStride*h.count);
        thermalGrid[0]={float(lon),float(lat),m.ceiling,float(h.count)};
        thermalGrid[1]={m.radius,min(m.radius,m.fade),0,0};
        double t=0.;
        for(int i=0;i<h.count;i++){
            auto &b=h.bands[i];
            double mid=t+.5*b.age;
            t+=b.age;
            auto dst=thermalGrid.data()+2+i*heatStride;
            double x,y;
            m.center(mid,x,y);
            auto center=DynamicWeather::point(x,y);
            bool enabled=mid>=m.start && (!m.duration || mid<m.start+m.duration);
            dst[0]={float(center.x),float(center.y),float(center.z),enabled?m.anomaly:0.f};
            for(int j=0;j<9;j++)for(int k=0;k<9;k++){
                constexpr double delta[]={-4.,-1.6875,-.5,-.0625,0,.0625,.5,1.6875,4.};
                x=remainder(lon+delta[k],360.);
                y=clamp(lat+delta[j],-90.,90.);
                auto [shelter,exposure]=world.thermalTerrain(x,y,track.utc);
                auto p=track.profile(x,y,mid,shelter,exposure);
                int q=1+(9*j+k)*2;
                dst[q]={float(p.seaLevel-p.anomaly),float(p.inversion),float(p.snowOffset),float(p.soil)};
                dst[q+1]={float(p.asphalt),float(p.concrete),float(p.bridge),float(p.runway)};
            }
        }
    }
    static_assert(seasonBase==913092); // terrain/seasons.hlsli
    XMFLOAT4 shipPlot[19]{};
    bool binoculars=false;
    vector<unsigned> navScreen,operations;
    bool navDirty=false;
    XMFLOAT4 hangarPose[5]{};
    shared_ptr<vector<XMFLOAT4>> hangarGrid, uploadedHangar;
#include "raceta_svs_gpu.inl"
    struct VehicleViews
    {
        Feed views[6];
        bool enabled = false;
    } feeds;
    Resource feedImages[6], feedDepth[6];
    array<XMFLOAT4,8> wakes{};
    int wakeCount=0;
    // Instance rows follow solar and wake data in the per-view upload buffer.
    static constexpr UINT particleLimit=4096;
    struct Sprite { XMFLOAT4 center,axis,color; };
    vector<Sprite> sprites;
    ComPtr<ID3D12PipelineState> particlePSO;
    Resource heatSource;
    bool atlasMaps=false;
    bool heatAllowed=true, opticalGlare=true;
    void beginObjects()
    {
        surveyScreen.clear();bridgeScreen.clear();cabin[0]={};trackOffset={};plantSource={};
        hangarGrid.reset();hangarPose[0]={};
        shipPlot[0]={};shipPlot[17]={};shipPlot[18]={};binoculars=false;
        sprites.clear();opticalSources.clear();fixtureUsed=0;wingLens[0]=wingLens[1]={};
        wakeCount=0;wakes={};
        parts.clear();
        meshes.clear();
        ++generation;
        for(auto it=meshCache.begin();it!=meshCache.end();){
            if(it->second.last+1>=generation){++it;continue;}
            for(UINT j=0;j<modelStride;j++)textures[paints+it->second.base+j].Reset();
            it=meshCache.erase(it);
        }
        focus = {};
        feeds = {};
    }
    // Tag mesh batches before transparent sorting. Proxy parts stay contiguous.
    void focusVehicle(XMFLOAT4 bounds, size_t firstPart, size_t firstMesh, bool cockpit)
    {
        // Shading must still know which vehicle the eye occupies with shadows off.
        for(size_t i=firstMesh;i<meshes.size();++i)
            meshes[i].cabinPane=cockpit && meshes[i].glass && !meshes[i].combiner;
        if (!detailedVehicleShadows)
            return;
        focus = {bounds, firstPart, parts.size(), meshes.size() - firstMesh, cockpit};
        for (size_t i = firstMesh; i < meshes.size(); ++i)
            meshes[i].focused = true;
    }
    // Camera-relative east/up/north. Range zero denotes directional, negative cone denotes point.
    struct Light
    {
        XMFLOAT4 positionRange, directionCone, radianceSize;
        float dayScale=1, glowCone=-1, softRadius=0;
        XMFLOAT4 optics{1,1,1,.05f};
    };
    vector<Light> lights;
    vector<DrawPart> hud;
    // Clip-space strokes for the optional HUD layer. No default aircraft symbology.
    void hudLine(XMFLOAT2 from, XMFLOAT2 to, float width, XMFLOAT4 color)
    {
        float x = (to.x - from.x) * .5f, y = (to.y - from.y) * .5f;
        float len = hypotf(x, y);
        if (len <= 0)
            return;
        float scale = width * .5f / len;
        hud.push_back({{from.x + x, from.y + y, 0, 3}, {x, y, 0, 0}, {-y * scale, x * scale, 0, 0}, {}, color});
    }
    Resource shadow, vehicleDepth, cockpitDepth, lighting;
    ComPtr<ID3D12PipelineState> shadowMesh, shadowPart, vehicleMesh, vehiclePart, overlay, transparentPart, emitter, glare;
    static constexpr UINT tile = 1536, vehicleTile = 4096, cockpitTile = 3072, maxLights = 64;
    Resource geometry;
    struct MeshResources{
        Resource vertices;
        UINT base=0;
        size_t last=0;
        shared_ptr<fleet::SpinLayout> spin;
    };
    map<string,MeshResources> meshCache;
    size_t generation=0;
    static constexpr UINT maxModels=32, basinSlot=94, regionSlot=95, roadSlot=96, demSlot=100, paints=101, modelStride=129;
    XMFLOAT4 surveyBounds{},surveyWindow{},riverGrid{};
    int riverFlowRow=0;
    ComPtr<ID3D12PipelineState> meshPSO, glassPSO;
    void uploadMesh(const vector<char> &data)
    {
        if (data.empty() || data.size() % 48 || data.size() > UINT_MAX)
            throw runtime_error("Bad vehicle vertices");
        auto staging = buffer(data.size());
        void *ptr;
        DX(staging->Map(0, nullptr, &ptr));
        memcpy(ptr, data.data(), data.size());
        staging->Unmap(0, nullptr);
        geometry = make(staging->GetDesc(), D3D12_RESOURCE_STATE_COPY_DEST);
        begin();
        list->CopyResource(geometry.Get(), staging.Get());
        barrier(geometry.Get(), D3D12_RESOURCE_STATE_COPY_DEST, D3D12_RESOURCE_STATE_VERTEX_AND_CONSTANT_BUFFER);
        finish();
    }
    ComPtr<ID3D12DescriptorHeap> srv, rtv, dsv;
    ComPtr<ID3D12QueryHeap> timer;
    static constexpr UINT environmentSlot=paints+maxModels*modelStride;
    static constexpr UINT groundSlot=environmentSlot+14;
    Resource textures[groundSlot+1], depth, indices, times;
    Resource environmentCube,environmentDepth;
    Resource interiorCube,interiorFaceRT;
    UINT interiorFace=0;
    UINT64 interiorOwner=0;
    XMFLOAT4 interiorCenter{};
    bool interiorValid=false;
    XMFLOAT4 lastEnvironmentGeo{},lastEnvironmentSun{};
    UINT environmentFace=0;
    bool environmentReflections=true,environmentValid=false;
    UINT64 serial = 0, freq = 0;
    UINT count = 0, globeCount = 0, rearFirst = 0;
    DXGI_FORMAT format = DXGI_FORMAT_R8G8B8A8_UNORM;
    void init(LUID *luid = nullptr, D3D_FEATURE_LEVEL level = D3D_FEATURE_LEVEL_11_0)
    {
        DX(CreateDXGIFactory2(0, IID_PPV_ARGS(&factory)));
        ComPtr<IDXGIAdapter1> adapter;
        if (luid)
            DX(factory->EnumAdapterByLuid(*luid, IID_PPV_ARGS(&adapter)));
        else
            DX(factory->EnumAdapterByGpuPreference(0, DXGI_GPU_PREFERENCE_HIGH_PERFORMANCE, IID_PPV_ARGS(&adapter)));
        DXGI_ADAPTER_DESC1 info;
        adapter->GetDesc1(&info);
        if(trace)trace->attach(adapter.Get(),info);
        wcout << info.Description << endl;
        DX(D3D12CreateDevice(adapter.Get(), level, IID_PPV_ARGS(&dev)));
        D3D12_COMMAND_QUEUE_DESC q = {};
        DX(dev->CreateCommandQueue(&q, IID_PPV_ARGS(&queue)));
        DX(dev->CreateCommandAllocator(q.Type, IID_PPV_ARGS(&allocator)));
        DX(dev->CreateCommandList(0, q.Type, allocator.Get(), nullptr, IID_PPV_ARGS(&list)));
        DX(list->Close());
        DX(dev->CreateFence(0, D3D12_FENCE_FLAG_NONE, IID_PPV_ARGS(&fence)));
        D3D12_QUERY_HEAP_DESC t = {D3D12_QUERY_HEAP_TYPE_TIMESTAMP, trace ? simperf::Trace::queries : 2u};
        DX(dev->CreateQueryHeap(&t, IID_PPV_ARGS(&timer)));
        DX(queue->GetTimestampFrequency(&freq));
        times = buffer(t.Count * sizeof(UINT64), true);
        auto heap = [&](auto type, auto &h, bool visible = false) {
            D3D12_DESCRIPTOR_HEAP_DESC d = {type, visible ? groundSlot+1 : 18u,
                                            visible ? D3D12_DESCRIPTOR_HEAP_FLAG_SHADER_VISIBLE
                                                    : D3D12_DESCRIPTOR_HEAP_FLAG_NONE};
            DX(dev->CreateDescriptorHeap(&d, IID_PPV_ARGS(&h)));
        };
        heap(D3D12_DESCRIPTOR_HEAP_TYPE_RTV, rtv);
        heap(D3D12_DESCRIPTOR_HEAP_TYPE_DSV, dsv);
        heap(D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV, srv, true);
    }
    Resource make(D3D12_RESOURCE_DESC d, D3D12_RESOURCE_STATES state, D3D12_HEAP_TYPE type = D3D12_HEAP_TYPE_DEFAULT)
    {
        D3D12_HEAP_PROPERTIES p = {type};
        Resource r;
        DX(dev->CreateCommittedResource(&p, D3D12_HEAP_FLAG_NONE, &d, state, nullptr, IID_PPV_ARGS(&r)));
        return r;
    }
    Resource buffer(size_t bytes, bool read = false)
    {
        D3D12_RESOURCE_DESC d = {D3D12_RESOURCE_DIMENSION_BUFFER, 0, bytes, 1, 1, 1, DXGI_FORMAT_UNKNOWN, {1, 0},
                                 D3D12_TEXTURE_LAYOUT_ROW_MAJOR};
        return make(d, read ? D3D12_RESOURCE_STATE_COPY_DEST : D3D12_RESOURCE_STATE_GENERIC_READ,
                    read ? D3D12_HEAP_TYPE_READBACK : D3D12_HEAP_TYPE_UPLOAD);
    }
    void begin()
    {
        DX(allocator->Reset());
        DX(list->Reset(allocator.Get(), nullptr));
    }
    chrono::steady_clock::time_point drawReady{},earthSubmitted{};
    bool earthTiming=false;
    void finish()
    {
        DX(list->Close());
        ID3D12CommandList *cmd = list.Get();
        queue->ExecuteCommandLists(1, &cmd);
        DX(queue->Signal(fence.Get(), ++serial));
        if(earthTiming)earthSubmitted=chrono::steady_clock::now();
        DX(fence->SetEventOnCompletion(serial, nullptr));
        if (fence->GetCompletedValue() == UINT64_MAX)
            DX(dev->GetDeviceRemovedReason());
    }
    void barrier(ID3D12Resource *r, D3D12_RESOURCE_STATES a, D3D12_RESOURCE_STATES b)
    {
        D3D12_RESOURCE_BARRIER t = {};
        t.Transition = {r, D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES, a, b};
        list->ResourceBarrier(1, &t);
    }
    // Retain only a small mip for smooth terrain color sampling, without GPU readback.
    struct GroundMip
    {
        vector<unsigned char> pixels;
        int width = 0, height = 0;
        XMFLOAT3 sample(double u, double v) const
        {
            if (pixels.empty()) return {.5f,.5f,.5f};
            double x = (u-floor(u))*width-.5;
            double y = clamp(v*height-.5,0.,height-1.);
            int i = int(floor(x)), j = int(y);
            auto channel = [&](int c) {
                auto row = [&](int r) {
                    auto at = [&](int col) {
                        float value = pixels[4*(r*width+(col+width)%width)+c]/255.f;
                        return value*value;
                    };
                    return lerp(at(i),at(i+1),float(x-i));
                };
                return lerp(row(j),row(min(j+1,height-1)),float(y-j));
            };
            return {channel(0),channel(1),channel(2)};
        }
    } globeTint, localTint;

    // First-order RGB spherical harmonics in the local east/up/north basis.
    // Normalization and diffuse convolution are folded into the four coefficients.
    using Ambient = array<XMFLOAT4,4>;
    Ambient environment(const Frame &f) const
    {
        if (!directional || studio) return {};
        bool earth = f.patch.z == 1, moon = f.patch.z == 2;
        auto ground = globeTint.sample((f.geo.x+180.)/360.,(90.-f.geo.y)/180.);
        if (earth && !localTint.pixels.empty())
        {
            float u = (f.geo.x+112.5f)/1.25f, v = (41-f.geo.y)/.95f;
            float k = clamp(min({u,v,1-u,1-v})*20.f,0.f,1.f) * clamp(1-f.geo.w/15000.f,0.f,1.f);
            auto local = localTint.sample(u,v);
            ground = {lerp(ground.x,local.x,k),lerp(ground.y,local.y,k),lerp(ground.z,local.z,k)};
        }
        float elevation = clamp(f.sun.y,0.f,1.f);
        float air = moon ? 0.f : exp(-max(0.f,f.geo.w)/12000.f);
        float bounce = (earth ? .14f : moon ? .07f : .09f) * (.1f+.9f*elevation);
        float r = moon ? 1737400.f : earth ? 6371000.f : 3396190.f;
        bounce *= powf(r/(r+max(0.f,f.geo.w)),2);
        float avg = max(.025f,(ground.x+ground.y+ground.z)/3);
        float scale = bounce*clamp(avg*3,.4f,1.4f);
        auto color = [&](float c) { return scale*(.48f+.52f*c/avg); };
        XMFLOAT3 bottom{color(ground.x),color(ground.y),color(ground.z)};
        if (!moon && !earth) { bottom.y*=.77f; bottom.z*=.55f; }
        float fill = earth ? .27f : .016f+.105f*elevation;
        XMFLOAT3 top = earth ? XMFLOAT3{.77f,.9f,1.16f} : XMFLOAT3{1.26f,.89f,.65f};
        float sky = fill*air;
        float scatter = .14f*sky;
        // A weak isotropic term approximates secondary reflections in deep shade.
        float floorLight = moon ? .001f+.009f*elevation : .003f*air;
        return {XMFLOAT4{floorLight+.5f*(top.x*sky+bottom.x),floorLight+.5f*(top.y*sky+bottom.y),
                         floorLight+.5f*(top.z*sky+bottom.z),1},
                XMFLOAT4{scatter*f.sun.x,scatter*f.sun.x,scatter*f.sun.x,0},
                XMFLOAT4{.5f*(top.x*sky-bottom.x),.5f*(top.y*sky-bottom.y),.5f*(top.z*sky-bottom.z),0},
                XMFLOAT4{scatter*f.sun.z,scatter*f.sun.z,scatter*f.sun.z,0}};
    }
#include "src/rendering/d3d12/roaming_upload.inl"
    #include "earth_upload.inl"
    void texture(int slot, int w, int h, const void *src, size_t bytes, bool color = false, int mips = 10, bool grayscale = false, bool normal = false, UINT slices = 1,
                 DXGI_FORMAT storage = DXGI_FORMAT_UNKNOWN, int firstMip=0,size_t arrayGap=0)
    {
        if(slot==0||slot==1)terrainQueued=false;
        if(slot==26)ridgeValid=false;
        int levels = color || grayscale || normal || slices>1 ? mips : 1;
        const bool bc5 = normal && !(w % 4 || h % 4);
        D3D12_RESOURCE_DESC d = {D3D12_RESOURCE_DIMENSION_TEXTURE2D,
                                 0,
                                 UINT64(w),
                                 UINT(h),
                                 UINT16(slices),
                                 UINT16(levels),
                                 storage!=DXGI_FORMAT_UNKNOWN ? storage :
                                 slices>1 ? DXGI_FORMAT_R8G8_UNORM :
                                 normal ? (bc5 ? DXGI_FORMAT_BC5_UNORM : DXGI_FORMAT_R8G8_UNORM) :
                                 grayscale ? DXGI_FORMAT_R8_UNORM : color ? DXGI_FORMAT_R8G8B8A8_UNORM_SRGB : DXGI_FORMAT_R16_SNORM,
                                 {1, 0}};
        if(earthWorker || arrayGap || fEarthImage){
            earthStrips(slot,d,static_cast<const char*>(src),bytes,arrayGap,firstMip);
            return;
        }
        auto &r = textures[slot];
        r = make(d, D3D12_RESOURCE_STATE_COPY_DEST);
        levels *= slices;
        vector<D3D12_PLACED_SUBRESOURCE_FOOTPRINT> fp(levels);
        UINT64 size;
        vector<UINT> rows(levels);
        vector<UINT64> rowBytes(levels);
        dev->GetCopyableFootprints(&d, 0, levels, 0, fp.data(), rows.data(), rowBytes.data(), &size);
        Resource staging = buffer(size);
        char *p;
        DX(staging->Map(0, nullptr, (void **)&p));
        begin();
        size_t offset = 0;
        for (int i = 0; i < levels; i++)
        {
            auto &f = fp[i].Footprint;
            size_t row = rowBytes[i];
            if (color && ((slot == 2 && i+firstMip == 3) || (slot == 3 && i+firstMip == 7)))
            {
                auto &mip = slot == 2 ? globeTint : localTint;
                size_t end = offset + row * f.Height;
                if (end > bytes) throw runtime_error("Truncated terrain mip");
                mip.width = int(f.Width);
                mip.height = int(f.Height);
                auto first = static_cast<const unsigned char *>(src);
                mip.pixels.assign(first + offset,first + end);
            }
            for (UINT y = 0; y < rows[i]; y++)
            {
                if (offset + row > bytes)
                    throw runtime_error("Truncated texture");
                memcpy(p + fp[i].Offset + y * f.RowPitch, (char *)src + offset, row);
                offset += row;
            }
            D3D12_TEXTURE_COPY_LOCATION to = {r.Get(), D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX};
            to.SubresourceIndex = i;
            D3D12_TEXTURE_COPY_LOCATION from = {staging.Get(), D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT};
            from.PlacedFootprint = fp[i];
            list->CopyTextureRegion(&to, 0, 0, 0, &from, nullptr);
        }
        staging->Unmap(0, nullptr);
        barrier(r.Get(), D3D12_RESOURCE_STATE_COPY_DEST, D3D12_RESOURCE_STATE_ALL_SHADER_RESOURCE);
        finish();
        if(trace)trace->upload(dev.Get(),slot,d,size);
        auto handle = srv->GetCPUDescriptorHandleForHeapStart();
        handle.ptr += slot * dev->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV);
        dev->CreateShaderResourceView(r.Get(), nullptr, handle);
    }
    // Cooked imagery is slice-major with a complete mip chain per slice.
    // Read only the retained tail of each chain, including for BC7 arrays.
    bool fEarthImage=false;
    void earthImage(int slot,const char *file,int w,int h,int levels,int skip,bool bc7=false,int slices=1)
    {
        if(skip<0 || skip>=levels)throw runtime_error("Invalid Earth imagery mip");
        size_t stride=0, prefix=0;
        for(int i=0;i<levels;++i){
            size_t x=max(1,w>>i),y=max(1,h>>i);
            stride+=bc7 ? ((x+3)/4)*((y+3)/4)*16 : x*y*4;
            if(i<skip)prefix=stride;
        }
        if(planet::earth::shared){
            planet::MappedAsset asset(file);
            if(asset.size()!=stride*slices)throw runtime_error(string("Invalid imagery: ")+file);
            fEarthImage=true;
            texture(slot,w>>skip,h>>skip,asset.data()+prefix,asset.size()-prefix,true,levels-skip,false,false,slices,
                    bc7?DXGI_FORMAT_BC7_UNORM_SRGB:DXGI_FORMAT_UNKNOWN,skip,prefix);
            fEarthImage=false;
            return;
        }
        ifstream in(file,ios::binary|ios::ate);
        if(!in || in.tellg()!=streamoff(stride*slices))throw runtime_error(string("Invalid imagery: ")+file);
        const size_t tail=stride-prefix;
        vector<char> data(tail*slices);
        for(int i=0;i<slices;++i){
            in.seekg(i*stride+prefix);
            if(!in.read(data.data()+i*tail,tail))throw runtime_error(string("Truncated imagery: ")+file);
        }
        texture(slot,w>>skip,h>>skip,data.data(),data.size(),true,levels-skip,false,false,slices,
                bc7?DXGI_FORMAT_BC7_UNORM_SRGB:DXGI_FORMAT_UNKNOWN,skip);
    }
    string sceneryFiles[8];
    void sceneryTexture(int index, const string &name, int width, int height, int levels)
    {
        string id = name + "|" + to_string(width) + "x" + to_string(height) + "x" + to_string(levels);
        if (sceneryFiles[index] == id)
            return;
        auto pixels = readFile(name);
        texture(34 + index, width, height, pixels.data(), pixels.size(), true, levels);
        sceneryFiles[index] = id;
    }
#include "src/rendering/stars.inl"
#include "src/rendering/clutter.inl"
#include "src/rendering/ridge.inl"
#include "src/rendering/iris.inl"
#include "src/rendering/sky_air.inl"
    // Only the final tone and HUD passes depend on the presentation format.
    ComPtr<ID3D12PipelineState> tones[3], overlays[3];
    void selectOutput(DXGI_FORMAT outputFormat, bool headset)
    {
        unsigned index = outputFormat == DXGI_FORMAT_R8G8B8A8_UNORM_SRGB ? 1 :
                         outputFormat == DXGI_FORMAT_B8G8R8A8_UNORM ? 2 : 0;
        format = outputFormat;
        tone = tones[index];
        overlay = overlays[index];
        heatAllowed = !headset;
    }
    void pipeline()
    {
        D3D12_DESCRIPTOR_RANGE ranges[] = {{D3D12_DESCRIPTOR_RANGE_TYPE_SRV, 85},
                                           {D3D12_DESCRIPTOR_RANGE_TYPE_UAV, 2, 0, 0, 85},
                                           {D3D12_DESCRIPTOR_RANGE_TYPE_SRV,maxModels*modelStride,0,1,paints},
            {D3D12_DESCRIPTOR_RANGE_TYPE_SRV,1,85,0,87},
            {D3D12_DESCRIPTOR_RANGE_TYPE_UAV,1,2,0,88},
            {D3D12_DESCRIPTOR_RANGE_TYPE_SRV,3,86,0,89},
            {D3D12_DESCRIPTOR_RANGE_TYPE_UAV,2,3,0,92},
            {D3D12_DESCRIPTOR_RANGE_TYPE_SRV,2,93,0,basinSlot},
            {D3D12_DESCRIPTOR_RANGE_TYPE_SRV,4,89,0,environmentSlot},
            {D3D12_DESCRIPTOR_RANGE_TYPE_UAV,3,5,0,environmentSlot+4},
            {D3D12_DESCRIPTOR_RANGE_TYPE_SRV,1,95,0,environmentSlot+7},
            {D3D12_DESCRIPTOR_RANGE_TYPE_UAV,1,8,0,environmentSlot+8},
            {D3D12_DESCRIPTOR_RANGE_TYPE_SRV,4,96,0,environmentSlot+9},
            {D3D12_DESCRIPTOR_RANGE_TYPE_UAV,1,9,0,environmentSlot+13},
            {D3D12_DESCRIPTOR_RANGE_TYPE_SRV,1,100,0,groundSlot},
            {D3D12_DESCRIPTOR_RANGE_TYPE_SRV,5,101,0,roadSlot}};
        D3D12_ROOT_PARAMETER params[2] = {};
        params[0].ParameterType = D3D12_ROOT_PARAMETER_TYPE_32BIT_CONSTANTS;
        params[0].Constants = {0, 0, frameWords};
        params[1].DescriptorTable = {UINT(size(ranges)), ranges};
        D3D12_STATIC_SAMPLER_DESC sampler = {D3D12_FILTER_MIN_MAG_MIP_LINEAR, D3D12_TEXTURE_ADDRESS_MODE_WRAP,
                                             D3D12_TEXTURE_ADDRESS_MODE_CLAMP, D3D12_TEXTURE_ADDRESS_MODE_CLAMP};
        sampler.MaxLOD = 16;
        sampler.ComparisonFunc = D3D12_COMPARISON_FUNC_ALWAYS;
        D3D12_STATIC_SAMPLER_DESC samplers[]{sampler, sampler, sampler, sampler, sampler};
        samplers[4].ShaderRegister=4;
        samplers[4].AddressU=D3D12_TEXTURE_ADDRESS_MODE_CLAMP;
        samplers[3].ShaderRegister=3;
        samplers[3].AddressV=D3D12_TEXTURE_ADDRESS_MODE_WRAP;
        samplers[3].Filter=D3D12_FILTER_ANISOTROPIC;
        samplers[3].MaxAnisotropy=16;
        samplers[2].AddressV=D3D12_TEXTURE_ADDRESS_MODE_WRAP;
        samplers[2].ShaderRegister=2;
        auto &compare = samplers[1];
        compare.Filter = D3D12_FILTER_COMPARISON_MIN_MAG_LINEAR_MIP_POINT;
        compare.AddressU = D3D12_TEXTURE_ADDRESS_MODE_CLAMP;
        compare.ComparisonFunc = D3D12_COMPARISON_FUNC_GREATER_EQUAL;
        compare.ShaderRegister = 1;
        D3D12_ROOT_SIGNATURE_DESC desc = {2, params, UINT(size(samplers)), samplers};
        desc.Flags = D3D12_ROOT_SIGNATURE_FLAG_ALLOW_INPUT_ASSEMBLER_INPUT_LAYOUT;
        ComPtr<ID3DBlob> blob, err;
        DX(D3D12SerializeRootSignature(&desc, D3D_ROOT_SIGNATURE_VERSION_1, &blob, &err));
        DX(dev->CreateRootSignature(0, blob->GetBufferPointer(), blob->GetBufferSize(), IID_PPV_ARGS(&root)));
        auto create = [&](string name, auto &result) {
            auto v = readFile("build/vs" + (name == "Tone" || name == "Cloud" || name == "CloudBlend" || name == "Occlusion" || name == "FilterAO" ? "Sky" : name) + ".cso"), p = readFile("build/ps" + (planet::earth::shared && name=="Terrain" ? string("EarthShared") : name) + ".cso");
            D3D12_GRAPHICS_PIPELINE_STATE_DESC d = {};
            d.pRootSignature = root.Get();
            d.VS = {v.data(), v.size()};
            d.PS = {p.data(), p.size()};
            d.BlendState.RenderTarget[0].RenderTargetWriteMask = 15;
            d.SampleMask = UINT_MAX;
            d.RasterizerState.FillMode = D3D12_FILL_MODE_SOLID;
            d.RasterizerState.CullMode = D3D12_CULL_MODE_NONE;
            d.RasterizerState.DepthClipEnable = true;
            d.DepthStencilState.DepthEnable = true;
            d.DepthStencilState.DepthFunc = D3D12_COMPARISON_FUNC_GREATER_EQUAL;
            d.DepthStencilState.DepthWriteMask = D3D12_DEPTH_WRITE_MASK_ALL;
            d.DSVFormat = DXGI_FORMAT_D32_FLOAT;
            d.PrimitiveTopologyType = D3D12_PRIMITIVE_TOPOLOGY_TYPE_TRIANGLE;
            d.NumRenderTargets = 1;
            d.RTVFormats[0] = (&result==&tone || &result==&overlay) ? format : sceneFormat;
            d.SampleDesc.Count = 1;
            D3D12_INPUT_ELEMENT_DESC layout[] = {{"POSITION", 0, DXGI_FORMAT_R32G32B32_FLOAT, 0, 0},
                                                 {"NORMAL", 0, DXGI_FORMAT_R32G32B32_FLOAT, 0, 12},
                                                 {"TEXCOORD", 0, DXGI_FORMAT_R32G32_FLOAT, 0, 24},
                                                 {"COLOR", 0, DXGI_FORMAT_R32G32B32A32_FLOAT, 0, 32}};
            if (name == "Mesh")
            {
                d.InputLayout = {layout, 4};
            }
            if (&result == &cloudBlend || &result == &particlePSO || &result == &starPSO || &result == &emitter || &result == &glare || &result == &field || &result == &glassPSO || &result == &overlay || &result == &transparentPart || &result == &clutter || &result==&riverSurface)
            {
                if (&result == &overlay)
                    d.DepthStencilState.DepthEnable = false;
                if (&result != &clutter && &result!=&riverSurface)
                    d.DepthStencilState.DepthWriteMask = D3D12_DEPTH_WRITE_MASK_ZERO;
                auto &blend = d.BlendState.RenderTarget[0];
                blend.BlendEnable = true;
                // Emissive sprites add light. Signs in the field batch remain opaque.
                blend.SrcBlend = (&result==&cloudBlend || &result==&particlePSO || &result==&starPSO || &result==&emitter || &result==&glare || &result==&field) ? D3D12_BLEND_ONE : D3D12_BLEND_SRC_ALPHA;
                blend.DestBlend = D3D12_BLEND_INV_SRC_ALPHA;
                blend.BlendOp = blend.BlendOpAlpha = D3D12_BLEND_OP_ADD;
                blend.SrcBlendAlpha = D3D12_BLEND_ONE;
                blend.DestBlendAlpha = D3D12_BLEND_INV_SRC_ALPHA;
            }
            if (&result == &tone || &result == &overlay || &result == &cloudMarch || &result == &cloudBlend || &result == &occlusion || &result == &filterAO)
            {
                d.DepthStencilState.DepthEnable = false;
                d.DepthStencilState.DepthWriteMask = D3D12_DEPTH_WRITE_MASK_ZERO;
                d.DSVFormat = DXGI_FORMAT_UNKNOWN;
                if (&result == &cloudMarch) d.RTVFormats[0]=DXGI_FORMAT_R16G16B16A16_FLOAT;
                if (&result == &occlusion)
                    d.RTVFormats[0] = DXGI_FORMAT_R8_UNORM;
            }
            if (&result == &filterAO)
            {
                auto &blend = d.BlendState.RenderTarget[0];
                blend.BlendEnable = true;
                blend.SrcBlend = blend.SrcBlendAlpha = D3D12_BLEND_ZERO;
                blend.DestBlend = D3D12_BLEND_SRC_COLOR;
                blend.DestBlendAlpha = D3D12_BLEND_ONE;
                blend.BlendOp = blend.BlendOpAlpha = D3D12_BLEND_OP_ADD;
            }
            vector<char> cutout;
            bool fine = &result == &vehicleMesh || &result == &vehiclePart;
            if (fine)
                d.DSVFormat = DXGI_FORMAT_D16_UNORM;
            if (fine || &result == &shadowMesh || &result == &shadowPart)
            {
                d.NumRenderTargets = 0;
                d.RTVFormats[0] = DXGI_FORMAT_UNKNOWN;
                cutout = readFile((&result == &shadowMesh || &result == &vehicleMesh) ? "build/psShadow.cso"
                                                                                      : "build/psPartShadow.cso");
                d.PS = {cutout.data(), cutout.size()};
            }
            if (&result == &fieldShadow){
                d.NumRenderTargets=0;
                d.RTVFormats[0]=DXGI_FORMAT_UNKNOWN;
                d.PS={};
            }
            if (&result == &foliageDepth){
                d.BlendState.RenderTarget[0].RenderTargetWriteMask=0;
                cutout=readFile("build/psClutterDepth.cso");
                d.PS={cutout.data(),cutout.size()};
            }
            if (&result == &clutterShadow)
            {
                d.NumRenderTargets = 0;
                d.RTVFormats[0] = DXGI_FORMAT_UNKNOWN;
                cutout = readFile("build/psClutterShadow.cso");
                d.PS = {cutout.data(), cutout.size()};
            }
            DX(dev->CreateGraphicsPipelineState(&d, IID_PPV_ARGS(&result)));
        };
        create("Clutter", clutter);
        create("Clutter", clutterShadow);
        create("Clutter",foliageDepth);
        if (density[0] || density[1] || density[2])
            initClutter();
        // Six slice-major RGBA8 mip chains. Keep the original procedural
        // ground when this optional library is absent or incomplete.
        constexpr size_t groundBytes=6ull*4*((4*1024*1024-1)/3);
        const char *groundFile="scenarios/ground-cover.rgba";
        error_code ec;
        if(filesystem::file_size(groundFile,ec)==groundBytes){
            auto pixels=readFile(groundFile);
            texture(groundSlot,1024,1024,pixels.data(),pixels.size(),true,11,false,false,6,DXGI_FORMAT_R8G8B8A8_UNORM);
        }else{
            if(!ec)cerr<<"Invalid ground-cover size, using procedural terrain"<<endl;
            UINT empty[6]{};
            texture(groundSlot,1,1,empty,sizeof(empty),true,1,false,false,6,DXGI_FORMAT_R8G8B8A8_UNORM);
        }
        initRidge();
        initIris();
        initSkyAir();
        for (auto outputFormat : {DXGI_FORMAT_R8G8B8A8_UNORM, DXGI_FORMAT_R8G8B8A8_UNORM_SRGB,
                                  DXGI_FORMAT_B8G8R8A8_UNORM})
        {
            int index = outputFormat == DXGI_FORMAT_R8G8B8A8_UNORM ? 0 :
                        outputFormat == DXGI_FORMAT_R8G8B8A8_UNORM_SRGB ? 1 : 2;
            format = outputFormat;
            create("Tone", tone);
            create("Part", overlay);
            tones[index] = std::move(tone);
            overlays[index] = std::move(overlay);
        }
        selectOutput(DXGI_FORMAT_R8G8B8A8_UNORM, false);
        create("Terrain", terrain);
        if(planet::earth::shared)create("River",riverSurface);
        create("Field",field);
        create("Field",fieldOpaque);
        create("Field",fieldShadow);
        create("Sky", sky);
        create("Cloud",cloudMarch);
        create("CloudBlend",cloudBlend);
        create("Particle",particlePSO);
        create("Star",starPSO);
        create("Occlusion", occlusion);
        create("FilterAO", filterAO);
        create("Part", part);
        create("Mesh", meshPSO);
        create("Mesh", glassPSO);
        create("Part", vehiclePart);
        create("Mesh", vehicleMesh);
        create("Part", shadowPart);
        create("Mesh", shadowMesh);
        create("Part", transparentPart);
        create("Part", emitter);
        create("Glare", glare);
        shadow = make({D3D12_RESOURCE_DIMENSION_TEXTURE2D,
                       0,
                       3 * tile,
                       tile,
                       1,
                       1,
                       DXGI_FORMAT_R32_TYPELESS,
                       {1, 0},
                       D3D12_TEXTURE_LAYOUT_UNKNOWN,
                       D3D12_RESOURCE_FLAG_ALLOW_DEPTH_STENCIL},
                      D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE);
        auto z = dsv->GetCPUDescriptorHandleForHeapStart();
        z.ptr += dev->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_DSV);
        D3D12_DEPTH_STENCIL_VIEW_DESC depthView{DXGI_FORMAT_D32_FLOAT, D3D12_DSV_DIMENSION_TEXTURE2D};
        dev->CreateDepthStencilView(shadow.Get(), &depthView, z);
        auto handle = srv->GetCPUDescriptorHandleForHeapStart();
        UINT descriptorStride = dev->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV);
        handle.ptr += 32 * descriptorStride;
        D3D12_SHADER_RESOURCE_VIEW_DESC resource{};
        resource.Shader4ComponentMapping = D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING;
        resource.Format = DXGI_FORMAT_R32_FLOAT;
        resource.ViewDimension = D3D12_SRV_DIMENSION_TEXTURE2D;
        resource.Texture2D.MipLevels = 1;
        dev->CreateShaderResourceView(shadow.Get(), &resource, handle);
        // A tightly bounded light-space depth interval gives sub-mm precision with D16.
        auto fineDesc = shadow->GetDesc();
        fineDesc.Width = fineDesc.Height = vehicleTile;
        fineDesc.Format = DXGI_FORMAT_R16_TYPELESS;
        vehicleDepth = make(fineDesc, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE);
        z.ptr += dev->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_DSV);
        depthView.Format = DXGI_FORMAT_D16_UNORM;
        dev->CreateDepthStencilView(vehicleDepth.Get(), &depthView, z);
        auto fineHandle = handle;
        fineHandle.ptr += 10 * descriptorStride;
        resource.Format = DXGI_FORMAT_R16_UNORM;
        dev->CreateShaderResourceView(vehicleDepth.Get(), &resource, fineHandle);
        fineDesc.Width = fineDesc.Height = cockpitTile;
        cockpitDepth = make(fineDesc, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE);
        z.ptr += dev->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_DSV);
        dev->CreateDepthStencilView(cockpitDepth.Get(), &depthView, z);
        fineHandle.ptr += descriptorStride;
        dev->CreateShaderResourceView(cockpitDepth.Get(), &resource, fineHandle);
        static_assert(mirrorBase == 237 + 3*particleLimit + 33);
        lighting = buffer(weatherEnd*sizeof(XMFLOAT4));
        {
            static constexpr unsigned baked[]={
#include "src/vehicles/raceta/raceta_bake.h"
            };
            static_assert(size(baked)==cabinSize);
            void *ptr; DX(lighting->Map(0,nullptr,&ptr));
            auto dst=static_cast<XMFLOAT4*>(ptr)+cabinBase;
            auto unpack=[](unsigned v){float x=float(v&255)/255;return x*x;};
            for(unsigned v:baked)*dst++={unpack(v),unpack(v>>8),unpack(v>>16),unpack(v>>24)};
            static constexpr unsigned hull[]={
#include "src/vehicles/raceta/hull_bake.h"
            };
            // Decode the fixed light field once. Four consecutive X samples per texel.
            dst=static_cast<XMFLOAT4*>(ptr)+hullBase;
            unsigned count=0;
            float samples[4]{};
            for(unsigned run:hull){
                unsigned length=run>>8;
                if(length>4*hullCells-count)throw runtime_error("Invalid hull bake");
                float value=unpack(run);
                for(unsigned i=0;i<length;i++){
                    samples[count++%4]=value;
                    if(!(count%4))*dst++={samples[0],samples[1],samples[2],samples[3]};
                }
            }
            if(count!=4*hullCells)throw runtime_error("Incomplete hull bake");
            lighting->Unmap(0,nullptr);
        }
        handle.ptr += descriptorStride;
        resource.Format = DXGI_FORMAT_R32G32B32A32_FLOAT;
        resource.ViewDimension = D3D12_SRV_DIMENSION_BUFFER;
        resource.Buffer = {};
        resource.Buffer.NumElements = weatherEnd;
        dev->CreateShaderResourceView(lighting.Get(), &resource, handle);
        // Initialize t77-78 even on a clear day and t79-84 for inactive cameras.
        auto placeholder = srv->GetCPUDescriptorHandleForHeapStart();
        placeholder.ptr += cloudSlot * descriptorStride;
        D3D12_SHADER_RESOURCE_VIEW_DESC black{};
        black.Format = format;
        black.ViewDimension = D3D12_SRV_DIMENSION_TEXTURE2D;
        black.Shader4ComponentMapping = D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING;
        black.Texture2D.MipLevels = 1;
        for (int i = 0; i < 8; i++, placeholder.ptr += descriptorStride)
            dev->CreateShaderResourceView(nullptr, &black, placeholder);
        for(int i=0;i<4;i++){
            auto handle=srv->GetCPUDescriptorHandleForHeapStart();
            handle.ptr+=(roadSlot+i)*descriptorStride;
            black.Format=i==1?DXGI_FORMAT_R32G32B32A32_FLOAT:i==2?DXGI_FORMAT_R32G32_UINT:DXGI_FORMAT_R32_UINT;
            dev->CreateShaderResourceView(nullptr,&black,handle);
        }
        auto emptySurvey=srv->GetCPUDescriptorHandleForHeapStart();
        emptySurvey.ptr+=demSlot*descriptorStride;
        black.Format=DXGI_FORMAT_R16_SNORM;
        dev->CreateShaderResourceView(nullptr,&black,emptySurvey);
        auto emptyWeather=srv->GetCPUDescriptorHandleForHeapStart();
        emptyWeather.ptr+=75*descriptorStride;
        black.Format=DXGI_FORMAT_R8_UNORM;
        dev->CreateShaderResourceView(nullptr,&black,emptyWeather);
        emptyWeather.ptr+=descriptorStride;
        black.ViewDimension=D3D12_SRV_DIMENSION_TEXTURE2DARRAY;
        black.Texture2DArray={0,1,0,12,0,0};
        dev->CreateShaderResourceView(nullptr,&black,emptyWeather);
        black.Format=sceneFormat;
        black.ViewDimension=D3D12_SRV_DIMENSION_TEXTURECUBE;
        black.TextureCube={0,1,0};
        dev->CreateShaderResourceView(nullptr,&black,irisSlot(environmentSlot));
        dev->CreateShaderResourceView(nullptr,&black,irisSlot(environmentSlot+11));
        black.ViewDimension=D3D12_SRV_DIMENSION_TEXTURE2D;
        black.Texture2D={0,1,0,0};
        dev->CreateShaderResourceView(nullptr,&black,irisSlot(environmentSlot+9));
        black.Format=DXGI_FORMAT_R32_FLOAT;
        dev->CreateShaderResourceView(nullptr,&black,irisSlot(environmentSlot+10));
        vector<UINT> ids;
        ids.reserve(6 * (384 * 1024 + 512 * 512 + 9 * 3 * 256 * 256));
        for (UINT y = 0; y < 384; y++)
            for (UINT x = 0; x < 1024; x++)
            {
                UINT i = y * 1025 + x;
                ids.insert(ids.end(), {i, i + 1, i + 1025, i + 1, i + 1026, i + 1025});
            }
        globeCount = UINT(ids.size());
        // Nested fixed grids. The next level covers twice the span, with
        // a square opening matching the entire preceding level.
        auto rings = [&](UINT side, UINT base) {
            UINT stride = side + 1;
            for (UINT level = 0; level < 10; level++)
                for (UINT y = 0; y < side; y++)
                    for (UINT x = 0; x < side; x++)
                    {
                        if (level && x >= side / 4 && x < 3 * side / 4 && y >= side / 4 && y < 3 * side / 4)
                            continue;
                        UINT i = base + level * stride * stride + y * stride + x;
                        ids.insert(ids.end(), {i, i + 1, i + stride, i + 1, i + stride + 1, i + stride});
                    }
        };
        rings(512, 0);
        rearFirst = UINT(ids.size());
        // Smaller rings retain full ground detail close to the mirror camera.
        rings(128, 10 * 513 * 513);
        count = UINT(ids.size());
        // The grid topology never changes. Keep it in local GPU memory so
        // each view avoids pulling the complete index stream over PCIe.
        // Explicit IDs keep the scree vertices separate from all clipmap levels.
        for(UINT i=0;i<48*48*252+40*40*54;++i)ids.push_back(4000000+i);
        auto staging = buffer(ids.size() * sizeof(UINT));
        void *data;
        DX(staging->Map(0, nullptr, &data));
        memcpy(data, ids.data(), ids.size() * sizeof(UINT));
        staging->Unmap(0, nullptr);
        indices = make(staging->GetDesc(), D3D12_RESOURCE_STATE_COPY_DEST);
        begin();
        list->CopyResource(indices.Get(), staging.Get());
        barrier(indices.Get(), D3D12_RESOURCE_STATE_COPY_DEST, D3D12_RESOURCE_STATE_INDEX_BUFFER);
        finish();
    }
    bool drawSurfaceStones=true;
    bool studio = false;
    double render(ID3D12Resource *target, const Frame &frame, bool reuseStereoShadows = false, ID3D12Resource *mirror = nullptr)
    {
        // Only the main view emits interior timestamps. Auxiliary views share this list.
        auto profile = studio ? nullptr : trace;
        if(profile)profile->renderStart=simperf::Clock::now();
        auto mark=[&](UINT index){
            if(profile)list->EndQuery(timer.Get(),D3D12_QUERY_TYPE_TIMESTAMP,index);
        };
        auto d = target->GetDesc();
        bool cloudy=clouds && (cloudCover>0 || (planetaryWeather && weather.mode!=0)) && frame.patch.z==1 && !studio && frame.frustum.x<frame.frustum.y;
        if(cloudy && planetaryWeather && weather.mode)loadWeather();
        if(cloudy && !textures[cloudSlot])cloudNoise();
        auto color = rtv->GetCPUDescriptorHandleForHeapStart(), z = dsv->GetCPUDescriptorHandleForHeapStart();
        D3D12_RENDER_TARGET_VIEW_DESC view = {format, D3D12_RTV_DIMENSION_TEXTURE2D};
        auto output=color;
        output.ptr+=9*dev->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_RTV);
        dev->CreateRenderTargetView(target,&view,output);
        if(!hdrImage || hdrImage->GetDesc().Width!=d.Width || hdrImage->GetDesc().Height!=d.Height){
            D3D12_RESOURCE_DESC hdr={D3D12_RESOURCE_DIMENSION_TEXTURE2D,0,d.Width,d.Height,1,1,sceneFormat,
                {1,0},D3D12_TEXTURE_LAYOUT_UNKNOWN,D3D12_RESOURCE_FLAG_ALLOW_RENDER_TARGET};
            bloomSize(UINT(d.Width),d.Height);
            hdrImage=make(hdr,D3D12_RESOURCE_STATE_ALL_SHADER_RESOURCE);
            dev->CreateRenderTargetView(hdrImage.Get(),nullptr,color);
            dev->CreateShaderResourceView(hdrImage.Get(),nullptr,irisSlot(89));
        }
        // DSV 0 is the writable eye, 1-3 shadows, 4-9 vehicle cameras.
        auto particleDepth=z;
        particleDepth.ptr+=10*dev->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_DSV);
        auto aoView = color;
        // RTV 0 is the eye, 1-6 are vehicle cameras.
        aoView.ptr += 7 * dev->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_RTV);
        if (!depth || depth->GetDesc().Width != d.Width || depth->GetDesc().Height != d.Height)
        {
            d.Format = DXGI_FORMAT_R32_TYPELESS;
            d.Flags = D3D12_RESOURCE_FLAG_ALLOW_DEPTH_STENCIL;
            depth = make(d, D3D12_RESOURCE_STATE_DEPTH_WRITE);
            D3D12_DEPTH_STENCIL_VIEW_DESC viewDepth{};
            viewDepth.Format = DXGI_FORMAT_D32_FLOAT;
            viewDepth.ViewDimension = D3D12_DSV_DIMENSION_TEXTURE2D;
            dev->CreateDepthStencilView(depth.Get(), &viewDepth, z);
            viewDepth.Flags=D3D12_DSV_FLAG_READ_ONLY_DEPTH;
            dev->CreateDepthStencilView(depth.Get(), &viewDepth, particleDepth);
            D3D12_SHADER_RESOURCE_VIEW_DESC sampleDepth{};
            sampleDepth.Format = DXGI_FORMAT_R32_FLOAT;
            sampleDepth.Shader4ComponentMapping = D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING;
            sampleDepth.ViewDimension = D3D12_SRV_DIMENSION_TEXTURE2D;
            sampleDepth.Texture2D.MipLevels = 1;
            auto slot = srv->GetCPUDescriptorHandleForHeapStart();
            slot.ptr += 47 * dev->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV);
            dev->CreateShaderResourceView(depth.Get(), &sampleDepth, slot);
            rawAO.Reset();
        }
        auto cloudView=aoView;
        cloudView.ptr+=dev->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_RTV);
        UINT divisor=clouds==3?2:clouds==2?3:5;
        UINT cw=UINT((d.Width+divisor-1)/divisor),ch=(d.Height+divisor-1)/divisor;
        // Supersampling should spend its extra pixels on geometry and instruments.
        // Keep the volume aspect ratio and resolve at the full eye dimensions.
        const double pixelBudget=clouds==3?1250000.:clouds==2?850000.:400000.;
        if(cloudy && double(cw)*ch>pixelBudget){
            double scale=sqrt(pixelBudget/(double(cw)*ch));
            cw=max(1u,UINT(cw*scale));
            ch=max(1u,UINT(ch*scale));
        }
        // Size a direction-locked equiangular cube from the eye's solid angle.
        // Both ends of every face include the boundary ray for seamless filtering.
        UINT cloudSide=0;
        if(cloudy){
            auto area=[](double x,double y){return atan2(x*y,sqrt(1+x*x+y*y));};
            auto f=frame.frustum;
            double omega=area(f.y,f.w)-area(f.x,f.w)-area(f.y,f.z)+area(f.x,f.z);
            // Keep eye-specific depth and the full ray march. Only change
            // angular sample density for the opt-in Shared Earth stereo path.
            bool balanced=frame.stereoEye && planet::earth::shared && planet::earth::balancedStereoClouds;
            double intervals=sqrt((balanced?1.15:1.90)*cw*ch/max(.000001,omega));
            // Very narrow optical zoom would allocate a huge mostly empty atlas.
            if(intervals<=1536){
                cloudSide=UINT(ceil(intervals))+1;
                cw=3*cloudSide;
                ch=2*cloudSide;
            }
        }
        // Reserve in blocks so slightly asymmetric eyes do not resize every draw.
        UINT allocW=cloudSide?(cw+127)&~127u:cw, allocH=cloudSide?(ch+127)&~127u:ch;
        if(cloudSide && cloudVolume){
            allocW=max(allocW,UINT(cloudVolume->GetDesc().Width));
            allocH=max(allocH,cloudVolume->GetDesc().Height);
        }
        if(cloudy && (!cloudVolume || cloudVolume->GetDesc().Width!=allocW || cloudVolume->GetDesc().Height!=allocH)){
            auto desc=target->GetDesc();
            desc.Format=DXGI_FORMAT_R16G16B16A16_FLOAT;
            desc.Width=allocW; desc.Height=allocH;
            desc.Flags=D3D12_RESOURCE_FLAG_ALLOW_RENDER_TARGET;
            cloudVolume=make(desc,D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE);
            dev->CreateRenderTargetView(cloudVolume.Get(),nullptr,cloudView);
            auto slot=srv->GetCPUDescriptorHandleForHeapStart();
            slot.ptr+=(cloudSlot+1)*dev->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV);
            dev->CreateShaderResourceView(cloudVolume.Get(),nullptr,slot);
        }
        if (ao && !rawAO)
        {
            d.Format = DXGI_FORMAT_R8_UNORM;
            d.Flags = D3D12_RESOURCE_FLAG_ALLOW_RENDER_TARGET;
            rawAO = make(d, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE);
            dev->CreateRenderTargetView(rawAO.Get(), nullptr, aoView);
            auto slot = srv->GetCPUDescriptorHandleForHeapStart();
            slot.ptr += 48 * dev->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV);
            dev->CreateShaderResourceView(rawAO.Get(), nullptr, slot);
        }
        bool refract=false;
        if(!sprites.empty()){
            if(heatAllowed)for(auto &sprite:sprites)if(sprite.axis.w==5){
                auto p=sprite.center;
                if(p.x*frame.forward.x+p.y*frame.forward.y+p.z*frame.forward.z>0){refract=true;break;}
            }
            auto desc=hdrImage->GetDesc();
            if(refract&&(!heatSource||heatSource->GetDesc().Width!=desc.Width||heatSource->GetDesc().Height!=desc.Height)){
                desc.Flags=D3D12_RESOURCE_FLAG_NONE;
                heatSource=make(desc,D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE);
            }
            D3D12_SHADER_RESOURCE_VIEW_DESC src{};
            src.Format=sceneFormat;src.Shader4ComponentMapping=D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING;
            src.ViewDimension=D3D12_SRV_DIMENSION_TEXTURE2D;src.Texture2D.MipLevels=1;
            auto slot=srv->GetCPUDescriptorHandleForHeapStart();
            slot.ptr+=29*dev->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV);
            dev->CreateShaderResourceView(refract?heatSource.Get():nullptr,&src,slot);
        }
        begin();
        list->EndQuery(timer.Get(), D3D12_QUERY_TYPE_TIMESTAMP, 0);
        copyTerrain();
        barrier(target, D3D12_RESOURCE_STATE_COMMON, D3D12_RESOURCE_STATE_RENDER_TARGET);
        barrier(hdrImage.Get(),D3D12_RESOURCE_STATE_ALL_SHADER_RESOURCE,D3D12_RESOURCE_STATE_RENDER_TARGET);
        list->OMSetRenderTargets(1, &color, false, &z);
        list->ClearDepthStencilView(z, D3D12_CLEAR_FLAG_DEPTH, 0, 0, 0, nullptr);
        D3D12_VIEWPORT vp = {0, 0, float(d.Width), float(d.Height), 0, 1};
        D3D12_RECT rect = {0, 0, LONG(d.Width), LONG(d.Height)};
        list->RSSetViewports(1, &vp);
        list->RSSetScissorRects(1, &rect);
        list->SetGraphicsRootSignature(root.Get());
        auto heap = srv.Get();
        list->SetDescriptorHeaps(1, &heap);
        list->SetGraphicsRoot32BitConstants(0, frameWords, &frame, 0);
        list->SetGraphicsRootDescriptorTable(1, srv->GetGPUDescriptorHandleForHeapStart());
        list->IASetPrimitiveTopology(D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
        int surfaceId=frame.surfaceBody>=0 ? frame.surfaceBody : int(frame.patch.z)-1;
        auto profileId=unsigned(surfaceId);
        auto population=profileId<surfaceProfiles.size()?surfaceProfiles[profileId]:surface_detail::Profile{};
        bool earthScatter=surfaceId==0 && frame.geo.w<8500 && abs(frame.geo.y)<65 &&
                          (density[0] || density[1] || density[2]);
        bool planetScatter=(surfaceId==1 || surfaceId==2) && surfaceDetail && population.abundance>0 &&
                           ((density[2] && population.material && frame.geo.w<155) ||
                            (population.flora && (density[0] || density[2]) && frame.geo.w<300));
        bool scatter=instances && !studio && !frame.backdropOnly && (earthScatter || planetScatter);
        bool stones=surfaceDetail && density[2] && population.material;
        setSurfaceConstants(population,earthScatter);
        if (scatter && !reuseStereoShadows)
            populateClutter(frame);
        bool nearbyScatter = scatter && frame.geo.w < 750;
        auto horizonDip=[](float height,float r){
            float h=max(0.f,height);
            return sqrtf(h*(2*r+h)/((r+h)*(r+h)));
        };
        float solarRadius=frame.patch.z==2?1737400.f:frame.patch.z==3?3396190.f:6371000.f;
        bool fine = shadowsEnabled && focus.centerRadius.w > 0 &&
                    frame.sun.y > -horizonDip(frame.geo.z,solarRadius)-.006f;
        bool shadows = shadowsEnabled && frame.sun.y > 0 && (nearbyScatter || parts.size() > focus.endPart - focus.beginPart ||
                                           meshes.size() > focus.meshCount);
        UINT lightCount = UINT(min<size_t>(maxLights, lights.size()));
        XMFLOAT4 header(float(lightCount), shadows ? 1.f : 0.f, float(tile), fine ? float(vehicleTile) : 0.f);
        void *data;
        DX(lighting->Map(0, nullptr, &data));
        memcpy(data, &header, sizeof(header));
        memcpy(static_cast<char *>(data) + sizeof(header), &focus.centerRadius, sizeof(XMFLOAT4));
        // Earth interprets this channel as the litter level. The other
        // surface shaders read the geological material selector instead.
        float floorMode=stones?float(population.material):0.f;
        // The ground material is independent of the latitude-limited object grid.
        if(surfaceId==0 && !studio && !frame.backdropOnly && density[2])
            floorMode=float(1+surfaceDetail);
        XMFLOAT4 inset(fine && focus.cockpit ? float(cockpitTile) : 0.f, 1.6f, floorMode, float(ao));
        memcpy(static_cast<char *>(data) + 2 * sizeof(header), &inset, sizeof(inset));
        // Keep the three-float4 GPU layout. Daylight affects reflected light only.
        float daylight=clamp((frame.sun.y+.07f)/.28f,0.f,1.f);
        daylight=daylight*daylight*(3-2*daylight);
        auto packed=static_cast<XMFLOAT4 *>(data)+3;
        for(UINT i=0;i<lightCount;i++){
            const auto &l=lights[i];
            float k=1-daylight*(1-l.dayScale);
            const auto &c=l.radianceSize;
            packed[3*i]=l.positionRange;
            packed[3*i+1]=l.directionCone;
            // The emitter receives its own radius through draw constants.
            packed[3*i+2]={c.x*k,c.y*k,c.z*k,l.softRadius>0?-l.softRadius*l.softRadius:c.w};
        }
        memcpy(static_cast<char *>(data)+(237+3*particleLimit)*sizeof(header),&sea::weather,sizeof(sea::weather));
        auto sh = environment(frame);
        sh[3].w = normalStrength;
        sh[2].w = float(waterDetail);
        // Only the shader reads the sign. Physics always uses the selected state.
        float offshore=sea::swell.period>0 || sea::weather.wind<0 ?
            float(seaState):min(4.f,sea::weather.wind/10);
        sh[1].w = whitecaps ? offshore : -offshore-1;
        if (frame.patch.z==1)
        {
            double lon=frame.geo.x+(frame.cellFraction&65535)/1073741824.;
            double lat=frame.geo.y+(frame.cellFraction>>16)/1073741824.;
            auto waves=sea::spectrum(lon,lat,waveTime(),1,sea::count);
            // Advect short waves downwind in the Earth-fixed texture frame.
            // The long spectrum above remains independent of local wind.
            if(sea::weather.wind>0 || rippleOrigin.east || rippleOrigin.north){
                auto v=rippleVelocity(sea::weather);
                double east=(rippleOrigin.east+waveTime()*v.east)/max(.15,cos(lat*.01745329252));
                double north=rippleOrigin.north+waveTime()*v.north;
                for(int j=5;j<=8;++j){
                    auto &w=waves[j];
                    w.east-=float(remainder(east*w.phase,1.));
                    w.north-=float(remainder(north*w.phase,1.));
                }
            }
            static_assert(sizeof(waves)==sea::count*sizeof(XMFLOAT4));
            memcpy(static_cast<char *>(data)+(3+3*maxLights+4)*sizeof(header),waves.data(),sizeof(waves));
        }
        memcpy(static_cast<char *>(data) + (3 + 3 * maxLights) * sizeof(header), sh.data(), sizeof(sh));
        static_assert(3+3*maxLights+4+sea::count==211);
        memcpy(static_cast<char *>(data)+211*sizeof(header),frame.solar,sizeof(frame.solar));
        memcpy(static_cast<char *>(data)+229*sizeof(header),wakes.data(),sizeof(wakes));
        static_assert(sizeof(Sprite)==3*sizeof(header));
        UINT spriteCount=UINT(min<size_t>(sprites.size(),particleLimit));
        if(spriteCount)memcpy(static_cast<char *>(data)+237*sizeof(header),sprites.data(),spriteCount*sizeof(Sprite));
        auto eyeFeeds = feeds;
        XMFLOAT4 projections[6][4]{};
        for (int i=0; i<6; ++i)
            if (eyeFeeds.views[i].mirrorVR)
                eyeFeeds.views[i].reflectEye(frame, projections[i]);
        memcpy(static_cast<char *>(data)+mirrorBase*sizeof(header), projections, sizeof(projections));
        // Restore the fractional part of the snapped terrain anchor for smooth advection.
        const double meters=111194.92664455873/1073741824.;
        auto drift=cloudDrift();
        XMFLOAT4 cloudParams[6]={{cloudBase,cloudTop,cloudCover,cloudy?float(clouds):0.f},
            {float(drift.east-meters*(frame.cellFraction&65535)*cos(frame.geo.y*.01745329252)),
             float(drift.north-meters*(frame.cellFraction>>16)),cloudDensity,float(cloudSide)}};
        const auto &groundWeather=weather.ground;
        auto seasons=static_cast<XMFLOAT4*>(data)+seasonBase;
        const auto &ap=groundWeather.airport;
        int airportCount=ap.enabled && frame.patch.z==1 && !studio?ap.count:0;
        auto airportFilm=[](const SkyWeather::Ground::Paving &p){
            auto surface=SkyWeather::Ground::airportContact(p);
            return XMFLOAT4(float(surface.snowCover),float(surface.wetness),float(surface.ice),float(surface.water));
        };
        seasons[7]={};
        for(int i=0;i<airportCount;++i){
            const auto &r=ap.rule(i);
            seasons[7+i*3]={float(airportCount),float(r.site),float(r.taxiMode),0};
            seasons[8+i*3]=airportFilm(r.runway);
            seasons[9+i*3]=airportFilm(r.taxi);
        }
        auto storm=static_cast<XMFLOAT4*>(data)+stormBase;
        const auto &h=groundWeather.history;
        storm[0]={h.active?float(h.count):0,float(h.radius),float(h.fade),float(h.width)};
        if(h.active){
            storm[1]={float(h.lapse),float(h.drying),float(h.temperature),0};
            for(int i=0;i<h.count;i++){
                auto &b=h.bands[i];
                storm[2+3*i]={float(b.start.x),float(b.start.y),float(b.start.z),float(b.amount)};
                storm[3+3*i]={float(b.delta.x),float(b.delta.y),float(b.delta.z),float(b.line)};
                storm[4+3*i]={float(b.age),float(b.span),0,0};
            }
        }
        auto heat=static_cast<XMFLOAT4*>(data)+thermalBase;
        if(h.active && groundWeather.track.model.mode && !thermalGrid.empty())
            memcpy(heat,thermalGrid.data(),thermalGrid.size()*sizeof(XMFLOAT4));
        else heat[0]={};
        seasons[3]=surveyBounds;
        seasons[4]=surveyWindow;
        seasons[5]=riverGrid;
        seasons[6]={float(riverFlowRow),float(fmod(waveTime(),6.)/6.),0,0};
        double groundHour=weatherEpoch+waterTime/3600.;
        float snowline=groundWeather.lineAt(groundHour,surfaceClockOffset+waterTime/3600.,weather.seed);
        seasons[0]={snowline,groundWeather.snow,groundWeather.wet,SkyWeather::Ground::winter(groundHour)};
        seasons[1]={groundWeather.lon==180 ? -180.f : groundWeather.lon,groundWeather.lat,groundWeather.radius,groundWeather.fade};
        // Transition width is strictly positive. Its sign selects the calendar baseline.
        seasons[2]={groundWeather.mode==1?groundWeather.width:-groundWeather.width,
                    float(groundWeather.mode && frame.patch.z==1 && !studio),groundWeather.cleared,SkyWeather::Ground::autumn(groundHour)};
        if(cloudy && planetaryWeather){
            const double r=.017453292519943295, lat=weatherLat*r,lon=weatherLon*r;
            double days=groundHour/24.+(weather.rate-1.)*(surfaceClockOffset+waterTime/3600.)/24.;
            double phase=days/46.3+weather.seed*.61803398875;
            double turn=days/17.7+weather.seed*.41421356237;
            double season=(days+156.5)*12/365.2425;
            cloudParams[2]={float(cos(lat)*cos(lon)),float(cos(lat)*sin(lon)),float(sin(lat)),float(weather.mode)};
            cloudParams[3]={weather.region*1000,weather.fade*1000,weather.seasonal?float(season-12*floor(season/12)):-1.f,
                weather.layers?1.f:0.f};
            cloudParams[4]={float(phase-floor(phase)),float(sin(turn*6.28318530718)),float(cos(turn*6.28318530718)),1};
            cloudParams[5]={float(sin(phase*6.28318530718)),float(cos(phase*6.28318530718)),0,0};
        }
        memcpy(static_cast<char*>(data)+(mirrorBase+24)*sizeof(header),cloudParams,sizeof(cloudParams));
        updateRidge(frame,static_cast<XMFLOAT4*>(data)+mirrorBase+30);
        // Earth uses this slot for the camera-to-ridge displacement and
        // curvature. Only planetary frames carry a site or survey correction.
        if(frame.patch.z!=1 || frame.solar[17].w==44)
            static_cast<XMFLOAT4*>(data)[mirrorBase+32]=frame.siteSphere;
        prepareIris(frame,static_cast<XMFLOAT4*>(data)+mirrorBase+33,reuseStereoShadows);
        auto center=focus.centerRadius;
        bool captureEnvironment=environmentReflections && !studio && focus.meshCount && frame.patch.z==1 &&
            frame.frustum.x<frame.frustum.y && frame.geo.w<8500 &&
            center.x*center.x+center.y*center.y+center.z*center.z<160*160;
        if(!captureEnvironment)environmentValid=false;
        const bool captureInterior=captureEnvironment && focus.cockpit &&
            any_of(meshes.begin(),meshes.end(),[](const MeshDraw &m){
                return m.cabinPane && m.transform.x.w!=2 && m.transform.color.w>0 && m.transform.color.w<=.02f;
            });
        if(!captureInterior)interiorValid=false;
        static_cast<XMFLOAT4*>(data)[mirrorBase+36]={captureEnvironment && (!reuseStereoShadows || environmentValid)?1.f:0.f,bloom && !studio && opticalGlare?1.f:0.f,0,0};
        auto atmosphere=static_cast<XMFLOAT4*>(data)+surveyBase+512*320/4;
        bool earthAir=frame.patch.z==1 && !studio && textures[basinSlot] && frame.geo.z<60000;
        bool active=earthAir && (weather.airPreset!=0 || poolMask);
        volumeQuality=active?weather.lightingQuality:0;
        bool airWithClouds=active && cloudy;
        atmosphere[12]={airWithClouds?1.f:0.f,editorClearAir?1.f:0.f,editorCloudLayer?1.f:0.f,weather.aerosolScale()};
        float terrainMask[4]{};
        atmosphere[0]={active && weather.airPreset?3.912f/(1000*weather.visibilityKm):0,weather.ceilingM,weather.depthM,weather.featherM};
        atmosphere[1]={weather.confined?1.f:0.f,float(weather.airPreset),active?float(poolMask):0.f,active?float(weather.lightingQuality):0.f};
        for(int k=0;k<4;k++){
            auto &r=weather.regions[k];
            atmosphere[2+k]={3.912f/(1000*r.visibility),poolCeiling[k],r.depth,r.transition};
            terrainMask[k]=r.valleys?1.f:0.f;
        }
        // Cloud lighting can run without an active fog volume.
        atmosphere[7]={float(weather.terrainShafts),float(weather.cloudShafts),float(weather.cityGlow && weather.lightingQuality>0),float(weather.beams)};
        memcpy(atmosphere+6,terrainMask,sizeof(terrainMask));
        // Prioritize nearby high-energy spots, independent of eye position.
        float selected[8]{};
        UINT selectedCount=0;
        if(volumeQuality && weather.beams){
            pair<float,UINT> scores[maxLights];
            for(UINT i=0;i<lightCount;i++){
                auto pos=packed[i*3],power=packed[i*3+2];
                float d2=pos.x*pos.x+pos.y*pos.y+pos.z*pos.z;
                if(pos.w<=0 || d2>(pos.w+1200)*(pos.w+1200))continue;
                float energy=max({power.x,power.y,power.z});
                if(energy<.01f)continue;
                scores[selectedCount++]={energy*(packed[i*3+1].w>=0?4:1)/(4+d2),3+i*3};
            }
            sort(scores,scores+selectedCount,[](auto a,auto b){return a>b;});
            selectedCount=min(selectedCount,volumeQuality==3?8u:volumeQuality==2?4u:2u);
            for(UINT i=0;i<selectedCount;i++)selected[i]=float(scores[i].second);
        }
        atmosphere[8]={float(selectedCount),0,0,0};
        memcpy(atmosphere+9,selected,sizeof(selected));
        // Emissive fixtures need their own optical path. The opaque depth
        // behind a tiny lamp may be a distant mountain or even the sky.
        bool separateRunway=active && any_of(airfieldBatches.begin(),airfieldBatches.end(),[&](auto &batch){
            return !batch.city && !batch.detail && !batch.road && batch.count>batch.boards &&
                airfield::within(batch.rangeSquared(frame.geo),airfield::runwayLightRange);
        });
        atmosphere[11]={float(separateRunway),float(d.Width),float(d.Height),frame.opticalZoom};
        auto lampsRT=rtv->GetCPUDescriptorHandleForHeapStart();
        lampsRT.ptr+=16*dev->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_RTV);
        if(separateRunway && (!runwayRadiance || runwayRadiance->GetDesc().Width!=d.Width || runwayRadiance->GetDesc().Height!=d.Height)){
            runwayRadiance=make(hdrImage->GetDesc(),D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE);
            dev->CreateRenderTargetView(runwayRadiance.Get(),nullptr,lampsRT);
            dev->CreateShaderResourceView(runwayRadiance.Get(),nullptr,irisSlot(environmentSlot+9));
        }
        auto page=static_cast<XMFLOAT4*>(data)+treadBase;
        *page=trackOffset;
        if(trackOffset.z>0)memcpy(page+1,trackPage.data(),trackPage.size()*sizeof(unsigned));
        if(bridgeScreen.size()>bridgeCount/4)throw runtime_error("Raceta instrument buffer overflow");
        memcpy(static_cast<XMFLOAT4*>(data)+cabinBase+cabinSize,cabin,sizeof(cabin));
        memcpy(static_cast<XMFLOAT4*>(data)+hullBase+hullCells,wingLens,sizeof(wingLens));
        if(fixtureUsed)memcpy(static_cast<XMFLOAT4*>(data)+hullBase+hullCells+2,fixtureRGB,fixtureUsed*64*sizeof(XMFLOAT4));
        auto hangarData=static_cast<XMFLOAT4*>(data)+hangarBase;
        memcpy(hangarData,hangarPose,sizeof(hangarPose));
        memcpy(hangarData+5+hangarSize,shipPlot,sizeof(shipPlot));
        if(navDirty && navScreen.size()==navPixels){
            memcpy(static_cast<XMFLOAT4*>(data)+navBase,navScreen.data(),navPixels*4);
            if(operations.size()==4*navPixels)
                memcpy(static_cast<XMFLOAT4*>(data)+navBase+navPixels/4,operations.data(),operations.size()*4);
            navDirty=false;
        }
        if(hangarGrid && uploadedHangar!=hangarGrid){
            memcpy(hangarData+5,hangarGrid->data(),hangarSize*sizeof(XMFLOAT4));
            uploadedHangar=hangarGrid;
        }
        atmosphere[15]={bridgeScreen.empty()?0.f:1.f,bridgeScreen.empty()?0.f:bridgeScreen[0].w,0,0};
        bool surveyActive=bridgeScreen.size()>7 && bridgeScreen[1].y>0 && !studio && !frame.backdropOnly;
        bool localSky=frame.patch.z==1 && orbitalAirMode==1 && !studio && frame.geo.z<65000;
        atmosphere[13]={surveyActive?1.f:0.f,float(orbitalAirMode),float(orbitalOzone),float(localSky)};
        if(!bridgeScreen.empty())
            memcpy(static_cast<XMFLOAT4*>(data)+bridgeBase,bridgeScreen.data(),bridgeScreen.size()*sizeof(XMFLOAT4));
        if(surveyScreen.size()==512*320)
            memcpy(static_cast<XMFLOAT4*>(data)+surveyBase,surveyScreen.data(),surveyScreen.size()*4);
        if(frame.patch.z==3)
            static_cast<XMFLOAT4*>(data)[mirrorBase+36].z=editorClearAir?0.f:float(MarsWind::at(frame.geo.x,frame.geo.y,weatherEpoch+waterTime/3600.).dust);
        lighting->Unmap(0, nullptr);
        if(localSky)updateSkyAir(frame);
        auto submit = [&](const DrawPart &p, UINT size, UINT first) {
            list->SetGraphicsRoot32BitConstants(0, p.origin.w==4 ? 28 : 20, &p, offsetof(Frame, bodies) / 4);
            list->DrawInstanced(size, 1, first, 0);
        };
        auto drawPart = [&](const DrawPart &p) { submit(p, p.origin.w == 2 || p.origin.w==6 || (p.origin.w == 4 && p.volume.w==0) ? 6 : p.origin.w == 1 ? 192 : p.origin.w == 5 ? 72 : 36, 0); };
        meshCalls=shadowCalls=0;
        auto submitMesh=[&](const MeshDraw &m){
            ++meshCalls;
            list->IASetVertexBuffers(0,1,&m.vertices);
            if(m.combiner && m.transform.color.w>1)
                list->SetGraphicsRoot32BitConstants(0,11,m.optics,offsetof(Frame,bodies)/4+20);
            // Opaque vehicle draws can reuse the first optics slot without touching the cascade index.
            const bool coated=!m.glass && !m.combiner && m.paintCoat.w!=0;
            if(coated)list->SetGraphicsRoot32BitConstants(0,4,&m.paintCoat,offsetof(Frame,bodies)/4+20);
            submit(m.transform,m.count,m.first);
            if(coated){
                const XMFLOAT4 disabled{};
                list->SetGraphicsRoot32BitConstants(0,4,&disabled,offsetof(Frame,bodies)/4+20);
            }
        };
        auto objects = [&](UINT cascade, bool auxiliary = false) {
            list->SetGraphicsRoot32BitConstants(0, 1, &cascade, offsetof(Frame, bodies) / 4 + 31);
            if (nearbyScatter && cascade >= 1 && cascade <= 3)
                drawClutter(cascade);
            // Use the same density prefix and shared stereo sun maps as the visible city.
            if(nearbyScatter && earthScatter && density[1] && cascade>=1 && cascade<=3){
                list->SetPipelineState(fieldShadow.Get());
                // Cull tile rectangles outside the projected receiver region.
                // Allow for tall casters at low sun and roofs crossing a tile edge.
                const float reach=(cascade==3?640.f:cascade==2?80.f:12.f)
                    +120.f+320.f*sqrtf(max(0.f,1-frame.sun.y*frame.sun.y));
                for(const auto &b:airfieldBatches){
                    if(!b.city)continue;
                    float dx=max(0.f,abs(frame.geo.x-b.bounds.x)-.0051f)*(b.bounds.x< -140?103000:84000);
                    float dy=max(0.f,abs(frame.geo.y-b.bounds.y)-.0051f)*110000;
                    if(dx*dx+dy*dy>reach*reach)continue;
                    UINT count=density[1]==1?b.signs:density[1]==2?b.count:b.first-b.buildings;
                    if(!count)continue;
                    list->SetGraphicsRoot32BitConstants(0,1,&b.buildings,offsetof(Frame,bodies)/4);
                    list->DrawInstanced(6,count,0,0);
                }
                list->SetGraphicsRoot32BitConstants(0,1,&frame.bodies[0],offsetof(Frame,bodies)/4);
            }
            list->SetPipelineState(cascade >= 4 ? vehicleMesh.Get() : cascade ? shadowMesh.Get() : meshPSO.Get());
            for (auto &m : meshes)
                if (!m.glass && !(auxiliary && m.transform.x.w > 0) && (!cascade || (m.castsShadow && m.focused == (cascade >= 4))))
                {
                    if(cascade)++shadowCalls;
                    submitMesh(m);
                }
            list->SetPipelineState(cascade >= 4 ? vehiclePart.Get() : cascade ? shadowPart.Get() : part.Get());
            for (size_t i = 0; i < parts.size(); ++i)
            {
                if(parts[i].origin.w==6 && (cascade || (auxiliary && parts[i].z.w!=-2)))continue;
                bool active = i >= focus.beginPart && i < focus.endPart;
                if (parts[i].color.w >= 1 && (!cascade || active == (cascade >= 4)))
                    drawPart(parts[i]);
            }
        };
        mark(1);
        if ((shadows || fine) && !reuseStereoShadows)
        {
            auto atlas = z;
            atlas.ptr += dev->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_DSV);
            auto depthPass = [&](ID3D12Resource *map, D3D12_CPU_DESCRIPTOR_HANDLE view, UINT size, UINT first,
                                 UINT count) {
                barrier(map, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE, D3D12_RESOURCE_STATE_DEPTH_WRITE);
                list->OMSetRenderTargets(0, nullptr, false, &view);
                list->ClearDepthStencilView(view, D3D12_CLEAR_FLAG_DEPTH, 0, 0, 0, nullptr);
                for (UINT i = 0; i < count; ++i)
                {
                    D3D12_VIEWPORT area{float(i * size), 0, float(size), float(size), 0, 1};
                    D3D12_RECT clip{LONG(i * size), 0, LONG((i + 1) * size), LONG(size)};
                    list->RSSetViewports(1, &area);
                    list->RSSetScissorRects(1, &clip);
                    objects(first + i);
                }
                barrier(map, D3D12_RESOURCE_STATE_DEPTH_WRITE, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE);
            };
            if (shadows)
                depthPass(shadow.Get(), atlas, tile, 1, 3);
            atlas.ptr += dev->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_DSV);
            if (fine)
                depthPass(vehicleDepth.Get(), atlas, vehicleTile, 4, 1);
            if (fine && focus.cockpit)
            {
                atlas.ptr += dev->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_DSV);
                depthPass(cockpitDepth.Get(), atlas, cockpitTile, 5, 1);
            }
            list->OMSetRenderTargets(1, &color, false, &z);
            list->RSSetViewports(1, &vp);
            list->RSSetScissorRects(1, &rect);
            list->SetGraphicsRoot32BitConstants(0, frameWords, &frame, 0);
        }
        mark(2);
        D3D12_INDEX_BUFFER_VIEW ib = {indices->GetGPUVirtualAddress(), UINT(indices->GetDesc().Width), DXGI_FORMAT_R32_UINT};
        list->IASetIndexBuffer(&ib);
        auto transparentParts=[&](bool auxiliary){
            bool volume=!auxiliary && any_of(parts.begin(),parts.end(),[](const auto &p){
                return p.origin.w==4 && p.volume.w>0;
            });
            const auto readDepth=D3D12_RESOURCE_STATE_DEPTH_READ|D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE;
            if(volume){
                barrier(depth.Get(),D3D12_RESOURCE_STATE_DEPTH_WRITE,readDepth);
                list->OMSetRenderTargets(1,&color,false,&particleDepth);
            }
            list->SetPipelineState(transparentPart.Get());
            for(auto &p:parts)if(p.color.w<1 && (!studio || p.origin.w==4)){
                // Mirror feeds use separate depth buffers with no sampling view.
                if(auxiliary && p.origin.w==4){
                    auto flat=p;
                    flat.volume={};
                    drawPart(flat);
                }else drawPart(p);
            }
            if(volume){
                barrier(depth.Get(),readDepth,D3D12_RESOURCE_STATE_DEPTH_WRITE);
                list->OMSetRenderTargets(1,&color,false,&z);
            }
        };
        auto drawWorld = [&](bool auxiliary,const Frame &view,float viewWidth,float viewHeight,bool capture=false) {
            if (studio)
            {
                const float bg[] = {.11f, .145f, .19f, 1};
                list->ClearRenderTargetView(color, bg, 0, nullptr);
                objects(0, false);
                transparentParts(auxiliary);
                list->SetPipelineState(glassPSO.Get());
                for (auto &m : meshes)
                    if (m.glass) submitMesh(m);
                return;
            }
            list->SetPipelineState(terrain.Get());
            // Body-fixed polar stereographic origin. Reduce the metre phase in
            // double precision before handing it to the terrain pixel shader.
            bool polarFloor=frame.solar[17].w!=44 && abs(frame.geo.y)>59 && frame.geo.z<90000;
            if(polarFloor){
                constexpr double deg=.017453292519943295;
                double lon=(frame.geo.x+(frame.cellFraction&65535)/1073741824.)*deg;
                double lat=(frame.geo.y+(frame.cellFraction>>16)/1073741824.)*deg;
                double bodyMeters=frame.patch.z==1?6371000.:frame.patch.z==2?1737400.:3396190.;
                double k=2/(1+abs(sin(lat))),r=bodyMeters*cos(lat)*k;
                XMFLOAT4 pole{float(remainder(r*sin(lon),128.)),float(remainder(-r*cos(lon),128.)),
                              float(k*cos(lon)),float(k*sin(lon))};
                list->SetGraphicsRoot32BitConstants(0,4,&pole,offsetof(Frame,bodies)/4+16);
            }
            float globeRadius=frame.patch.z==1?6371000.f:frame.patch.z==2?1737400.f:3396190.f;
            if(frame.solar[17].w==44)
            {
                auto kind=frame.solar[13].w;
                float height=frame.solar[14].y-frame.siteSphere.w;
                bool regional=kind<=0||kind>=4||(editorClearAir&&kind>=1&&kind<=3);
                // Titan's fifth ring expands to the optical horizon in vsTerrain.
                UINT rings=regional?8:5;
                if(!frame.backdropOnly && ((kind>=1&&kind<=3)||height<(regional?26000:2250)))
                    list->DrawIndexedInstanced(6*(512*512+(rings-1)*(512*512-256*256)),1,globeCount,0,0);
                if(!frame.backdropOnly && drawSurfaceStones && (kind<0||kind==1||kind==4||kind==6||
                   (stones && (kind==0||kind==5))) && height<1100)list->DrawIndexedInstanced((kind==1?48*48*252:64*64*54)+40*40*54,1,count,0,0);
            }
            else if (frame.geo.z >= 90000 && frame.geo.z<12*globeRadius)
                list->DrawIndexedInstanced(globeCount, 1, 0, 0, 0);
            else if(frame.geo.z<90000)
                list->DrawIndexedInstanced(auxiliary ? count - rearFirst : rearFirst - globeCount, 1,
                                           auxiliary ? rearFirst : globeCount, 0, 0);
            // Reuse the first ring's index topology for a separate water sheet.
            // River pixels write depth before clutter, bridge decks and vehicles.
            if(riverGrid.z>0 && riverSurface && frame.patch.z==1 && frame.geo.z<6500 &&
               frame.solar[17].w!=44 && !frame.backdropOnly){
                float dx=remainderf(frame.geo.x-riverGrid.x,360.f)*riverGrid.z;
                float dy=(riverGrid.y-frame.geo.y)*riverGrid.w;
                if(max(abs(dx-1024),abs(dy-1024))<3200){
                    list->SetPipelineState(riverSurface.Get());
                    list->DrawIndexedInstanced(6*512*512,1,globeCount,0,0);
                }
            }
            if(polarFloor)list->SetGraphicsRoot32BitConstants(0,4,&frame.bodies[4],offsetof(Frame,bodies)/4+16);
            if(surveyActive && !auxiliary && !capture)captureSurveyDepth(color,z);
            if(!capture){
                list->SetPipelineState(sky.Get());
                list->DrawInstanced(3, 1, 0, 0);
                if(frame.solar[13].w>=5||frame.solar[13].w<=0||frame.solar[17].w!=44||frame.solar[14].y>120000)drawStars(view,viewWidth,viewHeight,auxiliary);
            }
            auto drawField=[&](bool opaque,bool lampsOnly=false){
                if(frame.patch.z!=1 || (opaque && frame.geo.z>=11000))return;
                for(auto &batch:airfieldBatches){
                    auto b=batch.bounds;
                    // Only opaque geometry uses the short geographic prefilter.
                    // The lamp pass uses the same slant range as the optical pass.
                    if(opaque && (frame.geo.x<b.x-.15f || frame.geo.x>b.z+.15f ||
                       frame.geo.y<b.y-.15f || frame.geo.y>b.w+.15f))continue;
                    if(batch.road){
                        if(!opaque)continue;
                        float dx=(frame.geo.x-b.x)*(b.x< -140?104100:84900),dy=(frame.geo.y-b.y)*111060;
                        float reach=2000.f+1000.f*roadDetail;
                        if(dx*dx+dy*dy>reach*reach)continue;
                    }
                    if(batch.detail){
                        if(!opaque || !showBuildingDetails())continue;
                        float dx=(frame.geo.x-b.x)*(b.x< -140?104100:85000),dy=(frame.geo.y-b.y)*111000;
                        if(dx*dx+dy*dy>1600.f*1600.f)continue;
                    }
                    if(batch.city){
                        if(!opaque||!density[1])continue;
                        // Cull against the closest point of this 0.01 degree tile.
                        // The shader fades each building about its own fixed centre.
                        float east=max(0.f,abs(frame.geo.x-b.x)-.0051f)*(b.x< -140?102000:83500);
                        float north=max(0.f,abs(frame.geo.y-b.y)-.0051f)*110000;
                        float range=2000.f+1300.f*density[1];
                        if(east*east+north*north>range*range)continue;
                    }
                    UINT start=opaque?batch.buildings:batch.first;
                    UINT instances=opaque?batch.first-start:frame.sun.y<.16f?batch.count:batch.signs;
                    if(!batch.city && !batch.road && !batch.detail){
                        float squared=batch.rangeSquared(frame.geo);
                        if(opaque){
                            if(!airfield::within(squared,14500))continue;
                        }else{
                            auto span=airfield::fixtures(squared,batch.boards,batch.signs,batch.taxi,
                                batch.count,frame.sun.y>=.16f,separateRunway && !auxiliary,lampsOnly);
                            start+=span.offset;
                            instances=span.count;
                        }
                    }
                    if((batch.city||batch.detail)&&density[1]<3)instances=density[1]==1?batch.signs:batch.count;
                    if(!instances)continue;
                    list->SetPipelineState(opaque?fieldOpaque.Get():field.Get());
                    list->SetGraphicsRoot32BitConstants(0,1,&start,offsetof(Frame,bodies)/4);
                    // City faces reuse the phase word otherwise reserved for flashing fixtures.
                    float phase=batch.city ? 2000.f+1300.f*density[1] : float(waterTime*2-floor(waterTime*2));
                    list->SetGraphicsRoot32BitConstants(0,1,&phase,offsetof(Frame,bodies)/4+1);
                    list->DrawInstanced(batch.detail?36:batch.road?3:6,instances,0,0);
                }
                if(opaque && frame.geo.w<2300){
                    for(auto &block:roadFixtures){
                        float dx=max(0.f,abs(frame.geo.x-block.lon)*84900-270.f);
                        float dy=max(0.f,abs(frame.geo.y-block.lat)*111060-270.f);
                        float squared=dx*dx+dy*dy+frame.geo.w*frame.geo.w;
                        if(squared>4000000)continue;
                        UINT count=squared<=250000?block.total:block.rails;
                        if(!count)continue;
                        list->SetPipelineState(fieldOpaque.Get());
                        list->SetGraphicsRoot32BitConstants(0,1,&block.first,offsetof(Frame,bodies)/4);
                        list->DrawInstanced(3,count,0,0);
                    }
                }
                list->SetGraphicsRoot32BitConstants(0,2,&frame.bodies[0],offsetof(Frame,bodies)/4);
            };
            if(capture){
                // Avoid sampling a bound render target. Mesh shaders are excluded from capture.
                UINT pass=0;
                list->SetGraphicsRoot32BitConstants(0,1,&pass,offsetof(Frame,bodies)/4+31);
                list->SetPipelineState(part.Get());
                for(size_t k=0;k<parts.size();++k)
                    if((k<focus.beginPart || k>=focus.endPart) && parts[k].color.w>=1)drawPart(parts[k]);
                drawField(true);
                if(scatter)drawClutter(0,true);
                return;
            }
            if(!auxiliary)mark(4);
            objects(0, auxiliary); // Switch bodies[7].w from planet data to the camera pass.
            drawField(true);
            if(!auxiliary)mark(5);
            // Use this eye's reverse-Z buffer only. Mirrors, HUD and glass are excluded.
            if (ao && !auxiliary && (!meshes.empty() || !parts.empty() || frame.geo.w < 150))
            {
                barrier(rawAO.Get(), D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE, D3D12_RESOURCE_STATE_RENDER_TARGET);
                list->OMSetRenderTargets(1, &aoView, false, nullptr);
                barrier(depth.Get(), D3D12_RESOURCE_STATE_DEPTH_WRITE, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE);
                list->SetPipelineState(occlusion.Get());
                list->DrawInstanced(3, 1, 0, 0);
                list->OMSetRenderTargets(1, &color, false, nullptr);
                barrier(rawAO.Get(), D3D12_RESOURCE_STATE_RENDER_TARGET, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE);
                list->SetPipelineState(filterAO.Get());
                list->DrawInstanced(3, 1, 0, 0);
                barrier(depth.Get(), D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE, D3D12_RESOURCE_STATE_DEPTH_WRITE);
                list->OMSetRenderTargets(1, &color, false, &z);
            }
            if(!auxiliary)mark(6);
            // Vegetation fades over opaque geometry, before glass.
            if (scatter)
                drawClutter(0);
            drawField(false);
            if(separateRunway && !auxiliary){
                barrier(runwayRadiance.Get(),D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE,D3D12_RESOURCE_STATE_RENDER_TARGET);
                float black[4]{};
                list->ClearRenderTargetView(lampsRT,black,0,nullptr);
                list->OMSetRenderTargets(1,&lampsRT,false,&z);
                drawField(false,true);
                list->OMSetRenderTargets(1,&color,false,&z);
                barrier(runwayRadiance.Get(),D3D12_RESOURCE_STATE_RENDER_TARGET,D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE);
            }
            // Uniform work bound independent of the number of mapped roads.
            if(frame.patch.z==1 && frame.geo.w<3700 && frame.sun.y<-.012f && textures[54]){
                list->SetPipelineState(field.Get());
                UINT key=0xfffffffeu;
                if(frame.geo.w<425){
                    list->SetGraphicsRoot32BitConstants(0,1,&key,offsetof(Frame,bodies)/4);
                    list->DrawInstanced(12,24*24,0,0);
                }
                key=0xffffffffu;
                list->SetGraphicsRoot32BitConstants(0,1,&key,offsetof(Frame,bodies)/4);
                list->DrawInstanced(6,192*192,0,0);
                list->SetGraphicsRoot32BitConstants(0,1,&frame.bodies[0],offsetof(Frame,bodies)/4);
            }
            // Sample the actual eye depth only for the main view. Auxiliary cameras
            // retain the compact emitter and never sample a different eye's depth.
            const bool siteView=frame.solar[17].w==44, systemView=frame.solar[17].w==43;
            const float material=frame.solar[13].w;
            // Airless sites use their own sphere in vsGlare. In orbit the
            // ephemeris tests eclipses and local up isn't a horizon.
            bool solarGlare=opticalGlare && !auxiliary &&
                (!siteView || material<=0 || material>=5) &&
                ((siteView || systemView) ? frame.sun.w>=0 : view.sun.y>-.02f-horizonDip(view.geo.z,globeRadius)) &&
                view.sun.x*view.forward.x+view.sun.y*view.forward.y+view.sun.z*view.forward.z>0;
            bool optical=solarGlare || (opticalGlare && !auxiliary && !opticalSources.empty());
            if(opticalGlare && !auxiliary)for(UINT i=0;i<lightCount;i++)optical|=lights[i].radianceSize.w>0;
            const auto opticalDepth=D3D12_RESOURCE_STATE_DEPTH_READ|D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE;
            if(optical){
                list->OMSetRenderTargets(1,&color,false,nullptr);
                barrier(depth.Get(),D3D12_RESOURCE_STATE_DEPTH_WRITE,opticalDepth);
                list->OMSetRenderTargets(1,&color,false,&particleDepth);
                list->SetPipelineState(glare.Get());
                if(solarGlare){
                    DrawPart disc{};
                    disc.origin.w=2;
                    disc.color.x=-1;
                    drawPart(disc);
                }
            }else if(lightCount||!opticalSources.empty())list->SetPipelineState(emitter.Get());
            if(!auxiliary)for(auto lamp:opticalSources){
                if(!optical)lamp.y={};
                drawPart(lamp);
            }
            for (UINT i = 0; i < lightCount; i++)
                if (lights[i].radianceSize.w > 0)
                {
                    DrawPart lamp{};
                    lamp.origin.w = 2;
                    lamp.color.x = float(i);
                    lamp.color.y = lights[i].radianceSize.w;
                    lamp.color.z = lights[i].glowCone;
                    lamp.x = lights[i].radianceSize;
                    if(optical)lamp.y=lights[i].optics;
                    drawPart(lamp);
                }
            if(optical){
                list->OMSetRenderTargets(1,&color,false,nullptr);
                barrier(depth.Get(),opticalDepth,D3D12_RESOURCE_STATE_DEPTH_WRITE);
                list->OMSetRenderTargets(1,&color,false,&z);
            }
            if(!auxiliary)mark(7);
            if(cloudy && !auxiliary){
                D3D12_VIEWPORT cloudViewport={0,0,float(cw),float(ch),0,1};
                D3D12_RECT cloudRect={0,0,LONG(cw),LONG(ch)};
                list->RSSetScissorRects(1,&cloudRect);
                list->RSSetViewports(1,&cloudViewport);
                barrier(cloudVolume.Get(),D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE,D3D12_RESOURCE_STATE_RENDER_TARGET);
                list->OMSetRenderTargets(1,&cloudView,false,nullptr);
                barrier(depth.Get(),D3D12_RESOURCE_STATE_DEPTH_WRITE,D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE);
                list->SetPipelineState(cloudMarch.Get());
                list->DrawInstanced(3,1,0,0);
                list->RSSetViewports(1,&vp);
                list->RSSetScissorRects(1,&rect);
                list->OMSetRenderTargets(1,&color,false,nullptr);
                barrier(cloudVolume.Get(),D3D12_RESOURCE_STATE_RENDER_TARGET,D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE);
                // Compute the opaque background path before combining it with clouds.
                if(airWithClouds && volumeQuality){
                    barrier(depth.Get(),D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE,D3D12_RESOURCE_STATE_ALL_SHADER_RESOURCE);
                    dispatchAir(view);
                    barrier(depth.Get(),D3D12_RESOURCE_STATE_ALL_SHADER_RESOURCE,D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE);
                }
                list->SetPipelineState(cloudBlend.Get());
                list->DrawInstanced(3,1,0,0);
                barrier(depth.Get(),D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE,D3D12_RESOURCE_STATE_DEPTH_WRITE);
                list->OMSetRenderTargets(1,&color,false,&z);
            }
            if(!auxiliary)mark(8);
            if(!auxiliary&&spriteCount){
                list->OMSetRenderTargets(0,nullptr,false,nullptr);
                if(refract){
                    barrier(hdrImage.Get(),D3D12_RESOURCE_STATE_RENDER_TARGET,D3D12_RESOURCE_STATE_COPY_SOURCE);
                    barrier(heatSource.Get(),D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE,D3D12_RESOURCE_STATE_COPY_DEST);
                    list->CopyResource(heatSource.Get(),hdrImage.Get());
                    barrier(heatSource.Get(),D3D12_RESOURCE_STATE_COPY_DEST,D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE);
                    barrier(hdrImage.Get(),D3D12_RESOURCE_STATE_COPY_SOURCE,D3D12_RESOURCE_STATE_RENDER_TARGET);
                }
                // Reverse-Z rejects hidden fragments. The shader also samples
                // this same eye's depth to soften intersections in front.
                const auto readDepth=D3D12_RESOURCE_STATE_DEPTH_READ|D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE;
                barrier(depth.Get(),D3D12_RESOURCE_STATE_DEPTH_WRITE,readDepth);
                list->OMSetRenderTargets(1,&color,false,&particleDepth);
                list->SetPipelineState(particlePSO.Get());
                XMFLOAT4 fx(1/viewWidth,1/viewHeight,float(fmod(waterTime,1024.)),refract?1.f:0.f);
                list->SetGraphicsRoot32BitConstants(0,4,&fx,offsetof(Frame,bodies)/4);
                list->DrawInstanced(6,spriteCount,0,0);
                list->SetGraphicsRoot32BitConstants(0,4,view.bodies,offsetof(Frame,bodies)/4);
                barrier(depth.Get(),readDepth,D3D12_RESOURCE_STATE_DEPTH_WRITE);
                list->OMSetRenderTargets(1,&color,false,&z);
            }
            transparentParts(auxiliary);
            list->SetPipelineState(glassPSO.Get());
            for (auto &m : meshes)
                if (m.glass && !(auxiliary && m.transform.x.w > 0)){
                    if(!auxiliary && m.cabinPane && m.transform.color.w>0 && m.transform.color.w<=.02f){
                        // Glass-only draw constant. Keep HUD and mirror cameras independent.
                        auto pane=m;
                        pane.transform.color.z=interiorValid ? -2.f : -1.f;
                        submitMesh(pane);
                    }else submitMesh(m);
                }
        };
#include "src/rendering/environment_views.inl"
#include "src/vehicles/vehicle_views.inl"
        mark(3);
        drawWorld(false,frame,float(d.Width),float(d.Height));
        mark(9);
        finishIris(frame,reuseStereoShadows,output,airWithClouds);
        list->SetPipelineState(overlay.Get());
        if (frame.patch.z==1 && frame.geo.w<0 && !studio)
        {
            float opacity=clamp(-frame.geo.w*1.4f,0.f,.94f);
            float light=clamp(frame.sun.y+.1f,.01f,1.f)*expf(frame.geo.w*.14f);
            submit({{0,0,0,3},{1,0,0,0},{0,1,0,0},{},{.002f*light,.059f*light,.074f*light,opacity}},6,0);
        }
        for (auto &p : hud)
            submit(p, 6, 0);
        if (mirror)
        {
            // DXGI stretches the centered, aspect-matched crop to the window.
            auto m = mirror->GetDesc();
            UINT x = UINT((d.Width - m.Width) / 2), y = (d.Height - m.Height) / 2;
            D3D12_BOX crop{x, y, 0, x + UINT(m.Width), y + m.Height, 1};
            D3D12_TEXTURE_COPY_LOCATION src{target, D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX};
            D3D12_TEXTURE_COPY_LOCATION dst{mirror, D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX};
            barrier(target, D3D12_RESOURCE_STATE_RENDER_TARGET, D3D12_RESOURCE_STATE_COPY_SOURCE);
            barrier(mirror, D3D12_RESOURCE_STATE_PRESENT, D3D12_RESOURCE_STATE_COPY_DEST);
            list->CopyTextureRegion(&dst, 0, 0, 0, &src, &crop);
            barrier(mirror, D3D12_RESOURCE_STATE_COPY_DEST, D3D12_RESOURCE_STATE_PRESENT);
            barrier(target, D3D12_RESOURCE_STATE_COPY_SOURCE, D3D12_RESOURCE_STATE_COMMON);
        }
        else
            barrier(target, D3D12_RESOURCE_STATE_RENDER_TARGET, D3D12_RESOURCE_STATE_COMMON);
        const UINT queryCount=profile ? simperf::Trace::queries : 2u;
        list->EndQuery(timer.Get(), D3D12_QUERY_TYPE_TIMESTAMP, queryCount-1);
        list->ResolveQueryData(timer.Get(), D3D12_QUERY_TYPE_TIMESTAMP, 0, queryCount, times.Get(), 0);
        drawReady = chrono::steady_clock::now();
        finish();
        UINT64 *ticks;
        DX(times->Map(0, nullptr, (void **)&ticks));
        double ms = 1000. * (ticks[queryCount-1] - ticks[0]) / freq;
        if(profile)profile->record(ticks,freq,UINT(d.Width),d.Height,clouds,cloudy,drawReady,simperf::Clock::now());
        times->Unmap(0, nullptr);
        return ms;
    }
};
