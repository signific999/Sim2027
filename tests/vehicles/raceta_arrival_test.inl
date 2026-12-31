if(mode=="--arrival-test"){
    GPU g;g.init();g.pipeline();g.autoExposure=false;
    auto target=g.make({D3D12_RESOURCE_DIMENSION_TEXTURE2D,0,1440,900,1,1,g.format,{1,0},
        D3D12_TEXTURE_LAYOUT_UNKNOWN,D3D12_RESOURCE_FLAG_ALLOW_RENDER_TARGET},D3D12_RESOURCE_STATE_COMMON);
    pilot::Actor actor;actor.load("actors/Actor1.XML");
    Launch opts;opts.selectLocation(placeIndex("kona"));opts.vehicle="Raceta";
    World w(Body::Earth);w.init(g,-156.046,19.739);
    pilot::Scene sim;sim.init(opts,w,actor);sim.mode="Follow";sim.elevation=.26;
    auto &s=*sim.driver();auto &b=s.vehicle.body;Camera view;
    SpaceFlight flight;
    s.targetBody=int(Body::Titan);s.chooseSite(false);s.siteMode=2;
    sim.draw(view,g,w,false);
    s.origin.alt=150000;s.clearanceM=150000;
    flight.start(s.origin,w,Body::Titan,0,false,s.model.spec.rating/b.mass,s.siteLon,s.siteLat);
    if(!flight.active)throw runtime_error("Hawaii departure");
    vector<double> samples;double jump=0;dyn::V last{};
    for(int k=1;k<=720;k++){
        flight.step(s.origin,w,g,k*.05,.05,false,&b.attitude);
        s.transfer=flight.active;s.transferSeconds=36-k*.05;s.transferFraction=k/720.;
        s.origin.flightAxes={};s.avTime=k*.05;
        sim.draw(view,g,w,false);
        auto relative=b.attitude.inverse().rotate(fleet::delta(s.origin,view).unit());
        if(k>1)jump=max(jump,acos(clamp(relative.dot(last),-1.,1.))/rad);
        last=relative;
        if(k%10||w.body!=Body::Titan)continue;
        auto start=chrono::steady_clock::now();
        flight.stream(view,w,g);
        samples.push_back(chrono::duration<double,milli>(chrono::steady_clock::now()-start).count());
        auto f=view.frame(w,1.6f,float(k*.05));
        g.render(target.Get(),f);
    }
    sort(samples.begin(),samples.end());
    cout<<"Jump deg "<<jump<<" stream ms median "<<samples.at(samples.size()/2)<<" max "<<samples.back()<<endl;
    sim.mode="Normal";sim.draw(view,g,w,false);
    view.mounted=false;view.pitch=-90*rad;view.orbitPitch=true;view.alt=9819825;
    g.beginObjects();g.bridgeScreen.clear();
    auto frame=view.frame(w,1.6f,36);
    frame.forward={0,-1,0,0};frame.right={1,0,0,0};frame.up={0,0,1,0};
    g.render(target.Get(),frame);dump(g,target,"build/titan-limb.rgba");
    s.origin.flightAxes={};b.velocity=flight.shipTangent*nav::entrySpeed(w.body);b.L={};
    s.clearanceM=s.origin.alt-w.ground(s.origin.lon,s.origin.lat)-3.9;
    s.arriveSite();
    double wall=0,simTime=0;
    vector<double> approach;
    int handoffs=0;
    auto lastPage=w.native->page.get();
    for(;wall<360&&s.flyingSite;wall+=.05){
        s.advance(.05,w);
        simTime+=.05+s.advanceEntry(w,.05);
        auto start=chrono::steady_clock::now();
        flight.stream(s.origin,w,g);
        approach.push_back(chrono::duration<double,milli>(chrono::steady_clock::now()-start).count());
        if(lastPage!=w.native->page.get()){
            ++handoffs;lastPage=w.native->page.get();
        }
        if(int(wall*20)%20==0){
            sim.draw(view,g,w,false);
            auto f=view.frame(w,1.6f,float(simTime));
            g.render(target.Get(),f);
        }
        if(int(wall*20)%400==0)cout<<wall<<" s AGL "<<s.clearanceM<<" range "<<s.siteOffset().length()<<" speed "<<b.velocity.length()<<endl;
    }
    sort(approach.begin(),approach.end());
    cout<<"Terrain commits "<<handoffs<<" p99 ms "<<approach[approach.size()*99/100]<<" max ms "<<approach.back()<<endl;
    cout<<"Huygens wall "<<wall<<" simulated "<<simTime<<" AGL "<<s.clearanceM<<" miss "<<s.siteOffset().length()<<endl;
    if(s.flyingSite||!(abs(s.clearanceM-150)<1&&s.siteOffset().length()<2))throw runtime_error("Expedited arrival");
    return 0;
}
