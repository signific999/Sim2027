#pragma once
// TXY1 is the rotated KSLC grid. TXY2 stores its own north-up local frame.
namespace airfield {
struct GroundMap {
    static constexpr int scale=8;
    int width=4096,height=4608;
    double lon=-111.9769321333,lat=40.8074527167;
    float east=84405,north=111070,datum=1288,units=2000;
    bool rotated=true;
    static constexpr double lon0=-111.9769321333,lat0=40.8074527167;
    // Row-local exclusive end and full RG8 sample. Contact only needs four
    // samples, so keep cold airports compressed and expand on atlas upload.
    struct Run {uint16_t end,value;};
    vector<Run> mask;
    vector<unsigned> rows;
    uint16_t sample(int x,int y) const{
        auto it=upper_bound(mask.begin()+rows[y],mask.begin()+rows[y+1],x,
                            [](int key,Run r){return key<r.end;});
        return it->value;
    }
    void expand(uint16_t *dst,int pitch) const{
        for(int y=0;y<height;y++){
            int x=0;
            for(unsigned i=rows[y];i<rows[y+1];++i){
                fill(dst+x,dst+mask[i].end,mask[i].value);
                x=mask[i].end;
            }
            dst+=pitch;
        }
    }
    vector<short> heights;
    vector<XMFLOAT4> lines;
    pair<double,double> xy(double lng,double latitude) const{
        if(!rotated)return {(lng-lon)*east,(lat-latitude)*north};
        double e=(lng-lon0)*84405,n=(lat0-latitude)*111070;
        return {2200+.996123*e-.08782*n,328+.08782*e+.996123*n};
    }
    pair<double,double> position(double x,double y) const{
        if(!rotated)return {lon+x/east,lat-y/north};
        x-=2200;y-=328;
        double det=.996123*.996123+.08782*.08782;
        return {lon0+(.996123*x+.08782*y)/(84405*det),lat0+(.08782*x-.996123*y)/(111070*det)};
    }
    bool contains(double x,double y) const{return x>=8 && y>=8 && x<width-8 && y<height-8;}
    void load(const filesystem::path &dir){
        auto bytes=readFile((dir/"Ground.bin").string());
        size_t at=0;
        auto take=[&](void *dst,size_t size){
            if(size>bytes.size()-at)throw runtime_error("Truncated taxiway data");
            memcpy(dst,bytes.data()+at,size);at+=size;
        };
        uint32_t tag,size;
        take(&tag,4);take(&size,4);
        if(tag==0x32595854){
            take(&width,4);take(&height,4);take(&lon,8);take(&lat,8);
            take(&east,4);take(&north,4);take(&datum,4);
            units=200;rotated=false;
            if(width<=0 || height<=0 || width>8192 || height>8192 || width%32 || height%32 ||
               !(abs(lon)<=180 && abs(lat)<=90 && east>0 && north>0 && isfinite(datum)))
                throw runtime_error("Invalid airport projection");
        }else if(tag!=0x31595854)throw runtime_error("Unknown airport format");
        int tiles=(width/32)*(height/32);
        if(size<tiles*16 || size>16777216 || size%16)
            throw runtime_error("Invalid taxiway header");
        lines.resize((size+16383)/16384*1024);
        take(lines.data(),size);
        for(int j=0;j<tiles;j++){
            auto h=lines[j];
            if(!(h.x>=tiles && h.y>=0 && h.y<=1024 && h.x+h.y<=size/16))
                throw runtime_error("Invalid taxiway tile");
        }
        heights.resize(2*(width/scale)*(height/scale));
        take(heights.data(),heights.size()*2);
        rows.reserve(height+1);
        rows.push_back(0);
        mask.reserve((bytes.size()-at)/4+height);
        int offset=0;
        while(at<bytes.size()){
            uint16_t count,value;
            take(&count,2);take(&value,2);
            if(!count || offset+count>width*height)throw runtime_error("Invalid taxiway mask");
            while(count){
                int x=offset%width,n=min(int(count),width-x);
                mask.push_back({uint16_t(x+n),value});
                if(x+n==width)rows.push_back(unsigned(mask.size()));
                count-=n;
                offset+=n;
            }
        }
        if(offset!=width*height)throw runtime_error("Incomplete taxiway coverage");
    }
    template<class F> static double interpolate(double x,double y,int stride,F fetch){
        int ix=int(x),iy=int(y),i=iy*stride+ix;
        return lerp(lerp(fetch(i),fetch(i+1),x-ix),lerp(fetch(i+stride),fetch(i+stride+1),x-ix),y-iy);
    }
    bool paved(double lon,double lat,double *inset=nullptr) const{
        auto [x,y]=xy(lon,lat);
        if(mask.empty() || !contains(x,y))return false;
        double edge=interpolate(x-.5,y-.5,width,[&](int i){return double(sample(i%width,i/width)&255);});
        if(edge<128)return false;
        if(inset)*inset=(edge-128)/16.;
        return true;
    }
    double grade(double lon,double lat,double base) const{
        auto [x,y]=xy(lon,lat);
        if(mask.empty() || !contains(x,y))return base;
        auto field=[&](int channel){
            return interpolate(x/scale-.5,y/scale-.5,width/scale,[&](int i){return double(heights[i*2+channel]);});
        };
        double weight=field(1)/32767.;
        return weight>0?lerp(base,datum+field(0)/units,weight):base;
    }
};
}
