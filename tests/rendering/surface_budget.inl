// Off means the original renderer at the same population density. The measurements
// include shadow generation on the first eye, never a second shadow update or a
// counter readback between eyes. This test does not require a headset.
static int surfaceBudget(const string &option)
{
    const bool stereo = option != "--desktop";
    const bool roadside=option=="--roadside";
    const bool globalLand=option=="--global";
    const bool rocky=option=="--rocky";
    const UINT width = !stereo ? 2560 : (rocky || globalLand || roadside || option == "--supersample") ? 3200 : 2160;
    const UINT height = stereo ? width : 1440;
    string prefix = "build/surface-budget-" + to_string(width);
    if(roadside) prefix+="-roadside";
    if(globalLand) prefix+="-global";
    if(rocky) prefix+="-rocky";
    ofstream csv(prefix + ".csv"), report(prefix + "-summary.csv");
    if (!csv || !report) throw runtime_error("Cannot write surface budget results");
    csv << "scene,iteration,level,first_ms,second_ms\n";
    report << "scene,level,median_ms,p95_ms,p99_ms,paired_delta_ms,paired_delta_p95_ms,target_ms,flora,fine,medium,large\n";
    GPU g;
    g.density.fill(2);
    if(!rocky)g.surfaceProfileFile="scenarios/CrystalGrove.txt";
    g.init();
    g.pipeline();
    auto grove=g.surfaceProfiles[int(Body::Mars)];
    if (!rocky && (grove.material!=5 || grove.flora!=3)) throw runtime_error("Missing Crystal Grove profile");
    // Validate the feedback loop separately. Benchmark the maximum reach for
    // each level so backlog cannot quietly hide expensive frames.
    const auto previousLoad=g.stars.average;
    g.stars.average=.99;
    for (int j=0; j<120; ++j) g.updateSurfaceBudget(.1);
    const float minimum=g.surfaceReach;
    if (!(minimum>0 && minimum<1)) throw runtime_error("Surface reach did not contract");
    g.stars.average=.75;
    g.updateSurfaceBudget(.1);
    if (g.surfaceReach!=minimum) throw runtime_error("Surface reach oscillation");
    g.stars.average=.35;
    for (int j=0; j<120; ++j) g.updateSurfaceBudget(.1);
    if (g.surfaceReach!=1) throw runtime_error("Surface reach did not recover");
    g.stars.average=previousLoad;
    g.surfaceProfiles=surface_detail::defaults();
    auto target = [&](UINT w, UINT h) {
        return g.make({D3D12_RESOURCE_DIMENSION_TEXTURE2D,0,w,h,1,1,g.format,{1,0},
                       D3D12_TEXTURE_LAYOUT_UNKNOWN,D3D12_RESOURCE_FLAG_ALLOW_RENDER_TARGET},
                      D3D12_RESOURCE_STATE_COMMON);
    };
    auto display = target(width, height), capture = target(1280, 720);
    cout << width << "x" << height << (stereo ? " stereo pair" : " desktop")
         << " GPU ms, density 2, clear sky except jungle-stress" << endl;
    int over = 0, failures = 0;
    auto fail=[&](const string &message){
        ++failures;
        cerr << "Surface check failed: " << message << endl;
    };
    auto checkGround = [&](World &w, Camera view) {
        g.surfaceDetail=2;
        view.clearance=1.7;
        auto place=[&](double lon,double lat){
            view.lon=lon; view.lat=lat;
            view.alt=w.ground(lon,lat)+view.clearance;
            auto f=view.frame(w,16.f/9,0);
            if (abs(lon)>179) {
                auto digits=cout.precision(12);
                cout << "Camera lon " << view.lon << " sent " << f.geo.x << "+"
                     << (f.cellFraction & 65535)/1073741824. << endl;
                cout.precision(digits);
            }
            g.render(capture.Get(),f);
        };
        place(view.lon,view.lat);
        // Compare submitted centres, before burial, with the CPU contact surface.
        double maxError=0, worstLon=0, worstLat=0, cpuHeight=0, gpuHeight=0;
        for (const auto &sample : g.sampleClutter(GPU::Fragments)) {
            Camera probe=view;
            auto p=sample.data;
            probe.translate(p.x,p.z);
            double ground=w.ground(probe.lon,probe.lat);
            double drop=(p.x*p.x+p.z*p.z)/(2*(bodyRadius(w.body)+ground));
            double error=abs(p.y+view.alt+drop-ground);
            if (!isfinite(error)) throw runtime_error("Invalid rock position");
            if (error>maxError) {
                maxError=error;
                worstLon=probe.lon; worstLat=probe.lat;
                cpuHeight=ground; gpuHeight=p.y+view.alt+drop;
            }
        }
        auto digits=cout.precision(12);
        cout << bodyNames[int(w.body)] << " peak fragment anchor error " << maxError << " m at "
             << worstLon << "," << worstLat << " CPU " << cpuHeight << " GPU " << gpuHeight << endl;
        cout.precision(digits);
        if (maxError>.025) fail("Fragment ground mismatch");
        if (!w.local.empty()) {
            place(w.siteLon(),w.siteLat());
            auto counts=g.clutterCounts();
            if (counts[GPU::Gravel] || counts[GPU::Fragments] || counts[GPU::Blocks])
                fail("Settlement exclusion");
        }
        // Change level while crossing the antimeridian. Keep same-sized seeds
        // paired by checking the predicted eastward displacement as well.
        place(179.999999,0);
        auto before=g.sampleClutter(GPU::Fragments);
        double shift=(bodyRadius(w.body)+view.alt)*.000002*rad;
        g.surfaceDetail=3;
        place(-179.999999,0);
        auto after=g.sampleClutter(GPU::Fragments);
        size_t matches=0;
        vector<double> shifts;
        for (const auto &a : before) {
            double best=1e9, observed=0;
            for (const auto &b : after) {
                if (a.data.w!=b.data.w) continue;
                double dx=a.data.x-b.data.x;
                double error=hypot(dx-shift,a.data.z-b.data.z);
                if (error<best) { observed=dx; best=error; }
            }
            if (best<.005) ++matches;
            if (best<1e9) shifts.push_back(observed);
        }
        if (!shifts.empty()) {
            sort(shifts.begin(),shifts.end());
            cout << "Correspondences " << shifts.size() << " expected east " << shift << " observed "
                 << shifts.front() << " / " << shifts[shifts.size()/2] << " / " << shifts.back() << " m" << endl;
        }
        cout << "Antimeridian fragments retained " << matches << "/" << before.size() << endl;
        if (!matches || matches!=before.size()) fail("Fragment seam or level mismatch");
    };
    auto bench = [&](World &w, Camera view, string label, bool plants, bool geology,
                     double standard, double high, bool storm=false) {
        g.beginObjects();
        g.clouds=storm ? 3 : 0;
        if (storm) {
            g.planetaryWeather=false;
            g.cloudCover=.85f;
            g.cloudBase=1800;
            g.cloudTop=3800;
        }
        view.clearance = 1.7;
        view.alt = w.ground(view.lon, view.lat) + view.clearance;
        view.pitch = (plants ? -8 : -23) * rad;
        view.orbitPitch = true;
        // Fix daylight but retain the selected site's local basis and elevation.
        for (int k=0; k<720; ++k) {
            const auto sun=view.frame(w,1,0).sun;
            if (sun.y >= .35f && sun.y <= .8f && (!w.native || sun.w>=0)) break;
            ++view.hour;
        }
        auto fixedFrame=[&](float aspect,bool vr) {
            auto f=view.frame(w,aspect,0,vr);
            if (storm) f.sun={sqrtf(.99f),.1f,0,f.sun.w};
            return f;
        };
        Frame base = fixedFrame(float(width)/height,stereo);
        if (base.sun.y <= 0) throw runtime_error("No daylight in " + label);
        Frame eyes[] = {base,base};
        if (stereo) for (int eye=0; eye<2; ++eye) {
            XrView v{XR_TYPE_VIEW};
            v.pose.orientation.w=1;
            v.pose.position.x=eye ? .032f : -.032f;
            v.fov=eye ? XrFovf{-.74f,.86f,.8f,-.8f} : XrFovf{-.86f,.74f,.8f,-.8f};
            eyes[eye]=XR::eyeFrame(base,v);
        }
        // Keep image validation and instance readback out of the timing loop.
        auto desktop = fixedFrame(16.f/9,false);
        if(rocky || globalLand || roadside || label=="forest" || label=="jungle" || label=="moon"){
            g.surfaceDetail=2;
            for(int shot=0;shot<6;++shot){
                Camera eye=view;
                eye.pitch=(shot%2?-39.:-16.)*rad;
                eye.yaw+=(roadside ? (shot/2-1)*68. : double(shot/2)*110)*rad;
                g.render(capture.Get(),eye.frame(w,16.f/9,0));
                dump(g,capture,"build/ground-"+label+"-"+to_string(shot)+".rgba");
            }
        }
        string before;
        for (int level : {0,2}) {
            g.surfaceDetail=level;
            g.render(capture.Get(),desktop);
            ostringstream bytes;
            dump(g,capture,"",&bytes,true);
            auto image = bytes.str();
            if (level == 0) before = image;
            else {
                size_t changed=0;
                for (size_t i=0; i<before.size(); i+=4)
                    if (abs(int(uint8_t(image[i+1]))-int(uint8_t(before[i+1])))>2) ++changed;
                cout << label << " changed green-channel pixels " << changed << endl;
                if (changed < 32) fail("Surface detail invisible in " + label);
            }
            ofstream out("build/surface-"+label+"-"+to_string(level)+".rgba",ios::binary);
            if (!out.write(image.data(),image.size())) throw runtime_error("Surface capture failed");
        }
        constexpr int samples=100;
        array<vector<double>,4> totals,deltas;
        for (int i=-16; i<samples; ++i) {
            double times[4]{};
            // Rotate order to balance cache and clock bias. Every cycle measures
            // all three quality settings against its own Off observation.
            for (int j=0; j<4; ++j) {
                int level=(i+16+j)%4;
                g.surfaceDetail=level;
                double left=g.render(display.Get(),eyes[0]);
                double right=stereo ? g.render(display.Get(),eyes[1],true) : 0.;
                if (!(left>0) || (stereo && !(right>0)) || !isfinite(left+right))
                    throw runtime_error("Missing GPU timestamp");
                times[level]=left+right;
                csv << label << ',' << i << ',' << level << ',' << left << ',' << right << '\n';
            }
            if (i>=0) for (int level=0; level<4; ++level) {
                totals[level].push_back(times[level]);
                deltas[level].push_back(times[level]-times[0]);
            }
        }
        static_assert(samples==100, "Adjust nearest-rank p95 and p99 indices for new sample count");
        auto median=[](const vector<double> &v){return .5*(v[49]+v[50]);};
        for (int level=0; level<4; ++level) {
            array<UINT,4> populations{};
            // Atlas scree is indexed geometry. Non-Earth Off also skips dispatch.
            if (!w.native && (level || w.body==Body::Earth)) {
                g.surfaceDetail=level;
                g.render(display.Get(),eyes[0]);
                auto counts=g.clutterCounts();
                if (stereo) {
                    g.render(display.Get(),eyes[1],true);
                    if (counts!=g.clutterCounts()) fail("Stereo populations changed in " + label);
                }
                for (UINT n : counts) if (n>GPU::capacity) throw runtime_error("Instance overflow");
                populations={counts[GPU::NearTrees],counts[GPU::Gravel],counts[GPU::Fragments],counts[GPU::Blocks]};
                if ((!level || w.body==Body::Earth) && populations[0]) fail("Unexpected mesh trees in " + label);
                if (w.body==Body::Earth) populations[0]=counts[GPU::Canopy];
                if (level==2 && plants && w.body==Body::Earth && !counts[GPU::Sage])
                    fail("Missing understory in " + label);
                if (level==2 && ((plants && !populations[0]) ||
                    (geology && !(populations[1]+populations[2]+populations[3]))))
                    fail("Missing population in " + label);
            }
            auto &t=totals[level], &d=deltas[level];
            sort(t.begin(),t.end());
            sort(d.begin(),d.end());
            const double budget=!stereo || level<2 ? 0 : level==2 ? standard : high;
            report << label << ',' << level << ',' << median(t) << ',' << t[94] << ',' << t[98]
                   << ',' << median(d) << ',' << d[94] << ',';
            if (budget) report << budget;
            cout << label << " level " << level << " median " << median(t) << " p95 " << t[94]
                 << " p99 " << t[98] << " paired delta " << median(d) << " p95 " << d[94];
            if (budget) {
                cout << " target " << budget;
                if (median(d)>budget) { cout << " OVER"; ++over; }
            }
            if (w.native) { report << ",,,,"; cout << " indexed scree"; }
            else {
                cout << " instances";
                for (UINT n : populations) { report << ',' << n; cout << ' ' << n; }
            }
            report << endl;
            cout << endl;
        }
        csv.flush();
        if (!csv || !report) throw runtime_error("Cannot save surface timings");
    };
    if(rocky){
        for(int j=1;j<worldCount;++j){
            Body body=Body(j);
            const auto *site=findSite(body);
            if(outerWorld(body) && !site)continue;
            Camera eye;
            eye.planet=body;
            eye.lon=site?site->longitude+0.015:112.;
            eye.lat=site?site->latitude+0.006:12.;
            eye.yaw=32*rad;
            World land(body);
            cout<<"Loading "<<bodyNames[j]<<endl;
            land.init(g,eye.lon,eye.lat,true);
            if(land.native)land.native->seekDay=true;
            else if(!land.patch.pixels.empty()){
                land.patch.active=false;
                land.upload(g);
            }
            double target=body==Body::Moon?.4:body==Body::Mars?.5:.7;
            bench(land,eye,string("rock-")+bodyNames[j],false,false,target,2*target);
        }
        cout<<over<<" stereo median increments above target"<<endl;
        return failures || over ? 1 : 0;
    }
    if(globalLand){
        World earth(Body::Earth);
        earth.init(g,12.,24.,true);
        // Explicitly retire the fine patch to exercise the overview-only path.
        earth.patch.active=false;
        earth.upload(g);
        struct Probe { const char *name; double lon,lat; };
        for(auto site:{Probe{"sahara",12.,24.},Probe{"amazon",-63.,-5.},
                       Probe{"plateau",88.,33.},Probe{"arctic",-43.,76.},
                       Probe{"antarctic",40.,-89.9}}){
            Camera eye;
            eye.lon=site.lon; eye.lat=site.lat;
            if(eye.lat < -65)eye.hour=24.*183; // southern summer, avoid polar night
            eye.yaw=32*rad;
            cout<<site.name<<" overview height "<<earth.ground(eye.lon,eye.lat)<<endl;
            bench(earth,eye,site.name,false,false,1.2,2.);
        }
        cout<<over<<" stereo median increments above target"<<endl;
        return failures || over ? 1 : 0;
    }
    if(roadside){
        World road(Body::Earth);
        const auto &start=places[placeIndex("canyon")];
        road.init(g,start.lon,start.lat,true);
        for(auto id:{"canyon","riverbend"}){
            Camera eye;
            eye.enter(placeIndex(id),road,12.);
            double bearing=eye.yaw;
            eye.lon+=9*cos(bearing)/(111320*cos(eye.lat*rad));
            eye.lat-=9*sin(bearing)/111320;
            road.streamRoads(g,eye.lon,eye.lat);
            road.patch=Patch::load(int((eye.lon+180)*240),int((90-eye.lat)*240));
            road.upload(g);
            bench(road,eye,id,true,false,1.2,2.);
        }
        cout<<over<<" stereo median increments above target"<<endl;
        return failures || over ? 1 : 0;
    }
    for (auto id : {"coprim","jezbed","europaice"}) {
        int index=placeIndex(id);
        const auto &site=places[index];
        World w(site.body);
        w.init(g,site.lon,site.lat,true);
        Camera c;
        c.enter(index,w,20);
        if (w.body==Body::Moon)
            bench(w,c,"moon",false,true,.4,.8);
        else if (w.body==Body::Europa)
            bench(w,c,"europa",false,false,.7,1.4);
        else {
            bench(w,c,"mars",false,true,.5,1.);
            // Synthetic styles on identical relief for direct comparison. These
            // overrides never alter the installed planetary definitions.
            auto &profile=g.surfaceProfiles[int(w.body)];
            auto saved=profile;
            profile.material=4;
            bench(w,c,"ice-fixture",false,true,.7,1.4);
            profile.material=5;
            bench(w,c,"crystal-fixture",false,true,.9,1.8);
            profile=grove;
            bench(w,c,"alien-fixture",true,true,1.5,2.5);
            profile=saved;
        }
        if (!w.native) checkGround(w,c);
    }
    World w(Body::Earth);
    Camera c;
    c.lon=-111.63; c.lat=40.65; c.yaw=160*rad;
    w.init(g,c.lon,c.lat,true);
    bench(w,c,"forest",true,false,1.2,2.);
    if (HawaiianIslands::get().count) {
        c.lon=-155.18; c.lat=19.68; c.yaw=90*rad;
        w.streamRoads(g,c.lon,c.lat);
        w.patch=Patch::load(int((c.lon+180)*240),int((90-c.lat)*240));
        w.upload(g);
        bench(w,c,"jungle",true,false,1.5,2.5);
        bench(w,c,"jungle-stress",true,false,1.5,2.5,true);
    } else cout << "Skipping jungle, missing Hawaiian regional data" << endl;
    if (stereo) cout << over << " stereo median increments above target" << endl;
    return failures ? 1 : 0;
}
