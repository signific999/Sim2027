#pragma once
// Shared road extensions use the parent lattice. Grade pages and segment
// positions are in the parent frame, visual street pages in tile-local metres.
struct RoadTile {
    int x,y;
    unique_ptr<planet::MappedAsset> roads,streets,lamps;
    struct Block {
        int x,y;
        unsigned railVertices;
        vector<XMFLOAT4> vertices;
    };
    vector<Block> blocks;
    size_t bytes=0;
    static constexpr int width=512,words=width*width;
    const unsigned* directory()const{return reinterpret_cast<const unsigned*>(roads->data());}
    const float* records()const{return reinterpret_cast<const float*>(roads->data()+words*4);}
    const float *page(int x,int y) const{
        auto key=directory()[(y&511)*512+(x&511)];
        return key?records()+4*key:nullptr;
    }
    RoadTile(int col,int row,const string &root):x(col),y(row){
        auto open=[&](const char* name){
            return make_unique<planet::MappedAsset>(root+"/"+name);
        };
        roads=open("roads.bin");
        if(roads->size()<=words*4 || roads->size()%65536 || roads->size()>24*1048576)
            throw runtime_error("bad road tile length");
        size_t floats=roads->size()/4-words;
        for(auto key:span(directory(),words))if(key){
            size_t j=size_t(key)*4;
            if(j+20>floats)throw runtime_error("bad road offset");
            auto p=records()+j;
            if(!(p[0]>=0 && p[0]<1024 && p[0]==floor(p[0])) || p[1]!=0 || j+20+8*p[0]>floats)
                throw runtime_error("bad road header");
            for(int i=4;i<20+8*p[0];++i)if(!isfinite(p[i]))throw runtime_error("bad road coordinates");
            for(int i=20;i<20+8*p[0];i+=8)
                if(!(p[i+4]>0 && p[i+4]<100 && hypot(p[i+2],p[i+3])>0))
                    throw runtime_error("bad road segment");
        }
        bytes=roads->size();
        if(filesystem::exists(root+"/fixtures.bin")){
            auto file=open("fixtures.bin");
            if(file->size()>2097152)throw runtime_error("road fixture size");
            size_t pos=0;
            auto read=[&](void *dest,size_t n){
                if(n>file->size()-pos)throw runtime_error("truncated road fixtures");
                memcpy(dest,file->data()+pos,n);
                pos+=n;
            };
            unsigned h[4];read(h,sizeof h);
            if(memcmp(h,"RDS1",4) || h[1] || h[2] || h[3]>1024)throw runtime_error("road fixture header");
            blocks.resize(h[3]);
            for(auto &b:blocks){
                unsigned n;
                read(&b.x,4);read(&b.y,4);read(&n,4);
                if(n>32768 || abs(double(b.x))>4096 || abs(double(b.y))>4096)
                    throw runtime_error("road fixture block");
                b.vertices.resize(n*3);
                read(b.vertices.data(),n*48);
                b.railVertices=n*3;
                for(unsigned i=0;i<n*3;i+=3){
                    auto a=b.vertices[i];
                    if(a.w!=21 && a.w!=22 && a.w!=25)throw runtime_error("unknown fixture");
                    if(a.w==25)b.railVertices=min(i,b.railVertices);
                    for(unsigned j=i;j<i+3;j++){
                        auto v=b.vertices[j];
                        if(!(abs(v.x-b.x*512.-256)<270 && abs(v.y-b.y*512.-256)<270 &&
                             abs(v.z)<9000 && isfinite(v.w)))throw runtime_error("road fixture bounds");
                    }
                }
            }
            if(pos!=file->size())throw runtime_error("extra fixture bytes");
            bytes+=pos;
        }
        if(filesystem::exists(root+"/street-pages.bin")){
            streets=open("street-pages.bin");
            size_t n=streets->size()/8;
            if(n<65536 || n>2097152 || streets->size()%8192)throw runtime_error("bad street length");
            auto p=reinterpret_cast<const unsigned*>(streets->data());
            for(int i=0;i<65536;i++)if(auto offset=p[2*i]){
                if(offset<65536 || size_t(offset)+32>n)throw runtime_error("bad street directory");
                for(auto a:span(p+offset*2,64))if((a&0xffffff)+(a>>24)>n)
                    throw runtime_error("bad street segment");
            }
            bytes+=streets->size();
        }
        if(filesystem::exists(root+"/streetlights.bin")){
            lamps=open("streetlights.bin");
            if(lamps->size()%8 || lamps->size()>1048576)throw runtime_error("bad lamp length");
            auto p=reinterpret_cast<const unsigned*>(lamps->data());
            for(size_t i=0;i<lamps->size()/4;i+=2)
                if(!(p[i]>>20) || (p[i]&0xfffff)>=33960 || (p[i+1]&0xffffff)>=44424 || p[i+1]>>30)
                    throw runtime_error("bad lamp position");
            // A 10.6 x 13.9 km tile touches at most 35 x 45 lamp blocks.
            bytes+=35*45*64*4;
        }
    }
};
struct RoadRegions {
    vector<RoadTile> tiles;
    array<unsigned,128*128> table{};
    static int key(int x,int y){
        return x>=-64 && x<64 && y>=-64 && y<64?(y+64)*128+x+64:-1;
    }
    const RoadTile *at(int x,int y)const{
        int k=key(x,y);
        return k>=0 && table[k]?&tiles[table[k]-1]:nullptr;
    }
    explicit RoadRegions(const string &root="data/utah-roads/"){
        if(!planet::earth::shared)return;
        ifstream in(root+"index.txt");
        string line;
        while(getline(in,line)){
            if(line.empty() || line.front()=='#')continue;
            istringstream row(line);
            int x,y;
            string extra;
            if(!(row>>x>>y) || row>>extra || key(x,y)<0 || at(x,y) || tiles.size()>=512){
                cerr<<"Skipping invalid road tile: "<<line<<endl;
                continue;
            }
            try{
                tiles.emplace_back(x,y,root+to_string(x)+"_"+to_string(y));
                table[key(x,y)]=unsigned(tiles.size());
            }catch(const runtime_error &e){cerr<<"Skipping road tile "<<line<<": "<<e.what()<<endl;}
        }
    }
    static constexpr size_t MiB=1048576;
    vector<int> select(double lon,double lat,int budget,const vector<int>& active)const{
        auto &base=layout(Region::Utah);
        double x=remainder(lon-base.west,360.)*8,y=(lat-base.south)*8;
        vector<pair<double,int>> candidates;
        for(int i=0;i<int(tiles.size());++i){
            auto &t=tiles[i];
            double d=hypot(max(0.,abs(x-t.x-.5)-.5)*base.eastScale/8,
                           max(0.,abs(y-t.y-.5)-.5)*base.northScale/8);
            if(d<=13500 || (d<=17000 && find(active.begin(),active.end(),i)!=active.end()))
                candidates.emplace_back(d,i);
        }
        sort(candidates.begin(),candidates.end());
        vector<int> result;
        size_t bytes=2*MiB,streetBytes=0,roadBytes=0;
        for(auto [d,i]:candidates){
            auto &t=tiles[i];
            size_t s=t.streets?t.streets->size():0;
            if(bytes+t.bytes>budget*MiB || streetBytes+s>128*MiB || roadBytes+t.roads->size()>512*MiB)continue;
            bytes+=t.bytes;
            streetBytes+=s;
            roadBytes+=t.roads->size();
            result.push_back(i);
            if(result.size()==24)break;
        }
        sort(result.begin(),result.end());
        return result;
    }
};
inline const RoadRegions &extensions(){static const RoadRegions data;return data;}
