#pragma once

// RIV1 is an optional near-field refinement of a DEM1 survey. The three
// north-first R16 planes are level, signed shore distance and depth/bank mask.
namespace scenery {
struct RiverPatch {
    static constexpr int side=2048, area=side*side, rows=side+side/2+1;
    static constexpr int flowSide=side/4,flowRows=flowSide/4+1;
    struct Header {
        char magic[4];
        int width,height,flow;
        double west,north,eastPPD,northPPD;
    } header{};
    planet::MappedAsset map;
    const short *data;
    explicit RiverPatch(const string &file):map(file){
        static_assert(sizeof(Header)==48);
        if(map.size()<sizeof(Header))throw runtime_error("short river header");
        memcpy(&header,map.data(),sizeof(Header));
        auto &s=header;
        if(memcmp(s.magic,"RIV1",4)||s.width!=side||s.height!=side||(s.flow!=0 && s.flow!=1)||
           map.size()!=sizeof(Header)+6*area+s.flow*4*flowSide*flowSide||
           !(abs(s.west)<=180 && abs(s.north)<=90 && s.eastPPD>=4000 && s.eastPPD<=250000 &&
             s.northPPD>=4000 && s.northPPD<=250000 && s.north-(side-1)/s.northPPD>=-90))
            throw runtime_error("invalid river grid");
        data=reinterpret_cast<const short*>(map.data()+sizeof(Header));
        for(int k=0;k<area;++k)
            if(data[k]<0 || abs(int(data[k+area]))>32000 ||
               data[k+2*area]<-100 || data[k+2*area]>1200)
                throw runtime_error("invalid river sample");
        if(s.flow)for(int k=0;k<2*flowSide*flowSide;++k)
            if(abs(int(data[3*area+k]))>1000)throw runtime_error("invalid river drift");
    }
    pair<double,double> grid(double lon,double lat) const{
        return {wrap(lon-header.west)*header.eastPPD,(header.north-lat)*header.northPPD};
    }
    static const RiverPatch* at(double lon,double lat,double pad=0){
        static const auto patches=[]{
            vector<unique_ptr<RiverPatch>> result;
            vector<string> files;
            const filesystem::path root="data/surveys";
            if(filesystem::is_directory(root))for(auto &e:filesystem::directory_iterator(root))
                if(e.path().extension()==".riv")files.push_back(e.path().string());
            sort(files.begin(),files.end());
            for(auto &file:files){
                if(result.size()>=32)break;
                try{result.push_back(make_unique<RiverPatch>(file));}
                catch(const runtime_error &e){cerr<<"Skipping "<<file<<": "<<e.what()<<endl;}
            }
            return result;
        }();
        const RiverPatch* best=nullptr;
        double margin=-pad;
        for(auto &r:patches){
            auto [x,y]=r->grid(lon,lat);
            double d=min(min(x,side-1-x)/r->header.eastPPD,min(y,side-1-y)/r->header.northPPD);
            if(d>margin){best=r.get();margin=d;}
        }
        return best;
    }
    // Mirror riverSample in regional_dem.hlsli. Never average a missing
    // level into a bank. Fade the last 64 m of the 2 m grid to its parent.
    bool refine(double lon,double lat,double h,int id,WaterColumn &column) const{
        auto [x,y]=grid(lon,lat);
        double edge=min(min(x,y),min(side-1-x,side-1-y));
        if(edge<=0)return false;
        int k=int(y)*side+int(x);
        auto p=data+k;
        if(!p[0]||!p[1]||!p[side]||!p[side+1])return false;
        auto smooth=[](double t){t=clamp(t,0.,1.);return t*t*(3-2*t);};
        double weight=smooth(edge/32.);
        double u=x-int(x),v=y-int(y);
        double level=0,distance=0,wetDistance=0,wetDepth=0,dryWeight=0,dryMask=0;
        // Plane 3 has different units on either side. Preserve the dry
        // grading mask separately and extend the wet depth slope to zero
        // at the interpolated shoreline, even in mixed 2x2 footprints.
        auto add=[&](int offset,double w){
            auto q=p+offset;
            level+=w*q[0]/16.;
            double d=w*q[area]*.1;
            distance+=d;
            if(q[area]>0){
                wetDistance+=d;
                wetDepth+=w*q[2*area]*.01;
            }else{
                dryWeight+=w;
                dryMask-=w*q[2*area]*.01;
            }
        };
        add(0,(1-u)*(1-v));add(1,u*(1-v));add(side,(1-u)*v);add(side+1,u*v);
        bool wet=distance>0;
        double surface=level,depth=0;
        if(wet)depth=max(.02,wetDepth*distance/max(.0001,wetDistance));
        else{
            double bank=clamp(dryMask/max(.0001,dryWeight),0.,1.)*smooth((distance+16.)/12.);
            surface=lerp(h,level-distance*.27,bank);
        }
        double z=lerp(column.level,surface,weight);
        double bed=lerp(column.level-column.bed,depth,weight);
        if(weight<.5)wet=column.wet();
        column=wet?WaterColumn{z,z-max(.02,bed),true,id?id:1427689}:WaterColumn{z,z};
        return true;
    }
    // Place level and shore side by side below the overview. Fold the
    // third plane with one extra row for hardware filtering at its join.
    void pack(short *out) const{
        for(int y=0;y<side;++y){
            copy_n(data+y*side,side,out+2*y*side);
            copy_n(data+area+y*side,side,out+(2*y+1)*side);
        }
        for(int y=0;y<=side/2;++y)for(int half=0;half<2;++half)
            copy_n(data+2*area+min(side-1,y+half*side/2)*side,side,
                   out+2*area+(2*y+half)*side);
        // Each of the two 512-square flow planes folds into four strips.
        if(header.flow)for(int strip=0;strip<8;++strip)for(int y=0;y<flowRows;++y){
            int row=(strip/4)*flowSide+min(flowSide-1,(strip%4)*(flowRows-1)+y);
            copy_n(data+3*area+row*flowSide,flowSide,out+(rows+y)*2*side+strip*flowSide);
        }
    }
};
}
