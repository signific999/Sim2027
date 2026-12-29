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
    explicit Site(const filesystem::path &file){
        auto airport=pilot::Element::read(file);
        if(airport.tag!="Airport")throw runtime_error("Expected Airport in "+file.string());
        id=airport.attr("ICAO");
        scenery=file.parent_path()/"Scenery.txt";
        if(!airport.attr("GroundMap").empty()){
            network.load(file.parent_path());
            for(double x:{0.,double(network.width)})for(double y:{0.,double(network.height)})
                includePoint(network.position(x,y));
        }
        for(auto &xml:airport.children)if(xml.tag=="Runway"){
            auto &r=strips.emplace_back(xml);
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
    bool paved(double lon,double lat) const{
        for(auto &r:strips){
            auto [x,s]=r.local(lon,lat);
            // Tolerate sub-millimetre roundoff on the geographic boundary.
            if(r.edge(x,s)<=.001)return true;
        }
        return network.paved(lon,lat);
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
        if(!filesystem::exists("airports"))return;
        vector<filesystem::path> files;
        for(auto &dir:filesystem::directory_iterator("airports")){
            auto file=dir.path()/"Airport.xml";
            if(filesystem::is_regular_file(file))files.push_back(file);
        }
        sort(files.begin(),files.end());
        for(auto &file:files){
            auto &b=sites.emplace_back(file).bounds;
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
    void upload(GPU &gpu,int detail) const{
        // Pack metre grids on 32 m tile boundaries in a shared atlas.
        constexpr int width=8192;
        vector<int> skyline(width/32);
        vector<pair<int,int>> offsets(sites.size());
        vector<int> order;
        for(int i=0;i<int(sites.size());i++)if(!sites[i].network.mask.empty())order.push_back(i);
        sort(order.begin(),order.end(),[&](int a,int b){return sites[a].network.height>sites[b].network.height;});
        for(int i:order){
            auto &g=sites[i].network;
            int span=g.width/32,best=INT_MAX,left=0;
            for(int x=0;x+span<=int(skyline.size());x++){
                int y=*max_element(skyline.begin()+x,skyline.begin()+x+span);
                if(y<best){best=y;left=x;}
            }
            if(best>16384-g.height)throw runtime_error("Airport atlas capacity exceeded");
            fill_n(skyline.begin()+left,span,best+g.height);
            offsets[i]={left*32,best};
        }
        int height=max(32,*max_element(skyline.begin(),skyline.end()));
        vector<uint16_t> mask(width*height);
        vector<short> heights(width*height/32);
        vector<XMFLOAT4> lines,rows(7*(1+sites.size()));
        rows[1]={float(sites.size()),float(detail),float(width),float(height)};
        for(size_t i=0;i<sites.size();i++){
            auto &s=sites[i];
            auto &g=s.network;
            auto [x,y]=offsets[i];
            auto h=&rows[7*(1+i)];
            h[0]=s.bounds;
            h[5].x=s.crossing?1.f:0.f;
            h[1]={float(rows.size()/7),float(s.strips.size()),float(lines.size()),g.datum};
            if(!g.mask.empty()){
                h[2]={float(g.lon),float(g.lat),float((g.lon-float(g.lon))*g.east),float((float(g.lat)-g.lat)*g.north)};
                h[3]={g.east,-g.north,float(g.width),float(g.height)};
                h[4]={float(x),float(y),32767.f/g.units,g.rotated?1.f:0.f};
                for(int j=0;j<g.height;j++)
                    copy_n(g.mask.data()+j*g.width,g.width,mask.data()+(y+j)*width+x);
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
        gpu.texture(21,1440,720,cells.data(),cells.size()*2,false,1,false,false,1,DXGI_FORMAT_R16_UINT);
        if(!lines.empty()){
            gpu.texture(18,width,height,mask.data(),mask.size()*2,false,1,false,false,1,DXGI_FORMAT_R8G8_UNORM);
            gpu.texture(19,width/8,height/8,heights.data(),heights.size()*2,false,1,false,false,1,DXGI_FORMAT_R16G16_SNORM);
            gpu.texture(20,1024,int(lines.size()/1024),lines.data(),lines.size()*16,false,1,false,false,1,DXGI_FORMAT_R32G32B32A32_FLOAT);
        }
        if(!sites.empty()){
            auto tex=readFile("airports/pavement.rgba");
            gpu.texture(17,512,512,tex.data(),tex.size(),true,10,false,false,1,DXGI_FORMAT_R8G8B8A8_UNORM);
        }
    }
};
inline const Catalog &catalog(){static const Catalog c;return c;}
}
