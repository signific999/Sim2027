if(mode=="--navigation-test"){
#include "giant_column_test.inl"
    GPU g;g.init();g.pipeline();g.autoExposure=false;
    auto target=g.make({D3D12_RESOURCE_DIMENSION_TEXTURE2D,0,1440,900,1,1,g.format,{1,0},
        D3D12_TEXTURE_LAYOUT_UNKNOWN,D3D12_RESOURCE_FLAG_ALLOW_RENDER_TARGET},D3D12_RESOURCE_STATE_COMMON);
    pilot::Actor actor;actor.load("actors/Actor1.XML");
    Launch opts;opts.selectLocation(placeIndex("runway"));opts.vehicle="Raceta";
    World w(Body::Earth);w.init(g);
    pilot::Scene sim;sim.init(opts,w,actor);
    sim.mode="Normal";sim.azimuth=0;sim.elevation=-.15;
    Camera view;
    auto &s=*sim.driver();
    SpaceFlight f;
    s.origin.alt=350000;
    array<bool,256> keys{};
    auto read=[&](){s.cruiserControls(.016,0,0,true,0,false,&keys);};
    keys[VK_CONTROL]=keys[VK_SHIFT]=keys['N']=true;read();
    if(s.targetBody!=2)throw runtime_error("Keyboard system select");
    keys={};read();
    keys[VK_CONTROL]=keys[VK_RETURN]=true;read();
    if(s.armedBody!=2)throw runtime_error("Keyboard arming");
    keys={};read();
    input::value[input::ShipExecute]=1;read();
    if(s.requestedBody!=2)throw runtime_error("USB confirmation");
    input::value[input::ShipExecute]=0;read();
    s.requestedBody=-1;
    double time=0;
    auto now=f.systemAt(s.origin,0),end=f.systemAt(s.origin,36);
    auto epoch=Astronomy_AddDays(Astronomy_MakeTime(2026,6,21,0,0,0),s.origin.hour/24);
    auto titan=now.center[int(Body::Titan)]-now.center[int(Body::Saturn)];
    if((titan-nav::System::satellite(606,epoch.tt)).length()>100)throw runtime_error("Generic satellite track");
    int checked=0,avoided=0;
    for(int i=0;i<worldCount;i++)for(int j=0;j<worldCount;j++)if(i!=j){
        nav::Path path;
        if(!path.prepare(i,j,now.axes[i].x*nav::capture(i),now,end))
            throw runtime_error(string("Route clearance ")+bodyNames[i]+" to "+bodyNames[j]);
        checked++;avoided+=!path.bends.empty();
    }
    cout<<checked<<" directed routes, "<<avoided<<" diversions"<<endl;
    for(int j=1;j<=worldCount;j++){
        int dest=j%worldCount;
        cout<<"Route "<<bodyNames[int(w.body)]<<" to "<<bodyNames[dest]<<endl;
        s.targetBody=int(w.body);
        array<bool,worldCount> seen{};
        for(int k=1;k<worldCount;k++){
            s.navCommand(1);
            if(seen[s.targetBody]||s.targetBody==int(w.body))throw runtime_error("Destination cycle");
            seen[s.targetBody]=true;
        }
        s.targetBody=dest;s.requestedBody=-1;
        s.navCommand(2);if(s.armedBody!=dest||s.requestedBody!=-1)throw runtime_error("Arm");
        s.navCommand(2);if(s.requestedBody!=dest)throw runtime_error("Confirm");
        f.start(s.origin,w,Body(dest),time,false);
        if(!f.active)throw runtime_error("Route rejected");
        for(int k=1;k<=36;k++){
            f.step(s.origin,w,g,++time,1,false,&s.vehicle.body.attitude);
            if(k>=5&&!(s.vehicle.body.attitude.rotate(dyn::X).dot(f.shipTangent)>.99999))
                throw runtime_error("Misaligned route");
            s.origin.flightAxes={};s.transfer=f.active;s.avTime=time;s.transferSeconds=36-k;
            if(k==21||k==36){
                s.pages[0]=4;s.pages[1]=3;s.mapMode=dest%3;
                s.vehicle.body.velocity=f.active?dyn::V{}:f.shipTangent*nav::circular(dest);
                s.clearanceM=s.origin.alt-w.ground(s.origin.lon,s.origin.lat)-3.9;
                sim.draw(view,g,w,false);
                w.stream(g,view.lon,view.lat,view.alt);
                g.render(target.Get(),view.frame(w,1.6f,float(time)));
                if(k==36)dump(g,target,"build/nav-"+to_string(dest)+".rgba");
            }
        }
        if(f.active||int(w.body)!=dest||!(abs(s.origin.alt+bodyRadius(w.body)-nav::capture(dest))<.1)
           ||!(s.orbitError()<.1))throw runtime_error("Capture failure");
        cout<<"Capture "<<s.origin.alt<<" m "<<s.vehicle.body.velocity.length()<<" m/s"<<endl;
    }
    cout<<"Navigation passed"<<endl;
    return 0;
}
