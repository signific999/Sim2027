// Keep launch metadata independent of the large ground maps. Both paths
// consume the same parsed strip geometry, including displaced thresholds.
struct Definition {
    filesystem::path file;
    string id,entry,name,zone;
    bool ground=false;
    vector<Strip> strips;
    explicit Definition(const filesystem::path &path):file(path){
        auto airport=pilot::Element::read(file);
        if(airport.tag!="Airport")throw runtime_error("Expected Airport in "+file.string());
        id=airport.attr("ICAO");
        entry=airport.attr("Entry");
        name=airport.attr("Name");
        zone=airport.attr("Zone");
        ground=!airport.attr("GroundMap").empty();
        for(auto &xml:airport.children)if(xml.tag=="Runway")strips.emplace_back(xml);
        if(strips.empty())throw runtime_error("No runways in "+id);
    }
};
inline const vector<Definition>& definitions(){
    static const auto data=[]{
        vector<Definition> result;
        if(!filesystem::exists("airports"))return result;
        vector<filesystem::path> files;
        for(auto &dir:filesystem::directory_iterator("airports")){
            auto file=dir.path()/"Airport.xml";
            if(filesystem::is_regular_file(file))files.push_back(file);
        }
        sort(files.begin(),files.end());
        for(auto &file:files)result.emplace_back(file);
        return result;
    }();
    return data;
}
inline vector<entries::Record> destinations(const vector<Definition> &data){
    vector<entries::Record> result;
    for(auto &d:data){
        if(d.entry.empty())continue;
        if(d.name.empty() || d.id.empty())throw runtime_error("Missing airport name or code in "+d.file.string());
        bool primary=true;
        for(auto &r:d.strips){
            if(r.options.y>0)continue;
            double inset=min(110.,(r.length()-r.ends.y-r.ends.z)*.25);
            double heading=atan2(double(r.axis.z),double(r.axis.w))/rad;
            for(bool reverse:{false,true}){
                auto [lon,lat]=r.point(0,reverse?r.length()-r.ends.z-inset:r.ends.y+inset);
                auto split=r.name.find('/');
                string end=reverse?r.name.substr(split+1):r.name.substr(0,split);
                string key=primary?d.entry:d.entry+end;
                entries::Record row{key,d.id+" - "+d.name+" "+end,int(Body::Earth),lat,lon,2.1,
                    fmod(heading+(reverse?540.:360.),360.),-5,d.zone};
                entries::validate(row,result);
                result.push_back(move(row));
                primary=false;
            }
        }
        if(primary)throw runtime_error("No open runway in "+d.file.string());
    }
    return result;
}
struct Site {
    string id;
    filesystem::path scenery;
    GroundMap network;
    vector<Strip> strips;
    bool crossing=false;
    XMFLOAT4 bounds{180,90,-180,-90};
    void includePoint(pair<double,double> coord){
        auto [lon,lat]=coord;
        bounds.x=min(bounds.x,float(lon));bounds.y=min(bounds.y,float(lat));
        bounds.z=max(bounds.z,float(lon));bounds.w=max(bounds.w,float(lat));
    }
    explicit Site(const Definition &d):id(d.id),strips(d.strips){
        auto &file=d.file;
        scenery=file.parent_path()/"Scenery.txt";
        if(d.ground){
            network.load(file.parent_path());
            for(double x:{0.,double(network.width)})for(double y:{0.,double(network.height)})
                includePoint(network.position(x,y));
        }
        for(auto &r:strips){
            for(double x:{-1.,1.})for(double s:{-60.-r.options.z,r.length()+r.options.w+60.})
                includePoint(r.point(x*(r.limits.y+r.limits.z+60),s));
        }
        for(auto &a:strips)for(auto &b:strips){
            if(&a==&b)continue;
            auto start=b.point(0,0),end=b.point(0,b.length());
            auto [x,s]=a.local(start.first,start.second);
            auto [y,t]=a.local(end.first,end.second);
            if(x*y<0){
                double at=lerp(s,t,x/(x-y));
                if(at>=0 && at<=a.length())crossing=true;
            }
        }
        if(strips.empty())throw runtime_error("No runways in "+id);
    }
    bool contains(double lon,double lat) const{
        return lon>=bounds.x && lat>=bounds.y && lon<=bounds.z && lat<=bounds.w;
    }
    bool paved(double lon,double lat,bool *runway=nullptr,double *inset=nullptr) const{
        if(runway)*runway=false;
        for(auto &r:strips){
            auto [x,s]=r.local(lon,lat);
            // Tolerate sub-millimetre roundoff on the geographic boundary.
            if(r.edge(x,s)<=.001){
                if(runway)*runway=true;
                if(inset)*inset=abs(x)<=r.limits.y?.6:0.;
                return true;
            }
        }
        return network.paved(lon,lat,inset);
    }
    double grade(double lon,double lat,double base) const{
        base=network.grade(lon,lat,base);
        // First XML strip takes priority at a crossing. Blend back to the
        // other engineered profile over the verge, not to ungraded terrain.
        // Disjoint strips can share a verge. A solid surface then takes
        // precedence over any preceding verge contribution.
        for(size_t k=0;k<strips.size();k++){
            auto &strip=strips[crossing?strips.size()-1-k:k];
            auto [x,s]=strip.local(lon,lat);
            double d=strip.edge(x,s);
            if(d>=50)continue;
            double t=clamp((d-7)/43.,0.,1.);
            base=lerp(strip.profile(x,s),base,t*t*(3-2*t));
            if(!crossing && d<=7)break;
        }
        return base;
    }
};

struct Catalog {
    vector<Site> sites;
    // Each coarse cell stores the first possible site, one based.
    vector<uint16_t> cells=vector<uint16_t>(1440*720);
    Catalog(){
        for(auto &definition:definitions()){
            auto &b=sites.emplace_back(definition).bounds;
            for(int y=max(0,int((90-b.w)*4));y<=min(719,int((90-b.y)*4));y++)
                for(int x=max(0,int((180+b.x)*4));x<=min(1439,int((180+b.z)*4));x++){
                    auto &id=cells[y*1440+x];
                    if(!id)id=uint16_t(sites.size());
                }
        }
    }
    const Site *at(double lon,double lat) const{
        int x=int((lon+180)*4),y=int((90-lat)*4);
        if(unsigned(x)>=1440 || unsigned(y)>=720)return nullptr;
        size_t first=cells[y*1440+x];
        if(first)for(size_t i=first-1;i<sites.size();i++)
            if(sites[i].contains(lon,lat))return &sites[i];
        return nullptr;
    }
    bool paved(double lon,double lat) const{
        auto site=at(lon,lat);
        return site && site->paved(lon,lat);
    }
    double grade(double lon,double lat,double base) const{
        auto site=at(lon,lat);
        return site?site->grade(lon,lat,base):base;
    }
    struct Pavement {
        struct Slot {
            int site,x,y;
            bool operator==(const Slot&) const=default;
        };
        vector<Slot> slots;
        int width=32,height=32;
        bool operator==(const Pavement&) const=default;
        const Slot *find(int index) const{
            for(auto &s:slots)if(s.site==index)return &s;
            return nullptr;
        }
    };
    // Keep strip geometry global. Admit nearby ground maps nearest first,
    // then pack in stable height order so passing two fields won't repack.
    Pavement select(double lon,double lat,const Pavement& active) const{
        vector<pair<double,int>> nearSites;
        for(int i=0;i<int(sites.size());++i){
            if(sites[i].network.mask.empty())continue;
            auto b=sites[i].bounds;
            double dx=remainder(lon-(b.x+b.z)*.5,360.);
            double east=max(0.,abs(dx)-(b.z-b.x)*.5)*cos(lat*rad);
            double north=lat-clamp(lat,double(b.y),double(b.w));
            double distance=hypot(east,north)*111000;
            if(distance<=(active.find(i)?32000.:24000.))nearSites.emplace_back(distance,i);
        }
        sort(nearSites.begin(),nearSites.end());
        Pavement result;
        size_t records=0;
        for(auto [distance,index]:nearSites){
            auto count=sites[index].network.lines.size();
            if(records+count>1024u*16384u)continue;
            auto next=result;
            next.slots.push_back({index,0,0});
            sort(next.slots.begin(),next.slots.end(),[&](auto a,auto b){
                int h=sites[a.site].network.height,k=sites[b.site].network.height;
                return h!=k?h>k:a.site<b.site;
            });
            int skyline[256]={};
            next.width=next.height=32;
            bool fits=true;
            for(auto &slot:next.slots){
                auto &g=sites[slot.site].network;
                int span=g.width/32,best=INT_MAX,left=0;
                for(int x=0;x+span<=256;++x){
                    int y=*max_element(skyline+x,skyline+x+span);
                    if(y<best){best=y;left=x;}
                    if(!best)break;
                }
                if(best>8192-g.height){fits=false;break;}
                fill_n(skyline+left,span,best+g.height);
                slot.x=left*32;
                slot.y=best;
                next.width=max(next.width,slot.x+g.width);
                next.height=max(next.height,slot.y+g.height);
            }
            if(fits){
                result=move(next);
                records+=count;
                if(result.slots.size()==8)break;
            }
        }
        return result;
    }
    void uploadPavement(GPU &gpu,int detail,const Pavement &plan) const{
        int width=plan.width,height=plan.height;
        vector<uint16_t> mask(width*height);
        vector<short> heights(width*height/32);
        vector<XMFLOAT4> lines,rows(7*(1+sites.size()));
        rows[1]={float(sites.size()),float(detail),float(width),float(height)};
        for(size_t i=0;i<sites.size();i++){
            auto &s=sites[i];
            auto &g=s.network;

            auto h=&rows[7*(1+i)];
            h[0]=s.bounds;
            h[5].x=s.crossing?1.f:0.f;
            h[1]={float(rows.size()/7),float(s.strips.size()),float(lines.size()),g.datum};
            if(auto slot=plan.find(int(i))){
                int x=slot->x,y=slot->y;
                h[2]={float(g.lon),float(g.lat),float((g.lon-float(g.lon))*g.east),float((float(g.lat)-g.lat)*g.north)};
                h[3]={g.east,-g.north,float(g.width),float(g.height)};
                h[4]={float(x),float(y),32767.f/g.units,g.rotated?1.f:0.f};
                g.expand(mask.data()+y*width+x,width);
                for(int j=0;j<g.height/8;j++)
                    copy_n(g.heights.data()+j*g.width/4,g.width/4,heights.data()+((y/8+j)*width+x)/4);
                lines.insert(lines.end(),g.lines.begin(),g.lines.end());
            }
            for(auto &r:s.strips){
                auto opt=r.options;
                opt.y=r.options.y>0?-1.f:float(r.markings+4*r.endMarkings);
                rows.insert(rows.end(),{r.anchor,r.axis,r.limits,r.heights,r.ends,r.paint,opt});
            }
        }
        gpu.texture(16,7,int(rows.size()/7),rows.data(),rows.size()*16,false,1,false,false,1,DXGI_FORMAT_R32G32B32A32_FLOAT);
        // Publish typed empty textures too, so leaving coverage releases
        // all three previous resources in the same swap as the strip table.
        if(lines.empty())lines.resize(1024);
        gpu.texture(18,width,height,mask.data(),mask.size()*2,false,1,false,false,1,DXGI_FORMAT_R8G8_UNORM);
        gpu.texture(19,width/8,height/8,heights.data(),heights.size()*2,false,1,false,false,1,DXGI_FORMAT_R16G16_SNORM);
        gpu.texture(20,1024,int(lines.size()/1024),lines.data(),lines.size()*16,false,1,false,false,1,DXGI_FORMAT_R32G32B32A32_FLOAT);
    }
    void upload(GPU &gpu,int detail,const Pavement &plan) const{
        uploadPavement(gpu,detail,plan);
        gpu.texture(21,1440,720,cells.data(),cells.size()*2,false,1,false,false,1,DXGI_FORMAT_R16_UINT);
        if(!sites.empty()){
            auto tex=readFile("airports/pavement.rgba");
            gpu.texture(17,512,512,tex.data(),tex.size(),true,10,false,false,1,DXGI_FORMAT_R8G8B8A8_UNORM);
        }
    }
};
inline const Catalog &catalog(){static const Catalog c;return c;}
}
