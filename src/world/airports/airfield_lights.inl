// Called once when Earth loads. Group signs before lamps to skip the
// latter in daylight. All points are geographic, independent of the eye.
void uploadAirfieldLights(GPU &gpu,const roads::Atlas &region,bool geometryOnly=false) {
    if(!geometryOnly){
    #include "src/world/scenery/building_materials.inl"
    }
    vector<XMFLOAT4> data,extras;
    vector<GPU::FieldBatch> details;
    gpu.airfieldBatches.clear();
    for(const auto &site:airfield::catalog().sites){
        auto &grid=site.network;
        UINT buildings=UINT(data.size()/3);
        ifstream input(site.scenery);
        double lastLon=0,lastLat=0;
        float baseHeight=0;
        vector<pair<double,double>> signsPlaced;
        UINT first=buildings;
        int type;
        while(input>>type){
            double lon,lat;
            float h,x,y,u,v,w,z;
            if(!(input>>lon>>lat>>h>>x>>y>>u>>v>>w>>z))throw runtime_error("Malformed scenery "+site.id);
            if(type==6){
                // Search both verges on the inbound leg. Keep the sign off the pavement.
                bool placed=false;
                for(double back:{48.,65.,80.}){
                    for(double side:{-1.,1.}){
                        for(double off=10;off<=34;off+=2){
                            double a=lon+(-back*x+side*off*y)/(111320*cos(lat*rad));
                            double b=lat+(-back*y-side*off*x)/110700;
                            if(site.paved(a,b))continue;
                            if(!grid.paved(a-side*off*y/(111320*cos(lat*rad)),b+side*off*x/110700))break;
                            if(any_of(signsPlaced.begin(),signsPlaced.end(),[&](auto pos){
                                return hypot((pos.first-a)*90000,(pos.second-b)*110700)<12;
                            }))break;
                            lon=a;lat=b;placed=true;
                            signsPlaced.emplace_back(a,b);
                            break;
                        }
                        if(placed)break;
                    }
                    if(placed)break;
                }
                if(!placed)continue;
                float tmp=x;x=y;y=-tmp;
            }else{
                if(type<10 || type>12 || first!=data.size()/3)
                    throw runtime_error("Invalid scenery face "+site.id);
                first++;
            }
            if(lon!=lastLon || lat!=lastLat){
                lastLon=lon;lastLat=lat;
                baseHeight=float(ground(lon,lat));
            }
            data.push_back({float(lon),float(lat),baseHeight+h,float(type)});
            data.push_back({float(lon-float(lon)),float(lat-float(lat)),x,y});
            data.push_back({u,v,w,z});
        }
        auto add=[&](pair<double,double> location,float type,float east,float north,float forward,float reverse){
            auto [x,y]=location;
            float h=float(ground(x,y));
            if(h<=0)return;
            data.push_back({float(x),float(y),h,type});
            data.push_back({float(x-float(x)),float(y-float(y)),east,north});
            data.push_back({forward,reverse,0,0});
        };
        // The signed x flag identifies a holding bar, replicated in
        // every intersected paint tile. Use only its midpoint tile.
        for(int k=0;k<(grid.width/32)*(grid.height/32) && !grid.lines.empty();k++){
            auto tile=grid.lines[k];
            for(int i=int(tile.x);i<int(tile.x+tile.y);i++){
                auto l=grid.lines[i];
                if(l.x>=0)continue;
                double x=(l.z-l.x)/2,y=(l.y+l.w)/2;
                if(int(y/32)*(grid.width/32)+int(x/32)!=k)continue;
                auto [lon,lat]=grid.position(x,y);
                const airfield::Strip *nearest=nullptr;
                double best=170;
                for(auto &r:site.strips){
                    auto [u,s]=r.local(lon,lat);
                    double d=hypot(u,max({0.,-s,s-r.length()}));
                    if(r.options.y==0 && d<best){nearest=&r;best=d;}
                }
                if(!nearest)continue;
                double len=hypot(l.z+l.x,l.w-l.y);
                if(len<1)continue;
                double dx=(l.z+l.x)/len,dy=(l.w-l.y)/len;
                double east=grid.rotated?.996123*dx+.08782*dy:dx;
                double north=grid.rotated?.08782*dx-.996123*dy:-dy;
                float left=nearest->paint.x,right=nearest->paint.y;
                if(east*nearest->axis.z+north*nearest->axis.w>0)swap(left,right);
                // The positive bar tangent points left when looking at
                // the runway in the map's south-positive convention.
                for(double side:{1.,-1.}){
                    for(double off=len*.5+3;off<len*.5+16;off+=2){
                        auto pos=grid.position(x+side*off*dx,y+side*off*dy);
                        if(site.paved(pos.first,pos.second))continue;
                        add(pos,0,float(-east),float(-north),left,right);
                        break;
                    }
                }
            }
        }
        UINT boards=UINT(data.size()/3)-first;
        // Day-visible approach aids. The approach frame always points inward.
        for(auto &r:site.strips)for(int end=0;end<2;end++){
            if(r.options.y!=0)continue;
            auto &g=r.guidance[end];
            double dir=end?-1:1,threshold=end?r.length()-r.ends.z:r.ends.y;
            auto fixture=[&](double x,double s,int kind,double elevation,double code,double phase){
                auto [a,b]=r.point(dir*x,threshold+dir*s);
                data.push_back({float(a),float(b),float(elevation),float(kind)});
                data.push_back({float(a-float(a)),float(b-float(b)),float(dir*r.axis.z),float(dir*r.axis.w)});
                data.push_back({float(code),float(phase),0,0});
            };
            if(g.side){
                // Approximate 15 m threshold crossing height, common horizontal lamp plane.
                double station=15/tan(g.slope*rad),level=0;
                for(int iteration=0;iteration<4;iteration++){
                    station=clamp(station,80.,max(80.,.34*r.length()));
                    level=r.profile(0,threshold+dir*station)+.85;
                    for(int j=0;j<4;j++){
                        double x=g.side*(r.limits.y+15+9*(g.vasi?j%2:j));
                        double s=station+(g.vasi?(j/2-.5)*120:0);
                        auto [a,b]=r.point(dir*x,threshold+dir*s);
                        level=max(level,ground(a,b)+.65);
                    }
                    if(iteration<3)station=(r.profile(0,threshold)+15-level)/tan(g.slope*rad);
                }
                for(int j=0;j<4;j++){
                    double x=g.side*(r.limits.y+15+9*(g.vasi?j%2:j));
                    double s=station+(g.vasi?(j/2-.5)*120:0);
                    fixture(x,s,3,level,g.slope+(g.vasi?0:(1.5-j)/3.),x);
                }
            }
            if(g.approach.empty())continue;
            bool high=g.approach=="ALSF2",omni=g.approach=="ODALS";
            auto als=[&](double x,double ft,int color,double phase=-1.){
                double s=-ft*.3048;
                auto [a,b]=r.point(dir*x,threshold+dir*s);
                double h=max(r.profile(0,threshold)+.25,ground(a,b)+.3);
                fixture(x,s,omni?5:4,h,color,phase);
            };
            if(omni){
                for(int j=0;j<5;j++)als(0,1500-300*j,1,.14*j);
                for(int side:{-1,1})als(side*(r.limits.y+12),0,1,.7);
                continue;
            }
            for(int ft=high?100:200;ft<=(high?2400:1400);ft+=high?100:200){
                for(int k=-2;k<=2;k++)als(k*1.5,ft,1);
                if(ft==1000 || (high && ft==500))
                    for(int side:{-1,1})for(int j=3;j<=10;j++)als(side*j*1.5,ft,1);
                if(high && ft<=900)for(int side:{-1,1})for(int j=0;j<3;j++)als(side*(9+j*1.5),ft,4);
            }
            int start=g.approach=="MALSF"?1400:2400;
            for(int ft=start;ft>=(high?1000:g.approach=="MALSF"?1000:1600);ft-=high?100:200)
                als(0,ft,1,(start-ft)*.0005);
        }
        UINT signs=UINT(data.size()/3)-first;
        // Colour codes: 1 white, 2 amber, 3 green, 4 red, 5 blue, 0 off.
        for(auto &r:site.strips){
            if(r.options.y!=0 || !r.lights)continue;
            double length=r.length(),width=r.limits.y;
            auto lamp=[&](double x,double s,float f,float b){
                auto pos=r.point(x,s);
                for(auto &other:site.strips)if(&other!=&r && other.options.y==0){
                    auto [u,v]=other.local(pos.first,pos.second);
                    if(other.edge(u,v)<0 && x!=0)return;
                }
                add(pos,x==0?7:1,r.axis.z,r.axis.w,f,b);
            };
            int n=int(ceil(length/60.96));
            double caution=min(609.6,length*.5);
            for(int i=1;i<n;i++){
                double s=i*length/n;
                for(int side:{-1,1})lamp(side*(width+1),s,
                    s<r.ends.y?4:length-s<caution?2:1,length-s<r.ends.z?4:s<caution?2:1);
            }
            for(int side:{-1,1})for(int k=0;k<5;k++){
                double x=side*(width-2.7*k);
                lamp(x,0,r.ends.y>0?0:3,4);
                lamp(x,length,4,r.ends.z>0?0:3);
                if(r.ends.y>0)lamp(x,r.ends.y,3,0);
                if(r.ends.z>0)lamp(x,length-r.ends.z,0,3);
            }
            if(r.markings==0 || r.endMarkings==0){
                int count=int(ceil(length/15.24));
                auto centre=[](double d,int j){return d<304.8 || (d<914.4 && j%2)?4.f:1.f;};
                for(int i=1;i<count;i++){
                    double s=i*length/count;
                    lamp(0,s,centre(length-s,i),centre(s,count-i));
                }
            }
        }
        UINT taxi=UINT(data.size()/3)-first;
        // Thin candidate edge points to keep curves illuminated without
        // planting blue lights on a runway or in an apron.
        if(!grid.mask.empty()){
            int stride=(grid.width+31)/32;
            vector<pair<int,int>> used(stride*((grid.height+31)/32),{-100,-100});
            for(int y=4;y<grid.height-4;y++)for(unsigned run=grid.rows[y];run<grid.rows[y+1];run++){
                auto [end,value]=grid.mask[run];
                if(value<96 || value>=116)continue;
                int start=run==grid.rows[y]?0:grid.mask[run-1].end;
                for(int x=max(4,start);x<min(grid.width-4,int(end));++x){
                    int i=x/32,j=y/32;
                    bool clear=true;
                    for(int row=max(0,j-1);row<=min(grid.height/32-1,j+1);row++)
                        for(int col=max(0,i-1);col<=min(stride-1,i+1);col++){
                            auto [a,b]=used[row*stride+col];
                            if((x-a)*(x-a)+(y-b)*(y-b)<31*31)clear=false;
                        }
                    if(!clear)continue;
                    auto pos=grid.position(x+.5,y+.5);
                    for(auto &r:site.strips){
                        auto [u,v]=r.local(pos.first,pos.second);
                        if(r.edge(u,v)<6)clear=false;
                    }
                    if(!clear)continue;
                    used[j*stride+i]={x,y};
                    add(pos,2,0,0,5,5);
                }
            }
        }
        // Approach lights and imported scenery may extend beyond runway
        // grading bounds. Expand only the render bounds, never the contact map.
        auto bounds=site.bounds;
        float bottom=1e9f,top=-1e9f;
        for(size_t i=3*buildings;i<data.size();i+=3){
            const auto &p=data[i];
            bounds.x=min(bounds.x,p.x);bounds.z=max(bounds.z,p.x);
            bounds.y=min(bounds.y,p.y);bounds.w=max(bounds.w,p.y);
            bottom=min(bottom,p.z);top=max(top,p.z);
        }
        gpu.airfieldBatches.push_back({bounds,buildings,first,signs,UINT(data.size()/3)-first,false,false,false,
            boards,taxi,airfield::eastScale(bounds.y,bounds.w),bottom,top});
    }
    // City tiles are sorted by building volume. Store complete-building
    // boundaries for each density tier so walls and roofs appear together.
    bool regional=region.regional;
    ifstream city(regional?region.folder+"buildings.bin":"data/utah-buildings.bin",ios::binary);
    auto read=[&](auto &v){
        if(!city.read(reinterpret_cast<char*>(&v),sizeof(v)))throw runtime_error("Truncated city buildings");
    };
    char magic[4];read(magic);
    if(string_view(magic,4)!="UTB1")throw runtime_error("Invalid city buildings");
    while(city.peek()!=EOF){
        int x,y;UINT count;
        read(x);read(y);read(count);
        UINT start=UINT(data.size()/3),low=0,medium=0;
        size_t tileStart=extras.size(),lowEnd=tileStart,mediumEnd=tileStart;
        for(UINT i=0;i<count;i++){
            size_t beginFace=data.size();
            double lon,lat;float height;UINT faces;
            read(lon);read(lat);read(height);read(faces);
            if(faces>65536||data.size()+3*faces>768*16384)throw runtime_error("City mesh too large");
            float roof=float(ground(lon,lat))+height;
            for(UINT j=0;j<faces;j++){
                float f[7];read(f);
                data.push_back({float(lon),float(lat),roof,f[0]+(regional?2.f:0.f)});
                data.push_back({float(lon-float(lon)),float(lat-float(lat)),f[1],f[2]});
                data.push_back({f[3],f[4],f[0]==14?height:f[5],f[6]});
            }
            // Compute footprint metrics once. Only add hip roofs on convex quads.
            float area=0,longest=0,clearance=1e6f,ax=0,ay=0,bx=0,by=0;
            int walls=0;
            for(size_t k=beginFace;k<data.size();k+=3){
                if(data[k].w!=(regional?16:14))continue;
                auto a=data[k+1],b=data[k+2];
                float dx=b.x-a.z,dy=b.y-a.w,w=sqrtf(dx*dx+dy*dy);
                float cross=a.z*b.y-a.w*b.x;
                area+=.5f*cross;
                clearance=min(clearance,cross/max(.001f,w));
                walls++;
                if(w>longest){longest=w;ax=a.z;ay=a.w;bx=b.x;by=b.y;}
            }
            for(size_t k=beginFace;k<data.size();k+=3)
                if(data[k].w==(regional?16:14))data[k+2].w=area;
            if(longest>3 && extras.size()<3*58000 && extras.size()-tileStart<3*400){
                float ux=(bx-ax)/longest,uy=(by-ay)/longest;
                auto add=[&](float kind,float x,float y,float z,float span,float depth,float rise){
                    extras.push_back({float(lon),float(lat),roof+z,kind});
                    extras.push_back({float(lon-float(lon)),float(lat-float(lat)),x,y});
                    extras.push_back({ux*span,uy*span,depth,rise});
                };
                // The oriented bounding rectangle must closely fit the actual polygon.
                float depth=area/longest;
                bool rectangular=walls==4 && clearance>2 && depth>4;
                for(size_t k=beginFace;rectangular && k<data.size();k+=3){
                    if(data[k].w!=(regional?16:14))continue;
                    float x=data[k+1].z-ax,y=data[k+1].w-ay;
                    float u=x*ux+y*uy,v=y*ux-x*uy;
                    rectangular=min(abs(u),abs(u-longest))<.18f && min(abs(v),abs(v-depth))<.18f;
                }
                if(rectangular && height<8 && area<320 && longest<30){
                    add(17,(ax+bx-uy*depth)*.5f,(ay+by+ux*depth)*.5f,-.04f,longest+.22f,depth+.22f,min(2.7f,depth*.24f));
                }else if(area>190 && clearance>3.2f){
                    add(18,0,0,-.04f,3.5f,2.1f,1.15f);
                    if(longest>10)add(18,(ax+bx)*.5f,(ay+by)*.5f,-.04f,longest,.28f,.48f);
                }
                float key=float(lon)*538+float(lat)*997;
                if(height>22 && longest>8 && key-floorf(key)<(regional?.81f:.21f)){
                    int floors=int(roundf(height/3.35f));
                    for(int f=1;f<min(floors,19);f++)
                        add(19,(ax+bx)*.5f+uy*.54f,(ay+by)*.5f-ux*.54f,-height*f/floors,longest-.6f,1.2f,.24f);
                }
            }
            if(i*4<3*count)mediumEnd=extras.size();
            if(i*4<count){low=UINT(data.size()/3)-start;lowEnd=extras.size();}
            if(i*4<3*count)medium=UINT(data.size()/3)-start;
        }
        float lon=(x+.5f)*.01f,lat=(y+.5f)*.01f;
        if(extras.size()>tileStart)details.push_back({{lon,lat,lon,lat},UINT(tileStart/3),UINT(extras.size()/3),UINT((lowEnd-tileStart)/3),UINT((mediumEnd-tileStart)/3),false,false,true});
        gpu.airfieldBatches.push_back({{lon,lat,lon,lat},start,UINT(data.size()/3),low,medium,true});
    }
    region.appendScenery(gpu,data);
    if(data.size()+extras.size()<=768*16384){
        for(auto b:details){
            b.buildings+=UINT(data.size()/3);b.first+=UINT(data.size()/3);
            gpu.airfieldBatches.push_back(b);
        }
        data.insert(data.end(),extras.begin(),extras.end());
    }
    buildings=make_shared<BuildingIndex>(data);
    if(!geometryOnly&&!data.empty()){
        // 256 records per texture row, three texels per instance.
        data.resize((data.size()+767)/768*768);
        gpu.texture(22,768,int(data.size()/768),data.data(),data.size()*16,false,1,false,false,1,DXGI_FORMAT_R32G32B32A32_FLOAT);
    }
}
