if(mode=="--building-test"){
    using Clock=chrono::steady_clock;
    using dyn::V;
    auto check=[](bool ok,const char *why){if(!ok)throw runtime_error(why);};
    auto elapsed=[](auto start){return chrono::duration<double,milli>(Clock::now()-start).count();};
    auto report=[](string name,vector<double> times){
        sort(times.begin(),times.end());
        cout<<name<<" median "<<times[times.size()/2]<<" ms p95 "<<times[times.size()*95/100]<<" ms"<<endl;
    };
    World w;
    pilot::Scene scene;
    pilot::Actor actor;
    actor.load("actors/Actor1.XML");
    Launch config;
    config.selectScenario("MustangRange.xml");
    scene.init(config,w,actor);
    scene.units.pop_back();
    scene.drone={};
    scene.panels.clear();
    auto staging=make_unique<GPU>();
    auto start=Clock::now();
    w.uploadAirfieldLights(*staging,roads::atlas(roads::Region::Utah),true);
    auto &index=*w.buildings;
    cout<<index.faces.size()<<" triangles in "<<index.cells.size()<<" cells, geometry preparation "<<elapsed(start)<<" ms"<<endl;
    check(index.faces.size()>100000,"Missing Utah geometry");
    // Separately verify a pitched roof, a wall and an earlier obstruction.
    vector<XMFLOAT4> fixture={{-112,41,1400,14},{0,0,-5,-3},{5,-3,7,0},
        {-112,41,1400,13},{0,0,-5,-3},{5,-3,5,3},
        {-112,41,1399.96f,17},{0,0,0,0},{10,0,6,1.5}};
    BuildingIndex sample(fixture);
    double first=2;
    bool roof=false;
    V normal;
    check(sample.intersect(-112,41,1404,{0,0,-8},first,normal,roof)&&roof&&
        abs(first-.3175)<.001&&normal.z>.8,"Pitched roof intersection");
    first=.1;
    check(!sample.intersect(-112,41,1404,{0,0,-8},first,normal,roof),"Earlier hit ignored");
    first=2;
    check(sample.intersect(-112,41-6/sample.blocks[0].north,1397,{0,6,0},first,normal,roof)
        &&!roof&&abs(first-.5)<.001&&normal.y<-.99,"Wall intersection");
    first=2;
    check(!sample.intersect(-112,41,1410,{0,0,-2},first,normal,roof),"Above roof");
    struct Query {Camera at;V step;};
    vector<Query> rays;
    auto unpack=[](XMFLOAT3 p){return V{p.x,p.y,p.z};};
    for(auto &b:index.blocks){
        if(b.altitude<1000||b.altitude>2500||b.end==b.begin)continue;
        for(unsigned j=b.begin;j<b.end;j++){
            auto &f=index.faces[j];
            if(f.roof!=(rays.size()%2==0))continue;
            V a=unpack(f.a),u=unpack(f.b),v=unpack(f.c);
            V n=(u-a).cross(v-a);
            if(n.length()<.01)continue;
            n=n.unit();
            if(n.z<0)n=n*(-1.);
            auto p=(a+u+v)*(1./3)+n*3;
            Camera at;at.planet=Body::Earth;
            at.lon=b.lon+p.x/b.east;at.lat=b.lat+p.y/b.north;at.alt=b.altitude+p.z;
            rays.push_back({at,n*(-6.)});
            break;
        }
    }
    check(rays.size()>1000,"Too few city test rays");
    vector<double> samples;
    int walls=0,roofs=0;
    for(int frame=0;frame<600;frame++){
        auto t=Clock::now();
        for(int i=0;i<800;i++){
            auto &q=rays[((frame*800u+i)*7919u)%rays.size()];
            first=2;
            if(index.intersect(q.at.lon,q.at.lat,q.at.alt,q.step,first,normal,roof)){
                if(roof)roofs++;else walls++;
            }
        }
        samples.push_back(elapsed(t));
    }
    report("800 distributed segments",samples);
    cout<<walls<<" wall hits, "<<roofs<<" roof hits"<<endl;
    check(walls&&roofs&&walls+roofs==480000,"Lost building contacts");
    auto &fx=scene.effects;
    fx.detail=2;
    Camera eye=scene.driver()->origin;
    int hits=0;
    samples.clear();
    for(int frame=0;frame<600;frame++){
        auto t=Clock::now();
        for(int i=frame*100/60;i<(frame+1)*100/60;i++){
            auto &q=rays[i%rays.size()];
            pilot::Scene::PracticeRound shot{q.at,q.step*120,{},0,false,true};
            if(scene.moveRound(shot,w,1./120))hits++;
        }
        fx.update(scene.units,w,eye,1./60);
        samples.push_back(elapsed(t));
    }
    report("100 terminal rounds/s including effects update",samples);
    cout<<hits<<" stopped, "<<fx.buildingScars.size()<<" damage sites"<<endl;
    check(hits>950&&fx.buildingScars.size()==256,"Missing sustained building damage");
    // Fire a continuous stream through the live projectile loop. Compare
    // identical initial conditions with and without the building index.
    auto active=w.buildings;
    for(bool enabled:{false,true}){
        w.buildings=enabled?active:nullptr;
        samples.clear();
        fx.pool.clear();fx.buildingScars.clear();
        scene.rounds.clear();
        // Pick a roof with ground clearance and room for a 2 m spread.
        bool selected=false;
        for(auto &q:rays){
            if(q.step.z> -5.99||q.at.alt-w.ground(q.at.lon,q.at.lat)<16)continue;
            selected=true;
            for(double x:{-3.,3.})for(double y:{-3.,3.}){
                auto p=q.at;p.translate(x,y);
                first=2;
                if(!index.intersect(p.lon,p.lat,p.alt,{0,0,-6},first,normal,roof)||!roof)selected=false;
            }
            if(selected){eye=q.at;break;}
        }
        check(selected,"No clear roof fixture");
        if(enabled){
            Camera ramp;ramp.enter(placeIndex("runway"),w,0);
            fleet::Session heli("R44",ramp,w);
            double height=heli.origin.alt-w.ground(heli.origin.lon,heli.origin.lat);
            double roofLevel=eye.alt-3;
            heli.origin=eye;
            heli.origin.alt=roofLevel+height+.08;
            heli.vehicle.body.velocity={0,0,-.25};
            for(int i=0;i<180;i++)heli.advance(1./60,w);
            cout<<"Utah roof clearance "<<heli.origin.alt-roofLevel<<" m"<<endl;
            check(heli.origin.alt>roofLevel+.3&&heli.origin.alt<roofLevel+3&&
                  heli.vehicle.body.velocity.length()<.15,"R44 failed to settle on mapped building");
        }
        eye.alt+=360;
        int fired=0;
        for(int frame=0;frame<600;frame++){
            auto t=Clock::now();
            for(int tick=0;tick<2;tick++){
                while(fired*120<(frame*2+tick+1)*100){
                    Camera p=eye;
                    p.translate(2*sin(fired*.17),2*cos(fired*.11));
                    scene.rounds.push_back({p,{0,0,-800},{},0,false,true});
                    ++fired;
                }
                erase_if(scene.rounds,[&](auto &shot){return scene.moveRound(shot,w,1./120);});
            }
            fx.update(scene.units,w,eye,1./60);
            if(frame>=60)samples.push_back(elapsed(t));
        }
        report(enabled?"Sustained stream with buildings":"Sustained stream without buildings",samples);
        cout<<fired<<" fired, "<<scene.rounds.size()<<" airborne, "<<fx.buildingScars.size()<<" damage sites"<<endl;
        check(!enabled||!fx.buildingScars.empty(),"Stream missed all buildings");
    }
    fx.buildingScars.clear();
    fx.buildingHit(eye,dyn::Z,true,false);
    fx.buildingHit(eye,dyn::Z,true,true);
    check(fx.buildingScars.size()==1&&fx.buildingScars.front().damage==4,"Damage accumulation");
    Camera ramp;
    ramp.enter(placeIndex("runway"),w,0);
    float base=float(w.ground(ramp.lon,ramp.lat)),level=base+32;
    float lon=float(ramp.lon),lat=float(ramp.lat);
    w.buildings=make_shared<BuildingIndex>(vector<XMFLOAT4>{
        {lon,lat,level,13},{0,0,-60,-60},{60,-60,60,60},
        {lon,lat,level,13},{0,0,-60,-60},{60,60,-60,60}});
    for(string id:{"Corvette","F15D","Raceta"}){
        fleet::Session vehicle(id,ramp,w);
        vehicle.origin.alt+=32.08;
        vehicle.vehicle.body.velocity={0,0,-.25};
        for(int i=0;i<180;i++)vehicle.advance(1./60,w);
        double gap=vehicle.origin.alt-level;
        cout<<id<<" rooftop height "<<gap<<" m"<<endl;
        check(gap>.26&&gap<5&&abs(vehicle.vehicle.body.velocity.z)<.2,"Vehicle roof support");
    }
    return 0;
}
