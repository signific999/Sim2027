if(mode=="--titan-air-test"){
    GPU g;g.init();g.pipeline();g.autoExposure=false;g.clouds=0;g.weather.presetAir(0);
    auto target=g.make({D3D12_RESOURCE_DIMENSION_TEXTURE2D,0,1440,900,1,1,g.format,{1,0},
        D3D12_TEXTURE_LAYOUT_UNKNOWN,D3D12_RESOURCE_FLAG_ALLOW_RENDER_TARGET},D3D12_RESOURCE_STATE_COMMON);
    for(string id:{"kona","huygens"}){
        auto &p=places[placeIndex(id)];
        World w(p.body);w.init(g,p.lon,p.lat);
        Camera c;c.planet=w.body;c.lon=p.lon;c.lat=p.lat;c.orbitPitch=true;
        g.beginObjects();
        bool titan=w.body==Body::Titan;
        if(titan)w.native->seekDay=false;
        auto ground=w.ground(c.lon,c.lat);
        // Pick actual phases using the same sky orientation as the flight camera.
        auto phase=[&](double mu){
            double best=10,hour=0;
            c.alt=9819825;
            for(int i=0;i<96;i++){
                c.hour=i*(titan?4.:.25);
                auto f=c.frame(w,1.6f,0);
                double err=abs(f.sun.y-mu);
                if(err<best){best=err;hour=c.hour;}
            }
            return hour;
        };
        auto day=phase(.95),twilight=phase(.025),crescent=phase(-.83),night=phase(-1.);
        auto capture=[&](string label,double h,double pitch,double hour){
            c.alt=h;c.hour=hour;c.pitch=pitch*rad;c.yaw=0;
            auto start=chrono::steady_clock::now();
            w.stream(g,c.lon,c.lat,c.alt);
            double ms=chrono::duration<double,milli>(chrono::steady_clock::now()-start).count();
            auto f=c.frame(w,1.6f,0);
            if(!isfinite(f.sun.y)||(titan&&f.solar[17].w!=44))throw runtime_error("Air frame");
            vector<double> timings;
            for(int i=0;i<12;i++){
                double cost=g.render(target.Get(),f);
                if(i>=3)timings.push_back(cost);
            }
            sort(timings.begin(),timings.end());
            string name=string("air-")+(titan?"titan-":"earth-")+label;
            dump(g,target,"build/"+name+".rgba");
            cout<<name<<" alt "<<c.alt<<" sunY "<<f.sun.y<<" GPU median ms "<<timings[4]<<" stream ms "<<ms<<endl;
        };
        capture("ground",ground+15,-4,day);
        capture("dusk",ground+500,-6,twilight);
        capture("limb",450000,titan?-32:-21,day);
        capture("day",9819825,-90,day);
        if(!titan)continue;
        for(int km:{5,30,80,120,180,250,350}){
            double h=km*1000.;
            capture(to_string(km)+"km",h,-acos(bodyRadius(w.body)/(bodyRadius(w.body)+h))/rad,day);
        }
        capture("half",9819825,-90,twilight);
        capture("crescent",9819825,-90,crescent);
        capture("night",9819825,-90,night);
        capture("distant",35000000,-90,crescent);
        capture("nightground",ground+15,-4,night);
    }
    return 0;
}
