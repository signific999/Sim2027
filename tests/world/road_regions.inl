// Included in the offscreen --airport-test diagnostics. Fixture positions
// come from the source OSM graph, independently of the packed road index.
if(roadRegions || hawaiiRoads)check(planet::earth::shared,"road region test requires Shared");
if(roadRegions){
    auto &regions=roads::extensions();
    check(!regions.tiles.empty(),"install the supplemental Utah road pack");
    {
        string root="build/road-probes-"+to_string(GetCurrentProcessId())+"-"+to_string(GetTickCount64())+"/";
        check(filesystem::create_directory(root),"road probe scratch directory");
        check(roads::RoadRegions(root).tiles.empty(),"optional road pack absent");
        filesystem::create_directory(root+"0_0");
        ofstream(root+"index.txt")<<"0 0\n-65 0\n";
        ofstream(root+"0_0/roads.bin",ios::binary)<<"truncated";
        check(roads::RoadRegions(root).tiles.empty(),"invalid road pack fallback");
        filesystem::remove(root+"0_0/roads.bin");
        filesystem::remove(root+"0_0");
        filesystem::remove(root+"index.txt");
        filesystem::remove(root);
    }
    check(!regions.at(-65,0) && !regions.at(64,0),"road region bounds");
    check(regions.select(179.9,0,512,{}).empty(),"uncovered location");
}
if(roadRegions || hawaiiRoads){
    ifstream probes(hawaiiRoads?"tests/world/hawaii_roads.txt":"tests/world/road_regions.txt");
    check(bool(probes),"missing road region probes");
    array<bool,size(roads::layouts)> visited{};
    int locations=0,samples=0,failed=0;
    for(string line;getline(probes,line);){
        if(line.empty() || line.front()=='#')continue;
        string label;
        double lon,lat,heading;
        istringstream row(line);
        check(bool(row>>label>>lon>>lat>>heading),"invalid road probe "+line);
        ++locations;
        auto region=roads::regionAt(lon,lat);
        check((region!=roads::Region::Utah)==hawaiiRoads,"missing or unexpected region "+label);
        visited[size_t(region)]=true;
        auto &layout=roads::layout(region);
        if(roadRegions)for(int budget:{64,128,256,512}){
            auto &regions=roads::extensions();
            auto selected=regions.select(lon,lat,budget,{});
            check(selected==regions.select(lon+360.,lat,budget,{}),"wrapped road selection "+label);
            size_t bytes=2*regions.MiB;
            for(auto index:selected)bytes+=regions.tiles.at(index).bytes;
            check(bytes<=budget*regions.MiB && selected.size()<=24,"road residency budget "+label);
        }
        int missed=0,wet=0;
        double maxStep=0,previous=0;
        // Each selected straight source segment is at least 16 m long.
        // Query both directions, including points between terrain posts.
        for(int m=-6;m<=6;++m){
            double x=lon+m*sin(heading*rad)/layout.eastScale,y=lat+m*cos(heading*rad)/layout.northScale;
            if(!roads::region(x,y) || !roads::atlas(x,y).paved(x,y))++missed;
            auto column=world.water(x,y);
            if(column.wet())++wet;
            auto contact=world.contact(x,y);
            check(isfinite(contact.height) && isfinite(contact.normal.y) && contact.normal.y>0,
                  "invalid road contact "+label);
            check(abs(contact.height-world.contact(x+360,y).height)<.01,"wrapped road contact "+label);
            if(m!=-6)maxStep=max(maxStep,abs(contact.height-previous));
            previous=contact.height;
            ++samples;
        }
        cout<<"Road "<<label<<" missing "<<missed<<" wet "<<wet<<" max rise/m "<<maxStep<<endl;
        if(missed || wet || maxStep>.15)++failed;
    }
    cout<<"Road probes "<<locations<<" locations "<<samples<<" samples "<<failed<<" failures"<<endl;
    if(hawaiiRoads){
        for(auto id:{roads::Region::Maui,roads::Region::Oahu,roads::Region::BigIsland,
                     roads::Region::Kauai,roads::Region::MolokaiLanai}){
            check(visited[size_t(id)],string("missing island probes ")+roads::layout(id).folder);
            auto &a=roads::atlas(id);
            auto packed=a.compactIndex();
            size_t entries=size_t(a.side)*a.rows,header=entries/64;
            check(a.side%8==0 && a.rows%8==0 && a.index.size()==entries && packed.size()>=header,
                  "invalid island road directory "+a.folder);
            for(int y=0;y<a.rows;y+=8)for(int x=0;x<a.side;x+=8){
                size_t offset=packed[(y/8)*(a.side/8)+x/8];
                if(offset && (offset<header || offset+64>packed.size()))
                    check(false,"island road block out of range "+a.folder);
                for(int j=0;j<8;++j)for(int i=0;i<8;++i){
                    unsigned key=offset?packed[offset+j*8+i]:0u;
                    if(key!=a.index[(y+j)*a.side+x+i])
                        check(false,"island road page mismatch "+a.folder+to_string(x+i)+","+to_string(y+j));
                }
            }
            cout<<a.folder<<entries<<" road pages matched, "<<packed.size()*4<<" packed bytes"<<endl;
        }
        check(locations==12 && !failed,"Hawaii road coverage, water or grade");
        return 0;
    }
    check(locations==20 && !failed,"Utah road coverage, water or grade");
    auto &regions=roads::extensions();
    // I-80 crosses a signed 1/8-degree cell edge here. Read the actual
    // published GPU directory and grade samples, including offset rebasing.
    constexpr double seam=-112.15625, latitude=40.7670538256401;
    world.streamExtraRoads(gpu,seam,latitude,100);
    auto start=GetTickCount64();
    while(world.roadWork.valid()){
        world.streamExtraRoads(gpu,seam,latitude,100);
        check(GetTickCount64()-start<30000,"road tile publication timeout");
        Sleep(1);
    }
    auto texel=[&](int slot,UINT index){
        auto texture=gpu.textures[GPU::roadSlot+slot].Get();
        check(texture!=nullptr,"missing road texture");
        auto d=texture->GetDesc();
        UINT x=index%UINT(d.Width),y=index/UINT(d.Width);
        check(y<d.Height,"GPU road offset out of bounds");
        auto bytes=gpu.buffer(256,true);
        D3D12_TEXTURE_COPY_LOCATION dst={bytes.Get(),D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT};
        dst.PlacedFootprint.Footprint={d.Format,1,1,1,256};
        D3D12_TEXTURE_COPY_LOCATION src={texture,D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX};
        D3D12_BOX box{x,y,0,x+1,y+1,1};
        gpu.begin();
        gpu.barrier(texture,D3D12_RESOURCE_STATE_ALL_SHADER_RESOURCE,D3D12_RESOURCE_STATE_COPY_SOURCE);
        gpu.list->CopyTextureRegion(&dst,0,0,0,&src,&box);
        gpu.barrier(texture,D3D12_RESOURCE_STATE_COPY_SOURCE,D3D12_RESOURCE_STATE_ALL_SHADER_RESOURCE);
        gpu.finish();
        array<UINT,4> v{};
        void *data=nullptr;
        DX(bytes->Map(0,nullptr,&data));
        memcpy(v.data(),data,slot?16:4);
        bytes->Unmap(0,nullptr);
        return v;
    };
    for(int x:{-513,-512}){
        int y=2373;
        auto tile=regions.at(x>>9,y>>9);
        check(tile && tile->page(x,y),"I-80 edge missing");
        auto directory=texel(0,roads::RoadRegions::key(x>>9,y>>9))[0];
        check(directory!=0,"I-80 directory absent");
        auto page=texel(0,directory+(y&511)*512+(x&511))[0];
        check(page!=0,"I-80 GPU road page absent");
        for(int i=0;i<5;++i){
            auto row=texel(1,page+i);
            check(!memcmp(row.data(),tile->page(x,y)+4*i,16),"CPU/GPU road page mismatch");
        }
    }
    cout<<"I-80 seam matched both GPU pages and all 32 grade samples"<<endl;
    return 0;
}
