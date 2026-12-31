if(mode=="--surface-test"){
    GPU g;g.init();g.pipeline();g.autoExposure=false;
    auto target=g.make({D3D12_RESOURCE_DIMENSION_TEXTURE2D,0,1440,900,1,1,g.format,{1,0},
        D3D12_TEXTURE_LAYOUT_UNKNOWN,D3D12_RESOURCE_FLAG_ALLOW_RENDER_TARGET},D3D12_RESOURCE_STATE_COMMON);
    pilot::Actor actor;actor.load("actors/Actor1.XML");
    Launch opts;opts.selectLocation(placeIndex("runway"));opts.vehicle="Raceta";
    World w(Body::Earth);w.init(g);
    pilot::Scene sim;sim.init(opts,w,actor);sim.mode="Normal";sim.elevation=-.16;
    auto &s=*sim.driver();auto &b=s.vehicle.body;Camera view;
    SpaceFlight flight;
    double time=0;
    int failed=0;
    auto draw=[&](string file){
        sim.draw(view,g,w,false);
        g.render(target.Get(),view.frame(w,1.6f,float(time)));
        dump(g,target,"build/site-"+file+".rgba");
    };
    s.targetBody=int(Body::Jupiter);s.chooseSite(false);
    if(s.siteBody>=0)throw runtime_error("Giant site");
    for(string id:{"coprim","jezmesa","huygens","runway"}){
        auto &p=places[placeIndex(id)];
        s.origin.alt=200000;s.clearanceM=200000;s.siteBody=-1;
        s.targetBody=int(p.body);s.siteMode=2;
        s.pages[0]=4;
        s.panelAction({0,s.screenX(0,130),90});
        if(s.siteBody!=int(p.body))throw runtime_error("Touch site selection");
        s.siteBody=-1;
        for(int i=0;i<=int(places.size());i++){
            s.chooseSite(false);
            if(s.siteBody>=0&&abs(s.siteLon-p.lon)<1e-7&&abs(s.siteLat-p.lat)<1e-7)break;
        }
        if(s.siteBody!=int(p.body)||abs(s.siteLat-p.lat)>1e-7)throw runtime_error("Missing site");
        cout<<"Site "<<id<<endl;draw(id+"-plan");
        flight.start(s.origin,w,p.body,time,false,s.model.spec.rating/b.mass,p.lon,p.lat);
        if(!flight.active)throw runtime_error("Site route");
        for(int k=0;k<36;k++)flight.step(s.origin,w,g,++time,1,false,&b.attitude);
        b.L={};b.velocity=flight.shipTangent*nav::entrySpeed(w.body);s.origin.flightAxes={};
        s.clearanceM=s.origin.alt-w.ground(s.origin.lon,s.origin.lat)-3.9;
        if(!(b.velocity.unit().dot(s.siteOffset().unit())>.9999))throw runtime_error("Site course");
        s.navCommand(2);
        if(s.armedBody!=s.siteBody)throw runtime_error("Local site arm");
        s.navCommand(2);
        if(!s.flyingSite)throw runtime_error("Local site confirmation");
        draw(id+"-entry");
        for(int j=0;j<36000&&s.flyingSite;j++){
            s.advance(.1,w);
            if(j%3000==0)cout<<j/10<<"s "<<s.siteOffset().length()<<" m "<<s.clearanceM<<" agl "<<b.velocity.length()<<" m/s"<<endl;
        }
        cout<<"Hold "<<id<<" "<<s.siteOffset().length()<<" m "<<s.clearanceM<<" agl "<<b.velocity.length()<<" m/s "<<s.notice<<endl;
        if(s.flyingSite||!(s.siteOffset().length()<2&&abs(s.clearanceM-150)<1)){
            failed++;s.setAssist();continue;
        }
        draw(id+"-hover");
        s.gearDown=false;
        for(int j=0;j<120;j++)s.advance(.1,w);
        s.siteMode=3;s.arriveSite();
        for(int j=0;j<2500&&s.flyingSite;j++)s.advance(.1,w);
        cout<<"Landing "<<id<<" "<<s.clearanceM<<" divert "<<s.landingShift<<" "<<s.notice<<endl;
        if(s.flyingSite||s.touchdownSpeed>2.5||(id=="runway"&&(s.clearanceM>.001||!s.gearReady())))failed++;
    }
    if(!failed){
        s.siteMode=3;s.siteTraffic=true;s.origin.alt+=150;s.clearanceM=150;s.arriveSite();
        for(int j=0;j<100;j++)s.advance(.1,w);
        if(s.siteClear||s.clearanceM<145)throw runtime_error("Occupied site");
        s.siteTraffic=false;
        s.siteMode=1;s.arriveSite();s.advance(.1,w);
        if(s.flyingSite)throw runtime_error("Deorbit release");
        s.siteMode=2;s.arriveSite();
        array<bool,256> keys{};keys['W']=true;
        s.cruiserControls(.016,0,0,true,0,false,&keys);
        if(s.flyingSite)throw runtime_error("Manual override");
    }
    if(failed)throw runtime_error("Surface flight failures "+to_string(failed));
    return 0;
}
