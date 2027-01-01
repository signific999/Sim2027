// Exercise the same sparse-pack fallback and the actual D3D12 survey
// after the streamed patch settles at each Swiss test location.
using SwissSurvey=scenery::RegionalDEM;
{
    string path="build/swiss/short-"+to_string(GetCurrentProcessId())+"-"+to_string(GetTickCount64())+".dem";
    {ofstream out(path,ios::binary);out<<"DEM1";check(bool(out),"write short survey");}
    bool rejected=false;
    try{SwissSurvey invalid(path);}catch(const runtime_error&){rejected=true;}
    filesystem::remove(path);
    check(rejected,"reject short survey");
    rejected=false;
    {ofstream out(path,ios::binary);out<<"RIV1";}
    try{scenery::RiverPatch invalid(path);}catch(const runtime_error&){rejected=true;}
    filesystem::remove(path);
    check(rejected,"reject short river patch");
    check(!scenery::RiverPatch::at(-35,0),"no river patch");
    constexpr double dx=7.834949,dy=46.670801;
    if(auto delta=scenery::RiverPatch::at(dx,dy)){
        check(delta==scenery::RiverPatch::at(dx-360,dy),"wrapped delta");
        auto channel=world.water(dx,dy);
        check(channel.wet() && abs(channel.level-557.5)<.25,"delta channel level");
        check(!world.water(dx,dy-65./111160).wet(),"dry wooded island");
        check(world.water(dx,dy-140./111160).wet(),"second delta channel");
    }
    constexpr double px=7.86514482586,py=46.6901843174;
    if(auto r=scenery::RiverPatch::at(px,py)){
        check(r==scenery::RiverPatch::at(px+360,py),"wrapped river patch");
        auto water=world.water(px,py);
        auto deck=roads::atlas(px,py).flyover(px,py,1e6);
        check(water.wet() && water.level-water.bed>1 && water.level-water.bed<4,"canal depth");
        check(deck.height>water.level+1.2 && abs(world.surfaceAt(px,py,deck.height)-deck.height)<.01,
              "Brienzstrasse deck above channel");
        check(!world.water(px,46.690004397).wet() && !world.water(px,46.690634120).wet(),"dry canal banks");
        check(abs(world.water(px+360,py).bed-water.bed)<.001,"wrapped river depth");
        cout<<"Brienzstrasse water "<<water.level<<" bed "<<water.bed<<" deck "<<deck.height<<endl;
        // Southbound through the bridge end and the change from unclassified
        // to residential. Follow the mapped alignment, including two wheel paths.
        auto &atlas=roads::atlas(px,py);
        constexpr double approach[][2]={{7.865181,46.6900579},{7.8652116,46.6899319},
            {7.8652243,46.6898201},{7.8652239,46.6897275},{7.8652252,46.6896775},
            {7.865229,46.6896497},{7.8652379,46.6896262},{7.8652624,46.6895844}};
        double maxGrade=0,maxCross=0,maxGap=0;
        int incomplete=0;
        for(size_t j=1;j<size(approach);++j){
            auto &p=approach[j-1];
            double dx=(approach[j][0]-p[0])*atlas.eastScale;
            double dy=(approach[j][1]-p[1])*atlas.northScale;
            double length=hypot(dx,dy);
            int steps=int(ceil(length*4));
            double last[3]{};
            for(int k=0;k<=steps;++k){
                for(int lane=0;lane<3;++lane){
                    double lateral=(lane-1)*1.6/length;
                    double x=p[0]+(dx*k/steps-dy*lateral)/atlas.eastScale;
                    double y=p[1]+(dy*k/steps+dx*lateral)/atlas.northScale;
                    double h=world.surfaceAt(x,y,580.);
                    if(k)maxGrade=max(maxGrade,abs(h-last[lane])*steps/length);
                    last[lane]=h;
                    if(!atlas.flyover(x,y,580.).height){
                        if(!atlas.surface(x,y,h).complete)++incomplete;
                        maxGap=max(maxGap,abs(atlas.grade(x,y,h)-h));
                    }
                }
                maxCross=max(maxCross,abs(last[2]-last[0])/3.2);
            }
        }
        cout<<"Brienzstrasse south peak grade "<<maxGrade<<" crossfall "<<maxCross
            <<" terrain/contact gap m "<<maxGap<<" incomplete "<<incomplete<<endl;
        check(maxGrade<.18 && maxCross<.08 && maxGap<.16 && !incomplete,"Brienzstrasse south approach");
    }
    check(!SwissSurvey::at(-35,0),"no regional overlay");
    auto survey=SwissSurvey::at(8.55,47.35);
    check(survey && survey==SwissSurvey::at(368.55,47.35),"wrapped regional survey");
    auto &s=survey->header;
    double lat=s.north-1000./s.ppd;
    check(abs(survey->height(s.west,lat,100)-100)<1e-6,"regional edge fallback");
    double x=s.west+80./s.ppd;
    check(abs(survey->height(x,lat,100)-lerp(100.,survey->posts[1000*s.width+80]/6.,.5))<1e-6,
          "regional edge blend");
    check(abs(survey->height(8.55,47.35,0)-404.5)<.5,"Lake Zurich table");
    check(survey->height(8.0053,46.5775,0)>3800,"Eiger relief");
    check(survey->height(7.6586,45.9764,0)>4100,"Matterhorn relief");
}
auto verifySurvey=[&](const string& label,double lon,double lat){
    auto survey=SwissSurvey::at(lon,lat);
    auto texture=gpu.textures[GPU::demSlot].Get();
    check(survey && texture,"resident survey "+label);
    auto &s=survey->header;
    auto [x,y]=survey->grid(lon,lat);
    auto [i,j]=survey->origin(world.patch.x/240.-180,90-world.patch.y/240.);
    check(gpu.surveyWindow.x==i && gpu.surveyWindow.y==j && gpu.surveyWindow.z==s.ppd &&
          gpu.surveyBounds.z==s.width && gpu.surveyBounds.w==s.height,"survey metadata "+label);
    auto desc=texture->GetDesc();
    auto river=scenery::RiverPatch::at(world.patch.x/240.-180,90-world.patch.y/240.,.35);
    int rows=4096+s.height/5+(river?scenery::RiverPatch::rows:0);
    if(river && river->header.flow){
        check(gpu.riverFlowRow==rows,"river flow residency "+label);
        rows+=scenery::RiverPatch::flowRows;
    }else check(!gpu.riverFlowRow,"no stale river flow "+label);
    check(desc.Width==4096 && desc.Height==rows && desc.Format==DXGI_FORMAT_R16_SNORM,
          "survey atlas layout "+label);
    auto buffer=gpu.buffer(512,true);
    auto read=[&](UINT u,UINT v,short expected,UINT row){
        check(u<desc.Width && v<desc.Height,"survey sample in bounds "+label);
        D3D12_TEXTURE_COPY_LOCATION dst={buffer.Get(),D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT};
        dst.PlacedFootprint.Footprint={desc.Format,1,1,1,256};
        D3D12_TEXTURE_COPY_LOCATION src={texture,D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX};
        D3D12_BOX box{u,v,0,u+1,v+1,1};
        gpu.begin();
        gpu.barrier(texture,D3D12_RESOURCE_STATE_ALL_SHADER_RESOURCE,D3D12_RESOURCE_STATE_COPY_SOURCE);
        gpu.list->CopyTextureRegion(&dst,0,0,0,&src,&box);
        gpu.barrier(texture,D3D12_RESOURCE_STATE_COPY_SOURCE,D3D12_RESOURCE_STATE_ALL_SHADER_RESOURCE);
        gpu.finish();
        void* pixels=nullptr;
        DX(buffer->Map(0,nullptr,&pixels));
        short h;
        memcpy(&h,pixels,sizeof h);
        buffer->Unmap(0,nullptr);
        check(h==expected,"CPU/GPU survey "+label+" LOD "+to_string(row));
    };
    int px=int(x+.5),py=int(y+.5);
    read(px-i,py-j,survey->posts[py*s.width+px],0);
    read(px/5,4096+py/5,survey->posts[s.width*s.height+(py/5)*(s.width/5)+px/5],1);
    if(label=="lucerne"){
        constexpr double x0=8.3087350766,y0=47.0509796086;
        auto &a=roads::atlas(x0,y0);
        if(a.hasDryBanks){
            check(a.dryBank(x0,y0) && !world.water(x0,y0).wet() && !world.water(x0+360,y0).wet(),
                  "Bahnhofstrasse shoreline contact");
            check(world.water(8.315,47.052).wet(),"Lake Lucerne retained");
            auto page=a.page(int(round((x0-a.west)*16384)),int(round((y0-a.south)*16384)));
            check(page!=nullptr,"shoreline page");
            UINT k=UINT((page-a.records.data())/4);
            auto road=gpu.textures[50].Get();
            auto dstBuffer=gpu.buffer(512,true);
            D3D12_TEXTURE_COPY_LOCATION dst={dstBuffer.Get(),D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT};
            dst.PlacedFootprint={0,{DXGI_FORMAT_R32G32B32A32_FLOAT,1,1,1,256}};
            D3D12_TEXTURE_COPY_LOCATION src={road,D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX};
            UINT u=k%4096,v=k/4096;
            D3D12_BOX box{u,v,0,u+1,v+1,1};
            gpu.begin();
            gpu.barrier(road,D3D12_RESOURCE_STATE_ALL_SHADER_RESOURCE,D3D12_RESOURCE_STATE_COPY_SOURCE);
            gpu.list->CopyTextureRegion(&dst,0,0,0,&src,&box);
            gpu.barrier(road,D3D12_RESOURCE_STATE_COPY_SOURCE,D3D12_RESOURCE_STATE_ALL_SHADER_RESOURCE);
            gpu.finish();
            void *pixels=nullptr;
            DX(dstBuffer->Map(0,nullptr,&pixels));
            float header[4];
            memcpy(header,pixels,sizeof header);
            dstBuffer->Unmap(0,nullptr);
            check(header[3]==page[3],"CPU/GPU shoreline mask");
        }
    }
    check((gpu.riverGrid.z>0)==bool(river),"river residency "+label);
    if(river){
        unsigned y0=4096+s.height/5;
        for(int r:{1023,1024,1025}){
            auto p=river->data+r*2048+1024;
            read(1024,y0+r,p[0],2);
            read(3072,y0+r,p[scenery::RiverPatch::area],3);
            read(1024+(r/1024)*2048,y0+2048+r%1024,p[2*scenery::RiverPatch::area],4);
        }
        if(river->header.flow)for(int k=0;k<2;k++)for(int r:{127,128,255,256,384}){
            auto p=river->data+3*scenery::RiverPatch::area+(k*512+r)*512+256;
            read(256+(r/128)*512+2048*k,gpu.riverFlowRow+r%128,*p,5+k);
            if(r%128==0)read(256+(r/128-1)*512+2048*k,gpu.riverFlowRow+128,*p,5+k);
        }
    }
};
