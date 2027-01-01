{
    for(string pack:{"maui","molokai-lanai","oahu","kauai","big"}){
        bool paired=pack=="molokai-lanai",kauai=pack=="kauai",oahu=pack=="oahu",big=pack=="big";
        if(paired){
            world.streamRoads(gpu,-157.15,21.2);
            if(world.residentRoads!=roads::Region::MolokaiLanai)throw runtime_error("Unexpected channel reload");
        }
        if(kauai){
            world.streamRoads(gpu,-158.8,21.9);
            if(world.residentRoads!=roads::Region::Oahu)throw runtime_error("Oahu channel reload");
        }
        const auto &atlas=paired?roads::atlas(-157.1,21.1):kauai?roads::atlas(-159.4,22):big?roads::atlas(-155.5,19.7):oahu?roads::atlas(-157.85,21.3):roads::atlas(-156.4,20.8);
        world.streamRoads(gpu,atlas.west+.4,atlas.south+.4);
        size_t faces=0;
        for(auto &batch:gpu.airfieldBatches)
            if(batch.city&&abs(batch.bounds.x-atlas.west)<atlas.side/4096.+.01)faces+=batch.first-batch.buildings;
        cout<<pack<<" building faces "<<faces<<endl;
        if(faces<(paired?40000:100000))throw runtime_error("Missing island buildings");
        for(string id:paired?vector<string>{"molokaicoast","phmkroad","molokairoad","halawaroad","maunaloaroad","phnyroad","lanairoad","maneleroad"}:kauai?vector<string>{"kuhio","phliroad","hanaleiroad","poipuroad","waimearoad","kokeeroad","kauai"}:big?vector<string>{"phkoroad","saddleroad","phtoroad","keabase","keagravel","keasummit"}:oahu?vector<string>{"kalakaua","phnlroad","h1road","paliroad","nimitzroad","waikikiroad","oahu"}:vector<string>{"mauisouth","phogroad","hanaroad","summitroad","kiheiroad","maui"}){
            camera.enter(placeIndex(id),world,22);
            if(id!=pack && (atlas.material(camera.lon,camera.lat)==roads::Atlas::Material::None||world.water(camera.lon,camera.lat).wet()))
                throw runtime_error("Island driving entry "+id);
            if(id=="oahu"){camera.lon=-157.865;camera.lat=21.3;camera.alt=430;camera.pitch=-.48;camera.yaw=1.1;}
            if(id=="maui"){
                camera.lon=-156.468;camera.lat=20.88;camera.alt=400;camera.pitch=-.55;
            }
            auto frame=camera.frame(world,1.6f,0);
            vector<double> times;
            for(int i=0;i<24;i++){
                double t=gpu.render(target.Get(),frame);
                if(i>=5)times.push_back(t);
            }
            sort(times.begin(),times.end());
            cout<<id<<" GPU median "<<times[9]<<" ms"<<endl;
            dump(gpu,target,"build/"+pack+"-"+id+".rgba");
        }
        bool failed=false;
        for(string name:paired?vector<string>{"eastmolokai","maunaloa","lanaicity","manele"}:kauai?vector<string>{"hanalei","poipu","waimea"}:big?vector<string>{"saddle","maunakea"}:oahu?vector<string>{"pali","waikiki","honolulu"}:vector<string>{"hana","summit","kihei"}){
            ifstream in(atlas.folder+name+"-route.bin",ios::binary);
            double x,y,prev=0,grade=0,gap=0;
            int compacted=0,count=0,wet=0,miss=0,holes=0;
            while(in.read(reinterpret_cast<char*>(&x),8).read(reinterpret_cast<char*>(&y),8)){
                if(paired && roads::regionAt(x,y,true,roads::Region::Maui)!=roads::Region::MolokaiLanai)
                    throw runtime_error("Island road pack mismatch "+name);
                auto col=world.water(x,y);
                wet+=col.wet();
                auto surface=atlas.material(x,y);
                miss+=surface==roads::Atlas::Material::None;
                compacted+=surface==roads::Atlas::Material::Compacted;
                holes+=atlas.recess(x,y)>.04&&!atlas.onDeck(x,y);
                auto z=atlas.surface(x,y,0);
                if(!z.complete)throw runtime_error("Missing road grade "+name);
                gap=max(gap,abs(z.height-atlas.grade(x,y,0)));
                if(count++)grade=max(grade,abs(col.level-prev)*.5);
                prev=col.level;
            }
            cout<<name<<" stations "<<count<<" wet "<<wet<<" compacted "<<compacted<<" missing "<<miss<<" holes "<<holes
                <<" peak grade "<<grade*100<<"% gap "<<gap<<endl;
            if(name=="eastmolokai"||name=="maunaloa")failed|=compacted<100;
            if(name=="maunakea")failed|=compacted<2000||prev<4000;
            failed|=count<(paired?(name=="eastmolokai"?28000:name=="maunaloa"?7000:name=="manele"?8300:3200):kauai?(name=="hanalei"?24000:name=="poipu"?11500:33000):big?(name=="saddle"?63000:11000):oahu?(name=="pali"?12500:name=="waikiki"?7300:3900):10000)||wet||miss||holes||grade>.2||gap>.06;
        }
        if(failed)throw runtime_error(pack+" road continuity");
    }
    world.streamRoads(gpu,-111.98,40.78);
    if(world.residentRoads!=roads::Region::Utah||none_of(gpu.airfieldBatches.begin(),gpu.airfieldBatches.end(),
        [](const auto &batch){return batch.city && batch.bounds.x> -113;}))
        throw runtime_error("Utah scenery reload");
    world.streamRoads(gpu,-156.44,20.89);
    if(world.residentRoads!=roads::Region::Maui||none_of(gpu.airfieldBatches.begin(),gpu.airfieldBatches.end(),
        [](const auto &batch){return batch.city && batch.bounds.x< -150;}))
        throw runtime_error("Maui scenery reload");
}
