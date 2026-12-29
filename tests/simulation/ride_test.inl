// Constant-speed suspension rig on straight stretches of each route.
// Prescribe horizontal translation only. The Corvette's actual rigid body,
// suspension, wheels and tire solver are free in heave, pitch and roll.
{
    ifstream route("data/provo-route.bin",ios::binary);
    vector<array<double,2>> path;
    double peakGap=0;
    array<double,2> point;
    const auto &atlas=roads::atlas();
    while(route.read(reinterpret_cast<char*>(point.data()),2*sizeof(double))){
        path.push_back(point);
        auto [x,y]=point;
        auto h=atlas.surface(x,y,0);
        check(h.complete,"incomplete road spline");
        peakGap=max(peakGap,abs(h.height-atlas.grade(x,y,0)));
    }
    cout<<"Max road spline/mesh centerline gap "<<peakGap<<" m"<<endl;
    check(path.size()>8625 && peakGap<.04,"road mesh agreement");
    // Compare analytic slopes against independent differences across both
    // ordinary knots and 4x4 page edges.
    for(size_t i=0;i<path.size();i+=97){
        auto [x,y]=path[i];
        x=round(x*16384)/16384;
        auto h=atlas.surface(x,y,0);
        constexpr double e=1./16384/1024;
        auto z=[&](double a,double b){return atlas.surface(a,b,0).height;};
        check(abs((z(x+e,y)-z(x-e,y))*512-h.east)<1e-5 &&
              abs((z(x,y+e)-z(x,y-e))*512-h.north)<1e-5,"spline derivative");
    }
    // Select a real guardrail face and push the left front wheel against it.
    {
        bool tested=false;
        for(auto &[key,segments]:atlas.barriers){
            if(segments.empty())continue;
            auto [a,b]=segments.front();
            V tangent{b.x-a.x,b.y-a.y,0};
            if(tangent.length()<2)continue;
            V n=Z.cross(tangent).unit();
            Camera base=c;
            base.lon=-112.03125+(.5*(a.x+b.x)+n.x*.14)/84900;
            base.lat=40.1875+(.5*(a.y+b.y)+n.y*.14)/111060;
            base.alt=w.ground(base.lon,base.lat)+2;
            base.yaw=atan2(tangent.x,tangent.y);
            Session probe("Corvette",base,w);
            auto &body=probe.vehicle.body;
            V arm=body.attitude.rotate(probe.vehicle.spec.wheels.front().mount);
            probe.origin.translate(-arm.x,-arm.y);
            probe.origin.alt=.5*(a.z+b.z)-.5-arm.z;
            body.velocity=n*(-4);
            probe.roadsideForces();
            check(body.force.dot(n)>0 && probe.vehicle.impactSpeed>3,"guardrail reaction");
            body.force={};
            probe.origin.alt+=4;
            probe.roadsideForces();
            check(body.force.length()==0,"barrier vertical bounds");
            tested=true;
            break;
        }
        check(tested,"guardrail fixture");
    }
    // Run actual wheel contact through the freeway crossings at 25 m/s. Prescribe
    // only horizontal motion along each recorded path, leaving heave free.
    auto traverse=[&](string name,int center,bool upper,int extra=0){
        ifstream file("data/"+name+"-route.bin",ios::binary);
        vector<array<double,2>> route(401+extra);
        file.seekg((center-200)*sizeof(point));
        check(bool(file.read(reinterpret_cast<char*>(route.data()),route.size()*sizeof(point))),"stack route");
        Camera start=c;
        start.lon=route[0][0];start.lat=route[0][1];
        start.alt=w.ground(start.lon,start.lat)+2;
        start.yaw=atan2((route[1][0]-start.lon)*atlas.eastScale,(route[1][1]-start.lat)*atlas.northScale);
        Session car("Corvette",start,w);
        auto &body=car.vehicle.body;
        for(auto &wheel:car.vehicle.spec.wheels)wheel.rate=25/wheel.radius;
        int raised=0;
        for(int i=0;i<400+extra;i++){
            auto [x,y]=route[i];
            auto [u,v]=route[i+1];
            V direction=V{(u-x)*atlas.eastScale,(v-y)*atlas.northScale,0}.unit();
            for(int j=0;j<8;j++){
                auto &at=car.origin;
                at.lon=lerp(x,u,j/8.);at.lat=lerp(y,v,j/8.);
                body.velocity.x=25*direction.x;body.velocity.y=25*direction.y;
                car.advance(.01,w);
                double h=w.ground(at.lon,at.lat);
                auto deck=atlas.flyover(at.lon,at.lat,h+12);
                if(deck.height>h+5)raised++;
                double gap=at.alt-(upper&&deck.height?deck.height:h);
                check(gap>.15&&gap<1.8,"stack suspension "+name+" station "+to_string(i)+" gap "+to_string(gap));
            }
        }
        check(raised>30,"stack crossing "+name);
    };
    for(int j:{1136,2155,4006,4843})traverse("i15north",j,true);
    for(int j:{16108,15090,13233})traverse("i15south",j,true);
    // Drive Wasatch and Center in one pass. Their approaches are only
    // about 60 m apart, so separate fixtures would spawn below a deck.
    traverse("i15north",3172,true,278);
    traverse("i15south",13793,true,279);
    traverse("northbound",26345,true);
    traverse("i15north",537,false);
    traverse("i15south",16708,false);
    traverse("i15south",12398,true);
    traverse("belt",14629,false);
    traverse("beltreturn",8377,false);
    traverse("belt",5895,true);
    traverse("beltreturn",17090,true);
    traverse("parleys",2921,false);
    auto measureRide=[&](const auto &stations,size_t first){
        check(stations.size()>first+150,"ride sample range");
        Camera start=c,end=c;
        start.lon=stations[first][0]; start.lat=stations[first][1];
        end.lon=stations[first+150][0]; end.lat=stations[first+150][1];
        start.alt=end.alt=w.ground(start.lon,start.lat);
        V direction=delta(start,end);direction.z=0;direction=direction.unit();
        start.yaw=atan2(direction.x,direction.y);
        Session fixture("Corvette",start,w);
        auto runRide=[&](double speed,bool smooth){
            auto car=fixture.vehicle;
            auto &b=car.body;
            for(auto &wheel:car.spec.wheels)wheel.rate=speed/wheel.radius;
            auto triangle=[&](double x,double y){return atlas.grade(x,y,0);};
            double acc2=0,load2=0,travel2=0;
            int n=0;
            auto begin=chrono::steady_clock::now();
            int ticks=int(285/speed/step);
            for(int j=0;j<ticks;j++){
                b.velocity.x=direction.x*speed;b.velocity.y=direction.y*speed;
                double vz=b.velocity.z;
                car.tick({},fixture.environment(),[&](V center){
                    Camera at=start;
                    at.translate(center.x,center.y);
                    double x=at.lon,y=at.lat;
                    if(smooth){
                        auto hit=w.contact(x,y);
                        return Ground{hit.height-fixture.origin.alt,{hit.normal.x,hit.normal.z,hit.normal.y},Surface::Pavement};
                    }
                    constexpr double dx=.01*1.25/12288,dy=.01*.95/10240;
                    double sx=(triangle(x+dx,y)-triangle(x-dx,y))/(2*dx*84900);
                    double sy=(triangle(x,y+dy)-triangle(x,y-dy))/(2*dy*111060);
                    return Ground{triangle(x,y)-fixture.origin.alt,V{-sx,-sy,1}.unit(),Surface::Pavement};
                });
                if(j*step<2)continue;
                n++;
                acc2+=pow((b.velocity.z-vz)/step,2);
                for(auto &wheel:car.spec.wheels){
                    double equilibrium=b.mass*fixture.environment().gravity/car.spec.wheels.size();
                    load2+=pow(wheel.load-equilibrium,2);
                    travel2+=pow(wheel.compression-equilibrium/(wheel.spring>0?wheel.spring:b.mass*135/car.spec.wheels.size()),2);
                }
            }
            double ms=chrono::duration<double,milli>(chrono::steady_clock::now()-begin).count()/ticks/step/60;
            cout<<(smooth?"Spline":"Triangles")<<" "<<speed<<" m/s RMS vertical "<<sqrt(acc2/n)
                <<" m/s^2, travel from static "<<1000*sqrt(travel2/n/car.spec.wheels.size())
                <<" mm, load from static "<<sqrt(load2/n/car.spec.wheels.size())<<" N, rig ms/frame "<<ms<<endl;
            return sqrt(acc2/n);
        };
        for(double speed:{12.,22.,30.}){
            double before=runRide(speed,false),after=runRide(speed,true);
            check(after<before,"spline ride acceleration");
        }
    };
    measureRide(path,8475);
    for(auto [name,first]:map<string,size_t>{{"parleys",18479},{"bigwood",19904},{"littlewood",25248}}){
        cout<<"Ride test "<<name<<endl;
        ifstream file("data/"+name+"-route.bin",ios::binary);
        vector<array<double,2>> stations;
        while(file.read(reinterpret_cast<char*>(point.data()),2*sizeof(double)))stations.push_back(point);
        measureRide(stations,first);
    }
}
