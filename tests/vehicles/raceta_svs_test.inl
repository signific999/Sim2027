
if(mode=="--svs-test"){
    GPU g;g.init();g.pipeline();g.autoExposure=false;
    auto target=g.make({D3D12_RESOURCE_DIMENSION_TEXTURE2D,0,1440,900,1,1,g.format,{1,0},
        D3D12_TEXTURE_LAYOUT_UNKNOWN,D3D12_RESOURCE_FLAG_ALLOW_RENDER_TARGET},D3D12_RESOURCE_STATE_COMMON);
    pilot::Actor actor;actor.load("actors/Actor1.XML");
    for(string id:{"runway","coprim","jezmesa","caloris","prokofiev","discoveryrupes","venera13","pele","europaice","grooves","basins","mimasice","enceladusjets","tethysice","dioneice","rheaice","huygens","titandunes","titanshore"}){
        Launch opts;opts.selectLocation(placeIndex(id));opts.vehicle="Raceta";
        auto &p=places[opts.location];
        cout<<"SVS "<<id<<" "<<bodyNames[int(p.body)]<<endl;
        World w(p.body);w.init(g,p.lon,p.lat);
        pilot::Scene sim;sim.init(opts,w,actor);
        Camera view;
        auto &s=*sim.driver();
        s.origin.alt=w.ground(s.origin.lon,s.origin.lat)+390;
        s.clearanceM=386.1;s.pages[0]=7;s.pages[1]=4;
        s.vehicle.body.velocity=s.vehicle.body.attitude.rotate(dyn::X*64);
        sim.mode="Normal";sim.azimuth=0;sim.elevation=-.125;
        g.clouds=0;g.weather.presetAir(0);
        auto draw=[&](int n){
            s.svs.select(n);
            sim.draw(view,g,w,false);view.hour=7;
            auto frame=view.frame(w,1.6f,0);
            if(g.bridgeScreen.empty()||g.bridgeScreen[1].y!=n)throw runtime_error("SVS display state");
            g.render(target.Get(),frame);
            string name="build/svs-"+id+"-"+to_string(n)+".rgba";
            dump(g,target,name);
            return readFile(name);
        };
        if(id=="runway"){
            array<bool,256> keys{};
            auto read=[&](){s.cruiserControls(.016,0,0,true,0,false,&keys);};
            keys[VK_CONTROL]=keys['T']=true;read();
            if(s.svs.mode!=1 || s.assist==fleet::Session::Assist::Atmosphere)throw runtime_error("SVS shortcut conflict");
            keys['T']=false;read();keys[VK_SHIFT]=keys['T']=true;read();
            if(s.svs.mode)throw runtime_error("SVS shortcut restore");
            keys={};read();
            input::value[input::ShipTerrain]=1;read();input::value[input::ShipTerrain]=0;read();
            if(s.svs.mode!=1)throw runtime_error("SVS USB action");
            s.panelAction({0,s.screenX(0,520),266});
            if(s.svs.mode!=2)throw runtime_error("SVS touch");
            s.vehicle.body.velocity.z=-95;s.svs.next=0;s.predictTerrain(w,30000);
            if(s.svs.level!=3)throw runtime_error("Missing terrain pull up");
            s.vehicle.body.velocity.z=0;s.svs.next=0;
            s.predictTerrain(w,30000);
            if(s.svs.level==3)throw runtime_error("False terrain pull up");
            auto gain=s.displayGain;
            keys[VK_CONTROL]=keys[VK_SHIFT]=keys[VK_UP]=true;read();keys={};read();
            if(s.svs.gain<=.68 || s.displayGain!=gain)throw runtime_error("SVS brightness routing");
            s.hudMode=0;sim.draw(view,g,w,false);
            if(g.bridgeScreen[1].y!=0)throw runtime_error("SVS during HUD off");
            s.hudMode=2;sim.mode="Follow";sim.draw(view,g,w,false);
            if(g.bridgeScreen[1].y!=0)throw runtime_error("SVS in external camera");
            sim.mode="Normal";s.transfer=true;sim.draw(view,g,w,false);
            if(g.bridgeScreen[1].y!=0)throw runtime_error("SVS during transfer");
            s.transfer=false;s.rig->selectView(1);sim.draw(view,g,w,false);
            if(g.bridgeScreen[1].y!=2)throw runtime_error("SVS copilot");
            s.rig->selectView(0);
            s.walking=true;sim.draw(view,g,w,false);
            if(g.bridgeScreen[1].y!=0)throw runtime_error("SVS walking");
            s.walking=false;
            cout<<"Controls, warning and cockpit gating passed"<<endl;
        }
        auto off=draw(0),on=draw(3);
        size_t changed=0;
        for(size_t k=0;k<on.size()/2;k+=4)if(abs(int((unsigned char)on[k+1])-int((unsigned char)off[k+1]))>7)changed++;
        cout<<"Changed "<<changed<<endl;
        if(changed<200)throw runtime_error("No synthetic terrain at "+id);
        if(id=="runway"){
            draw(1);draw(2);
            s.vehicle.body.velocity.z=-95;
            draw(2);dump(g,target,"build/svs-pullup.rgba");s.vehicle.body.velocity.z=0;
            s.vehicle.body.attitude=s.vehicle.body.attitude*dyn::Q::rotation(dyn::X*.49);
            draw(2);dump(g,target,"build/svs-bank.rgba");
            s.vehicle.body.attitude=s.vehicle.body.attitude*dyn::Q::rotation(dyn::X*(-.49));
            g.weather.presetAir(5);g.weather.ceilingM=2150;g.weather.visibilityKm=.8;g.weather.confined=false;
            for(int n:{0,2}){
                draw(n);
                dump(g,target,"build/svs-fog"+to_string(n)+".rgba");
            }
            g.clouds=2;g.cloudCover=.52f;g.cloudBase=3000;g.cloudTop=5000;
            s.origin.alt=4100;s.clearanceM=s.origin.alt-w.ground(s.origin.lon,s.origin.lat)-3.9;
            draw(3);dump(g,target,"build/svs-cloud.rgba");
            g.clouds=0;g.weather.presetAir(0);
            s.origin.alt=w.ground(s.origin.lon,s.origin.lat)+390;s.clearanceM=386.1;
            draw(0);draw(2);draw(3);
            for(int n:{0,2}){
                s.svs.select(n);sim.draw(view,g,w,true);
                auto base=view.frame(w,1.6f,0,true);
                auto stereo=g.make({D3D12_RESOURCE_DIMENSION_TEXTURE2D,0,2160,2160,1,1,g.format,{1,0},
                    D3D12_TEXTURE_LAYOUT_UNKNOWN,D3D12_RESOURCE_FLAG_ALLOW_RENDER_TARGET},D3D12_RESOURCE_STATE_COMMON);
                vector<double> times;
                for(int i=0;i<32;i++){
                    double both=0;
                    for(int eye=0;eye<2;eye++){
                        XrView v{XR_TYPE_VIEW};v.pose.orientation.w=1;
                        v.pose.position.x=eye?.032f:-.032f;v.fov={-.80f,.80f,.70f,-.70f};
                        both+=g.render(stereo.Get(),XR::eyeFrame(base,v),eye!=0);
                        if(!i)dump(g,stereo,"build/svs-eye"+to_string(eye)+"-"+to_string(n)+".rgba");
                    }
                    if(i>=6)times.push_back(both);
                }
                sort(times.begin(),times.end());cout<<"Stereo "<<n<<" "<<times[13]<<" ms"<<endl;
            }
        }
    }
    return 0;
}
