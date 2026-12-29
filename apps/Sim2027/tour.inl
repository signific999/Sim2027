if (mode=="--tour" || mode=="--tour-preview")
{

    bool preview=mode=="--tour-preview";
    UINT width=preview?640:1920,height=preview?360:1080;
    const char *path=preview?"build/tour-preview.rgba":"build/tour.rgba";
    if(filesystem::exists(path) && !preview)throw runtime_error("Move existing build/tour.rgba before rendering.");
    ofstream movie(path,ios::binary);
    movie.exceptions(ios::badbit|ios::failbit);
    auto target=gpu.make({D3D12_RESOURCE_DIMENSION_TEXTURE2D,0,width,height,1,1,gpu.format,{1,0},
        D3D12_TEXTURE_LAYOUT_UNKNOWN,D3D12_RESOURCE_FLAG_ALLOW_RENDER_TARGET},D3D12_RESOURCE_STATE_COMMON);
    struct Shot {string place; double hour; string subject;};
    const Shot shots[]={
        {"slc",13,"orbit"},{"wasatch",16,"ridge"},{"wasatch",19,"forest"},
        {"runway",22,"Bavaria"},{"slc",24,"F15D"},{"saltwater",25,"sunset"},
        {"kslc16l",30,"airport"},{"runway",31,"lights"},
        {"napali",21,"coast"},{"oahu",23,"R44"},{"oahu",25,"waves"},
        {"oahu",26,"Truman"},{"oahu",26,"F14B"},
        {"copernicus",0,"orbit"},{"copernicus",0,"base"},
        {"jezero",0,"orbit"},{"jezero",0,"base"},{"slc",3,"orbit"}
    };
    constexpr int dwell[]={105,105,210,116,133,270,240,120,144,123,255,156,120,95,148,95,148,118};
    constexpr int legs[]={0,104,65,84,65,84,82,56,150,85,75,66,72,210,90,213,90,208};
    static_assert(size(dwell)==size(shots));
    gpu.density={3,2,2};
    gpu.waterDetail=2;gpu.whitecaps=true;gpu.runwayDetail=2;
    static_assert(size(legs)==size(shots));
    auto smooth=[](double x){x=clamp(x,0.,1.);return x*x*(3-2*x);};
    auto unit=[](const Camera &c){
        double a=c.lat*rad,b=c.lon*rad;
        return dyn::V{cos(a)*cos(b),cos(a)*sin(b),sin(a)};
    };
    auto arc=[&](Camera &c,const Camera &a,const Camera &b,double q){
        auto va=unit(a),vb=unit(b);
        double angle=acos(clamp(va.dot(vb),-1.,1.));
        auto v=angle<1e-8?va:(va*sin((1-q)*angle)+vb*sin(q*angle)).unit();
        c.lat=asin(v.z)/rad;c.lon=atan2(v.y,v.x)/rad;
        c.yaw=a.yaw+remainder(b.yaw-a.yaw,2*dyn::pi)*q;
        c.pitch=lerp(a.pitch,b.pitch,q);
        c.hour=lerp(a.hour,b.hour,q);
    };
    // Keep the same instant throughout the space legs, with both bases in sunlight.
    Camera clock;
    double day=0;
    for(int d=0;d<365;d++){
        clock.hour=26+24*d;
        auto sys=SpaceFlight::systemAt(clock,0);
        auto sun=[&](int j,const char *name){
            auto &p=places[placeIndex(name)];
            return -sys.axes[j].horizon(p.lon,p.lat).y.dot(sys.center[j].unit());
        };
        double m=sun(1,"copernicus"),r=sun(2,"jezero");
        if(m>.26&&m<.75&&r>.26&&r<.8){day=d*24;break;}
    }
    Camera last;
    shared_ptr<fleet::Session> previous;
    int written=0;
    auto render=[&](Camera c){
        int frame=written++;
        if(preview && frame%15)return;
        gpu.eyeSeconds=preview?.5f:1.f/30;
        gpu.waterTime=world.waterTime=frame/30.;
        gpu.beginObjects();
        if(c.planet==Body::Earth){
            auto add=[&](fleet::Session &s){
                auto offset=fleet::delta(c,s.origin)*-1.;
                if(offset.length()>15000)return;
                s.append(gpu,offset,false);
            };
            if(previous)add(*previous);
            if(drive)add(*drive);
            for(auto &unit:scene.units)add(*unit.sim);
        }else if(c.alt<100000)sites[int(c.planet)].draw(gpu,world,c);
        gpu.render(target.Get(),c.frame(world,16.f/9,float(frame/30.)));
        dump(gpu,target,"",&movie,true);
    };
    int index=0;
    for(auto [place,hour,id]:shots){
        int leg=legs[index],frames=dwell[index];
        cout<<"Tour "<<++index<<" / "<<size(shots)<<" "<<place<<" "<<id<<" frame "<<written<<endl;
        int loc=placeIndex(place);
        auto &p=places[loc];
        bool transfer=world.body!=p.body;
        bool pacific=id=="coast", dive=id=="base";
        bool orbit=id=="orbit",deck=id=="Truman"||id=="F14B";
        if(transfer){
            // Back away from the deck or base, then hand our exact pose to SpaceFlight.
            Camera lift=last;
            double ground=world.ground(last.lon,last.lat);
            constexpr int climb=85;
            for(int k=1;k<=climb;k++){
                double u=smooth(double(k)/climb);
                lift.alt=ground+exp(lerp(log(max(1.,last.alt-ground)),log(.85*bodyRadius(world.body)),u));
                lift.pitch=lerp(last.pitch,-90*rad,smooth(u*1.65));
                lift.yaw=last.yaw*(1-u);
                render(lift);
            }
            flight.start(lift,world,p.body,written/30.,false);
            int count=leg-climb;
            for(int k=1;k<=count;k++){
                double time=SpaceFlight::duration*k/count;
                flight.step(lift,world,gpu,written/30.,time-flight.elapsed,false);
                render(lift);
            }
            if(flight.active || world.body!=p.body)throw runtime_error("Incomplete transfer");
            last=lift;
            leg=0;
        }
        Patch departure;
        if(pacific){
            departure=move(world.patch);
            world.patch=Patch::load(int((p.lon+180)*240),int((90-p.lat)*240));
            world.upload(gpu);
        }
        Camera start;
        start.enter(loc,world,day+(p.body==Body::Earth?hour:26));
        // Locate the solar horizon on the actual tour date.
        if(id=="sunset"){
            double low=day+23,high=day+30;
            for(int j=0;j<18;j++){
                start.hour=(low+high)*.5;
                if(start.frame(world,1,0).sun.y>0)low=start.hour;else high=start.hour;
            }
        }
        if(id=="Bavaria"||id=="F15D"||id=="R44"){
            if(id=="R44")start.alt+=420;
            drive=make_shared<fleet::Session>(id,start,world);
            if(drive->rig)drive->rig->cockpit=false;
            if(id=="Bavaria")drive->u.throttle=.65;
        }
        if(deck){
            scene.viewed=id=="Truman"?0:1;
            scene.setView("Follow",camera);
        }
        for(int n=0;n<frames;n++){
            double x=double(n)/(frames-1),u=.32*x+.68*smooth(x);
            double t=(written+(n?0:leg))/30.;
            world.waterTime=t;
            if(drive)for(int j=0;j<2;j++)drive->advance(1./60,world);
            if(deck)for(int j=0;j<2;j++){
                auto &ship=*scene.units[0].sim;
                ship.advance(1./60,world);ship.refreshDeck(1./60);
                scene.units[1].sim->advance(1./60,world);
            }
            camera=start;
            // Compute the chase pose without submitting models twice per frame.
            auto follow=[&](fleet::Session &subject,double bearing,double elevation,double zoom){
                camera=subject.origin;
                auto front=subject.vehicle.body.attitude.rotate(dyn::X);
                bearing+=atan2(front.x,front.y);
                double range=max(8.,subject.model.spec.bodyRadius*(subject.rig?2.:2.65))*zoom;
                camera.translate(-sin(bearing)*range,-cos(bearing)*range);
                camera.alt=max(camera.alt+range*elevation,world.ground(camera.lon,camera.lat)+2);
                auto ray=fleet::delta(camera,subject.origin);
                camera.yaw=atan2(ray.x,ray.y);
                camera.pitch=atan2(ray.z,hypot(ray.x,ray.y));
                camera.hour=day+hour;
            };
            if(drive){
                drive->orbit=2.8-2.12*u;
                drive->elevation=.43-.32*u;
                drive->zoom=id=="F15D"?1.29-.34*u:1.08-.35*u;
                follow(*drive,drive->orbit,drive->elevation,drive->zoom);
            }else if(deck){
                scene.azimuth=id=="Truman"?.23+1.48*u:2.85-2.04*u;
                scene.elevation=id=="Truman"?.74-.53*u:.54-.42*u;
                scene.distanceScale=id=="Truman"?1.21-.5*u:1.09-.39*u;
                follow(*scene.units[scene.viewed].sim,scene.azimuth,scene.elevation,scene.distanceScale);
            }else if(orbit){
                camera.pitch=-90*rad;
                if(transfer){
                    Camera dest=start;
                    dest.pitch=-90*rad;dest.yaw=0;
                    if(p.body!=Body::Earth){
                        dest.lat=world.siteLat();dest.lon=world.siteLon();
                    }
                    // Stay north-up even when the arrival point is near the opposite meridian.
                    double turn=smooth(x);
                    camera.lat=lerp(last.lat,dest.lat,turn);
                    camera.lon=last.lon+wrap(dest.lon-last.lon)*turn;
                    camera.hour=lerp(last.hour,dest.hour,turn);
                    camera.yaw=0;
                    camera.alt=lerp(last.alt,bodyRadius(p.body)*(index==size(shots)?2.4:.78),smooth(x));
                }else{
                    camera.yaw=-.42+.42*u;
                    camera.lon+=35*(u-1);
                    camera.alt=bodyRadius(p.body)*(2.55-1.62*u);
                }
            }else{
                double distance=0;
                if(id=="ridge"){camera.alt+=490-170*u;distance=920;camera.pitch=-.48+.23*u;camera.yaw+=.28*u;}
                if(id=="forest"){
                    camera.lat=40.82924;
                    camera.lon=-111.75660;
                    camera.yaw=90*rad;
                    camera.translate(235*x,-74+12*sin(dyn::pi*x));
                    // Follow the hillside with a short look-ahead to soften changes in grade.
                    double ground=0;
                    for(int i=-4;i<=4;i++)
                        ground+=world.ground(camera.lon+i*.000055,camera.lat)/9;
                    camera.alt=ground+23+23*pow(1-u,4)+13*pow(u,6);
                    double grade=(world.ground(camera.lon+.0007,camera.lat)-ground)/59.;
                    camera.pitch=clamp(atan(grade)-.15,-.48,.12);
                    camera.yaw+=.27-.45*u;
                }
                if(id=="sunset"){
                    camera.hour=start.hour-.94+1.36*u;
                    auto sun=camera.frame(world,1,0).sun;
                    camera.yaw=atan2(sun.x,sun.z)+.31-.52*u;
                    camera.alt+=88-72*u;
                    distance=780;
                    camera.pitch=.018-.071*u;
                }
                if(id=="airport"){
                    auto airport=airfield::catalog().at(-111.97468,40.788);
                    for(auto &r:airport->strips)if(r.name=="16L/34R"){
                        double along=-1020+2500*(.55*x+.45*u);
                        auto [lon,lat]=r.point(0,along);
                        camera.lon=lon;camera.lat=lat;
                        camera.alt=r.heights.x+11+65*pow(1-u,3)+185*pow(u,5);
                        camera.viewZoom=1+1.1*smooth(x*4)*smooth((1-x)*2);
                        camera.yaw=atan2(r.axis.z,r.axis.w)+.49*pow(u,4);
                        camera.pitch=-.074-.45*pow(u,4);
                    }
                }
                if(id=="waves"){
                    camera.lat=21.20;camera.lon=-157.965;
                    camera.yaw=1.14+.58*u;
                    camera.translate(235*x,21*sin(dyn::pi*x));
                    camera.alt=5.8+13*pow(1-u,4)+4*pow(u,5);
                    camera.pitch=-.19-.18*pow(1-u,2);
                }
                if(id=="lights"){camera.alt=10400-5400*u;distance=5400;camera.yaw=1.28-.83*u;camera.pitch=-.76-.37*u;}
                if(id=="coast"){distance=970;camera.alt+=280-260*u;camera.yaw-=.49*u;}
                if(id=="base"){
                    double r=440-300*u;
                    camera.yaw=1.47*u-.8;
                    camera.alt=world.ground(world.siteLon(),world.siteLat())+180-126*u;
                    camera.pitch=-.36;
                    camera.lon=world.siteLon();camera.lat=world.siteLat();
                    distance=-r;
                }else distance*=u;
                camera.lat+=distance*cos(camera.yaw)/(rad*bodyRadius(p.body));
                camera.lon+=distance*sin(camera.yaw)/(rad*bodyRadius(p.body)*cos(camera.lat*rad));
                
            }
            if(!n && leg){
                auto swapPatch=[&](){swap(world.patch,departure);world.upload(gpu);};
                if(pacific)swapPatch();
                bool descending=dive||index==2;
                double datum=dive?world.ground(camera.lon,camera.lat):index<=8?1200.:0.;
                double h0=max(1.,last.alt-datum),h1=max(1.,camera.alt-datum);
                double span=fleet::delta(last,camera).length();
                double peak=max({h0,h1,span*.48});
                for(int k=1;k<=leg;k++){
                    if(pacific && k==leg/2){swapPatch();gpu.seaState=world.seaState=3;}
                    double f=double(k)/(leg+1),s=smooth(f);
                    double q=descending?s:smooth(smooth(s));
                    Camera c=last;
                    arc(c,last,camera,q);
                    double lift=pow(sin(dyn::pi*f),2);
                    double h=lerp(log(h0),log(h1),s);
                    if(!descending){
                        h=lerp(h,log(peak),lift);
                        c.pitch=lerp(c.pitch,pacific?-.99:-1.24,lift);
                        if(pacific)c.yaw-=1.94*lift;
                    }else{
                        c.pitch=lerp(last.pitch,camera.pitch,smooth((f-.47)/.53));
                    }
                    c.alt=max(datum+exp(h),world.ground(c.lon,c.lat)+2);
                    render(c);
                }
                previous.reset();
            }
            render(camera);
            if(n==frames-1)last=camera;
        }
        previous=move(drive);
    }
    movie.close();
    if(written!=4500)throw runtime_error("Tour timing mismatch");
    return 0;
}



