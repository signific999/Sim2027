#pragma once
// Sparse 4x4 pages of the near terrain lattice. Each directory offset
// addresses a float4 header, four grade rows and pairs of segment records.
namespace roads {
enum class Region {Utah,Maui,Oahu,BigIsland,Kauai,MolokaiLanai};
struct Layout {
    int width,height;
    double west,south,eastScale,northScale;
    const char *folder;
    bool contains(double x,double y,double margin=0) const{
        return x>=west-margin&&x<west+width/4096.+margin&&y>=south-margin&&y<south+height/4096.+margin;
    }
};
inline constexpr Layout layouts[]={
    {2816,2816,-112.03125,40.1875,84900,111060,"data/"},
    {3328,3328,-156.75,20.4375,104100,110800,"data/hawaii/"},
    {3328,3328,-158.375,21.125,103700,110800,"data/hawaii/oahu/"},
    {4608,2304,-156.0625,19.5,104850,110800,"data/hawaii/big/"},
    {2560,2560,-159.875,21.75,103200,110800,"data/hawaii/kauai/"},
    {2560,2560,-157.34375,20.625,104100,110800,"data/hawaii/molokai-lanai/"}
};
inline const Layout& layout(Region id){return layouts[size_t(id)];}
inline bool available(Region id){
    static const auto installed=[]{
        array<bool,size(layouts)> result{};
        if(filesystem::exists("data/hawaii/index.bin"))
            for(size_t i=1;i<result.size();++i)
                result[i]=filesystem::exists(string(layouts[i].folder)+"roads.bin");
        return result;
    }();
    return installed[size_t(id)];
}
inline Region islandAt(double lon,double lat,bool preload=false,Region current=Region::Utah){
    if(lon> -154||lon< -161||lat<19||lat>23)return Region::Utah;
    // Split the overlapping preload margins offshore, east of Halawa and west of Maui.
    constexpr auto pair=Region::MolokaiLanai;
    double divide=lat>21.055?-156.72:-156.79;
    if(preload)divide+=current==pair?.008:current==Region::Maui?-.008:0.;
    if(lon<divide && layout(pair).contains(lon,lat,preload?.08:0.) && available(pair))
        return pair;
    for(auto id:{Region::Maui,Region::Oahu,Region::BigIsland,Region::Kauai}){
        bool narrow=id==Region::BigIsland||(id==Region::Maui&&lat<layout(id).south);
        double margin=narrow?(current==id?.20:.15):(current==id?.35:.25);
        if(layout(id).contains(lon,lat,preload?margin:0)&&available(id))return id;
    }
    return Region::Utah;
}
// Tensor-product uniform cubic B-spline. The 4x4 support crosses page
// boundaries, so longitudinal and transverse slopes remain C1 at every knot.
struct Basis {
    double w[4], d[4];
    explicit Basis(double t){
        double r=1-t;
        w[0]=r*r*r/6; w[1]=2./3-t*t+.5*t*t*t;
        w[2]=2./3-r*r+.5*r*r*r; w[3]=t*t*t/6;
        d[0]=-.5*r*r; d[1]=-2*t+1.5*t*t;
        d[2]=2*r-1.5*r*r; d[3]=.5*t*t;
    }
};
struct Sample {
    double height=0, east=0, north=0; // metres and metres per lattice interval
    bool complete=false;
};
struct Atlas {
    bool island;
    int side,rows;
    double west,south,eastScale,northScale;
    string folder;
    vector<unsigned> ownedIndex;
    shared_ptr<const planet::MappedAsset> mappedRoads;
    std::span<const unsigned> index;
    vector<float> records;
    struct Tile {int x,y;vector<XMFLOAT4> triangles;};
    vector<Tile> tiles;
    // Index deck footprints independently of the pavement atlas, which
    // includes other roads and rounded paint end caps at the same location.
    struct Face { XMFLOAT2 a,b,c; };
    map<pair<int,int>,vector<Face>> decks;
    // Raised spans leave the original spline intact for traffic below.
    struct Span { XMFLOAT4 a,b,c; };
    map<pair<int,int>,vector<Span>> spans;
    struct DeckHit { double height=0,east=0,north=0,heading=0; };
    DeckHit flyover(double lon,double lat,double altitude) const{
        double x=(lon-west)*eastScale,y=(lat-south)*northScale;
        auto it=spans.find({int(x/16),int(y/16)});
        if(it==spans.end())return {};
        for(auto &f:it->second){
            auto &a=f.a;
            double bx=f.b.x-a.x,by=f.b.y-a.y,cx=f.c.x-a.x,cy=f.c.y-a.y;
            double det=bx*cy-by*cx;
            if(abs(det)<1e-6)continue;
            double u=((x-a.x)*cy-(y-a.y)*cx)/det,v=(bx*(y-a.y)-by*(x-a.x))/det;
            if(u<-.00001||v<-.00001||u+v>1.00001)continue;
            double bz=f.b.z-a.z,cz=f.c.z-a.z,z=a.z+u*bz+v*cz;
            if(altitude>=z-1.1)return {z,(bz*cy-cz*by)/det,(bx*cz-cx*bz)/det,f.b.w-10.};
        }
        return {};
    }
    // Beam and parapet segments use the same geometry as the visible faces.
    struct Barrier { XMFLOAT3 a,b; };
    map<pair<int,int>,vector<Barrier>> barriers;
    struct Impact {double x=0,y=0,depth=0;};
    Impact barrier(double lon,double lat,double height,double radius) const{
        double x=(lon-west)*eastScale,y=(lat-south)*northScale;
        auto it=barriers.find({int(x/16),int(y/16)});
        Impact best;
        if(it==barriers.end())return best;
        for(auto &rail:it->second){
            double dx=rail.b.x-rail.a.x,dy=rail.b.y-rail.a.y;
            double u=x-rail.a.x,v=y-rail.a.y;
            double t=clamp((u*dx+v*dy)/max(1e-8,dx*dx+dy*dy),0.,1.);
            double top=lerp(double(rail.a.z),double(rail.b.z),t);
            if(height>top+.08 || height<top-1.05)continue;
            u-=t*dx;v-=t*dy;
            double length=sqrt(u*u+v*v);
            if(length>1e-7 && radius-length>best.depth)
                best={u/length,v/length,radius-length};
        }
        return best;
    }
    bool onDeck(double lon,double lat) const{
        double x=(lon-west)*eastScale,y=(lat-south)*northScale;
        auto it=decks.find({int(x/16),int(y/16)});
        if(it==decks.end())return false;
        auto side=[&](XMFLOAT2 a,XMFLOAT2 b){return (b.x-a.x)*(y-a.y)-(b.y-a.y)*(x-a.x);};
        for(auto &f:it->second){
            auto a=side(f.a,f.b),b=side(f.b,f.c),c=side(f.c,f.a);
            if(min({a,b,c})>=-.001||max({a,b,c})<=.001)return true;
        }
        return false;
    }
    void loadScenery(){
        ifstream file(folder+"roadside.bin",ios::binary);
        auto read=[&](void *p,size_t n){
            if(!file.read(static_cast<char*>(p),n))throw runtime_error("Truncated roadside data");
        };
        unsigned h[4];read(h,sizeof h);
        if(memcmp(h,"RDS1",4)||h[1]>65536||h[2]>65536||h[3]>4096)
            throw runtime_error("Invalid roadside data");
        const size_t limit=records.size();
        const double width=side*eastScale/4096, height=rows*northScale/4096;
        for(int type:{1,2})for(unsigned i=0;i<h[type];i++){
            unsigned offset;read(&offset,4);
            size_t pos=size_t(offset)*4;
            if(!pos||pos+20>limit)throw runtime_error("Bad roadside page");
            size_t first=records.size(),count=type==1?16:4;
            records[pos+type]=float(first/4);
            records.resize(first+count);
            read(records.data()+first,count*4);
        }
        records.resize((records.size()+16383)/16384*16384);
        tiles.resize(h[3]);
        for(auto &tile:tiles){
            unsigned count;read(&tile.x,4);read(&tile.y,4);read(&count,4);
            if(count>65536)throw runtime_error("Bad roadside tile");
            tile.triangles.resize(count*3);
            read(tile.triangles.data(),tile.triangles.size()*16);
            for(size_t i=0;i<tile.triangles.size();i+=3){
                auto a=tile.triangles[i],b=tile.triangles[i+1],c=tile.triangles[i+2];
                // First triangle of a vertical rail quad. Skip horizontal caps.
                if((a.w==22||a.w==23)&&c.w==0 && c.z-b.z>.25f){
                    if(!(a.x>0&&a.x<width&&a.y>0&&a.y<height&&abs(a.x-b.x)+abs(a.y-b.y)<12))
                        throw runtime_error("Invalid barrier");
                    for(int x=int((min(a.x,b.x)-1)/16);x<=int((max(a.x,b.x)+1)/16);x++)
                        for(int y=int((min(a.y,b.y)-1)/16);y<=int((max(a.y,b.y)+1)/16);y++)
                            barriers[{x,y}].push_back({{a.x,a.y,a.z+c.z-b.z},{b.x,b.y,c.z}});
                }
                if(a.w!=20)continue;
                if(!(min({a.x,b.x,c.x,a.y,b.y,c.y})>=0 && max({a.x,b.x,c.x})<width && max({a.y,b.y,c.y})<height &&
                     abs(a.x-b.x)+abs(a.x-c.x)+abs(a.y-b.y)+abs(a.y-c.y)<32))
                    throw runtime_error("Invalid deck triangle");
                for(int x=int(min({a.x,b.x,c.x})/16);x<=int(max({a.x,b.x,c.x})/16);x++)
                    for(int y=int(min({a.y,b.y,c.y})/16);y<=int(max({a.y,b.y,c.y})/16);y++)
                        if(b.w>6)spans[{x,y}].push_back({a,b,c});
                        else decks[{x,y}].push_back({{a.x,a.y},{b.x,b.y},{c.x,c.y}});
            }
        }
    }
    explicit Atlas(Region id=Region::Utah):island(id!=Region::Utah),
        side(layout(id).width),rows(layout(id).height),west(layout(id).west),south(layout(id).south),
        eastScale(layout(id).eastScale),northScale(layout(id).northScale),folder(layout(id).folder){
        const size_t directory=size_t(side)*rows*4;
        auto load=[&](const auto& bytes){
            if(bytes.size()<=directory || bytes.size()%65536)throw runtime_error("Bad road atlas size");
            records.resize((bytes.size()-directory)/4);
            memcpy(records.data(),bytes.data()+directory,records.size()*4);
            if(mappedRoads)index={reinterpret_cast<const unsigned*>(bytes.data()),directory/4};
            else{
                ownedIndex.resize(directory/4);
                memcpy(ownedIndex.data(),bytes.data(),directory);
                index=ownedIndex;
            }
        };
        if(planet::earth::shared){
            mappedRoads=make_shared<planet::MappedAsset>(folder+"roads.bin");
            load(*mappedRoads);
        }else load(readFile(folder+"roads.bin"));
        for(size_t offset:index)if(offset){
            size_t j=offset*4;
            if(j+20>records.size() || !(records[j]>=0 && records[j]<1024) ||
               j+20+8*records[j]>records.size())throw runtime_error("Invalid road page");
        }
        loadScenery();
        // Mark lifted segment copies on every atlas page that references
        // them. Transverse lanes retain independent pavement and markings.
        if(!spans.empty())for(auto key:index)if(key){
            auto s=records.data()+4*key+20;
            for(int k=0;k<records[4*key];k++,s+=8){
                double lon=west+(s[0]+.5*s[2])/eastScale,lat=south+(s[1]+.5*s[3])/northScale;
                auto deck=flyover(lon,lat,1e6);
                if(deck.height && deck.height>grade(lon,lat,0)+.3 &&
                   abs(s[2]*cos(deck.heading)+s[3]*sin(deck.heading))>.94*hypot(s[2],s[3]))
                    s[7]+=4;
            }
        }
    }
    void appendScenery(GPU &gpu,vector<XMFLOAT4> &data) const{
        for(auto &tile:tiles){
            UINT start=UINT(data.size()/3);
            data.insert(data.end(),tile.triangles.begin(),tile.triangles.end());
            if(data.size()>768*16384)throw runtime_error("Road scenery texture overflow");
            float x=float(west+(tile.x+.5)*512/eastScale);
            float y=float(south+(tile.y+.5)*512/northScale);
            gpu.airfieldBatches.push_back({{x,y,x,y},start,UINT(data.size()/3),0,0,false,true});
        }
    }
    void upload(GPU &gpu) const{
        gpu.texture(49,side,rows,index.data(),index.size()*4,false,1,false,false,1,DXGI_FORMAT_R32_UINT);
        auto data=records;
        data[0]=float(gpu.roadDetail);
        data[1]=float(west);
        data[2]=float(south);
        data[3]=float(side)/4096;
        // First record of every page starts at index 1. Scale is selected
        // in the shader from the same georeferenced region as the CPU.
        gpu.texture(50,4096,int(data.size()/16384),data.data(),data.size()*4,false,1,false,false,1,DXGI_FORMAT_R32G32B32A32_FLOAT);
    }
    unsigned page(int x,int y) const{
        if(unsigned(x)>=side*4 || unsigned(y)>=rows*4)return 0;
        return index[(y/4)*side+x/4]*4;
    }
    double vertex(int x,int y) const{
        auto j=page(x,y);
        return j?records[j+4+(y&3)*4+(x&3)]:0;
    }
    Sample surface(double lon,double lat,double raw) const{
        double u=(lon-west)*16384,v=(lat-south)*16384;
        int x=int(floor(u)),y=int(floor(v));
        // Skip empty areas, including the common case outside the road buffer.
        if(!page(x-1,y-1)&&!page(x+2,y-1)&&!page(x-1,y+2)&&!page(x+2,y+2))
            return {raw};
        Basis a(u-x),b(v-y);
        Sample result{raw,0,0,true};
        for(int j=0;j<4;j++){
            double row=0,slope=0;
            for(int i=0;i<4;i++){
                double z=vertex(x+i-1,y+j-1);
                // Missing samples at the outer feather carry zero displacement.
                // There the caller differentiates the combined terrain instead.
                if(!z){result.complete=false;continue;}
                row+=a.w[i]*(z-raw);
                slope+=a.d[i]*(z-raw);
            }
            result.height+=b.w[j]*row;
            result.east+=b.w[j]*slope;
            result.north+=b.d[j]*row;
        }
        return result;
    }
    // Near-field rendered triangle height for contact alignment diagnostics.
    double grade(double lon,double lat,double raw) const{
        double u=(lon-west)*16384,v=(lat-south)*16384;
        int x=int(floor(u)),y=int(floor(v));
        u-=x;v-=y;
        // Same diagonal as GPU::rings.
        double a=vertex(x+1,y),b=vertex(x,y+1);
        bool upper=u+v>1;
        double c=vertex(x+upper,y+upper);
        if(!a||!b||!c)return raw;
        return c+(a-c)*(upper?1-v:u)+(b-c)*(upper?1-u:v);
    }
    double cut(int x,int y) const{
        auto j=page(x,y);
        if(!j||!records[j+1])return 0;
        return records[4*unsigned(records[j+1])+4*(y&3)+(x&3)];
    }
    double recess(double lon,double lat) const{
        double u=(lon-west)*16384,v=(lat-south)*16384;
        int x=int(floor(u)),y=int(floor(v));
        u-=x;v-=y;
        bool upper=u+v>1;
        double c=cut(x+upper,y+upper);
        return c+(cut(x+1,y)-c)*(upper?1-v:u)+(cut(x,y+1)-c)*(upper?1-u:v);
    }
    double level(double lon,double lat,double upper,double altitude) const{
        auto deck=flyover(lon,lat,altitude);
        if(deck.height)return deck.height;
        double depth=recess(lon,lat);
        if(depth<=0 || (altitude>=upper-1.1 && onDeck(lon,lat)))return upper;
        return grade(lon,lat,upper)-depth;
    }
    enum class Material {None,Paved,Compacted};
    bool paved(double lon,double lat) const{return material(lon,lat)==Material::Paved;}
    Material material(double lon,double lat,bool lower=false) const{
        double u=lon-west,v=lat-south;
        auto j=page(int(floor(u*16384)),int(floor(v*16384)));
        if(!j)return Material::None;
        double best=0;
        Material result=Material::None;
        auto s=records.data()+j+20;
        for(int i=0;i<records[j];++i,s+=8){
            if(lower && s[7]>=4)continue;
            double x=u*eastScale-s[0],y=v*northScale-s[1];
            double t=clamp((x*s[2]+y*s[3])/(s[2]*s[2]+s[3]*s[3]),0.,1.);
            x-=t*s[2];y-=t*s[3];
            if(x*x+y*y>s[4]*s[4])continue;
            double d=sqrt(x*x+y*y)-s[4];
            if(result==Material::None||d<best){
                best=d;
                result=s[7]==2?Material::Compacted:Material::Paved;
            }
        }
        return result;
    }
};
inline bool region(double lon,double lat){
    return layout(Region::Utah).contains(lon,lat)||islandAt(lon,lat)!=Region::Utah;
}
inline const Atlas& atlas(Region id){
    switch(id){
    case Region::MolokaiLanai:{static const Atlas pack(Region::MolokaiLanai);return pack;}
    case Region::Kauai:{static const Atlas pack(Region::Kauai);return pack;}
    case Region::BigIsland:{static const Atlas pack(Region::BigIsland);return pack;}
    case Region::Oahu:{static const Atlas pack(Region::Oahu);return pack;}
    case Region::Maui:{static const Atlas pack(Region::Maui);return pack;}
    default:{static const Atlas utah;return utah;}
    }
}
inline const Atlas& atlas(double lon=-112,double lat=40.5){return atlas(islandAt(lon,lat));}
}
