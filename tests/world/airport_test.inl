// Included inside the off-screen diagnostics path in main.cpp.
if(mode=="--airport-test"){
    auto target=gpu.make({D3D12_RESOURCE_DIMENSION_TEXTURE2D,0,1440,900,1,1,gpu.format,{1,0},
                    D3D12_TEXTURE_LAYOUT_UNKNOWN,D3D12_RESOURCE_FLAG_ALLOW_RENDER_TARGET},
                    D3D12_RESOURCE_STATE_COMMON);
    const auto &airport=airfield::catalog();
    auto check=[](bool ok,string what){if(!ok)throw runtime_error("Runway test: "+what);};
    check(airport.paved(-111.97468,40.788),"legacy entry");
#include "runway_range.inl"
#include "road_regions.inl"
#include "swiss_test.inl"
    if(northAirports){
        auto invalid=airfield::definitions();
        invalid.front().entry="bad entry";
        invalid.front().name="Invalid";
        invalid.front().zone="Mountain Standard Time";
        bool rejected=false;
        try{airfield::destinations(invalid);}catch(const runtime_error&){rejected=true;}
        check(rejected,"invalid installed destination");
        vector<WaterAtlas::Run> sampleRuns={{7,4,5,9100,1},{7,6,8,9100,2}};
        istringstream malformed("4 7 1\n-1 7 2");
        rejected=false;
        try{WaterAtlas::applyExclusions(sampleRuns,malformed);}catch(const runtime_error&){rejected=true;}
        check(rejected && sampleRuns.size()==2 && sampleRuns.front().id==1,"atomic water exclusion validation");
        istringstream valid("4 7 1");
        WaterAtlas::applyExclusions(sampleRuns,valid);
        check(sampleRuns.size()==1 && sampleRuns.front().id==2,"single lake cell exclusion");
        // Exercise a superseded request, unloaded fallback and re-entry.
        auto slc=airport.at(-111.97468,40.788);
        auto slcIndex=int(slc-airport.sites.data());
        auto local=airport.select(-111.97468,40.788,{});
        check(local.find(slcIndex),"SLC admitted");
        double outer=slc->bounds.w+27000./111000;
        check(!airport.select(-111.97468,outer,{}).find(slcIndex) &&
              airport.select(-111.97468,outer,local).find(slcIndex),"pavement hysteresis");
        world.streamPavement(gpu,-112.0,41.88);
        world.streamPavement(gpu,179.99,0,true);
        check(world.pavement.slots.empty() && gpu.textures[18]->GetDesc().Width==32,"empty atlas");
        check(airport.paved(-111.97468,40.788),"unloaded pavement contact");
        world.streamPavement(gpu,-111.97468,40.788);
        check(world.pavement.find(slcIndex),"teleport pavement");
        size_t oldBytes=0,runBytes=0;
        for(auto &s:airport.sites){
            auto &g=s.network;
            if(g.mask.empty())continue;
            oldBytes+=size_t(g.width)*g.height*2;
            runBytes+=g.mask.capacity()*sizeof(airfield::GroundMap::Run)+g.rows.capacity()*sizeof(unsigned);
            vector<uint16_t> expanded(size_t(g.width)*g.height);
            g.expand(expanded.data(),g.width);
            for(int y=0;y<g.height;y+=17)for(int x=0;x<g.width;x+=31)
                check(g.sample(x,y)==expanded[y*g.width+x],"contact versus atlas");
        }
        cout<<"CPU mask storage "<<oldBytes<<" bytes expanded, "<<runBytes<<" compressed"<<endl;
        for(string id:{"kogd","kogd21","kogd17","kogd35","ksvr","ksvr34","kbtf","kbtf35",
                       "klgu","klgu35","klgu10","klgu28","khcr","khcr22","kbmc","kbmc35","kspk","kspk30",
                       "42u","42u21","ktvy","ktvy35","kenv","kenv26","kenv12","kenv30"}){
            int index=placeIndex(id);
            check(!entries::isUserEntry(index),"installed entry "+id);
            camera.enter(index,world,19.5);
            world.streamPavement(gpu,camera.lon,camera.lat,true);
            if(planet::earth::shared){
                auto start=GetTickCount64();
                do{
                    world.stream(gpu,camera.lon,camera.lat,camera.alt,false,camera.viewZoom);
                    gpu.render(target.Get(),camera.frame(world,1.6f,0));
                    check(GetTickCount64()-start<60000,"streaming timeout "+id);
                }while(world.roadWork.valid() || world.job.valid() || world.tileWork.valid() || world.patchWork.valid() || world.detailWork.valid());
                cout<<id<<" imagery windows "<<world.visibleTiles.size()<<endl;
            }
            if(id=="kbmc" && filesystem::exists("airports/WaterExclusions.txt")){
                for(auto [x,y]:{pair{16306,11624},pair{16305,11625}}){
                    double lon=(x+.5)/240.-180,lat=90-(y+.5)/240.;
                    check(!world.lakeAt(lon,lat).id && !world.lakeAt(lon+360,lat).id &&
                          !world.water(lon,lat).wet(),"Brigham City west infield");
                }
            }
            auto site=airport.at(camera.lon,camera.lat);
            check(site && !_strnicmp(site->id.c_str(),id.c_str(),site->id.size()) && site->paved(camera.lon,camera.lat),id);
            check(world.pavement.find(int(site-airport.sites.data()))!=nullptr,"resident pavement "+id);
            auto desc=gpu.textures[18]->GetDesc();
            check(desc.Width==world.pavement.width && desc.Height==world.pavement.height,"atlas dimensions "+id);
            cout<<id<<" pavement "<<desc.Width<<"x"<<desc.Height<<" maps "<<world.pavement.slots.size()<<endl;
            bool aligned=false;
            for(auto &r:site->strips){
                auto [x,s]=r.local(camera.lon,camera.lat);
                double yaw=places[index].heading*rad;
                double along=sin(yaw)*r.axis.z+cos(yaw)*r.axis.w;
                if(abs(x)>.02 || abs(along)<.99999 || s<=r.ends.y || s>=r.length()-r.ends.z)continue;
                aligned=along>0?s<r.ends.y+111:s>r.length()-r.ends.z-111;
                if(aligned)break;
            }
            check(aligned,"heading and threshold "+id);
            check(!world.water(camera.lon,camera.lat).wet(),"dry contact "+id);
            double height=world.ground(camera.lon,camera.lat);
            check(abs(height-site->grade(camera.lon,camera.lat,0))<.05,"runway grade "+id);
            gpu.render(target.Get(),camera.frame(world,1.6f,0));
            dump(gpu,target,"build/"+id+".rgba");
            if(id.size()==site->id.size()){
                camera.alt+=920;
                camera.pitch=-.78;
                gpu.render(target.Get(),camera.frame(world,1.6f,0));
                dump(gpu,target,"build/"+id+"-overview.rgba");
            }
            cout<<id<<" runway contact "<<height<<" m"<<endl;
        }
        return 0;
    }
    for(string id:{"sandynorth","sandysouth","stacknorth","stacksouth","stackeast","stackwest","airportover","airportunder","i15orem","i15draper","i15south","i15provo","beltwest","belteast","beltreturn","sr92","afcanyon","alpineloop","centerstreet","university","slceast","riverbend","cottonwood","kslcroad","parleys","bigwood","littlewood","kpvuroad","canyon","deercreek","heberroad"}){
        camera.enter(placeIndex(id),world,19.5);
        check(roads::atlas().paved(camera.lon,camera.lat)&&!world.water(camera.lon,camera.lat).wet(),"road entry "+id);
        vector<double> times;
        for(int i=0;i<16;i++){
            double ms=gpu.render(target.Get(),camera.frame(world,1.6f,0));
            if(i>=4)times.push_back(ms);
        }
        sort(times.begin(),times.end());
        cout<<id<<" 1440x900 GPU median "<<times[6]<<" ms"<<endl;
        dump(gpu,target,"build/"+id+".rgba");
    }
    // Traverse the lower lanes across both decks, including the median.
    auto &utah=roads::atlas();
    auto under=[&](string id,double lon,double lat,double slope){
        int crossings=0;
        bool inside=false;
        for(int tick=-550;tick<=550;tick++){
            double m=tick*.1;
            double x=lon+m/utah.eastScale,y=lat+m*slope/utah.northScale;
            double h=world.ground(x,y);
            auto deck=utah.flyover(x,y,h+10);
            if(deck.height){
                if(!inside)crossings++;
                check(deck.height-h>6.9 && abs(world.surfaceAt(x,y,h+.5)-h)<.001,id+" clearance");
                check(utah.material(x,y,true)==roads::Atlas::Material::Paved,id+" lower pavement "+to_string(m));
                check(!utah.barrier(x,y,h+.5,.5).depth,id+" lower barrier");
            }
            inside=deck.height>0;
        }
        check(crossings==2,id+" paired spans "+to_string(crossings));
        camera.lon=lon-50/utah.eastScale;
        camera.lat=lat-50*slope/utah.northScale;
        camera.alt=world.ground(camera.lon,camera.lat)+1.6;
        camera.pitch=.03;camera.yaw=atan2(1.,slope);
        gpu.render(target.Get(),camera.frame(world,1.6f,0));
        dump(gpu,target,"build/under-"+id+".rgba");
    };
    under("9000",-111.90038,40.587924,0);
    under("9000west",-111.90038,40.58811,.01);
    under("sego",-111.89995,40.56970,-.022);
    under("wasatch",-111.905,40.605939,0);
    under("center",-111.90596,40.61089,.05);
    under("7200",-111.9041,40.62072,-.04);
    under("5300",-111.9017,40.654652,.12);
    under("4500",-111.9015,40.674387,.01);
    under("california",-111.9494,40.74043,0);
    under("belt",-111.9049,40.63486,-.13);
    under("airport",-111.9506,40.765415,.084);
    under("airportwest",-111.9506,40.765569,.079);
    under("beltwest",-111.9049,40.636228,-.01);
    under("5300west",-111.9017,40.654825,.115);
    under("4500west",-111.9015,40.67456,0);
    under("californiawest",-111.9494,40.740531,0);
    for(auto [name,minimum]:map<string,int>{{"parleys",25000},{"bigwood",25000},{"littlewood",25000},
        {"northbound",40000},{"southbound",40000},{"i15north",17000},{"i15south",17000},
        {"belt",22800},{"beltreturn",22800},{"alpine",22500}}){
        ifstream path("data/"+name+"-route.bin",ios::binary);
        double x,y,last=0,peak=0,gap=0,lastSlope=0,bump=0;
        int lifted=0,spans=0;
        bool elevated=false;
        int samples=0,miss=0,wet=0,holes=0,blocked=0,deep=0;
        double prevX=0,prevY=0;
        bool freeway=name.starts_with("i15")||name.starts_with("belt")||name.ends_with("bound");
        auto &atlas=roads::atlas();
        while(path.read(reinterpret_cast<char*>(&x),8).read(reinterpret_cast<char*>(&y),8)){
            auto col=world.water(x,y);
            if(col.wet())wet++;
            if(!atlas.paved(x,y))miss++;
            if(atlas.recess(x,y)>.04&&!atlas.onDeck(x,y))holes++;
            auto h=atlas.surface(x,y,0);
            check(h.complete,name+" spline coverage "+to_string(samples));
            gap=max(gap,abs(h.height-atlas.grade(x,y,0)));
            if(atlas.barrier(x,y,h.height+.4,1.1).depth>0)blocked++;
            auto top=atlas.flyover(x,y,h.height+10);
            double travel=col.level;
            bool sandy=y>40.565&&y<40.625;
            if((name.starts_with("i15") && y>40.565) || (name.ends_with("bound")&&sandy) ||
               (name.starts_with("belt")&&x< -111.94)){
                if(top.height){
                    travel=top.height;
                    if(!elevated)spans++;
                    check(abs(world.surfaceAt(x,y,last+.55)-top.height)<.01,name+" approach");
                }
                elevated=top.height>0;
                if(top.height>h.height+5){
                    check(abs(world.surfaceAt(x,y,top.height+.45)-top.height)<.001,name+" upper support");
                    check(!atlas.barrier(x,y,top.height+.5,.5).depth,name+" upper barrier");
                    lifted++;
                }
            }
            if(name.starts_with("i15")&&abs(y-40.558972)<.00009){
                check(top.height-h.height>6.8&&atlas.material(x,y,true)==roads::Atlas::Material::Paved,"10600 clearance");
                check(abs(world.surfaceAt(x,y,h.height+.6)-h.height)<.01,"10600 lower support");
            }
            if(freeway && samples){
                // Test outer lane tracks across staggered overpass approaches.
                double dx=(x-prevX)*atlas.eastScale,dy=(y-prevY)*atlas.northScale;
                double len=hypot(dx,dy);
                if(len>.1)for(double offset:{-9.,-7.2,-5.4,-3.6,-1.8,1.8,3.6,5.4,7.2,9.}){
                    double u=x+offset*dy/len/atlas.eastScale,v=y-offset*dx/len/atlas.northScale;
                    if(atlas.recess(u,v)>.04&&!atlas.onDeck(u,v)&&atlas.paved(u,v))holes++;
                }
            }
            prevX=x;prevY=y;
            if(freeway && atlas.recess(x,y)>5 && atlas.onDeck(x,y)){
                if(!deep){
                    check(abs(world.surfaceAt(x,y,h.height+.5)-h.height)<.001 && world.surfaceAt(x,y,h.height-4)<h.height-4.9,name+" overpass levels");
                    camera.lon=x;camera.lat=y;camera.alt=h.height+36;
                    camera.translate(0,-45);
                    camera.pitch=-.65;camera.yaw=0;
                    gpu.render(target.Get(),camera.frame(world,1.6f,0));
                    dump(gpu,target,"build/overpass-"+name+".rgba");
                }
                deep++;
            }
            if(samples){
                double slope=(travel-last)*.5;
                if(samples>1)bump=max(bump,abs(slope-lastSlope));
                lastSlope=slope;
                peak=max(peak,abs(slope));
            }
            samples++;
            last=travel;
        }
        cout<<name<<" samples "<<samples<<" wet "<<wet<<" unpaved "<<miss<<" holes "<<holes
            <<" barriers "<<blocked<<" elevated samples "<<deep<<" grade "<<peak*100<<"% slope change "<<bump<<" mesh gap "<<gap<<endl;
        if(name.starts_with("i15")||name.starts_with("belt"))check(lifted>200&&spans==(name.starts_with("i15")?8:2),name+" elevated lanes "+to_string(spans));
        check(!freeway||deep>0,name+" missing overpasses");
        check(samples>minimum&&!blocked&&!wet&&!miss&&!holes&&peak<.15&&gap<(name=="alpine"?.05:.03)&&bump<.03,name+" continuity");
    }
    ifstream route("data/provo-route.bin",ios::binary);
    {
        double x,y,last=0,peak=0;
        int samples=0,miss=0,wet=0;
        while(route.read(reinterpret_cast<char*>(&x),8).read(reinterpret_cast<char*>(&y),8)){
            if(samples==8254||samples==16064||samples==16107||samples==1374||samples==14045){
                camera.lon=x;camera.lat=y;
                camera.alt=world.ground(x,y)+(samples==16107?42:2.1);
                camera.pitch=samples==16107?-.66:-.1;
                double nextX,nextY;
                auto position=route.tellg();
                route.seekg(16*3,ios::cur);
                route.read(reinterpret_cast<char*>(&nextX),8).read(reinterpret_cast<char*>(&nextY),8);
                route.seekg(position);
                camera.yaw=atan2((nextX-x)*84900,(nextY-y)*111060);
                if(samples==16107){
                    check(roads::atlas().recess(x,y)>5 && roads::atlas().onDeck(x,y),"bridge clearance");
                    double top=world.ground(x,y);
                    check(world.surfaceAt(x,y,top+.5)==top && world.surfaceAt(x,y,top-4)<top-5,"bridge levels");
                    camera.translate(0,-48);
                    camera.yaw=0;
                }
                if(samples==8254)camera.yaw+=.48;
                gpu.render(target.Get(),camera.frame(world,1.6f,0));
                dump(gpu,target,"build/road"+to_string(samples)+".rgba");
            }
            if(roads::atlas().recess(x,y)>.4)
                check(roads::atlas().onDeck(x,y),"route bridge footprint "+to_string(samples));
            auto col=world.water(x,y);
            if(col.wet())wet++;
            if(!roads::atlas().paved(x,y))miss++;
            if(samples++)peak=max(peak,abs(col.level-last)/2);
            last=col.level;
        }
        cout<<"Road route samples "<<samples<<" wet "<<wet<<" unpaved "<<miss<<" peak grade "<<peak*100<<"%"<<endl;
        check(samples>25000&&!wet&&!miss&&peak<.12,"Provo to Heber continuity");
    }
    const auto &slc=*airport.at(-111.97468,40.788);
    for(string id:{"kpvu","kpvu31","kpvu18","kpvu36","provo"}){
        camera.enter(placeIndex(id),world,19.5);
        world.streamPavement(gpu,camera.lon,camera.lat,true);
        if(id!="provo"){
            auto site=airport.at(camera.lon,camera.lat);
            check(site&&site->id=="KPVU"&&site->paved(camera.lon,camera.lat),"Provo start "+id);
            if(id=="kpvu")for(auto &r:site->strips){
                double previous=0,peak=0;
                for(int i=0;i<=int(2*r.length());i++){
                    auto [x,y]=r.point(0,i*.5);
                    double h=world.ground(x,y);
                    check(!world.water(x,y).wet()&&h>1368&&h<1372,"KPVU elevation "+r.name);
                    if(i)peak=max(peak,abs(h-previous)*2.);
                    previous=h;
                }
                cout<<"KPVU "<<r.name<<" grade "<<peak*100<<"%"<<endl;
                check(peak<.035,"KPVU centreline "+r.name);
            }
        }
        gpu.render(target.Get(),camera.frame(world,1.6f,0));
        dump(gpu,target,"build/"+id+".rgba");
        if(id=="provo"){
            check(any_of(gpu.airfieldBatches.begin(),gpu.airfieldBatches.end(),[](auto &batch){
                return batch.city&&batch.bounds.y<40.3&&batch.first>batch.buildings;
            }),"Provo city tiles");
            vector<double> times;
            for(int i=0;i<24;i++){
                double ms=gpu.render(target.Get(),camera.frame(world,1.6f,0));
                if(i>=6)times.push_back(ms);
            }
            sort(times.begin(),times.end());
            cout<<"Provo downtown 1440x900 GPU median "<<times[9]<<" ms"<<endl;
            camera.lon=-111.895;camera.lat=40.755;
            camera.alt=world.ground(camera.lon,camera.lat)+325;
            gpu.render(target.Get(),camera.frame(world,1.6f,0));
            dump(gpu,target,"build/utah-slc.rgba");
        }
        if(id=="kpvu"){
            camera.alt+=880;camera.pitch=-.65;
            gpu.render(target.Get(),camera.frame(world,1.6f,0));
            dump(gpu,target,"build/pvu-overview.rgba");
        }
    }
    vector<Frame> frames;
    camera.enter(placeIndex("runway"),world,19.5);
    world.streamPavement(gpu,camera.lon,camera.lat,true);
    fleet::Session testCar("Roadster",camera,world);
    for(auto &r:slc.strips){
        double length=r.length(),half=r.limits.y;
        for(int i=0;i<=500;i++){
            double s=i*length/500;
            auto [lon,lat]=r.point(0,s);
            auto hit=world.contact(lon,lat);
            check(abs(hit.height-r.profile(0,s))<.001 && hit.normal.y>.999,r.name+" centre");
            for(double sign:{-1.,1.}){
                auto [x,y]=r.point(sign*half,s);
                check(abs(world.ground(x,y)-hit.height+half*r.limits.w)<.001,r.name+" crown");
                if(i==0||i==500)continue;
                check(testCar.material(x,y)==dyn::Surface::Pavement,r.name+" grip");
                auto [u,v]=r.point(sign*(half+r.limits.z+.1),s);
                check((testCar.material(u,v)==dyn::Surface::Pavement)==slc.network.paved(u,v),r.name+" verge or exit");
            }
        }
        auto capture=[&](string label,double x,double s,double h,double pitch,bool reverse){
            auto [lon,lat]=r.point(x,s);
            Camera c;
            c.lon=lon;c.lat=lat;c.alt=world.ground(lon,lat)+h;
            c.pitch=pitch*rad;c.yaw=atan2(r.axis.z,r.axis.w)+(reverse?180*rad:0);
            auto f=c.frame(world,1.6f,0);
            gpu.render(target.Get(),f);
            dump(gpu,target,"build/kslc-"+label+".rgba");
            return f;
        };
        if(r.name=="16L/34R"){
            check(r.guidance[0].side==-1 && r.guidance[0].approach=="ALSF2","16L lighting");
            for(int delta:{-1,0,1}){
                auto [x,y]=r.point(0,-800);
                Camera c;
                c.lon=x;c.lat=y;c.hour=7;
                c.alt=r.heights.x+16+800*tan(3*rad)+delta*17;
                c.pitch=-3*rad;c.yaw=atan2(r.axis.z,r.axis.w);
                gpu.render(target.Get(),c.frame(world,1.6f,0));
                string image="build/papi-"+to_string(delta+1)+".rgba";
                dump(gpu,target,image);
                auto pixels=readFile(image);
                // Fixed 1440x900 camera. Find the brightest pixel in each lamp column.
                for(int j=0;j<4;j++){
                    int red=0,green=0;
                    for(int y=420;y<479;y++)for(int x=674+j*6;x<=678+j*6;x++){
                        size_t at=(1440*y+x)*4;
                        if(int(uint8_t(pixels[at]))>red){
                            red=uint8_t(pixels[at]);green=uint8_t(pixels[at+1]);
                        }
                    }
                    check(red>150 && (green>red*.65)==(j<2*(delta+1)),"PAPI colour "+image);
                }
            }
        }
        auto slash=r.name.find('/');
        capture(r.name.substr(0,slash),0,-85,44,-14,false);
        capture(r.name.substr(slash+1),0,length+85,44,-14,true);
        if(r.name=="16L/34R" || r.name=="16R/34L"){
            auto label=r.name.substr(0,slash);
            frames.push_back(capture(label+"-low",1,263,2.1,-8,false));
            capture(label+"-close",2,290,1.3,-36,false);
            capture(label+"-over",0,-40,280,-51,false);
        }
        cout<<r.name<<" "<<length<<" m passed"<<endl;
    }
    check(frames.size()==2,"KSLC parallels");
    auto taxiView=[&](string name,double x,double y,double yaw,double agl,double pitch){
        auto [lon,lat]=slc.network.position(x,y+128);
        Camera c;
        if(name=="night")c.hour=7;
        c.lon=lon;c.lat=lat;c.yaw=(yaw-5.04)*rad;c.pitch=pitch*rad;
        c.alt=world.ground(lon,lat)+agl;
        auto f=c.frame(world,1.6f,0);
        gpu.render(target.Get(),f);
        if(name=="hold" || name=="apron")frames.push_back(f);
        dump(gpu,target,"build/taxi-"+name+".rgba");
    };
    taxiView("direction",1936,1720,180,2,-2);
    taxiView("concourse",1440,2120,180,64,-14);
    taxiView("terminal",1430,2330,0,570,-73);
    taxiView("hold",2094,836,90,2.1,-10);
    taxiView("sign",2066,836,66,2,-4);
    taxiView("junction",1936,1930,0,66,-36);
    taxiView("exit",2200,836,270,135,-50);
    taxiView("night",1936,1930,0,66,-36);
    taxiView("apron",966,2317,90,2.1,-9);
    taxiView("west",508,1350,180,160,-30);
    int verges=0,exits=0;
    for(int i=0;i<3650;i++){
        auto [lon,lat]=slc.network.position(2160,328+i);
        if(slc.network.paved(lon,lat))exits++;else verges++;
    }
    check(exits>200 && verges>1000,"mixed pavement along 16L");
    double previous=0;
    for(int i=0;i<=2360;i++){
        auto [lon,lat]=slc.network.position(2017+i*.1,964);
        auto z=world.contact(lon,lat);
        if(i<=1830)check(testCar.material(lon,lat)==dyn::Surface::Pavement,"H11 exit gap");
        if(i>0 && i<=1830)check(abs(z.height-previous)<.006 && z.normal.y>.998,"H11 grade");
        previous=z.height;
    }
    for(auto id:{"kslch11","kslcapron","kslcfoxtrot"}){
        Camera c;
        c.enter(placeIndex(id),world,19.5);
        check(slc.network.paved(c.lon,c.lat),string(id)+" entry on pavement");
    }
    auto benchmark=[&](){
        for(auto &frame:frames){
            vector<double> times;
            for(int j=0;j<80;j++){
                double ms=gpu.render(target.Get(),frame);
                if(j>=15)times.push_back(ms);
            }
            sort(times.begin(),times.end());
            cout<<" "<<times[32]<<" ms";
        }
        cout<<endl;
    };
    cout<<"Views: 16L, 16R, H11, terminal apron"<<endl;
    cout<<"1440x900 pavement GPU";benchmark();
    XMFLOAT4 empty[7]={{180,90,-180,-90}};
    gpu.texture(16,7,1,empty,sizeof(empty),false,1,false,false,1,DXGI_FORMAT_R32G32B32A32_FLOAT);
    cout<<"1440x900 imagery GPU";benchmark();
    airfield::catalog().uploadPavement(gpu,gpu.runwayDetail,world.pavement);
    for(string id:{"F15D","Corvette","R44"}){
        if(!filesystem::is_directory("vehicles/"+id)) continue;
        camera.enter(placeIndex(id=="Corvette"?"kslc34l":"kslc16l"),world,19.5);
        fleet::Session vehicle(id,camera,world);
        for(int j=0;j<180;j++)vehicle.advance(1./60,world);
        auto &origin=vehicle.origin;
        double agl=origin.alt-world.ground(origin.lon,origin.lat);
        cout<<id<<" after 3 s "<<agl<<" m AGL"<<endl;
        check(agl>0 && agl<5 && airport.paved(origin.lon,origin.lat),id+" ground contact");
        vehicle.orbit=.62;
        vehicle.elevation=.25;
        vehicle.draw(camera,gpu,world,false);
        gpu.render(target.Get(),camera.frame(world,1.6f,3));
        dump(gpu,target,"build/kslc-"+id+".rgba");
    }
    return 0;
}
