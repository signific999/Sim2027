// Replay a fixed route independently of F-15 trim in the dense atmosphere.
// Report wall time as well as GPU timestamps. Include a chart re-anchor.
if(mode=="--venus-flight-test"){
    using Timer=chrono::steady_clock;
    auto graphics=make_unique<GPU>();
    auto &g=*graphics;
    g.init();g.pipeline();
    auto target=g.make({D3D12_RESOURCE_DIMENSION_TEXTURE2D,0,1920,1080,1,1,g.format,{1,0},
        D3D12_TEXTURE_LAYOUT_UNKNOWN,D3D12_RESOURCE_FLAG_ALLOW_RENDER_TARGET},D3D12_RESOURCE_STATE_COMMON);
    auto world=make_unique<World>(Body::Venus);
    auto &w=*world;
    w.init(g,-56.5,-7.5,true);
    w.native->seekDay=true;
    Camera start,view;
    start.enter(placeIndex("venera13"),w,0);
    start.alt+=650;start.yaw=90*rad;
    auto session=make_unique<fleet::Session>("F15D",start,w,"",true);
    auto &jet=*session;
    jet.rig->cockpit=true;
    auto home=w.native->homeChart();
    ofstream log("build/venus-flight.csv");
    log<<"frame,east_m,draw_ms,stream_ms,render_ms,gpu_ms,total_ms,page,ridge\n";
    vector<double> frame,stream;
    int pages=0,slow=0;
    for(int i=-30;i<=1200;++i){
        auto t0=Timer::now();
        double east=8.*max(0,i);
        auto [lon,lat]=home.ll(east,0);
        jet.origin.lon=lon;jet.origin.lat=lat;
        jet.draw(view,g,w,false);
        auto t1=Timer::now();
        auto previous=w.native->page.get();
        auto ridges=g.ridgeUpdates;
        w.stream(g,view.lon,view.lat,view.alt);
        auto t2=Timer::now();
        double gpuTime=g.render(target.Get(),view.frame(w,16.f/9,i/60.f));
        auto t3=Timer::now();
        if(i<0)continue;
        bool moved=previous!=w.native->page.get();
        double ms=simperf::ms(t0,t3),load=simperf::ms(t1,t2);
        frame.push_back(ms);stream.push_back(load);
        pages+=moved;slow+=ms>1000./60;
        if(moved || load>8)cout<<"east "<<east<<" stream "<<load<<" total "<<ms<<" GPU "<<gpuTime<<endl;
        log<<i<<','<<east<<','<<simperf::ms(t0,t1)<<','<<load<<','<<simperf::ms(t2,t3)<<','<<gpuTime<<','<<ms<<','<<moved<<','<<(ridges!=g.ridgeUpdates)<<'\n';
        this_thread::sleep_until(t0+chrono::microseconds(16667));
    }
    sort(frame.begin(),frame.end());sort(stream.begin(),stream.end());
    cout<<"Venus F-15 1080p pages "<<pages<<" median "<<frame[600]<<" p99 "<<frame[1188]<<" max "<<frame.back()
        <<" max stream "<<stream.back()<<" over 16.67 ms "<<slow<<endl;
    if(pages<16)throw runtime_error("Venus flight did not stream the route");
    return 0;
}
if(mode=="--venus-test"){
    auto require=[](bool ok,const char* what){if(!ok)throw runtime_error(what);};
    auto surface=dyn::air(dyn::Planet::Venus,0);
    require(surface.pressure==9200000 && abs(surface.density-65)<1,"Venus reference atmosphere");
    double pressure=1e10;
    for(int z=-5000;z<=150000;z+=100){
        auto a=venus::column(z);
        require(a.pressure<pressure && a.density>0 && a.kelvin>0,"Venus lapse profile");
        pressure=a.pressure;
    }
    require(abs(venus::column(50000).pressure-100000)<20000 && venus::column(70000).west==100,"Venus cloud layer");
    GPU g;g.init();g.pipeline();g.autoExposure=false;
    auto target=g.make({D3D12_RESOURCE_DIMENSION_TEXTURE2D,0,1440,900,1,1,g.format,{1,0},
        D3D12_TEXTURE_LAYOUT_UNKNOWN,D3D12_RESOURCE_FLAG_ALLOW_RENDER_TARGET},D3D12_RESOURCE_STATE_COMMON);
    World w(Body::Venus);
    w.init(g,-56.5,-7.5,true);
    auto &atlas=*w.native;
    auto &src=*atlas.survey;
    if(atlas.venusSurvey){
        auto pixelTarget=g.make({D3D12_RESOURCE_DIMENSION_TEXTURE2D,0,65,65,1,1,g.format,{1,0},
            D3D12_TEXTURE_LAYOUT_UNKNOWN,D3D12_RESOURCE_FLAG_ALLOW_RENDER_TARGET},D3D12_RESOURCE_STATE_COMMON);
        struct Checkpoint {double lon,lat,base,stereo;};
        for(auto p:std::initializer_list<Checkpoint>{
            {3.409473257,64.497614025,10030.2145,1059},
            {.46142578125,64.97314453125,10887,-2439.3154},{2.3,65.9,10267.9933,-354.867},
            {6,65,7992.772,-123.152},{7,65.9,4603.528,87.631},
            {5.66,64.96,8490.074,-743.045},{7,66.09,4753.639,-1573.821},
            {102.799396084772,-15.2059172397097,703.17796,65.3465},{-56.5,-7.5,362,0},{93.4,-6.1,4018.60,60.18},{6.46,64.98,7441.73,-381.70},
            {-165.4,.5,8195.17,0},{0,0,-308.50,0}}){
            auto m=src.measurements(p.lon,p.lat);
            require(m.valid && abs(m.base-p.base)<.01,"Venus datum or registration");
            if(src.magellan->stereo.bytes){
                auto raw=m;
                raw.residual=0;
                planet::venus::Stereo(src.magellan->stereo.data()).apply(p.lon,p.lat,raw);
                require(abs(raw.residual-p.stereo)<.01,"Venus stereo registration");
                require(abs(m.residual-raw.residual)<=(src.magellan->useRebuilt()?350.01:.01),"Venus reconstruction bound");
            }
            require(src.height(p.lon,p.lat,true)==m.height() && src.height(p.lon,p.lat,false)==m.height(),
                    "Generated relief in survey mode");
            Camera probe;
            probe.enter(placeIndex("venera13"),w,0);
            probe.lon=p.lon;probe.lat=p.lat;probe.alt=60000;probe.pitch=-90*rad;
            auto f=probe.frame(w,1,0,false,true,true);
            // Keep the bloom filter footprint inside the selected sample.
            f.frustum={-.000001f,.000001f,-.000001f,.000001f};
            f.solar[11].x=6;f.solar[10].z=99;f.solar[9].x=float(m.height());
            g.render(pixelTarget.Get(),f);
            ostringstream pixels;
            dump(g,pixelTarget,"",&pixels,true);
            auto bytes=pixels.str();
            const auto* center=reinterpret_cast<const unsigned char*>(bytes.data())+4*(32*65+32);
            cout<<"Survey GPU "<<p.lon<<" "<<p.lat<<" target "<<m.height()<<" m, error "
                <<(center[1]<200?">=1":center[2]>200?"<0.1":"<1")<<" m"<<endl;
            cout<<"Survey indicator RGB "<<int(center[0])<<" "<<int(center[1])<<" "<<int(center[2])<<endl;
            require(center[1]>200 && center[1]>center[0]+60,"Venus GPU survey registration");
        }
    }
    require(abs(src.survey(-56.5,-7.5)-362)<1,"GTDR origin or height datum");
    require(abs(src.height(-180,20,true)-src.height(180,20,true))<.001,"Venus longitude wrap");
    require(abs(src.height(0,90,true)-src.height(140,90,true))<.001,"Venus north pole");
    if(src.magellan->stereo.bytes)
        require(abs(src.magellan->correction(93.4,-6.1))>1,"Ovda stereo correction missing");
    // Opposite signs exercise the left/right and top/bottom strip offsets.
    for(int direction:{-1,1}){
        auto c=atlas.chart();
        c.shiftX+=direction*512;
        c.shiftZ-=direction*512;
        roaming::Page slid(src,c,atlas.datum,atlas.page.get()),fresh(src,c,atlas.datum);
        require(slid.nearGrid==fresh.nearGrid && slid.farGrid==fresh.farGrid,"Venus incremental page mismatch");
    }
    cout<<"Venus stereo "<<bool(src.magellan->stereo.bytes)<<" materials "<<bool(src.magellan->material.bytes)<<endl;
    auto capture=[&](string name,Frame f){
        auto cost=g.render(target.Get(),f);
        string file="build/venus-check-"+name+".rgba";
        dump(g,target,file);
        auto data=readFile(file);
        size_t lit=0;
        for(size_t i=0;i<data.size();i+=4)lit+=uint8_t(data[i])>15;
        require(lit>15000,"Empty Venus capture");
        cout<<name<<" "<<lit<<" pixels "<<cost<<" ms"<<endl;
    };
    Camera c;
    auto view=[&](string id){
        auto &p=places[placeIndex(id)];
        w.stream(g,p.lon,p.lat,0);
        atlas.seekDay=true;
        c.enter(placeIndex(id),w,0);
        require(isfinite(c.alt) && abs(c.alt-w.ground(c.lon,c.lat)-p.clearance)<.01,"Venus entry clearance");
        auto f=c.frame(w,1.6f,0);
        require(f.solar[13].w==4 && f.solar[17].w==44,"Wrong Venus shader selection");
        return f;
    };
    for(auto id:{"venera14","maxwell","maat","sapas","aphrodite","ishtar","ovda","artemis","mead","venusclouds","venusentry","venera13"}){
        capture(id,view(id));
        if(string_view(id)=="maxwell" || string_view(id)=="ovda" ||
           string_view(id)=="venera13" || string_view(id)=="maat" || string_view(id)=="venera14"){
            double ground=w.ground(c.lon,c.lat);
            c.pitch=-90*rad;c.alt=ground+7;
            g.drawSurfaceStones=false;
            g.render(target.Get(),c.frame(w,1.6f,0));
            g.drawSurfaceStones=true;
            ostringstream depth;
            dump(g,g.depth,"",&depth,true);
            float z;
            memcpy(&z,depth.str().data()+4*(450*1440+720),4);
            cout<<"Contact "<<id<<" error m "<<abs(.08/z-7)<<endl;
            require(z>0 && abs(.08/z-7)<.04,"Venus stereo terrain contact");
        }
    }
    for(int z:{350,3500,12000,29500,44500,47000,58000,68000,72000,90000,200000,9500000}){
        c.alt=z;
        c.pitch=z>300000?-1.54:z>60000?-.34:-.18;
        capture(to_string(z),c.frame(w,1.6f,0));
    }
    auto start=view("venera13");
    for(int i=1;i<7;i++){
        atlas.venusView=i;
        capture("mode"+to_string(i),c.frame(w,1.6f,0));
    }
    atlas.venusView=0;
    auto above=view("venusclouds");
    auto later=above;
    later.solar[11].w+=24; // Keep all other inputs fixed.
    capture("later",later);
    require(readFile("build/venus-check-later.rgba")!=readFile("build/venus-check-venusclouds.rgba"),"Static cloud deck");
    for(auto f:{start,above}){
        double times[7]{};
        for(auto &ms:times)for(float eye:{-.032f,.032f}){
            f.right.w=eye;
            ms+=g.render(target.Get(),f);
        }
        sort(begin(times),end(times));
        cout<<"Venus stereo 1440x900 median ms/pair "<<times[3]<<endl;
    }
    atlas.surface=false;
    atlas.phase=.65f;
    c.yaw=c.pitch=0;
    c.alt=bodyRadius(Body::Venus)*1.55;
    for(int modeId:{0,2,3,5}){
        atlas.venusView=modeId;
        capture("atlas"+to_string(modeId),c.frame(w,1.6f,0));
    }
    auto disc=readFile("build/venus-check-atlas0.rgba");
    require(uint8_t(disc[4*(450*1440+720)])>40,"Occluded Venus atlas centre");
    if(atlas.venusSurvey){
        atlas.longitude=float(93.4*rad);atlas.latitude=float(-6.1*rad);
        atlas.distance=1.3f;
        atlas.beginLanding(g);
        auto [lon,lat]=atlas.chart().ll(atlas.east,atlas.north);
        require(abs(lon-93.4)<.00001 && abs(lat+6.1)<.00001,"Venus altitude transition moved site");
        require(abs(atlas.lift+atlas.ground(atlas.east,atlas.north)+1.7-.3*bodyRadius(Body::Venus))<1,
                "Venus altitude transition jumped");
    }
    return 0;
}
