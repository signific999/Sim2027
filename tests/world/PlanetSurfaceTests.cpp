#include "src/planetary/venus.h"
#include <iostream>
#include "src/planetary/regions.h"

using namespace planet;
static void check(bool ok,const char* what){
    if(!ok)throw std::runtime_error(what);
}
int main() try {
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
