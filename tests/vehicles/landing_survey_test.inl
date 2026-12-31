if(mode=="--landing-survey-test"){
    GPU g;g.init();g.pipeline();g.autoExposure=false;
    pilot::Actor actor;actor.load("actors/Actor1.XML");
    for(string id:{"runway","coprim","huygens","jezmesa","mimasice"}){
        Launch opts;opts.selectLocation(placeIndex(id));opts.vehicle="Raceta";
        auto &p=places[opts.location];World w(p.body);w.init(g,p.lon,p.lat,true);
        pilot::Scene sim;sim.init(opts,w,actor);sim.mode="Normal";sim.elevation=-.16;
        auto &s=*sim.driver();auto &b=s.vehicle.body;
        s.origin.alt=w.ground(s.origin.lon,s.origin.lat)+153.9;s.clearanceM=150;
        s.setAssist();b.velocity={};
        array<bool,256> keys{};
        auto tap=[&](int k,bool shift=false){
            keys[VK_CONTROL]=true;keys[VK_SHIFT]=shift;keys[k]=true;
            s.cruiserControls(.016,0,0,true,0,false,&keys);
            keys={};s.cruiserControls(.016,0,0,true,0,false,&keys);
        };
        tap('7',true);
        auto &q=s.survey;
        using Clock=chrono::steady_clock;
        vector<double> costs;
        for(int i=0;i<120&&q.done<99;i++){
            auto t=Clock::now();s.updateSurvey(w);
            costs.push_back(chrono::duration<double,milli>(Clock::now()-t).count());
        }
        if(q.done!=99||q.selected!=-1||s.flyingSite)throw runtime_error("Survey state");
        int good=0;
        for(auto &cell:q.cells)if(cell.state==decltype(s.survey.cells)::value_type::Level)++good;
        sort(costs.begin(),costs.end());
        cout<<id<<" level "<<good<<" calls "<<costs.size()<<" p95 ms "<<costs[costs.size()*95/100]<<endl;
        tap(VK_RETURN);
        if(s.siteBody>=0||s.flyingSite)throw runtime_error("Unselected pad accepted");
        tap(VK_OEM_PERIOD);
        Camera view;
        auto target=g.make({D3D12_RESOURCE_DIMENSION_TEXTURE2D,0,1440,900,1,1,g.format,{1,0},
            D3D12_TEXTURE_LAYOUT_UNKNOWN,D3D12_RESOURCE_FLAG_ALLOW_RENDER_TARGET},D3D12_RESOURCE_STATE_COMMON);
        sim.draw(view,g,w,false);
        g.render(target.Get(),view.frame(w,1.6f,0));
        dump(g,target,"build/survey-"+id+".rgba");
        if(id=="runway"){
            auto measure=[&](bool open){
                s.survey.open=open;
                vector<double> ms;
                for(int j=0;j<22;j++){
                    sim.draw(view,g,w,false);
                    double cost=g.render(target.Get(),view.frame(w,1.6f,0));
                    if(j>=4)ms.push_back(cost);
                }
                sort(ms.begin(),ms.end());
                cout<<"Land GPU survey "<<open<<" median "<<ms[9]<<" p95 "<<ms[17]<<endl;
            };
            measure(false);measure(true);
        }
        if(id=="runway"&&!good)throw runtime_error("No level runway pad");
        if(good){
            if(id=="runway"&&good>1)tap(VK_OEM_PERIOD);
            auto selected=q.cells[q.selected];
            tap(VK_RETURN);
            if(s.siteLon!=selected.lon||s.siteLat!=selected.lat||s.flyingSite||s.siteIndex!=-2)throw runtime_error("Operator designation");
            tap(VK_RETURN);
            if(s.flyingSite||s.armedBody!=int(p.body))throw runtime_error("Expected arm");
            tap(VK_RETURN);
            if(!s.flyingSite)throw runtime_error("Expected approach");
            s.siteTraffic=true;
            for(int j=0;j<30;j++)s.advance(.05,w);
            if(s.siteClear||s.siteLon!=selected.lon||s.siteLat!=selected.lat||s.clearanceM<145)throw runtime_error("Divert or unsafe descent");
            s.setAssist();s.siteTraffic=false;
            if(id=="runway"){
                s.arriveSite();
                for(int j=0;j<3000&&s.flyingSite;j++)s.advance(.1,w);
                cout<<"Pilot-selected landing "<<s.siteOffset().length()<<" m, AGL "<<s.clearanceM<<endl;
                if(s.flyingSite||s.siteOffset().length()>1||s.clearanceM>.05||!s.gearReady())throw runtime_error("Pilot-selected landing");
                s.origin.alt+=150;s.clearanceM=150;b.velocity={};
            }
        }
        s.startSurvey(true);
        for(int i=0;i<110&&q.done<99;i++)s.updateSurvey(w);
        if(q.done!=99||!q.wide)throw runtime_error("Wide scan");
        int wide=0;
        for(auto &pad:q.cells)if(pad.state==decltype(s.survey.cells)::value_type::Level)++wide;
        cout<<id<<" wide "<<wide<<endl;
        using State=decltype(s.survey.cells)::value_type;
        auto flat=[](double){return 0.;};
        auto ridge=[](double f){return f>.42&&f<.58?125.:0.;};
        double radius=bodyRadius(p.body);
        if(s.traceSurvey(radius,150,260,0,ridge).state!=State::Masked||
           s.traceSurvey(radius,150,260,0,flat).state!=State::Unknown||
           s.traceSurvey(radius,26000,0,0,flat).state!=State::Out||
           s.traceSurvey(radius,30,240,0,flat).state!=State::Out)
            throw runtime_error("Radar geometry");
        s.origin.alt=w.ground(s.origin.lon,s.origin.lat)+5003.9;s.clearanceM=5000;b.velocity={};
        s.startSurvey(true);costs.clear();
        for(int i=0;i<110&&q.done<99;i++){
            auto t=Clock::now();s.updateSurvey(w);
            costs.push_back(chrono::duration<double,milli>(Clock::now()-t).count());
        }
        int recon=0,masked=0;
        for(auto &pad:q.cells){
            if(pad.state==State::Level)throw runtime_error("Distant false clearance");
            recon+=pad.state==State::Recon;masked+=pad.state==State::Masked;
        }
        if(q.done!=99||q.pitchM!=2500)throw runtime_error("Altitude coverage");
        sort(costs.begin(),costs.end());
        cout<<id<<" recon "<<recon<<" masked "<<masked<<" p95 ms "<<costs[costs.size()*95/100]<<endl;
        if(id=="runway"&&!recon)throw runtime_error("No recon");
        s.cyclePad(1);
        sim.draw(view,g,w,false);
        g.render(target.Get(),view.frame(w,1.6f,0));
        dump(g,target,"build/survey-high-"+id+".rgba");
        if(recon){
            s.designatePad();
            if(s.siteIndex!=-3||s.siteMode!=2)throw runtime_error("Recon designation");
            s.siteMode=3;s.arriveSite();if(s.flyingSite)throw runtime_error("Recon autoland");
        }
        s.avTime+=91;s.updateSurvey(w);
        if(s.validSurvey())throw runtime_error("Stale survey");
    }
    for(string id:{"pele","jezmesa","europaice","orbitjupiter","orbitsaturn","orbituranus","orbitneptune"}){
        auto &p=places[placeIndex(id)];bool giant=nav::gas(int(p.body));
        World w(p.body);w.init(g,p.lon,p.lat,!giant);g.beginObjects();
        auto target=g.make({D3D12_RESOURCE_DIMENSION_TEXTURE2D,0,1280,800,1,1,g.format,{1,0},
            D3D12_TEXTURE_LAYOUT_UNKNOWN,D3D12_RESOURCE_FLAG_ALLOW_RENDER_TARGET},D3D12_RESOURCE_STATE_COMMON);
        Camera c;c.planet=p.body;c.lat=p.lat;c.lon=p.lon;c.yaw=37*rad;
        double ground=giant?0:w.ground(c.lon,c.lat);
        for(int j=0;j<3;j++){
            c.alt=giant?bodyRadius(p.body):ground+(id=="jezmesa"?4000.:j==2?380.:4.);
            c.pitch=id=="jezmesa"?.06:j==2?-.73:id=="pele"?.38:0;
            if(giant){c.lat=18;c.yaw=c.pitch=0;}
            w.stream(g,c.lon,c.lat,c.alt);
            auto f=c.frame(w,1.6f,0);
            float el=float((id=="jezmesa"?4:j==2&&!giant?-22:12)*rad);
            f.sun={.6f*cosf(el),sinf(el),.8f*cosf(el),0};
            if(giant)f.sun={.8f,.0f,-.6f,0};
            f.solar[14].w=j==0?0:j==1?20:3600;
            vector<double> ms;
            for(int n=0;n<16;n++){
                double t=g.render(target.Get(),f);
                if(n>4)ms.push_back(t);
            }
            sort(ms.begin(),ms.end());
            cout<<id<<" "<<j<<" GPU "<<ms[5]<<endl;
            dump(g,target,"build/env-"+id+to_string(j)+".rgba");
        }
    }
    return 0;
}
