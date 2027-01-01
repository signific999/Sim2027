// Inside --airport-test. Compare identical views with each class of
// lights isolated, so bright roads and the city cannot pass the test.
if(rangeLights){
    auto &site=*airport.at(-111.97468,40.788);
    auto it=find_if(site.strips.begin(),site.strips.end(),[](auto &r){return r.name=="16L/34R";});
    check(it!=site.strips.end() && it->lights,"16L fixture definition");
    auto &r=*it;
    auto xml=pilot::Element::read("airports/KSLC/Airport.xml").child("Runway");
    xml.attrs["Lights"]="off";
    check(!airfield::Strip(xml).lights,"unlit runway");
    xml.attrs["Lights"]="unknown";
    bool invalid=false;
    try{auto bad=airfield::Strip(xml);(void)bad;}catch(const runtime_error &){invalid=true;}
    check(invalid,"invalid runway Lights");
    const auto batches=gpu.airfieldBatches;
    gpu.clouds=0;
    auto sample=[&](string tag,double hour,float visibility,bool approach){
        constexpr double metres=19500.;
        auto [x,y]=r.point(0,-metres);
        Camera c;
        c.lon=x;c.lat=y;c.hour=hour;
        c.alt=r.heights.x+16+metres*tan(3*rad);
        c.pitch=-3*rad;c.yaw=atan2(r.axis.z,r.axis.w);
        gpu.weather.presetAir(visibility>0?5:0);
        gpu.weather.mode=0;gpu.weather.confined=false;
        gpu.weather.ceilingM=4000;gpu.weather.featherM=120;
        if(visibility>0)gpu.weather.visibilityKm=visibility;
        auto frame=c.frame(world,1.6f,0);
        auto capture=[&](bool lit){
            gpu.airfieldBatches=batches;
            for(auto &batch:gpu.airfieldBatches){
                if(batch.road || batch.detail || batch.city)continue;
                if(!lit)batch.count=batch.taxi=batch.signs=batch.boards;
                else if(approach)batch.count=batch.taxi=batch.signs;
                else batch.boards=batch.signs; // boards culled at this distance
            }
            for(int i=0;i<3;i++)gpu.render(target.Get(),frame);
            auto ms=gpu.render(target.Get(),frame);
            string path="build/runway-range-"+tag+(lit?"-lit":"-dark")+".rgba";
            dump(gpu,target,path);
            cout<<tag<<(lit?" lit ":" dark ")<<ms<<" ms"<<endl;
            return readFile(path);
        };
        auto dark=capture(false),lit=capture(true);
        gpu.airfieldBatches=batches;
        int peak=0,count=0;
        for(int y=420;y<482;y++)for(int x=680;x<760;x++){
            int delta=0;
            for(int k=0;k<3;k++){
                int p=(y*1440+x)*4+k;
                delta=max(delta,int(uint8_t(lit[p]))-int(uint8_t(dark[p])));
            }
            peak=max(peak,delta);
            count+=delta>=12;
        }
        cout<<tag<<" 19.5 km peak increase "<<peak<<" pixels "<<count<<endl;
        return count;
    };
    int runway=sample("night-runway",7,0,false);
    int approach=sample("night-approach",7,0,true);
    int daytime=sample("day-approach",19.5,0,true);
    int haze=sample("light-haze",7,50,true);
    int fog=sample("dense-fog",7,1,true);
    check(runway>2,"night runway range");
    check(approach>2,"night approach range");
    check(daytime>2,"day approach range");
    check(haze>2,"optical pass range");
    check(fog==0,"fog attenuation");
    return 0;
}
