#include "src/planetary/venus.h"
#include "src/planetary/earth.h"
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include "src/planetary/earth_tiles.h"
#include <iostream>
#include "src/planetary/regions.h"
#include "src/world/titan_hydro.h"

using namespace planet;
static void check(bool ok,const char* what){
    if(!ok)throw std::runtime_error(what);
}
int main() try {
    {
        roaming::TitanHydro hydro;
        hydro.load("missing-test-directory/TitanHydro.bin");
        check(hydro.distance(116,74.9)==hydro.outside,"absent Titan overlay");
        constexpr int n=roaming::TitanHydro::side;
        std::vector<short> data(8+n*n);
        auto raw=reinterpret_cast<char*>(data.data());
        size_t bytes=data.size()*sizeof(short);
        auto rejected=[&](size_t length){
            try{hydro.decode(raw,length);}catch(const std::runtime_error&){return true;}
            return false;
        };
        check(rejected(bytes),"invalid Titan hydrographic header");
        memcpy(raw,"THYDRO01",8);
        unsigned header[]={n,128};
        memcpy(raw+8,header,sizeof header);
        check(rejected(bytes-1),"truncated Titan hydrographic field");
        data[8+n/2*n+n/2]=-300;
        hydro.samples=hydro.decode(raw,bytes);
        check(hydro.coverage({116,74.9,2574730})==0x1ffffff &&
              hydro.coverage({-110,77,2574730})==0,"Titan hydrographic page mask");
        check(hydro.distance(116,74.9)==-300 && hydro.distance(-244,74.9)==-300 &&
              hydro.distance(476,74.9)==-300,"Titan east longitude and wrapping");
        check(hydro.distance(-110,77)==hydro.outside,"independent northern shore");
        check(hydro.relief(0,73.5,200,0,0,0,0)==0 &&
              hydro.relief(400,73.5,200,0,0,0,0)>300 &&
              hydro.relief(-250,73.5,200,0,0,0,0)<0,"Titan canyon profile");
        check(hydro.relief(21000,74.5,-50,0,0,0,0)>0 &&
              hydro.relief(24000,74.5,-50,0,0,0,0)==-50,"Titan dry collar and fallback");
    }
    {
        check(earth::shared && earth::forced<0,"Shared default, launcher selection available");
        check(!earth::balancedStereoClouds && !earth::prewarm,"Earth VR experiment defaults");
        char app[]="app", preset[]="--earth-vr-clouds", balanced[]="balanced", warm[]="--earth-prewarm";
        char flight[]="--earth-flight", invalid[]="unknown", full[]="full";
        char *args[]={app,preset,balanced,flight,warm,nullptr};
        int argc=5;
        earth::arguments(argc,args);
        check(argc==2 && args[1]==flight && !args[2] && earth::prewarm &&
              earth::balancedStereoClouds && earth::shared && earth::forced<0,"Earth options preserve renderer and mode");
        char renderer[]="--earth-renderer", classic[]="classic", shared[]="shared";
        for(auto value:{classic,shared}){
            char *options[]={app,renderer,value,flight,nullptr};
            argc=4;
            earth::arguments(argc,options);
            check(earth::shared==(value==shared) && earth::forced==int(value==shared) &&
                  argc==2 && options[1]==flight && !options[2],"explicit Earth renderer override");
        }
        for(int size:{2,3}){
            char *bad[]={app,preset,invalid,nullptr};
            bool rejected=false;
            try{earth::arguments(size,bad);}catch(const std::invalid_argument&){rejected=true;}
            check(rejected,"reject missing and unknown cloud settings");
        }
        char *restore[]={app,preset,full,nullptr};
        argc=3;
        earth::arguments(argc,restore);
        check(!earth::balancedStereoClouds && argc==1,"restore full stereo quality");
        earth::prewarm=false;
        earth::TileCatalog catalog("missing-test-directory");
        catalog.layers.push_back({32,22,1,-112.,41.,1.,1.,false,{}});
        catalog.layers.push_back({32,22,2,-112.,41.,1.,1.,false,{}});
        auto select=[&](double alt,double memory){return catalog.select(-111.5,40.5,alt,memory,3);};
        auto low=select(1000,4096),high=select(1000,24000);
        check(low.size()==1 && low[0].layer==1 && low[0].width==4,"page priority and low tier");
        check(high.size()==1 && high[0].width==12 && high[0].height==12,"high tier page capacity");
        check(catalog.select(-111.45,40.5,1000,24000,3,high)==high,"small motion retains window");
        check(catalog.select(-111.3,40.5,1000,24000,3,high)!=high,"approaching boundary moves window");
        earth::Selection layers{{1,4,6,4,3},{0,3,4,2,2}};
        check(earth::previousSlice(layers,1,5,7)==5,"retained slice stride");
        check(earth::previousSlice(layers,0,4,5)==15,"layer slice offset");
        check(earth::previousSlice(layers,1,8,6)==-1 && earth::previousSlice(layers,2,5,7)==-1,"new optical page");
        check(select(400000,24000).empty(),"orbital tile demotion");
        check(catalog.select(30,20,1000,24000,3).empty(),"outside region");
        check(catalog.select(-111.5,40.5,1000,24000,0).empty(),"detail disabled");
        earth::TileCatalog pyramid("missing-test-directory");
        pyramid.layers.push_back({30,19,12,5.75,47.95,5.,2.25,false,{},true});
        pyramid.layers.push_back({17,29,13,7.45,47.60,1.51,1.71,false,{},true});
        pyramid.layers.push_back({16,24,15,8.415,47.54,.355,.36,false,{},true});
        pyramid.layers.push_back({15,19,17,8.511,47.502,.081,.069,false,{},true});
        for(auto [memory,cap]:{std::pair{4096,16},std::pair{6000,36},std::pair{8000,64},std::pair{24000,144}}){
            auto windows=pyramid.select(8.557,47.451,100,memory,3);
            check(windows.size()==4,"all imagery tiers at the terminal");
            check(windows==pyramid.select(368.557,47.451,100,memory,3),"wrapped optical longitude");
            int total=0,layer=0;
            for(auto &w:windows){
                auto &a=pyramid.layers[w.layer];
                double u=(8.557-a.west)*a.columns/a.spanX,v=(a.north-47.451)*a.rows/a.spanY;
                check(w.layer==layer++ && w.width>=2 && w.height>=2 &&
                      u>=w.x && u<w.x+w.width && v>=w.y && v<w.y+w.height,"nested imagery order and coverage");
                total+=w.width*w.height;
            }
            check(total<=cap,"nested optical budget");
        }
        auto cruise=pyramid.select(8.557,47.451,8000,4096,3);
        check(cruise.size()==2 && cruise[0].layer==0 && cruise[1].layer==1,"demote fine optical tiers at altitude");
        for(int budget:{4096,24000}){
            auto climb=[&](double metres){return pyramid.select(8.60283268,47.53758975,metres,budget,3);};
            auto below=climb(32001*.3048);
            check(below.size()==2 && below==climb(33000*.3048),"continuous Zurich cruise imagery");
            check(climb(30000).size()==1 && climb(60000).empty(),"release optical levels by resolution");
        }
        check(select(10001,24000).empty(),"legacy optical residency cap");
        check(earth::mip(3,3000,24000)==0,"high memory close view");
        check(earth::mip(3,3000,4096)==1,"low memory cap");
        check(earth::mip(3,400000,24000)==5,"orbital overview");
        check(earth::mip(0,500,24000)==3,"quality cap");
        check(earth::mip(3,0,3071)==2 && earth::mip(3,0,3072)==1 &&
              earth::mip(3,0,5499)==1 && earth::mip(3,0,5500)==0,"local budget boundaries");
        check(earth::overviewMip(3072)==2 && earth::overviewMip(3073)==1 &&
              earth::overviewMip(4096)==1 && earth::overviewMip(4097)==0,"overview budget boundaries");
        auto admission=[](bool home,bool outer,int image,int gpu,int host){
            check(earth::canStageDestination(home,outer,image,gpu,host),"stage at threshold");
            check(!earth::canStageDestination(home,outer,image,gpu-1,host),"GPU reserve");
            check(!earth::canStageDestination(home,outer,image,gpu,host-1),"host reserve");
        };
        admission(true,false,0,3072,4096);
        admission(true,false,1,3072,4096);
        for(int i=2;i<=3;++i)admission(true,false,i,4096,4096);
        admission(false,false,0,2048,2048);
        admission(false,true,3,1024,1024);
        earth::Motion m;
        m.observe(179.99,10,500,.02);
        m.observe(-179.99,10,495,.02);
        check(m.vx>0 && m.aheadX(3)>-179.99 && m.vz<0,"forecast across date line");
        m.observe(10,20,1000,.1);
        check(m.vx==0 && m.vz==0,"teleport resets prediction");
        earth::Motion descent;
        descent.observe(0,0,400000,.01,24000);
        descent.observe(0,0,388000,.01,24000);
        check(descent.planningHeight(1)>=180000,"one drop stays orbital");
        for(int i=2;i<=5;++i)descent.observe(0,0,400000-i*12000,.01,24000);
        check(descent.planningHeight(1)<4200,"accelerated arrival preloads fine levels");
        check(!earth::surveyVisible(descent.alt,1),"predicted ground does not expose early DEM");
        check(!earth::surveyVisible(250000,1) && earth::surveyVisible(249999,1) &&
              earth::surveyVisible(400000,2),"survey release uses actual altitude and zoom");
        descent.observe(0,0,339000,.1,24000);
        check(descent.planningHeight(1)<4200,"slow frame does not undo preload");
        descent.observe(0,0,345000,.01,24000);
        check(descent.planningHeight(1)>=170000,"reversal releases descent forecast");
        descent.observe(60,25,400000,.01,24000);
        check(descent.planningHeight(1)==400000 && descent.planningHeight(40)==10000,"reset and optical zoom");
    }
    {
        unsigned char chip[]={1,2,3,4};
        RegionCache cache;
        std::vector<std::int16_t> atlas(16384);
        std::vector<Region> layers;
        for(double lon:{179.,20.,40.,60.})layers.push_back({lon,1,2,2,2,2,1,chip});
        int start=appendRegions(atlas,layers,cache);
        check(atlas[start*16384+90*360]!=0,"wrapped coverage");
        int uploads=0;
        auto upload=[&](int row,auto data){
            std::copy(data.begin(),data.end(),atlas.begin()+row*16384);
            ++uploads;
        };
        for(double lon:{-179.5,180.,21.,41.,61.})cache.stream(lon,0,6051800,upload);
        check(uploads==8 && !cache.directory[cache.items[0].address],"region reuse and eviction");
        bool rejected=false;
        try{regions(chip);}catch(const std::invalid_argument&){rejected=true;}
        check(rejected,"invalid regional package");
        short tile[16]={};tile[11]=120;tile[10]=40;
        check(regionalHeight(tile,4,1,0,1,.5f,0,0,0,1,.1f,.1f)==80,"local elevation interpolation");
    }
    // Deliberately asymmetric so a flip, a transposition or a half-pixel
    // error cannot pass a round-trip test by cancelling itself.
    std::int16_t raw[]={1,2,3,4,11,12,13,14};
    auto data=std::span(reinterpret_cast<const unsigned char*>(raw),sizeof raw);
    GlobalGrid global(data,4,-180,1,-1);
    check(global.sample(-135,45).height()==0 && global.sample(135,-45).height()==13,"centers");
    check(global.sample(-180,90).height()==1.5 && global.sample(180,90).height()==1.5,"seam");
    check(global.sample(0,0).height()==6.5,"bilinear");
    check(!global.sample(0,91).valid,"latitude bounds");
    GlobalGrid mercury(data,4,0,.5,-300), titan(data,4,-180,1,360);
    check(mercury.sample(-45,45).height()==-298 && titan.sample(-135,45).height()==361,"provider units");
    raw[0]=-32768;
    check(!global.sample(-135,45).valid && global.sample(-90,45).height()==1,"void weights");
    for(double lat:{0.,64.98,89.999,-89.999}){
        Chart chart{179.999,lat,venus::radius};
        auto ll=chart.ll(512,-710);
        auto [x,z]=chart.xy(ll.first,ll.second);
        check(std::abs(x-512)<.001 && std::abs(z+710)<.001,"chart precision");
    }
    Chart chart{0,0,venus::radius};
    StreamPolicy policy{320};
    using Decision=StreamPolicy::Decision;
    check(policy.assess(540,25,false)==Decision::Publish &&
          policy.assess(600,740,false)==Decision::Discard &&
          policy.assess(900,570,false)==Decision::Rebuild &&
          policy.assess(900,570,true)==Decision::Publish &&
          policy.assess(17000,900,true)==Decision::Rebuild,"stale page policy");
    auto shifted=chart;shifted.shiftX=8;shifted.shiftZ=-8;
    auto field=[](double lon,double lat){return float(lon+lat*17);};
    std::vector<float> old(64),fresh(64),slid(64);
    fillGrid(8,8,chart,nullptr,{},old,field);
    fillGrid(8,8,shifted,nullptr,{},fresh,field);
    int built=0;
    fillGrid(8,8,shifted,&chart,old,slid,[&](double x,double y){++built;return field(x,y);});
    check(fresh==slid && built==15,"strip reuse");
    // Overlay coordinates must move with the page. Reapplying the overlay
    // to reused values or using page-relative offsets would change heights.
    auto layered=[&](Chart c, const Chart* prior, std::vector<float>& dst){
        fillGridIndexed(8,8,c,prior,old,dst,[&](double lon,double lat,int x,int z){
            return field(lon,lat)+float((x+c.shiftX)*3-(z+c.shiftZ));
        });
    };
    layered(chart,nullptr,old);
    layered(shifted,nullptr,fresh);
    layered(shifted,&chart,slid);
    check(fresh==slid,"regional strip reuse");
    check(triangle(.75f,.75f,[](float x,float z){return x*z;})==.5f,"contact diagonal");
    std::vector<unsigned char> bytes(venus::indexBytes+venus::tileBytes);
    bytes[0]=1;
    std::int16_t end=-200;
    std::memcpy(bytes.data()+venus::indexBytes+254,&end,2);
    venus::Stereo stereo(bytes);
    Sample sample{};sample.valid=true;
    stereo.apply((venus::west+128*1200)/(venus::radius*radians),
                 (venus::north-600)/(venus::radius*radians),sample);
    check(sample.hasResidualTile && std::abs(sample.residual+100)<.001,"sparse boundary");
    bool rejected=false;
    try{venus::Stereo bad({bytes.data(),bytes.size()-1});}catch(const std::invalid_argument&){rejected=true;}
    check(rejected,"truncated payload");
    std::cout<<"Planetary coordinate, sampler, page, contact and stereo tests passed\n";
    return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
