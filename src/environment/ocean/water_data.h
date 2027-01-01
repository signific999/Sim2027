#pragma once
struct LakeCell { int code=0,id=0; };
struct WaterAtlas
{
    struct Run { int y,x,end,code,id; };
    vector<Run> runs;
    vector<char> overview,banks;
    vector<LakeCell> regional;
    WaterAtlas():regional(6144*5120)
    {
        banks=readFile("data/banks.bin");
        overview=readFile("data/water.bin");
        if(banks.size()!=regional.size() || overview.size()!=5400*2700*2)
            throw runtime_error("Invalid shoreline data");
        for(size_t i=0;i<banks.size();++i) regional[i].code=int(banks[i])<<16;
        auto local=readFile("data/reservoirs.bin");
        if(local.size()%12) throw runtime_error("Invalid reservoir data");
        for(size_t i=0;i<local.size();i+=12){
            int index; LakeCell cell;
            memcpy(&index,local.data()+i,4);
            memcpy(&cell,local.data()+i+4,8);
            if(unsigned(index)>=regional.size() || cell.id<=0 || cell.code<65536 || cell.code>=7*65536)
                throw runtime_error("Invalid reservoir cell");
            regional[index]=cell;
        }
        auto data=readFile("data/hydrolakes.bin");
        if(data.empty() || data.size()%sizeof(Run)) throw runtime_error("Invalid lake atlas");
        runs.resize(data.size()/sizeof(Run));
        memcpy(runs.data(),data.data(),data.size());
        int prev=-1;
        for(auto &r:runs){
            if(r.y<prev || r.y>=43200 || r.y<0 || r.x<0 || r.end>86400 || r.x>=r.end ||
               r.id<1 || r.id>1427688 || r.code<2000 || r.code>30000) throw runtime_error("Invalid lake run");
            prev=r.y;
        }
        // A single coarse lake cell may cover a whole apron. Match the
        // source ID and exact one-cell extent, never a region or a box.
        // Apply once before CPU queries and GPU patch generation diverge.
        const filesystem::path path="airports/WaterExclusions.txt";
        if(filesystem::exists(path)){
            ifstream input(path);
            if(!input)throw runtime_error("Cannot open "+path.string());
            applyExclusions(runs,input);
        }
        buildSaltShore();
    }
    static void applyExclusions(vector<Run>& data,istream &input){
        vector<size_t> removeRows;
        string line;
        while(getline(input,line)){
            if(line.empty() || line.front()=='#')continue;
            int x,y,id;
            string extra;
            istringstream row(line);
            if(!(row>>x>>y>>id) || row>>extra || unsigned(x)>=86400 || unsigned(y)>=43200 ||
               id<=0 || id>1427688 || removeRows.size()>=4096)
                throw runtime_error("Invalid water exclusion: "+line);
            auto it=lower_bound(data.begin(),data.end(),y,[](Run r,int key){return r.y<key;});
            while(it!=data.end() && it->y==y && !(it->id==id && it->x==x && it->end==x+1))++it;
            if(it==data.end() || it->y!=y){
                cerr<<"Skipped unmatched water exclusion: "<<line<<endl;
                continue;
            }
            removeRows.push_back(size_t(it-data.begin()));
        }
        for(auto index:removeRows)data[index].id=0;
        if(!removeRows.empty())erase_if(data,[](Run r){return r.id==0;});
    }
    // banks.bin already marks 3DEP samples below 1278.72 m. Flood from
    // open lake at the survey edges, including the arm east of Antelope
    // Island. Four neighbours keep diagonal gaps in causeways closed.
    void buildSaltShore(){
        constexpr int W=2900,H=1900;
        vector<unsigned char> wet(W*H);
        vector<int> queue;
        auto visit=[&](int x,int y){
            int i=y*W+x,j=y*6144+x;
            if(!wet[i] && banks[j] && !regional[j].id){
                wet[i]=1;
                queue.push_back(i);
            }
        };
        for(int x=0;x<W;x++)
            if(at(16200+int((x+.5)*300/6144),11760).id==67)visit(x,0);
        for(int y=0;y<H;y++)
            if(at(16200,11760+int((y+.5)*228/5120)).id==67)visit(0,y);
        for(size_t k=0;k<queue.size();k++){
            int x=queue[k]%W,y=queue[k]/W;
            if(x)visit(x-1,y);
            if(x+1<W)visit(x+1,y);
            if(y)visit(x,y-1);
            if(y+1<H)visit(x,y+1);
        }
        // Two-pass chamfer distance in metres. Store signed distance
        // biased by 32768 in the unused level bits of non-reservoirs.
        vector<int> dist(W*H,32000);
        for(int step:{1,-1}){
            for(int k=0;k<W*H;k++){
                int i=step==1?k:W*H-1-k,x=i%W,y=i/W;
                auto relax=[&](int j,int cost){
                    dist[i]=min(dist[i],wet[i]==wet[j]?dist[j]+cost:cost/2);
                };
                if(unsigned(x-step)<W)relax(i-step,18);
                if(unsigned(y-step)<H){
                    relax(i-W*step,20);
                    if(x)relax(i-W*step-1,27);
                    if(x+1<W)relax(i-W*step+1,27);
                }
            }
        }
        for(int i=0;i<W*H;i++){
            auto &cell=regional[i/W*6144+i%W];
            if(!cell.id)cell.code|=32768+(wet[i]?dist[i]:-dist[i]);
        }
    }
    double saltDistance(double u,double v) const {
        double x=clamp(u*6144-.5,0.,2898.999),y=clamp(v*5120-.5,0.,1898.999);
        auto row=[&](int j){
            auto value=[&](int i){
                auto c=regional[j*6144+i];
                return c.id?-10.:(c.code&65535)-32768.;
            };
            return lerp(value(int(x)),value(int(x)+1),x-int(x));
        };
        return lerp(row(int(y)),row(int(y)+1),y-int(y));
    }
    static const WaterAtlas &get(){ static WaterAtlas atlas; return atlas; }
    auto firstRow(int y) const {
        return lower_bound(runs.begin(),runs.end(),y,[](Run r,int row){return r.y<row;});
    }
    LakeCell at(int x,int y) const {
        LakeCell result;
        for(auto it=firstRow(y);it!=runs.end() && it->y==y;++it)
            if(x>=it->x && x<it->end) result={it->code,it->id};
        return result;
    }
    vector<LakeCell> window(int x,int y) const
    {
        vector<LakeCell> result(2048*2048);
        for(auto it=firstRow(y-1024);it!=runs.end() && it->y<y+1024;++it)
            for(int origin:{x-1024,x-1024-86400,x-1024+86400}){
                int first=max(0,it->x-origin),last=min(2048,it->end-origin);
                if(last>first) fill_n(result.begin()+(it->y-y+1024)*2048+first,last-first,LakeCell{it->code,it->id});
            }
        return result;
    }
};
struct WaterColumn
{
    double level,bed;
    bool inland=false;
    int id=0;
    bool wet() const {return bed<level;}
};
