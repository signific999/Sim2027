if(mode=="--climb-test"){
    GPU g;g.init();g.pipeline();g.autoExposure=false;
    pilot::Actor actor;actor.load("actors/Actor1.XML");
    int failures=0;
    for(string id:{"huygens","runway","venera13","jezmesa","coprim","mimasice",
                   "caloris","pele","europaice","grooves","basins","enceladusjets","tethysice","dioneice","rheaice"}){
        Launch opts;opts.selectLocation(placeIndex(id));opts.vehicle="Raceta";
        auto &p=places[opts.location];
        World w(p.body);w.init(g,p.lon,p.lat,true);
        pilot::Scene sim;sim.init(opts,w,actor);
        auto &s=*sim.driver();auto &b=s.vehicle.body;
        cout<<"Start "<<id<<" alt "<<s.origin.alt<<" mass "<<b.mass<<" thrust "<<s.model.spec.rating<<endl;
        array<bool,256> keys{};
        auto inputFrame=[&](){s.cruiserControls(.016,0,0,true,0,false,&keys);};
        auto tap=[&](int k){keys[k]=true;inputFrame();keys[k]=false;inputFrame();};
        tap(VK_PRIOR);tap('O');
        if(!s.orbitQueued)throw runtime_error("Queue");
        double maxQ=0,peak=0,maxA=0,climb=0;int time=0,first=-1;
        double previousPitch=asin(clamp(b.attitude.rotate(dyn::X).z,-1.,1.))/rad;
        double trough=0,pitchTravel=0,peakRate=0;
        for(;time<2400&&!s.orbitCoast;time++){
            for(int j=0;j<10;j++){
                s.advance(.1,w);
                double rho=dyn::air(s.environment().planet,s.origin.alt).density;
                double v=b.velocity.length();
                maxQ=max(maxQ,.5*rho*v*v);maxA=max(maxA,s.vehicle.thrust/b.mass);
                double pitch=asin(clamp(b.attitude.rotate(dyn::X).z,-1.,1.))/rad;
                peak=max(peak,pitch);trough=min(trough,pitch);
                pitchTravel+=abs(pitch-previousPitch);
                peakRate=max(peakRate,abs(pitch-previousPitch)/.1);
                previousPitch=pitch;
                climb=max(climb,b.velocity.z);
                if(!isfinite(v)||!isfinite(s.origin.alt))throw runtime_error("Invalid trajectory");
            }
            if(first<0&&s.origin.alt>=100000)first=time+1;
            if(time%100==19)cout<<time+1<<" alt "<<s.origin.alt<<" vs "<<b.velocity.z<<" hor "<<hypot(b.velocity.x,b.velocity.y)<<" pitch "<<asin(b.attitude.rotate(dyn::X).z)/rad<<endl;
        }
        cout<<"Result "<<id<<" 100km "<<first<<" orbit "<<time<<" alt "<<s.origin.alt<<" error "<<s.orbitError()<<" maxQ "<<maxQ<<" pitch "<<peak<<" climb "<<climb<<" thrustAcc "<<maxA<<endl;
        // From level to nose-up, down to braking pitch and back to
        // level is twice the pitch range. Any hunting adds extra travel.
        double extraTravel=pitchTravel-2*(peak-trough);
        cout<<"Pitch "<<id<<" excess deg "<<extraTravel<<" peak deg/s "<<peakRate<<endl;
        if(!isfinite(extraTravel)||extraTravel>12||peakRate>12)failures++;
        if(!s.orbitCoast||maxQ>s.maxQPa||maxA>2.6*s.standardG+.001||abs(s.origin.alt-s.climbTarget())>5)failures++;
        for(int i=0;i<600;i++)s.advance(.1,w);
        if(!s.orbitCoast||abs(s.origin.alt-s.climbTarget())>50||s.orbitError()>2){
            cout<<"Coast failure "<<id<<" "<<s.origin.alt<<" "<<s.orbitError()<<endl;
            failures++;
        }
    }
    return failures;
}
