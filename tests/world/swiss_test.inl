if(swissTest){
    check(planet::earth::shared,"Swiss scenery requires Shared");
    check(scenery::RegionalDEM::at(8.54,47.37)!=nullptr,"Swiss survey missing");
    check(world.water(8.549,47.348).wet(),"Lake Zurich");
    check(!world.water(8.54,47.378).wet(),"Zurich station");
    size_t wetSpans=0;
    for(size_t i=size_t(roads::Region::FirstCity);i<size(roads::layouts);++i){
        auto id=roads::Region(i);
        if(!string_view(roads::layout(id).folder).starts_with("data/swiss/"))continue;
        check(roads::available(id),"missing city "+string(roads::layout(id).folder));
        auto &a=roads::atlas(id);
        auto packed=a.compactIndex();
        check(packed[0]==a.eastScale && packed[1]==a.northScale &&
              packed[2]==a.side && packed[3]==a.rows && packed[4]==unsigned(roads::Divider::White),"city projection "+a.folder);
        size_t pages=0;
        for(int y=0;y<a.rows;++y)for(int x=0;x<a.side;++x){
            unsigned block=packed.at(5+(y/8)*(a.side/8)+x/8);
            unsigned key=block?packed.at(block+(y&7)*8+(x&7)):0;
            if(key!=a.index[y*a.side+x])check(false,"city road directory "+a.folder);
            pages+=key!=0;
        }
        check(pages>0,"empty road network "+a.folder);
        for(auto &[cell,tris]:a.spans){
            for(auto &tri:tris){
                double lon=a.west+(tri.a.x+tri.b.x+tri.c.x)/(3*a.eastScale);
                double lat=a.south+(tri.a.y+tri.b.y+tri.c.y)/(3*a.northScale);
                auto column=world.water(lon,lat);
                auto deck=a.flyover(lon,lat,1e6);
                if(!column.wet() || deck.height<column.level+1.2)continue;
                check(abs(world.surfaceAt(lon,lat,deck.height)-deck.height)<.01,"bridge contact");
                check(!a.flyover(lon,lat,column.level).height,"under-bridge clearance");
                ++wetSpans;
                break;
            }
        }
        cout<<a.folder<<pages<<" road pages verified"<<endl;
    }
    check(wetSpans>0,"missing raised river crossings");
    cout<<wetSpans<<" bridge cells over water"<<endl;
    filesystem::create_directories("build/swiss");
#include "swiss_dem_test.inl"
#include "swiss_road_contact.inl"
    for(string id:{"lszh","lszh34","lszh14","lszh32","lszh10","lszh28","kloten","zurichfield","zurich","lucerne",
                   "eiger","delta-view","canal-view","brienz-view","lauterbrunnen","aletsch","matterhorn","furka","gotthard","tremola","furkaroad","seestrasse","zurich"}){
        int index=placeIndex(id.ends_with("-view")?"eiger":id);
        camera.enter(index,world,11);
        if(id=="delta-view"){camera.lon=7.834949;camera.lat=46.670801;camera.alt=915;}
        if(id=="canal-view"){camera.lon=7.8644976067;camera.lat=46.6902837259;camera.alt=578.802;}
        if(id=="brienz-view"){camera.lon=7.891;camera.lat=46.6899;camera.alt=850;}
        world.motion={};
        auto start=GetTickCount64();
        do{
            world.stream(gpu,camera.lon,camera.lat,camera.alt,false,camera.viewZoom);
            check(GetTickCount64()-start<60000,"streaming timeout "+id);
            Sleep(2);
        }while(world.roadWork.valid() || world.pavementWork.valid() || world.job.valid() ||
               world.tileWork.valid() || world.patchWork.valid() || world.detailWork.valid());
        verifySurvey(id,camera.lon,camera.lat);
        auto h=world.ground(camera.lon,camera.lat);
        check(isfinite(h) && h>300 && h<4700,"elevation "+id);
        check(abs(h-world.ground(camera.lon+360,camera.lat))<.02,"longitude wrap "+id);
        check(world.residentRoads==roads::regionAt(camera.lon,camera.lat,true,world.residentRoads),"city residency "+id);
        if(id=="tremola" || id=="furkaroad" || id=="seestrasse"){
            auto &a=roads::atlas(camera.lon,camera.lat);
            double last=0,peak=0;
            for(int m=-8;m<=8;++m){
                double x=camera.lon+m*sin(places[index].heading*rad)/a.eastScale;
                double y=camera.lat+m*cos(places[index].heading*rad)/a.northScale;
                check(a.paved(x,y) && !world.water(x,y).wet(),"dry pavement "+id);
                double z=world.contact(x,y).height;
                if(m>-8)peak=max(peak,abs(z-last));
                last=z;
            }
            cout<<id<<" maximum rise per metre "<<peak<<endl;
            check(peak<.18,"approach grade "+id);
        }
        if(id.starts_with("lszh")){
            auto site=airport.at(camera.lon,camera.lat);
            check(site && site->id=="LSZH" && site->paved(camera.lon,camera.lat),"paved "+id);
            check(world.pavement.find(int(site-airport.sites.data()))!=nullptr,"resident pavement "+id);
            check(!world.water(camera.lon,camera.lat).wet() && abs(h-site->grade(camera.lon,camera.lat,0))<.05,"runway grade "+id);
        }
        cout<<id<<" ground "<<h<<" m, windows "<<world.visibleTiles.size()<<endl;
        gpu.render(target.Get(),camera.frame(world,1.6f,0));
        dump(gpu,target,"build/swiss/"+id+".rgba");
        if(id=="canal-view" && scenery::RiverPatch::at(camera.lon,camera.lat) && gpu.riverGrid.z>0){
            auto original=camera;
            camera.lon=7.8644976067;camera.lat=46.6902837259;
            camera.alt=578.802;camera.yaw=102.62*rad;camera.pitch=-29.884*rad;
            auto grid=gpu.riverGrid;
            auto selectGround=[&](int on){gpu.riverGrid=on?grid:XMFLOAT4{};};
            auto frame=camera.frame(world,1.6f,0);
            auto bankView=[&](int on){
                selectGround(on);
                gpu.render(target.Get(),frame);
                string path="build/swiss/river-"+to_string(on)+".rgba";
                dump(gpu,target,path);
                return readFile(path);
            };
            auto coarse=bankView(0),refined=bankView(1);
            check(coarse!=refined,"river overlay on/off");
            const char *groundLabel="Interlaken river vs DEM1";
#include "tests/rendering/ground_benchmark.inl"
            selectGround(1);
            camera=original;
        }
        if(id=="seestrasse" || id=="furkaroad"){
            auto saved=gpu.weather.ground;
            auto &g=gpu.weather.ground;
            g.mode=2;g.snow=0;g.radius=0;
            auto frame=camera.frame(world,1.6f,0);
            auto roadView=[&](int percent){
                g.wet=percent*.01f;
                gpu.render(target.Get(),frame);
                string path=string("build/swiss/")+(id=="seestrasse"?"road-":"furka-road-")+to_string(percent)+".rgba";
                dump(gpu,target,path);
                return readFile(path);
            };
            auto dry=roadView(0),damp=roadView(40),wet=roadView(100);
            check(dry!=damp && damp!=wet && dry!=wet,"road wetness progression");
            auto selectGround=[&](int on){g.wet=float(on);};
            const char *groundLabel=id=="seestrasse"?"Seestrasse wet vs dry":"Furka wet vs dry";
#include "tests/rendering/ground_benchmark.inl"
            gpu.weather.ground=saved;
        }
    }
    return 0;
}
