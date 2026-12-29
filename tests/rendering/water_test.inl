auto check=[](bool ok,const char *why){ if (!ok) throw runtime_error(why); };
check(!world.water(-111.97468,40.788).wet(),"Runway inundated");
check(!world.water(-116.8,36.25).wet(),"Below-sea-level land flooded");
check(world.water(-87,44).inland,"Lake Michigan mask missing");
check(world.water(-111.78,40.2).inland,"Utah Lake mask missing");
auto target=gpu.make({D3D12_RESOURCE_DIMENSION_TEXTURE2D,0,2560,1440,1,1,gpu.format,{1,0},
                      D3D12_TEXTURE_LAYOUT_UNKNOWN,D3D12_RESOURCE_FLAG_ALLOW_RENDER_TARGET},D3D12_RESOURCE_STATE_COMMON);
{
    auto deer=world.water(-111.48270,40.45737);
    check(deer.wet() && deer.inland && deer.id==112084 && deer.level==1646,"Deer Creek surface missing");
    check(!world.water(-111.49491,40.45737).wet(),"Deer Creek hillside flooded");
    check(world.water(-111.418966,40.613228).id==9181,"Jordanelle missing");
    check(world.water(-111.406148,40.949067).id==111920,"Echo missing");
    check(world.water(-111.591899,40.911401).id==111936,"East Canyon missing");
    check(world.water(-111.392314,40.773169).id==111972,"Rockport missing");
    auto saved=sea::weather;
    auto savedSwell=sea::swell;
    SkyWeather overrideWind;
    overrideWind.windKts=32;overrideWind.windFrom=270;
    sea::Controls windTest;
    windTest.start("DeerCreek.xml",overrideWind);
    check(sea::weather.wind==32 && sea::weather.east<-.999f,"Weather wind failed to override scenario");
    sea::Controls controls;
    controls.start("DeerCreek.xml");
    auto state=[&]{return world.waterState(-111.48270,40.45737,deer.id);};
    check(abs(state()-.35)<.001,"Deer Creek region override failed");
    check(abs(world.waterState(-120,32,0)-1.8)<.001,"Wind speed override failed");
    auto example=pilot::Element::read("scenarios/DeerCreek.xml").child("Water");
    example.children.resize(1);
    sea::weather=sea::configure({},example);
    check(state()>0 && state()<1.8,"Missing reservoir shelter");
    sea::weather=controls.scenario;
    pilot::Element manual;manual.tag="Water";
    manual.children.clear();
    pilot::Element rule;rule.tag="Body";rule.attrs={{"id","112084"},{"state","3"}};
    manual.children.push_back(rule);
    sea::weather=sea::configure(sea::weather,manual);
    check(state()==3 && world.waterState(-111.78,40.2,788)<2,"Water override leaked");
    sea::weather=controls.scenario;
    Launch localLaunch;
    localLaunch.selectScenario("DeerCreek.xml");
    pilot::Scene localScene;
    localScene.init(localLaunch,world,actor);
    Camera view;
    view.enter(localLaunch.location,world,19);
    for(int j=0;j<180;++j){
        world.waterTime+=1./60;
        localScene.update({},1./60,world,view,false,0,0);
    }
    check(localScene.units[0].sim->immersion>0,"Deer Creek pontoon failed to float");
    cout<<"Deer Creek level "<<deer.level<<" m, body "<<deer.id<<", pontoon immersion "<<localScene.units[0].sim->immersion<<endl;
    view.enter(localLaunch.location,world,19);
    view.alt=deer.level+38;
    view.pitch=-.28;
    gpu.waterTime=world.waterTime;
    gpu.render(target.Get(),view.frame(world,16.f/9,0));
    dump(gpu,target,"build/deerwater.rgba");
    // Oblique west bank view exposes both depth banding and shoreline aliasing.
    view.lon=-111.4853;
    view.lat=40.45735;
    view.alt=deer.level+88;
    view.yaw=213*rad;
    view.pitch=-.64;
    gpu.render(target.Get(),view.frame(world,16.f/9,0));
    dump(gpu,target,"build/deer-bank.rgba");
    sea::weather=saved;
    sea::swell=savedSwell;
}
{
    auto saved=sea::weather;
    auto savedSwell=sea::swell;
    int savedState=world.seaState;
    world.patch=Patch::load(int((180-157.95)*240),int((90-21.3)*240));
    world.upload(gpu);
    world.seaState=gpu.seaState=4;
    sea::weather={};
    sea::weather.wind=40;
    sea::swell={180,12,15,-157.95,21.3};
    auto waves=sea::spectrum(-157.95,21.3,0,1);
    double open=world.swellGain(-157.95,21.1,0,waves);
    double harbor=world.swellGain(-157.969,21.36,0,waves);
    double onshore=world.oceanExposure(-157.85,21.26,0,-1);
    double offshore=world.oceanExposure(-157.85,21.26,0,1);
    cout<<"Oahu storm swell gain offshore "<<open<<" harbor "<<harbor
        <<" coastal exposure from south "<<onshore<<" north "<<offshore<<endl;
    check(abs(open-5)<.001 && harbor>0 && harbor<open*.25,"Coastal swell shelter failed");
    check(onshore>offshore+.2,"Coastal wind direction lost");
    sea::weather.wind=0;
    check(world.swellGain(-157.95,21.1,0,waves)==open,"Calm local wind erased swell");
    sea::weather.wind=40;
    Camera view;
    view.enter(placeIndex("pacific"),world,19);
    view.lon=-157.969;view.lat=21.36;view.alt=110;view.pitch=-.55;view.yaw=rad*180;
    gpu.render(target.Get(),view.frame(world,16.f/9,0));
    dump(gpu,target,"build/oahu-harbor.rgba");
    sea::weather=saved;
    sea::swell=savedSwell;
    world.seaState=gpu.seaState=savedState;
}
for (string id:{"saltwater","pacific"})
{
    camera.enter(placeIndex(id),world,19);
    world.patch=Patch::load(int((camera.lon+180)*240),int((90-camera.lat)*240));
    world.upload(gpu);
    camera.enter(placeIndex(id),world,19);
    auto c=world.water(camera.lon,camera.lat);
    cout<<id<<" level "<<c.level<<" bed "<<c.bed<<endl;
    check(c.wet() && c.inland==(id=="saltwater"),"Unexpected water type");
    // Compare shorelines across the 90 km grid change and a small camera translation.
    if(id=="saltwater"){
        Camera high=camera;
        high.lon=-112.55; high.yaw=0; high.pitch=-.85;
        for(int altitude:{67000,109000}){
            high.alt=altitude;
            for(int step=0;step<2;++step){
                high.lat=41.2-altitude*.000008+step*.003;
                gpu.render(target.Get(),high.frame(world,16.f/9,0));
                dump(gpu,target,"build/lake-"+to_string(altitude)+"-"+to_string(step)+".rgba");
            }
        }
    }
    for (int i=0;i<100;++i) gpu.render(target.Get(),camera.frame(world,16.f/9,0));
    for (int setting=0;setting<5;++setting)
    {
        gpu.seaState=setting;
        gpu.waterDetail=setting<3 ? setting : 1;
        vector<double> ms;
        for(int i=0;i<24;++i)
        {
            gpu.waterTime=5+i/60.;
            auto elapsed=gpu.render(target.Get(),camera.frame(world,16.f/9,0));
            if(i>=3)ms.push_back(elapsed);
        }
        sort(ms.begin(),ms.end());
        cout<<id<<" state "<<setting<<" detail "<<gpu.waterDetail<<" 1440p median GPU ms "<<ms[10]<<endl;
        dump(gpu,target,"build/"+id+to_string(setting)+".rgba");
    }
    if (id=="saltwater")
    {
        // Fixed-camera motion trace at 81 m above Great Salt Lake. Keep lighting
        // stationary so temporal changes isolate water rather than the sun.
        Camera lake=camera;
        lake.alt=1360;
        lake.pitch=-.34;
        gpu.seaState=3;
        gpu.waterDetail=1;
        auto traceTarget=gpu.make({D3D12_RESOURCE_DIMENSION_TEXTURE2D,0,960,540,1,1,gpu.format,{1,0},
                       D3D12_TEXTURE_LAYOUT_UNKNOWN,D3D12_RESOURCE_FLAG_ALLOW_RENDER_TARGET},D3D12_RESOURCE_STATE_COMMON);
        auto view=lake.frame(world,16.f/9,0);
        ostringstream trace;
        for(int i=0;i<240;++i)
        {
            gpu.waterTime=6+i/60.;
            gpu.render(traceTarget.Get(),view);
            dump(gpu,traceTarget,"",&trace);
            if(i==120)dump(gpu,traceTarget,"build/lake-1360.rgba");
        }
        // Measure the worst change over a 16x16 water region between adjacent
        // frames. Averaging across the region keeps isolated sun glints legal.
        auto pixels=trace.view();
        constexpr size_t stride=960*16*4;
        check(pixels.size()==240*stride,"Missing lake motion samples");
        double peak=0;
        for(size_t frame=stride;frame<pixels.size();frame+=stride)
            for(int tile=0;tile<960;tile+=16)
            {
                int change=0;
                for(int y=0;y<16;++y)
                    for(int x=tile;x<tile+16;++x)
                    {
                        size_t i=frame+4*(960*y+x);
                        int diff=0;
                        for(int c=0;c<3;++c)
                            diff+=int(BYTE(pixels[i+c]))-int(BYTE(pixels[i+c-stride]));
                        change+=abs(diff);
                    }
                peak=max(peak,change/(256.*3));
            }
        cout<<"Great Salt Lake 1360 m peak tile change "<<peak<<endl;
        check(peak>0 && peak<2.5,"Frozen or excessively fast lake ripples");
        gpu.seaState=world.seaState;
        Camera shore=camera;
        shore.lon=-112.32;
        shore.lat=40.69114;
        shore.yaw=0;
        check(!world.water(shore.lon,shore.lat).wet(),"Shore test must start on land");
        fleet::Session car("Roadster",shore,world);
        car.vehicle.body.velocity=dyn::Y*24;
        for(auto &wheel:car.vehicle.spec.wheels)wheel.rate=24/wheel.radius;
        car.u.throttle=.8;
        for(int i=0;i<420;++i)
        {
            world.waterTime+=1./60;
            car.advance(1./60,world);
        }
        cout<<"Shore crossing lat "<<car.origin.lat<<" flooded "<<car.flooding<<endl;
        check(car.flooding>0 && world.water(car.origin.lon,car.origin.lat).wet(),"Car failed to cross shore");
    }
    else
    {
        gpu.whitecaps=false;
        gpu.render(target.Get(),camera.frame(world,16.f/9,0));
        dump(gpu,target,"build/pacific-no-foam.rgba");
        gpu.whitecaps=true;
        for (int state : {2,4})
        for (int altitude : {150,1000,5000})
        {
            gpu.seaState=state;
            Camera flight=camera;
            flight.alt=altitude;
            flight.pitch=-.65;
            flight.hour=23;
            gpu.waterDetail=1;
            gpu.render(target.Get(),flight.frame(world,16.f/9,0));
            dump(gpu,target,"build/flight-"+to_string(state)+"-"+to_string(altitude)+".rgba");
        }
        auto stereo=gpu.make({D3D12_RESOURCE_DIMENSION_TEXTURE2D,0,2160,2160,1,1,gpu.format,{1,0},
                       D3D12_TEXTURE_LAYOUT_UNKNOWN,D3D12_RESOURCE_FLAG_ALLOW_RENDER_TARGET},D3D12_RESOURCE_STATE_COMMON);
        gpu.waterDetail=1;
        vector<double> pairs;
        for(int i=0;i<51;++i)
        {
            auto f=camera.frame(world,1,0,true);
            double ms=0;
            for(float x:{-.032f,.032f})
            {
                XrView eye{XR_TYPE_VIEW};
                eye.pose.orientation.w=1;
                eye.pose.position.x=x;
                eye.fov={-.81f+x,.81f+x,.81f,-.81f};
                ms+=gpu.render(stereo.Get(),XR::eyeFrame(f,eye),x>0);
            }
            if (i>=10)pairs.push_back(ms);
        }
        sort(pairs.begin(),pairs.end());
        cout<<"Balanced synthetic stereo pair GPU ms "<<pairs[20]<<endl;
        config.selectScenario("Water.xml");
        world.seaState=4;
        scene.init(config,world,actor);
        check(scene.units.size()==2 && !scene.units[1].parked,"Floating scenario inactive");
        Camera watch=camera;
        for(int j=0;j<120;++j)
        {
            world.waterTime+=1./60;
            scene.update({},1./60,world,watch,false,0,0);
        }
        check(scene.units[1].sim->immersion>0,"Unoccupied platform inactive");
        scene.hours=19;
        scene.draw(watch,gpu,world,false);
        gpu.waterTime=world.waterTime;
        gpu.render(target.Get(),watch.frame(world,16.f/9,0));
        dump(gpu,target,"build/Water-scenario.rgba");
        gpu.beginObjects();
        fleet::Session large("Pontoon",camera,world);
        auto &spec=large.vehicle.spec;
        spec.dry=95000000;
        spec.hull={310,42,20,-12,185000,0};
        large.vehicle.body.mass=spec.dry;
        large.vehicle.body.inertia={2e10,7.8e11,7.8e11};
        large.origin.alt=2;
        world.seaState=4;
        auto begin=chrono::steady_clock::now();
        for(int i=0;i<600;++i)
        {
            world.waterTime+=1./60;
            large.advance(1./60,world);
        }
        cout<<"310m hull simulation CPU ms/frame "<<chrono::duration<double,milli>(chrono::steady_clock::now()-begin).count()/600
            <<" final height "<<large.origin.alt<<endl;
        check(abs(large.origin.alt-2)<.6 && large.vehicle.body.attitude.rotate(dyn::Z).z>.98,"Large hull unstable");
    }
    for (string model:{"Roadster","Trainer","Pontoon"})
    {
        world.waterTime=0;
        world.seaState=4;
        fleet::Session session(model,camera,world);
        auto &body=session.vehicle.body;
        if(model=="Trainer")
        {
            session.origin.alt=c.level+4;
            body.velocity=body.attitude.rotate(dyn::X*42)-dyn::Z*4;
            session.u.throttle=session.lever=0;
        }
        if(model=="Roadster")body.velocity=body.attitude.rotate(dyn::X*16);
        double low=1e5,high=-1e5;
        for (int k=0;k<1200;++k)
        {
            world.waterTime+=1./60;
            session.advance(1./60,world);
            double height=session.origin.alt-c.level;
            if(model=="Pontoon"){
                auto waves=sea::spectrum(session.origin.lon,session.origin.lat,world.waterTime,1);
                height-=world.swellGain(session.origin.lon,session.origin.lat,c.id,waves)*sea::displacement(waves,0,0,c.inland);
            }
            check(isfinite(height) && isfinite(body.L.length()) && height>=c.bed-c.level,"Unstable water impact");
            if (k>600) {low=min(low,height);high=max(high,height);}
        }
        cout<<model<<" waterline-relative height "<<low<<".."<<high<<" flooding "<<session.flooding<<endl;
        if (model=="Pontoon")
        {
            check(low>-.9 && high<2 && high-low>.003 && body.attitude.rotate(dyn::Z).z>.85,"Pontoon unstable");
            session.orbit=1.95;
            session.draw(camera,gpu,world,false);
            gpu.waterTime=world.waterTime;
            gpu.render(target.Get(),camera.frame(world,16.f/9,0));
            dump(gpu,target,"build/"+id+"-hull.rgba");
            gpu.beginObjects();
        }
        else check(high<-.5 && session.flooding>.9,"Vehicle did not sink");
    }
    if(id=="pacific"){
        // Lock the waves, sun and exposure so only the cloud deck changes.
        gpu.seaState=world.seaState=1;
        gpu.waterTime=5;
        gpu.waterDetail=1;
        gpu.cloudBase=1500;
        gpu.cloudTop=3500;
        gpu.cloudDensity=1;
        auto sunset=[&](int altitude,int heading,string name){
            Camera view=camera;
            view.alt=altitude;
            view.yaw=heading*rad;
            view.pitch=-.12;
            auto frame=view.frame(world,16.f/9,0);
            frame.sun={float(sin(view.yaw)*.9993908),.0348995f,float(cos(view.yaw)*.9993908),frame.sun.w};
            vector<double> ms;
            if(name.empty())gpu.render(target.Get(),frame);
            else for(int i=-10;i<51;++i){
                double elapsed=gpu.render(target.Get(),frame);
                if(i>=0)ms.push_back(elapsed);
            }
            // Measure the disc peak and area of bright glitter below the horizon.
            ostringstream stream;
            dump(gpu,target,"",&stream,true);
            auto pixels=stream.view();
            int peak=0,bright=0;
            for(int y=615;y<850;++y)
                for(int x=1160;x<1400;++x){
                    int i=4*(2560*y+x);
                    int rgb=BYTE(pixels[i])+BYTE(pixels[i+1])+BYTE(pixels[i+2]);
                    peak=max(peak,rgb);
                    if(rgb>600)++bright;
                }
            if(!name.empty()){
                sort(ms.begin(),ms.end());
                ofstream("build/"+name+".rgba",ios::binary).write(pixels.data(),pixels.size());
                cout<<name<<" 1440p median GPU ms "<<ms[25]<<" p95 "<<ms[48]
                    <<" reflection peak "<<peak/3.<<" bright pixels "<<bright<<endl;
            }
            return pair{peak/3.,bright};
        };
        for(int altitude:{5,1200}){
            gpu.clouds=2;
            double clearPeak=0;
            for(int cover:{0,55,100}){
                gpu.cloudCover=cover*.01f;
                string name="sun-water-"+to_string(altitude)+"-"+to_string(cover);
                double peak=sunset(altitude,0,name).first;
                if(cover==0)clearPeak=peak;
                if(cover==100)check(peak>70 && clearPeak-peak>60,"Overcast should suppress direct sun and retain sky reflection");
            }
            for(int quality:{1,3}){
                gpu.clouds=quality;
                double peak=sunset(altitude,0,"").first;
                cout<<"Overcast "<<altitude<<" m quality "<<quality<<" reflection peak "<<peak<<endl;
                check(peak>70 && clearPeak-peak>20,"Overcast water reflection outside expected range");
            }
        }
        // World Editor Earth preview with Clouds enabled and Fog disabled.
        // Look into several different cloud banks at the same solar elevation.
        gpu.clouds=2;
        gpu.cloudBase=3000;
        gpu.cloudTop=5000;
        gpu.cloudCover=.45f;
        gpu.waterTime=0;
        gpu.editorClearAir=true;
        gpu.weather.presetAir(0);
        gpu.ao=1;
        for(int altitude:{5,1200}){
            for(int heading:{0,90,180,270}){
                string name="editor-sun-"+to_string(altitude)+"-"+to_string(heading);
                int bright=sunset(altitude,heading,name).second;
                if(altitude==5 && heading==270)check(bright<2500,"Excessive glare under broken cloud");
                if(altitude==5 && heading==180)check(bright>3500,"Sunlit gap lost its glitter");
            }
        }
    }
}
return 0;
