#pragma once
#include "src/rendering/d3d12/gpu.h"
#include "src/input/controls.h"
#include "deps/astronomy.h"
#include "session.h"
#include "streaming/Residency.h"
constexpr double rad = 3.141592653589793 / 180;
inline double wrap(double x)
{
    return x - 360 * floor((x + 180) / 360);
}
#include "src/environment/ocean/water_data.h"
#include "src/world/scenery/regional_dem.h"
#include "src/world/scenery/roads.h"
#include "src/world/scenery/building_index.h"
struct Patch
{
    int x = 0, y = 0;
    vector<short> pixels;
    vector<LakeCell> lakes;
    // Computed by the patch loader, off the render thread during flight.
    // Align cells to the global survey grid so moving the patch does not
    // move the cold pools. Values are basin floor, shelter and local ground.
    vector<XMFLOAT4> basins;
    // A retired patch keeps its storage until a fenced replacement is ready.
    // Place its sample footprint beyond the pole for both CPU and shaders.
    bool active=true;
    int sampleY() const {return active?y:-4096;}
    void mapBasins(){
        constexpr int N=512;
        const int dx=(4-x%4)%4,dy=(4-y%4)%4;
        vector<float> h(N*N);
        basins.resize(N*N);
        auto at=[&](int i,int j){return h[clamp(j,0,N-1)*N+clamp(i,0,N-1)];};
        for(int j=0;j<N;j++)for(int i=0;i<N;i++){
            int sum=0;
            for(int b=0;b<4;b++)for(int a=0;a<4;a++)
                sum+=pixels[min(2047,4*j+dy+b)*2048+min(2047,4*i+dx+a)];
            h[j*N+i]=max(-430.f,sum/16.f);
        }
        for(int j=0;j<N;j++){
            float east=1/max(.3f,float(cos(rad*(90-(y-1024+j*4+dy+2)/240.))));
            for(int i=0;i<N;i++){
                float floorM=at(i,j),ground=floorM,shield=0;
                // Low-pass the valley bottom, retaining separate hanging valleys.
                for(int b=-2;b<=2;b++)for(int a=-2;a<=2;a++)
                    floorM=min(floorM,at(i+a,j+b)+12.f*(a*a+b*b));
                for(int k=0;k<8;k++){
                    constexpr int ex[]={1,1,0,-1,-1,-1,0,1},ey[]={0,1,1,1,0,-1,-1,-1};
                    float ridge=ground;
                    for(int n:{2,4,6,9,13,17}){
                        float d=(k&1)?.707107f*n:float(n);
                        ridge=max(ridge,at(i+ex[k]*int(d*east+.5f),j+ey[k]*int(d+.5f)));
                    }
                    shield+=clamp((ridge-ground-60)/440.f,0.f,1.f);
                }
                float enclosure=clamp((shield-1.1f)/3.1f,0.f,1.f);
                basins[j*N+i]={floorM,enclosure*clamp(1-(ground-floorM)/380.f,0.f,1.f),ground,0};
            }
        }
    }
    // Each non-lake code stores eight four-bit open-water distances, clockwise
    // from north. Sweep toward each source once, then reuse for any wind.
    void mapCoast(){
        constexpr int n=2048;
        vector<unsigned char> run(n*n);
        for(int k=0;k<8;++k){
            constexpr int east[]={0,1,1,1,0,-1,-1,-1},north[]={1,1,0,-1,-1,-1,0,1};
            int dx=east[k],dy=-north[k];
            for(int row=0;row<n;++row){
                int j=dy>0?n-1-row:row;
                double c=max(.05,cos(rad*(90-(y-1024+j+.5)/240.)));
                double step=hypot(dx*c,dy)*463.3125;
                unsigned table[256];
                for(int r=0;r<256;++r)
                    table[r]=unsigned(min(15.,round(15*sqrt(max(0.,(r-.5)*step/10000)))))<<(4*k);
                for(int col=0;col<n;++col){
                    int i=dx>0?n-1-col:col,index=j*n+i;
                    auto &cell=lakes[index];
                    if(pixels[index]>=0 || cell.id){run[index]=0;continue;}
                    int r=unsigned(i+dx)>=n || unsigned(j+dy)>=n?255:
                        min(255,1+run[index+dy*n+dx]);
                    run[index]=static_cast<unsigned char>(r);
                    cell.code|=int(table[r]);
                }
            }
        }
    }
    // Assemble a continuous window from 15 degree blocks, wrapping longitude.
    static Patch load(int x, int y, Body body = Body::Earth)
    {
        Patch p{x, y, vector<short>(2048 * 2048)};
        for (int j = 0; j < 2048;)
        {
            int row = clamp(y + j - 1024, 0, 43199);
            int rows = min(2048 - j, 3600 - row % 3600);
            for (int i = 0; i < 2048;)
            {
                int col = (x + i - 1024 + 86400) % 86400;
                int cols = min(2048 - i, 3600 - col % 3600);
                auto path = string(body == Body::Earth ? "data/earth/" : body == Body::Moon ? "data/moon/" : "data/mars/") + to_string(row / 3600 * 24 + col / 3600) + ".bin";
                auto copyRows=[&](const auto &file){
                    if (file.size() != 25920000)
                        throw runtime_error("Invalid planetary DEM block");
                    for (int k = 0; k < rows; k++)
                        memcpy(&p.pixels[(j + k) * 2048 + i], file.data() + 2 * ((row % 3600 + k) * 3600 + col % 3600),
                               cols * 2);
                };
                if(planet::earth::shared)copyRows(planet::MappedAsset(path));
                else copyRows(readFile(path));
                i += cols;
            }
            j += rows;
        }
        if (body==Body::Earth){p.lakes=WaterAtlas::get().window(x,y);p.mapBasins();p.mapCoast();}
        return p;
    }
};
inline double sample(const short *data, int w, int h, double u, double v, bool repeat = false)
{
    double x = clamp(u * w - .5, repeat ? -.5 : 0., repeat ? w - .5 : w - 1.), y = clamp(v * h - .5, 0., h - 1.);
    int a = int(floor(x)), b = int(y);
    auto line = [&](int j) {
        return lerp(double(data[j * w + (a + w) % w]), double(data[j * w + (repeat ? (a + 1) % w : min(w - 1, a + 1))]),
                    x - a);
    };
    return lerp(line(b), line(min(b + 1, h - 1)), y - b);
}
#include "src/world/scenery/hawaii.h"
#include "src/world/airports/airport.h"
// Uniform cubic B-spline, mirrored by surveyHeight in world.hlsl.
// Nonnegative weights avoid overshoot at crater rims and graded pads.
inline double surveyHeight(const short *data,int size,double u,double v)
{
    double x=u*size-.5,y=v*size-.5;
    int i=int(floor(x)),j=int(floor(y));
    auto weights=[](double f){
        double g=1-f;
        return array<double,4>{g*g*g/6,(4-6*f*f+3*f*f*f)/6,
                                (4-6*g*g+3*g*g*g)/6,f*f*f/6};
    };
    auto wx=weights(x-i),wy=weights(y-j);
    double h=0;
    for(int b=0;b<4;b++)
        for(int a=0;a<4;a++)
            h+=wy[b]*wx[a]*data[clamp(j+b-1,0,size-1)*size+clamp(i+a-1,0,size-1)];
    return h;
}
inline double edge(double u, double v)
{
    double t = clamp((min({u, v, 1 - u, 1 - v}) - .001) / .034, 0., 1.);
    return t * t * (3 - 2 * t);
}
struct Contact
{
    double height;
    XMFLOAT3 normal; // east, up, north
    double eastSpacing, northSpacing;
    enum Quality
    {
        Fallback,
        Global,
        Regional
    } quality;
};
#include "src/environment/solar.h"
#include "src/simulation/orbital/orbit.h"
#include "src/world/planetary/navigation.h"
#include "src/world/planetary/boulder_field.h"
// Immutable elevation samples can be shared with worker snapshots without
// copying hundreds of MiB. Classic and bootstrap grids retain their vectors.
struct SurfaceSamples {
    vector<char> owned;
    shared_ptr<const planet::MappedAsset> file;
    void open(const char* path){
        if(planet::earth::shared)file=make_shared<planet::MappedAsset>(path);
        else owned=readFile(path);
    }
    SurfaceSamples& operator=(vector<char>&& v){owned=move(v);file.reset();return *this;}
    void resize(size_t n){owned.resize(n);}
    size_t size()const{return file?file->size():owned.size();}
    bool empty()const{return !size();}
    const char* data()const{return file?file->data():owned.data();}
};
struct World
{
    Body body;
    double waterTime=0;
    SkyWeather::Ground roadWeather;
    int roadWeatherSeed=0;
    double roadWeatherStart=0;
    int seaState=1;
    SurfaceSamples base,local;
    vector<char> relief,deltaSurvey;
    Patch patch;
    // Match poolAnchor in atmosphere.hlsli. Each cell spans four source
    // samples. Trace a short horizon over the same terrain used for fog.
    pair<double,double> thermalTerrain(double lon,double lat,double utcHours) const {
        if(body!=Body::Earth || !patch.active || patch.basins.size()!=512*512)return {.5,1};
        double u=(wrap(lon+180-patch.x/240.)*240+1024-(4-patch.x%4)%4-2)/4;
        double v=((90-lat)*240-patch.y+1024-(4-patch.y%4)%4-2)/4;
        if(u<1 || u>=510 || v<1 || v>=510)return {.5,1};
        auto at=[&](double x,double y){
            int i=int(x),j=int(y);
            auto &b=patch.basins;
            auto blend=[](const XMFLOAT4 &a,const XMFLOAT4 &c,double t){
                return XMFLOAT4(0,float(a.y+(c.y-a.y)*t),float(a.z+(c.z-a.z)*t),0);
            };
            int k=j*512+i;
            return blend(blend(b[k],b[k+1],x-i),blend(b[k+512],b[k+513],x-i),y-j);
        };
        auto local=at(u,v);
        auto sun=Thermal::sun(lon,lat,utcHours);
        double horizontal=hypot(sun.east,sun.north);
        double exposure=1;
        if(sun.up>0 && horizontal>1.e-5){
            double dx=sun.east/(horizontal*max(.08,cos(lat*rad))),dy=-sun.north/horizontal;
            double horizon=-1.;
            for(double r:{1.,2.,4.,7.,12.,18.}){
                double x=u+r*dx,y=v+r*dy;
                if(x<0 || x>=511 || y<0 || y>=511)break;
                horizon=max(horizon,(at(x,y).z-local.z)/(r*1853.25));
            }
            exposure=DynamicWeather::smooth(.5+(sun.up/horizontal-horizon)/.05);
        }
        return {local.y,exposure};
    }
    future<Patch> job;
    unique_ptr<OrbitAtlas> native;
    // One local tangent chart for simulation contacts and stereo rendering.
    pair<float,float> siteXY(double lon,double lat) const{
        return native->chart().xy(lon,lat);
    }
    bool traversable(double lon,double lat) const{
        return body!=Body::Titan||!native||!native->surface||native->titanPassable(lon,lat);
    }
    double localHeight(double lon,double lat,bool bed=false) const{
        if(!native||!native->surface)return 0;
        return native->terrainAt(lon,lat,bed);
    }
    explicit World(Body selected = Body::Earth) : body(selected)
    {
        if(outerWorld(body))return;
        if (body != Body::Earth)
        {
            string dir = body == Body::Moon ? "data/moon/" : "data/mars/";
            if (!filesystem::exists(dir + "overview.bin"))
            {
                // Bootstrap-only installations still have the original PDS grids.
                auto raw = readFile(body == Body::Moon ? "data/moon.img" : "data/mars.img");
                if (raw.size() != 5760 * 2880 * 2)
                    throw runtime_error("Invalid planetary elevation grid");
                base.resize(raw.size());
                auto dst = reinterpret_cast<short *>(base.owned.data());
                for (int y = 0; y < 2880; ++y)
                    for (int x = 0; x < 5760; ++x)
                    {
                        short value;
                        memcpy(&value, &raw[2 * (y * 5760 + (x + 2880) % 5760)], 2);
                        dst[y * 5760 + x] = body == Body::Moon ? short(round(.5 * value)) : short(_byteswap_ushort(value));
                    }
                return;
            }
            base.open((dir+"overview.bin").c_str());
            local.open((dir+"site.bin").c_str());
            auto layer=[&](string name,vector<char>& data){
                if(!filesystem::exists(dir+name))return;
                data=readFile(dir+name);
                if(data.size()!=2048*2048*2)throw runtime_error("Invalid terrain layer "+name);
            };
            layer("relief.bin",relief);
            if(body==Body::Mars)layer("delta.bin",deltaSurvey);
            if (base.size() != 14400 * 7200 * 2 || local.size() != 1536 * 1536 * 2)
                throw runtime_error("Invalid planetary elevation grid");
            return;
        }
        base.open("data/base.bin");
        local.open("data/slc.bin");
        if (base.size() != 116640000 || local.size() != 251658240)
            throw runtime_error("Invalid elevation data");
    }
    // Preserve fractional metres through bilinear filtering on the GPU.
    // Keep the shader's existing normalized scale and the compact disk data.
    static void uploadSurvey(GPU &gpu,int slot,int size,const void *pixels)
    {
        auto src=static_cast<const short*>(pixels);
        vector<float> heights(size_t(size)*size);
        transform(src,src+heights.size(),heights.begin(),[](short h){return h/32767.f;});
        gpu.texture(slot,size,size,heights.data(),heights.size()*sizeof(float),
                    false,1,false,false,1,DXGI_FORMAT_R32_FLOAT);
    }
    void init(GPU &gpu, double lon = -111.977, double lat = 40.788, bool surfaceEntry=false)
    {
        if(body==Body::Earth && planet::earth::shared){
            gpu.measureEarth();
            visibleTiles=planet::earth::tiles().select(lon,lat,0,gpu.earthBudget,gpu.imageryQuality);
            gpu.uploadEarthTiles(visibleTiles);
        }
        if(outerWorld(body) && planet::earth::shared)gpu.releaseEarthLayers();
        if(body!=Body::Earth && gpu.islandSkip>=0){
            HawaiianIslands::get().upload(gpu,-1);
            gpu.islandSkip=-1;
        }
        if(gpu.atlasMaps&&!outerWorld(body)){
            gpu.textures[26].Reset();
            gpu.atlasMaps=false;
        }
        // The atlas fills all five shared slots. Avoid loading Earth's
        // night maps and the inner globes just to discard them at startup.
        if(outerWorld(body))gpu.loadStars();
        else solar::maps(gpu);
        if(outerWorld(body)){
            short zero=0;
            for(int i=0;i<8;i++)gpu.texture(i,1,1,&zero,sizeof zero);
            native=make_unique<OrbitAtlas>();
            native->select(gpu,int(body)-3);
            gpu.atlasMaps=true;
            if(localWorld(body)&&(surfaceEntry||lat!=0||lon!=0)){
                native->site=siteNumber(body,lat);
                native->land(gpu);
                native->seekDay=false;
                native->stream(gpu,lon,lat);
            }
            return;
        }
        if (body != Body::Earth)
        {
            if (local.empty())
            {
                gpu.texture(0, 5760, 2880, base.data(), base.size());
                short empty = 0;
                for (int i = 1; i < 8; ++i)
                    gpu.texture(i, 1, 1, &empty, sizeof(empty));
                return;
            }
            gpu.texture(0, 14400, 7200, base.data(), base.size());
            uploadSurvey(gpu,1,1536,local.data());
            patch = Patch::load(int((lon + 180) * 240), clamp(int((90 - lat) * 240), 1024, 42176), body);
            upload(gpu);
            short empty = 0;
            string dir = body == Body::Moon ? "data/moon/" : "data/mars/";
            if (filesystem::exists(dir + "globe.rgba"))
            {
                auto uploadMap = [&](int slot, const char *file, bool gray) {
                    if(planet::earth::shared && !gray){
                        // Full-resolution globe, streamed through the shared bounded
                        // staging buffers instead of two additional 683 MiB copies.
                        gpu.earthImage(slot,(dir+file).c_str(),16384,8192,10,0);
                        return;
                    }
                    SurfaceSamples pixels;
                    pixels.open((dir+file).c_str());
                    gpu.texture(slot, gray ? 4096 : 16384, gray ? 4096 : 8192,
                                pixels.data(), pixels.size(), !gray, 10, gray);
                };
                uploadMap(2, "globe.rgba", false);
                uploadMap(3, "region.r8", true);
                uploadMap(5, "base.r8", true);
            }
            else
                for (int i : {2, 3, 5})
                    gpu.texture(i, 1, 1, &empty, sizeof(empty));
            // Reuse Earth aerial imagery descriptors on planets.
            for(int i : {6,7}){
                auto &data=i==6?relief:deltaSurvey;
                if(!data.empty())uploadSurvey(gpu,i,2048,data.data());
                else gpu.texture(i,1,1,&empty,sizeof(empty));
            }
            return;
        }
        pavement=wantedPavement=airfield::catalog().select(lon,lat,{});
        pavementLon=lon;pavementLat=lat;
        airfield::catalog().upload(gpu,gpu.runwayDetail,pavement);
        const auto &atlas=WaterAtlas::get().overview;
        gpu.texture(8,5400,2700,atlas.data(),atlas.size());
        auto &banks=WaterAtlas::get().regional;
        gpu.texture(11,6144,5120,banks.data(),banks.size()*8,false,1,false,false,1,DXGI_FORMAT_R32G32_UINT);
        auto ripples=readFile("data/ripples.rg");
        gpu.texture(10,256,256,ripples.data(),ripples.size(),false,9,false,false,64);
        gpu.texture(0, 10800, 5400, base.data(), base.size());
        gpu.texture(1, 12288, 10240, local.data(), local.size());
        gpu.earthImage(2,"data/earth.rgba",10800,5400,10,
                       planet::earth::shared?planet::earth::overviewMip(gpu.earthBudget):0);
        gpu.earthImage(7,"data/west.rgba",4800,4800,10,3-gpu.imageryQuality);
        patch = Patch::load(int((lon + 180) * 240), clamp(int((90 - lat) * 240), 1024, 42176));
        upload(gpu);
        streamRoads(gpu,lon,lat,true);
        if(planet::earth::shared)streamExtraRoads(gpu,lon,lat,0,true);
    }
    roads::Region residentRoads=roads::Region::Utah;
    shared_ptr<const BuildingIndex> buildings;
    void streamImagery(GPU &gpu,double lon,double lat,bool force=false){
        const auto region = scenery::residency(lon, lat, !force && gpu.utahSkip >= 0 && gpu.utahSkip < 5,
                                               !force && gpu.islandSkip >= 0);
        const int skip = planet::earth::shared?planet::earth::mip(gpu.imageryQuality,0,gpu.earthBudget):3-gpu.imageryQuality;
        const int hi = region.hawaii && HawaiianIslands::get().count ? skip : -1;
        const int ut = region.utah ? skip : 5;
        auto hawaii=[&]{
            if(force || hi!=gpu.islandSkip){
                HawaiianIslands::get().upload(gpu,hi);
                gpu.islandSkip=hi;
                if(gpu.trace)gpu.trace->sample(hi<0?"hawaii_inactive":"hawaii_loaded");
            }
        };
        // Demote the departing region first, including on a direct teleport.
        if(hi<0)hawaii();
        if(force || ut!=gpu.utahSkip){
            gpu.earthImage(3,"data/slc.rgba",12288,10240,10,ut);
            gpu.earthImage(5,"data/basin.rgba",4096,4096,10,ut);
            gpu.earthImage(6,"data/aerial.rgba",16384,11264,10,planet::earth::shared && planet::earth::tiles().airport?max(2,ut):ut);
            gpu.earthImage(30,"data/provo.bc7",16384,11264,9,ut,true);
            gpu.utahSkip=ut;
            if(gpu.trace)gpu.trace->sample(ut==5?"utah_overview":"utah_loaded");
        }
        if(hi>=0)hawaii();
    }
    void streamRoads(GPU &gpu,double lon,double lat,bool force=false){
        streamImagery(gpu,lon,lat,force);
        using R=roads::Region;
        R next=roads::regionAt(lon,lat,true,residentRoads);
        // Avoid uploading Utah while crossing an inter-island channel.
        if(next==R::Utah && lon>=-160 && lon<=-155 && lat>=20 && lat<=22.5)
            next=residentRoads;
        if(!force&&next==residentRoads)return;
        residentRoads=next;
        uploadRoads(gpu,next);
    }
    void uploadRoads(GPU& gpu,roads::Region next){
        auto &region=roads::atlas(next);
        region.upload(gpu);
        // Keep only the resident region. Empty directories support older packs.
        {
            auto file=region.folder+"street-pages.bin";
            auto pages=filesystem::exists(file)?readFile(file):vector<char>(512*1024);
            if(pages.size()<512*1024 || pages.size()>16*1024*1024 || pages.size()%8192)
                throw runtime_error("Invalid visual street atlas");
            gpu.texture(55,1024,int(pages.size()/8192),pages.data(),pages.size(),false,1,false,false,1,DXGI_FORMAT_R32G32_UINT);
        }
        if(region.regional){
            auto mask=readFile(region.folder+"building-mask.bin");
            int width=region.side/2,height=region.rows*4;
            if(mask.size()!=size_t(width)*height)throw runtime_error("Invalid island roof mask");
            gpu.texture(53,width,height,mask.data(),mask.size(),false,1,false,false,1,DXGI_FORMAT_R8_UINT);
        }else{
            unsigned char empty=0;
            gpu.texture(53,1,1,&empty,1,false,1,false,false,1,DXGI_FORMAT_R8_UINT);
        }
        // Indexed by the same region and metre scale as pavement. Pack one
        // ground elevation, fixture class and both local offsets in 32 bits.
        {
            vector<UINT> lamps(512*512);
            ifstream src(region.folder+"streetlights.bin",ios::binary);
            UINT rec[2];
            while(src.read(reinterpret_cast<char*>(rec),sizeof rec)){
                UINT u=rec[0],v=rec[1]&0xffffff,type=(rec[1]>>24)&3,orientation=rec[1]>>26;
                if(u>=4096*128 || v>=4096*128 || orientation>15)throw runtime_error("Bad street lamp");
                double lon=region.west+(u+.5)*.3125/region.eastScale;
                double lat=region.south+(v+.5)*.3125/region.northScale;
                if(auto site=airfield::catalog().at(lon,lat)){
                    // Island terminal roads can lie inside the airport's
                    // bounding box. Keep runway approaches and aprons dark.
                    if(!planet::earth::shared || !region.regional || site->paved(lon,lat))continue;
                    bool protectedStrip=false;
                    for(auto &strip:site->strips){
                        auto [x,s]=strip.local(lon,lat);
                        if(abs(x)<150 && s>-1000 && s<strip.length()+1000)protectedStrip=true;
                    }
                    if(protectedStrip)continue;
                }
                auto terrain=water(lon,lat);
                if(terrain.wet())continue;
                if(terrain.level>2530)continue;
                UINT z=UINT(clamp(round(terrain.level*1.6)+32,1.,4095.));
                UINT slot=(v>>10)*512+(u>>10);
                if(!lamps[slot]){
                    if(lamps.size()+64>2097152)throw runtime_error("Street light budget exceeded");
                    lamps[slot]=UINT(lamps.size());
                    lamps.resize(lamps.size()+64);
                }
                lamps[lamps[slot]+((v>>7)&7)*8+((u>>7)&7)]=(z<<20)|(orientation<<16)|(type<<14)|((v&127)<<7)|(u&127);
            }
            // Reserved status word outside the coverage directory.
            lamps.resize((lamps.size()+1023)/1024*1024);
            lamps[262143]=lamps.size()>262144?1:0;
            gpu.texture(54,1024,int(lamps.size()/1024),lamps.data(),lamps.size()*4,false,1,false,false,1,DXGI_FORMAT_R32_UINT);
        }
        uploadAirfieldLights(gpu,region);
    }
#include "src/world/airports/airfield_lights.inl"
    // One coverage channel per region. The anchor is geographic, never the
    // moving observer. Flood fill across shared edges, not diagonal corners.
    void uploadRegions(GPU &gpu){
        constexpr int N=512;
        vector<unsigned char> mask(N*N*4);
        int ox=(4-patch.x%4)%4,oy=(4-patch.y%4)%4;
        gpu.poolMask=0;
        for(int k=0;k<4;k++){
            auto &r=gpu.weather.regions[k];
            gpu.poolCeiling[k]=r.ceiling;
            if(!r.mode)continue;
            r.check();
            double lat=r.mode==1?gpu.weatherLat:r.lat,lon=r.mode==1?gpu.weatherLon:r.lon;
            double x=(wrap(lon+180-patch.x/240.)*240+1024-ox-2)/4;
            double y=((90-lat)*240-patch.y+1024-oy-2)/4;
            double km=111.195/60,aspect=max(.02,cos(lat*rad));
            int sx=int(round(x)),sy=int(round(y));
            vector<int> queue;
            if(r.mode==3){
                if(sx<0 || sx>=N || sy<0 || sy>=N)continue;
                int start=sy*N+sx;
                if(!r.ceiling)gpu.poolCeiling[k]=patch.basins[start].x+r.depth;
                if(patch.basins[start].z>=gpu.poolCeiling[k])continue;
                queue.push_back(start);
            }
            bool any=false;
            auto weight=[&](int i,int j){
                double distance=km*hypot((i-x)*aspect,j-y);
                double t=clamp((r.radiusKm-distance)/r.fadeKm,0.,1.);
                return int(round(t*t*(3-2*t)*255));
            };
            if(r.mode==3){
                mask[queue[0]*4+k]=255;
                for(size_t n=0;n<queue.size();n++){
                    int p=queue[n];
                    for(int q:{p-1,p+1,p-N,p+N}){
                        if(q<0 || q>=N*N || abs(q%N-p%N)>1 || mask[4*q+k] ||
                           patch.basins[q].z>=gpu.poolCeiling[k])continue;
                        int w=weight(q%N,q/N);
                        if(w){mask[4*q+k]=(unsigned char)w;queue.push_back(q);}
                    }
                }
                any=true;
            }else{
                for(int j=max(0,int(y-r.radiusKm/km));j<=min(N-1,int(y+r.radiusKm/km));j++)
                    for(int i=max(0,int(x-r.radiusKm/(km*aspect)));i<=min(N-1,int(x+r.radiusKm/(km*aspect)));i++){
                        int w=weight(i,j);
                        mask[(j*N+i)*4+k]=(unsigned char)w;
                        any|=w!=0;
                    }
            }
            if(any)gpu.poolMask|=1u<<k;
        }
        if(gpu.poolMask || !gpu.textures[GPU::regionSlot])
            gpu.texture(GPU::regionSlot,N,N,mask.data(),mask.size(),false,1,false,false,1,DXGI_FORMAT_R8G8B8A8_UNORM);
    }
    void upload(GPU &gpu)
    {
        if (!patch.lakes.empty()) gpu.texture(9,2048,2048,patch.lakes.data(),patch.lakes.size()*8,false,1,false,false,1,DXGI_FORMAT_R32G32_UINT);
        if(body!=Body::Earth)uploadSurvey(gpu,4,2048,patch.pixels.data());
        else{
            gpu.texture(4, 2048, 2048, patch.pixels.data(), patch.pixels.size() * 2);
            if(planet::earth::shared)scenery::RegionalDEM::upload(gpu,patch.x,patch.y);
            if(!patch.basins.empty())uploadRegions(gpu);
            if(!patch.basins.empty())
                gpu.texture(GPU::basinSlot,512,512,patch.basins.data(),patch.basins.size()*16,false,1,false,false,1,DXGI_FORMAT_R32G32B32A32_FLOAT);
        }
    }
    #include "streaming/earth_shared.inl"
    void stream(GPU &gpu, double lon, double lat, double alt, bool editorOverview=false,double zoom=1,bool requireContact=false)
    {
        if(native&&native->global()){native->stream(gpu,lon,lat,editorOverview,false,requireContact?0.:alt);return;}
        if (local.empty()) return;
        if(body==Body::Earth)streamPavement(gpu,lon,lat);
        if(planet::earth::shared){
            streamShared(gpu,lon,lat,requireContact && body!=Body::Earth?0.:alt,zoom);
            return;
        }
        if(body==Body::Earth)streamRoads(gpu,lon,lat);
        if (job.valid())
        {
            if (job.wait_for(chrono::seconds(0)) == future_status::ready)
            {
                patch = job.get();
                upload(gpu);
            }
            return;
        }
        int x = int((lon + 180) * 240), y = clamp(int((90 - lat) * 240), 1024, 43200 - 1024);
        if (alt < 250000 && (abs(wrap((x - patch.x) / 240.)) * 240 > 470 || abs(y - patch.y) > 470))
            job = async(launch::async, Patch::load, x, y, body);
    }
    double sitePPD() const { return body == Body::Moon ? 512. : 1200.; }
    double siteLon() const { return body == Body::Moon ? -20.11145 : 79.56052222222222; }
    double siteLat() const { return body == Body::Moon ? 9.739097222222224 : 19.061961111111113; }
    // Same wind exposure mask and fade as exploration.py. A dimensionless
    // gameplay parameter for loose sand, not a measured soil property.
    double looseSand(double lon,double lat) const
    {
        if(body!=Body::Mars)return 0;
        auto smooth=[](double t){t=clamp(t,0.,1.);return t*t*(3-2*t);};
        double m=rad*bodyRadius(body);
        double e=(lon-siteLon())*m*cos(rad*siteLat()), n=(lat-siteLat())*m;
        double fade=0;
        if(!relief.empty() && max(abs(e),abs(n))<3060){
            double d=hypot(max({0.,-280-e,e-220}),max(0.,abs(n)-200));
            fade=smooth((d-180)/480)*smooth((3060-max(abs(e),abs(n)))/550);
        }else if(!deltaSurvey.empty()){
            e=(lon-77.45)*m*cos(rad*18.4663);
            n=(lat-18.44)*m;
            fade=smooth((.495-max(abs(e),abs(n))/16384)/.12);
        }
        return fade>0 ? fade*smooth(.38+.44*sin(e/188+n/105)+.31*cos(n/81-e/127)) : 0;
    }
    // Rendering and all obstacle queries share the same physical distribution.
    // Keep the original survey fields (including their station clearances)
    // and add a sparse body-fixed shell beyond their edges.
    template<class Visit> void rocks(double lon,double lat,double range,Visit visit) const
    {
        if((body!=Body::Moon && body!=Body::Mars) || local.empty())return;
        lon=wrap(lon);
        double m=rad*bodyRadius(body);
        bool delta=body==Body::Mars && abs(lon-77.45)<.2 && abs(lat-18.44)<.2;
        double x0=delta?77.45:siteLon(),y0=delta?18.44:siteLat();
        double east=m*cos(y0*rad);
        double x=(lon-x0)*east,y=(lat-y0)*m;
        double limit=delta?7900:3000;
        if(max(abs(x),abs(y))+range*1.01>=limit){
            planet::boulderField(bodyRadius(body),body==Body::Moon?959u:2731u,lon,lat,range,
                [&](double px,double py,double dx,double dy,double r,double angle,double aspect){
                    // Test each candidate, never the observer, at the handoff.
                    if(max(abs(wrap(px-x0))*east,abs(py-y0)*m)<=limit || looseSand(px,py)>.76)return;
                    visit(dx,dy,ground(px,py),r,angle,aspect);
                });
        }
        if(max(abs(x),abs(y))>limit+range)return;
        int reach=int(ceil((range+10)/28));
        int cx=int(floor(x/28)),cy=int(floor(y/28));
        for(int j=cy-reach;j<=cy+reach;j++)for(int i=cx-reach;i<=cx+reach;i++){
            unsigned seed=unsigned(i)*73856093u ^ unsigned(j)*19349663u ^
                          (delta?8753u:body==Body::Moon?959u:2731u);
            auto random=[&](){
                seed+=0x9e3779b9u;
                unsigned h=seed;
                h=(h^(h>>16))*0x7feb352du;
                h=(h^(h>>15))*0x846ca68bu;
                return double(h^(h>>16))/4294967296.;
            };
            if(random()>.44)continue;
            double a=(i+random())*28,b=(j+random())*28;
            for(int k=0;k<5;k++){
                double e=a+16*(random()-.5),n=b+16*(random()-.5);
                double size=random(),r=.12+(k?.55:1.65)*size*size;
                double angle=random()*6.2831853,aspect=.58+.6*random();
                if(max(abs(e),abs(n))>limit || (!delta && abs(e)<495 && abs(n)<430))continue;
                double dx=e-x,dy=n-y;
                if(dx*dx+dy*dy>range*range)continue;
                double px=x0+e/east,py=y0+n/m;
                if(looseSand(px,py)>.76)continue;
                visit(dx,dy,ground(px,py),r,angle,aspect);
            }
        }
    }
    void boulderStep(double lon,double lat,double feet,double &east,double &north) const
    {
        if((body!=Body::Moon && body!=Body::Mars) || local.empty())return;
        planet::slideBoulders(bodyRadius(body),feet,east,north,[&](double range,auto visit){
            rocks(lon,lat,range,visit);
        });
    }
    double rawHeight(double lon, double lat, roads::Sample *road=nullptr,bool *dryBank=nullptr) const
    {
        if(outerWorld(body))return localHeight(lon,lat);
        double u = (lon + 180) / 360, v = (90 - lat) / 180;
        if (local.empty()) return sample((short *)base.data(), 5760, 2880, u, v, true);
        bool planet = body != Body::Earth;
        double h = sample((short *)base.data(), planet ? 14400 : 10800, planet ? 7200 : 5400, u, v, true);
        double s = wrap(360 * u - patch.x / 240.) * 240 / 2048 + .5, t = (43200 * v - patch.sampleY()) / 2048 + .5;
        if (planet)
        {
            // BE240 heights are grid posts, unlike the cell-centered Earth data.
            s += .5 / 2048;
            t += .5 / 2048;
        }
        if (!patch.pixels.empty() && edge(s,t)>0)
            h = lerp(h, planet ? surveyHeight(patch.pixels.data(),2048,s,t)
                               : sample(patch.pixels.data(),2048,2048,s,t), edge(s,t));
        if (planet)
        {
            u = (lon - siteLon()) * sitePPD() / 1536 + .5;
            v = (siteLat() - lat) * sitePPD() / 1536 + .5;
            if(edge(u,v)>0)h=lerp(h,surveyHeight((short *)local.data(),1536,u,v),edge(u,v));
            double metres=rad*bodyRadius(body);
            if(!relief.empty()){
                double x=.5+(lon-siteLon())*metres*cos(rad*siteLat())/6144;
                double y=.5+(siteLat()-lat)*metres/6144;
                if(max(abs(x-.5),abs(y-.5))<.499)
                    h+=surveyHeight((const short*)relief.data(),2048,x,y)/128;
            }
            if(!deltaSurvey.empty()){
                double x=.5+(lon-77.45)*metres*cos(rad*18.4663)/16384;
                double y=.5+(18.44-lat)*metres/16384;
                double t=clamp((.495-max(abs(x-.5),abs(y-.5)))/.12,0.,1.);
                if(t>0)h=lerp(h,surveyHeight((const short*)deltaSurvey.data(),2048,x,y)/8,t*t*(3-2*t));
            }
            return h;
        }
        if (lon<-154 && lat>18 && lat<=30)
            h=HawaiianIslands::elevation(lon,lat,h);
        else {
            u = (lon + 112.5) / 1.25;
            v = (41 - lat) / .95;
            h=lerp(h, sample((short *)local.data(), 12288, 10240, u, v) / 8., edge(u, v));
        }
        if(auto dem=scenery::RegionalDEM::at(lon,lat))h=dem->height(lon,lat,h);
        if(roads::region(lon,lat)){
            auto &a=roads::atlas(lon,lat);
            if(dryBank)*dryBank=a.dryBank(lon,lat);
            auto profile=a.surface(lon,lat,h);
            h=profile.height;
            if(road && !airfield::catalog().at(lon,lat))*road=profile;
        }
        return airfield::catalog().grade(lon,lat,h);
    }
    LakeCell lakeAt(double lon,double lat) const
    {
        int x=int((wrap(lon)+180)*240)%86400,y=clamp(int((90-lat)*240),0,43199);
        int i=(x-patch.x+43200+86400)%86400-43200+1024,j=y-patch.sampleY()+1024;
        return !patch.lakes.empty() && i>=0 && i<2048 && j>=0 && j<2048 ?
            patch.lakes[j*2048+i] : WaterAtlas::get().at(x,y);
    }
    static bool localLake(double lon,double lat){
        return lon>-112.45 && lon<-111.3 && lat>40.09 && lat<40.96;
    }
    static LakeCell reservoir(double lon,double lat){
        return WaterAtlas::get().regional[int((41-lat)*5120/.95)*6144+int((lon+112.5)*6144/1.25)];
    }
    float oceanExposure(double lon,double lat,float east,float north) const {
        double u=wrap(lon+180-patch.x/240.)*240+1023.5,v=(90-lat)*240-patch.sampleY()+1023.5;
        double edge=min({u,v,2047-u,2047-v});
        if(edge<=2 || patch.lakes.empty())return 1;
        int i=int(u),j=int(v);
        auto sampleAt=[&](int x,int y){
            auto &cell=patch.lakes[y*2048+x];
            return sea::exposure(cell.id?0u:unsigned(cell.code),east,north);
        };
        double a=lerp(sampleAt(i,j),sampleAt(i+1,j),u-i);
        double b=lerp(sampleAt(i,j+1),sampleAt(i+1,j+1),u-i);
        double t=clamp((edge-2)/70.,0.,1.);
        return float(lerp(1.,lerp(a,b,v-j),t*t*(3-2*t)));
    }
    float swellGain(double lon,double lat,int id,const sea::Spectrum &waves) const {
        if(id)return sea::gain(waterState(lon,lat,id));
        float state=sea::resolve(float(seaState),0,lon,lat,0,sea::swell.period>0);
        float len=max(1.e-8f,hypot(waves[0].east,waves[0].north));
        return sea::gain(state)*oceanExposure(lon,lat,-waves[0].east/len,-waves[0].north/len);
    }
    float waterState(double lon,double lat,int id) const {
        float fetch=0;
        if(id>0){
            double dx=sea::weather.east/(111195*max(.01,cos(rad*lat))),dy=sea::weather.north/111195.;
            for(float r=40;r<=16000;r*=1.65f){
                double x=wrap(lon+dx*r),y=lat+dy*r;
                int other=localLake(x,y) && id!=67 && id!=788 ? reservoir(x,y).id : lakeAt(x,y).id;
                if(other!=id) break;
                fetch=r;
            }
        }
        return sea::resolve(float(seaState),id,lon,lat,fetch);
    }
    WaterColumn water(double lon,double lat,roads::Sample *road=nullptr) const
    {
        if(body==Body::Earth && (lon< -180 || lon>=180))lon=wrap(lon);
        bool dryBank=false;
        double h=rawHeight(lon,lat,road,&dryBank);
        if(body!=Body::Earth) return {h,h};
        auto &atlas=WaterAtlas::get();
        int x=int((wrap(lon)+180)*240)%86400,y=clamp(int((90-lat)*240),0,43199);
        int coarse=reinterpret_cast<const short*>(atlas.overview.data())[(y/16)*5400+x/16];
        auto cell=lakeAt(lon,lat);
        if(auto dem=scenery::RegionalDEM::at(lon,lat)){
            WaterColumn column{};
            if(dem->water(lon,lat,h,cell.id,column,dryBank)){
                if(road && column.level!=h)road->complete=false;
                return column;
            }
        }
        bool localArea=localLake(lon,lat);
        bool saltAtlas=cell.id==67;
        double depth=12;
        if(localArea){
            auto region=reservoir(lon,lat);
            if(region.id){
                double level=(region.code&65535)/8.;
                if(h<level+1) return {level,min(h,level-2.*(region.code>>16)),true,region.id};
                return {h,h};
            }
            cell={};
            if(lat<40.4 && lon>-111.94 && lon<-111.64 && h<1367.09) cell={9468,788};
            depth=4.5*max(.02,(region.code>>16)/6.);
        }
        // Match saltShore in world.hlsl. The coarse DEM is quantized
        // to metres. Restore its global tolerance away from the survey.
        double u=(lon+112.5)/1.25,v=(41-lat)/.95;
        if(u<.49 && v<.38 && min(u,v)>-.25 && (saltAtlas || (!cell.id && u>=0 && v>=0))){
            // Beyond the last sample, the nearest connected water
            // can expand by at most the distance travelled off survey.
            // Ease in that allowance as survey confidence diminishes.
            double outside=hypot(min(u,0.)*105000,min(v,0.)*105000);
            double confidence=clamp(1.-outside/8000.,0.,1.);
            confidence*=confidence*(3-2*confidence);
            double t=clamp(-min(u,v)/.25,0.,1.);
            double margin=1278.72+4.905*t*t*(3-2*t)-h;
            double shore=saltAtlas?clamp(margin*100.,-500.,500.):-500.;
            if(confidence>0 && u<.47 && v<.37)
                shore=lerp(shore,atlas.saltDistance(u,v)+outside*(1-confidence),confidence);
            if(shore>0 && margin>0)
                return {1278.625,min(h,1278.625-lerp(12.,clamp(shore/24.,.1,5.),confidence)),true,67};
            return {h,h};
        }
        if(cell.id && cell.code>0){
            double level=cell.id==67?1278.625:(cell.code-4000)*.25;
            if(h<level+5) return {level,min(h,level-depth),true,cell.id};
            return {h,h};
        }
        if (coarse<0 && h<0) return {0,h};
        return {h,h};
    }
    double ground(double lon,double lat) const
    {
        auto h=water(lon,lat).level;
        if(body==Body::Moon && !local.empty() && abs(lon-siteLon())<.011 && abs(lat-siteLat())<.006){
            double m=rad*(bodyRadius(body)-3495);
            double x=(lon-siteLon())*m*cos(siteLat()*rad),y=(lat-siteLat())*m;
            // Match the flat station tangent plane, including planetary curvature.
            double deck=-3495+(x*x+y*y)/(2*(bodyRadius(body)-3495));
            if(abs(x+110)<30 && abs(y-95)<24)return deck+.015;
            if(abs(x+240)<33){
                double dy=y-clamp(35+100*round((y-35)/100.),-65.,135.);
                double d=hypot(x+240,dy);
                if(d<32)return lerp(h,deck+.087,clamp((32-d)/1.5,0.,1.));
            }
        }
        return h;
    }
    double surfaceAt(double lon,double lat,double altitude) const{
        double h=ground(lon,lat);
        return body==Body::Earth&&roads::region(lon,lat)?roads::atlas(lon,lat).level(lon,lat,h,altitude):h;
    }
    bool picksRoadDeck(double lon,double lat,double eyeAltitude) const{
        if(body!=Body::Earth || !roads::region(lon,lat))return false;
        auto deck=roads::atlas(lon,lat).flyover(lon,lat,eyeAltitude);
        return deck.height && deck.height>ground(lon,lat);
    }
    // A picked bridge is a surface choice, not an absolute launch altitude.
    // Re-query the local road mesh and fall back to terrain if it is absent.
    double startSurface(double lon,double lat,bool roadDeck) const{
        double level=ground(lon,lat);
        if(roadDeck && body==Body::Earth && roads::region(lon,lat)){
            auto deck=roads::atlas(lon,lat).flyover(lon,lat,1e6);
            if(deck.height && deck.height>level)return deck.height;
        }
        return level;
    }
    // Use analytic road derivatives where no other layer overrides the grade.
    // The returned quality tells simulation clients whether detail is resident.
    Contact contact(double lon, double lat,bool bed=false) const
    {
        if (!isfinite(lon) || !isfinite(lat) || abs(lat) > 90)
            throw invalid_argument("Invalid coordinates");
        lon = wrap(lon);
        if(outerWorld(body)){
            double dy=.25/(bodyRadius(body)*rad),dx=dy/max(.0001,cos(lat*rad));
            double sx=2*(localHeight(lon+dx,lat,bed)-localHeight(lon-dx,lat,bed));
            double sz=2*(localHeight(lon,lat+dy,bed)-localHeight(lon,lat-dy,bed));
            float inv=float(1/sqrt(1+sx*sx+sz*sz));
            return {localHeight(lon,lat,bed),{float(-sx*inv),inv,float(-sz*inv)},1,1,Contact::Regional};
        }
        const double angle = lat * rad;
        double u = (lon + 112.5) / 1.25, v = (41 - lat) / .95;
        double s = wrap(lon + 180 - patch.x / 240.) * 240 / 2048 + .5;
        double t = ((90 - lat) * 240 - patch.sampleY()) / 2048 + .5;
        bool full = body == Body::Earth && edge(u, v) == 1;
        bool detail = !patch.pixels.empty() && edge(s, t) == 1;
        double dx = full ? 1.25 / 12288 : (detail ? 1. / 240 : 1. / 30);
        double dy = full ? .95 / 10240 : dx;
        if (body==Body::Earth && HawaiianIslands::page(lon,lat))
        {
            full=true;
            dx=dy=1./10800;
        }
        if(body==Body::Earth)if(auto dem=scenery::RegionalDEM::at(lon,lat)){
            full=true;
            dx=dy=1./dem->header.ppd;
        }
        if (body != Body::Earth)
        {
            full = !local.empty() && edge((lon - siteLon()) * sitePPD() / 1536 + .5,
                        (siteLat() - lat) * sitePPD() / 1536 + .5) == 1;
            dx = dy = 1. / (full ? sitePPD() : detail ? 240. : local.empty() ? 16. : 40.);
            double m=rad*bodyRadius(body);
            if(!relief.empty() && max(abs(lon-siteLon())*cos(rad*siteLat()),abs(lat-siteLat()))*m<3072)
                dx=dy=3/m;
            if(!deltaSurvey.empty() && max(abs(lon-77.45)*cos(rad*18.4663),abs(lat-18.44))*m<8192)
                dx=dy=8/m;
        }
        double q = sqrt(1 - .00669437999 * sin(angle) * sin(angle));
        double east = rad * 6378137 * cos(angle) / q;
        double north = rad * 6335439.327 / (q * q * q);
        if (body != Body::Earth)
        {
            north = rad * bodyRadius(body);
            east = north * cos(angle);
        }
        if(body==Body::Earth && roads::region(lon,lat)){
            roads::Sample road;
            auto column=water(lon,lat,&road);
            if(road.complete && !column.wet()){
                double sx=road.east*16384/east,sy=road.north*16384/north;
                double inv=1/sqrt(1+sx*sx+sy*sy);
                return {road.height,{float(-inv*sx),float(inv),float(-inv*sy)},
                        east/16384,north/16384,Contact::Regional};
            }
        }
        double slopeX =
            east < .001 ? 0
                        : (ground(wrap(lon + .01 * dx), lat) - ground(wrap(lon - .01 * dx), lat)) / (.02 * dx * east);
        double hi = min(90., lat + .01 * dy), lo = max(-90., lat - .01 * dy);
        double slopeY = (ground(lon, hi) - ground(lon, lo)) / ((hi - lo) * north);
        double inv = 1 / sqrt(1 + slopeX * slopeX + slopeY * slopeY);
        return {ground(lon, lat),
                {float(-inv * slopeX), float(inv), float(-inv * slopeY)},
                east * dx,
                north * dy,
                full ? Contact::Regional : (detail ? Contact::Global : Contact::Fallback)};
    }
};
struct Camera
{
    double clearance = 2, viewZoom = 1;
    bool mounted = false, orbitPitch = false;
    array<XMFLOAT4,3> flightAxes{};
    dyn::Q mount;
    double lon = -111.977, lat = 40.788, alt = 3150, yaw = 1.52, pitch = -.24, speed = 1, hour = 19.5;
    double startHour = 19.5;
    Body planet = Body::Earth;
    int homeIndex = 0;

    void enter(int id, const World &w, double epoch)
    {
        const auto &place = places[id];
        mounted=orbitPitch=false;
        homeIndex = id;
        planet = place.body;
        hour = startHour = epoch;
        lat = place.lat;
        lon = place.lon;
        alt = w.startSurface(lon,lat,place.roadDeck) + place.clearance;
        yaw = place.heading * rad;
        pitch = place.pitch * rad;
        speed = 1;
    }
    bool approaching=false,landingHeld=false;
    float landingTime=0,landingStart=0,startPitch=0;
    void move(double dt, bool vr, const World &w)
    {
        using namespace input;
        auto down = [](Action a) { return value[a] > .5; };
        bool landKey=(GetAsyncKeyState(VK_END)&0x8000)&&!(GetAsyncKeyState(VK_CONTROL)&0x8000)&&!(GetAsyncKeyState(VK_SHIFT)&0x8000);
        if(landKey&&!landingHeld){
            landingStart=float(max(0.,alt-w.ground(lon,lat)-clearance));
            landingTime=0;startPitch=float(pitch);
            approaching=!approaching&&landingStart>0;
        }
        landingHeld=landKey;
        if(down(Reset)||down(Orbit)||down(Rise)||down(Fall)||down(Forward)||down(Backward))approaching=false;
        if(approaching){
            float t=landingProgress(landingTime+=float(dt),landingStart);
            alt=w.ground(lon,lat)+clearance+descentClearance(t,landingStart);
            if(!vr)pitch=landingAngle(t,startPitch);
            if(t>=1)approaching=false;
            return;
        }
        if (down(Reset))
            enter(homeIndex, w, startHour);
        if (planet == Body::Earth)
        {
            if (down(Low) || down(Hills) || down(Airport) || down(Region))
            {
                double previous = hour;
                int home = homeIndex;
                double epoch = startHour;
                enter(0, w, epoch);
                homeIndex = home;
                hour = previous;
                if (down(Low))
                {
                    alt = 1300;
                    pitch = 0;
                }
                if (down(Hills))
                {
                    lon = -111.79;
                    alt = 4200;
                }
                if (down(Airport))
                {
                    alt = 2450;
                    pitch = -1.4;
                }
                if (down(Region))
                {
                    lat = 40.61;
                    lon = -112.1;
                    alt = 165000;
                    pitch = -1.57079;
                    yaw = 0;
                }
            }
        }
        if (down(Orbit)&&(!w.native||(w.native->surface)))
        {
            alt = bodyRadius(planet) * 2.35;
            pitch = -1.5707963;
        }
        if (!vr)
        {
            yaw += dt * (value[YawRight] - value[YawLeft]);
            pitch = clamp(pitch + dt * (value[PitchUp] - value[PitchDown]), -1.57079, 1.57079);
        }
        auto rate = [&](Action a) {
            return (bindings[a][0].starts_with("wheel") || bindings[a][1].starts_with("wheel")) && wheel != 0 ? 1.
                                                                                                              : dt * 4;
        };
        speed = clamp(speed * pow(1.4, value[Faster] * rate(Faster) - value[Slower] * rate(Slower)), .01, 100.);
        hour += dt * (value[HourUp] - value[HourDown] + 24 * (value[DayUp] - value[DayDown]));
        double height = planet == Body::Earth ? alt - 1200 : alt - w.ground(lon, lat);
        double distance = dt * speed * max(18., height * .35) * (down(Boost) ? 8 : 1);
        double f = (value[Forward] - value[Backward]) * distance, r = (value[Right] - value[Left]) * distance;
        double a = vr ? 0 : pitch;
        alt = clamp(alt + distance * (value[Rise] - value[Fall]) + f * sin(a), planet == Body::Earth ? 0. : -15000.,
                    90000000.);
        translate(f * cos(a) * sin(yaw) + r * cos(yaw), f * cos(a) * cos(yaw) - r * sin(yaw));
    }
    // Advance on a great circle and parallel-transport the camera heading.
    // This avoids division by cos(latitude) and keeps the view continuous across poles.
    void translate(double east, double north)
    {
        double distance = hypot(east, north);
        if (distance < 1e-12)
            return;
        double arc = distance / (bodyRadius(planet) + alt), b = lat * rad;
        double x = east / distance, z = north / distance;
        double a = sin(arc) * x;
        double b0 = cos(arc) * cos(b) - sin(arc) * z * sin(b);
        double b1 = cos(arc) * sin(b) + sin(arc) * z * cos(b);
        double dl = atan2(a, b0);
        double de = cos(arc) * x, dr = -sin(arc) * cos(b) - cos(arc) * z * sin(b);
        double dz = -sin(arc) * sin(b) + cos(arc) * z * cos(b);
        double next = atan2(b1, hypot(a, b0));
        double bearing = atan2(de * cos(dl) - dr * sin(dl), dz * cos(next) - (dr * cos(dl) + de * sin(dl)) * sin(next));
        yaw = remainder(yaw + bearing - atan2(x, z), 360 * rad);
        lat = next / rad;
        lon = wrap(lon + dl / rad);
    }
    Frame frame(World &w, float aspect, float time, bool vr = false, bool enforceClearance = true, bool backdropOnly = false)
    {
        auto column=w.water(lon,lat);
        if(planet==Body::Earth&&roads::region(lon,lat)&&!column.wet())
            column.level=column.bed=roads::atlas(lon,lat).level(lon,lat,column.level,alt);
        double ground=column.level;
        if (enforceClearance)
            alt=max(alt,(mounted ? column.bed : ground)+clearance);
        float p = vr && !orbitPitch ? 0 : float(pitch), y = float(yaw);
        auto date = Astronomy_AddDays(Astronomy_MakeTime(2026, 6, 21, 0, 0, 0), hour / 24 + time / 86400.);
        auto &tile = w.patch;
        Frame f = {{cos(y), 0, -sin(y), 0},
                   {-sin(y) * sin(p), cos(p), -cos(y) * sin(p), 0},
                   {sin(y) * cos(p), sin(p), cos(y) * cos(p), 0},
                   {-aspect * .62f, aspect * .62f, -.62f, .62f},
                   {float(lon), float(lat), float(alt), float(alt - ground)},
                   {},
                   {tile.x / 240.f - 180, 90 - tile.sampleY() / 240.f, 1.f + int(planet), 0}};
        if (!vr)
        {
            f.frustum.x /= float(viewZoom);
            f.frustum.y /= float(viewZoom);
            f.frustum.z /= float(viewZoom);
            f.frustum.w /= float(viewZoom);
            f.opticalZoom=float(viewZoom);
        }
        if (mounted)
        {
            auto axis = [&](dyn::V a) {
                auto v = mount.rotate(a);
                return XMFLOAT4(float(v.x), float(v.z), float(v.y), 0);
            };
            f.right = axis(dyn::Y * (-1));
            f.up = axis(dyn::Z);
            f.forward = axis(dyn::X);
        }
        if(flightAxes[0].x || flightAxes[0].y || flightAxes[0].z){
            f.right=flightAxes[0];f.up=flightAxes[1];f.forward=flightAxes[2];
        }
        // Split the observer coordinate at a binary grid line. The integer
        // portion stays exact in FP32 everywhere on Earth.
        if (alt < 90000 && !outerWorld(planet))
        {
            auto split = [](double angle, float &anchor) {
                double cell = angle * 16384;
                anchor = float(floor(cell) / 16384);
                return UINT((cell - floor(cell)) * 65536);
            };
            f.cellFraction = split(lon, f.geo.x) | (split(lat, f.geo.y) << 16);
        }
        f.aerialOrigin = {float((lon + 111.999) / .116), float((40.811 - lat) / .060)};
        if (planet != Body::Earth)
            f.aerialOrigin = w.local.empty() ? XMFLOAT2{} : XMFLOAT2{float(w.siteLon()), float(w.siteLat())};
        if((planet==Body::Moon || planet==Body::Mars) && !w.local.empty()){
            // The local and delta survey origins are not exactly representable
            // in FP32. Pass their low parts separately for sub-metre anchors.
            f.siteSphere={float(f.aerialOrigin.x-w.siteLon()),float(f.aerialOrigin.y-w.siteLat()),
                          float(double(77.45f)-77.45),float(double(18.44f)-18.44)};
        }
        if(w.native){
            auto &a=*w.native;
            f.patch.z=2;
            if(a.surface){
                // In Shared orbital transit the previous tangent chart can
                // be on the far side of the planet. Use the observer basis.
                backdropOnly=backdropOnly || (planet::earth::shared && alt>=90000);
                if(planet==Body::Titan && alt>=3000){
                    auto [dx,dz]=w.siteXY(lon,lat);
                    backdropOnly|=alt>=30000||max(abs(dx),abs(dz))>16000;
                }
                f.backdropOnly=backdropOnly;
                auto [x,z]=backdropOnly?pair<float,float>{0.f,0.f}:w.siteXY(lon,lat);
                a.east=x;a.north=z;
                a.lift=float(alt)-(backdropOnly?float(ground):a.ground(a.east,a.north))-1.7f;
                f=a.compose(f,hour,time);
                f.solar[14]={x,float(alt)-a.datum,z,time};
            }else{
                // WorldEditor orbit preview uses its standard pan/zoom controls.
                a.longitude=float(lon*rad);a.latitude=float(lat*rad);
                a.distance=float(clamp(1+alt/bodyRadius(planet),1.035,50.));
                f.geo.z=1e9f;
                f=a.compose(f,hour,time);
            }
            return f;
        }
        solar::System(date).fill(f,planet,lon,lat,alt);
        return f;
    }
};
