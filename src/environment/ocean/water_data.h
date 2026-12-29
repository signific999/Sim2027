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
