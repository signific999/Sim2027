if(mode=="--carrier-test"){
    using namespace dyn;
    auto &s=*scene.units.at(0).sim;
    auto &j=*scene.units.at(1).sim;
    auto check=[](bool ok,string what){if(!ok)throw runtime_error("Carrier: "+what);};
    if(motionTest){
#include "tests/simulation/seakeeping_test.inl"
        return 0;
    }
    auto tickSea=[&](){gpu.waterTime=world.waterTime+=1./60;};
    auto run=[&](int n){for(int i=0;i<n;i++){
        tickSea();
        s.advance(1./60,world);s.refreshDeck(1./60);j.advance(1./60,world);
    }};
    if(recoveryTest){
        int caught=-1;
        double minPitch=90,maxRate=0,noseLoad=0;
        check(j.recovery.active && j.host==&s && !j.rig->parking &&
              j.rig->amount(j.rig->gearName)<.01 && j.rig->amount("Hook")>.99 &&
              j.rig->amount("Flaps")>.99,"recovery configuration");
        double runout=0,peakLift=0;
        V catchPoint;
        auto &b=j.vehicle.body;
        for(int i=0;i<720;i++){
            j.attach(scene.nearby(j.origin));
            run(1);

            V p=s.vehicle.body.attitude.inverse().rotate(fleet::delta(s.origin,j.origin));
            double pitch=asin(clamp(b.attitude.rotate(X).z,-1.,1.))/rad;
            if(j.wire>=0 && caught<0){
                caught=j.wire;catchPoint=p;
                cout<<"Capture at "<<(i+1)/60.<<" s, wire "<<4-caught<<", pitch "<<pitch<<" deg"<<endl;
            }
            if(j.wire>=0){
                auto &h=j.rig->hookHinge;
                peakLift=max(peakLift,j.hookLift/rad);
                check(j.hookLift>=0 && j.hookLift<=h.travel &&
                      abs((j.hookTip()-h.pivot).length()-(j.rig->tailHook-h.pivot).length())<1e-6,
                      "hook travel and length");
                runout=(p-catchPoint).dot(j.recovery.axis);
                minPitch=min(minPitch,pitch);
                maxRate=max(maxRate,b.attitude.inverse().rotate(b.omega(b.attitude,b.L)).y/rad);
                double load=0;
                for(auto &wheel:j.vehicle.spec.wheels)if(wheel.steers)load+=wheel.load;
                noseLoad=max(noseLoad,load);
            }
            if((i+1)%30==0)cout<<(i+1)/60.<<" s deck x "<<p.x<<" z "<<p.z<<" vz "<<b.velocity.z<<" pitch "<<pitch<<" wire "<<(j.wire<0?0:4-j.wire)<<endl;
        }
        cout<<"Peak hook lift "<<peakLift<<" deg, resting lift "<<j.hookLift/rad<<" deg"<<endl;
        cout<<"During arrest: min pitch "<<minPitch<<" deg, peak nose-down rate "<<maxRate
            <<" deg/s, peak nose gear "<<noseLoad<<" N, runout "<<runout<<" m"<<endl;
        check(peakLift>40 && j.hookLift>0 && j.hookLift/rad<peakLift-10 &&
              minPitch>-5 && noseLoad>0,"loaded hook, pitch and return to steel");
        check(caught==1 && runout>65 && runout<105 && !j.recovery.active && j.wire<0 && s.occupiedWires.empty() && scene.stopped(j,world),"automatic third wire recovery");
        return 0;
    }
    if(placementTest){
        auto &parked=*scene.units.at(2).sim;
        check(scene.occupied==1 && j.host==&s && parked.host==&s,"Maui crew and host");
        auto cat=s.rig->level("FlightDeck")->station("Cat2");
        auto local=[&](auto &guest){return s.vehicle.body.attitude.inverse().rotate(fleet::delta(s.origin,guest.origin));};
        auto nose=local(j)+s.vehicle.body.attitude.inverse().rotate(j.vehicle.body.attitude.rotate(j.rig->launchBar));
        check(hypot(nose.x-cat->point.x,nose.y-cat->point.y)<.05,"Cat 2 launch bar alignment");
        auto start=local(parked);
        check(abs(start.x+60)<.05 && abs(start.y)<.05 && start.z>9 && start.z<14,"Hangar 1");
        for(int i=0;i<120;i++){
            run(1);
            parked.advance(1./60,world);
        }
        check((local(parked)-start).length()<1 && local(j).z>24,"Maui deck stability");
        cout<<"Cat 2 and hangar starts passed"<<endl;
        return 0;
    }
    auto height=[&](V p){
        Ground g;
        auto q=s.vehicle.body.attitude;
        check(s.support(q.rotate(p),g),"missing surface "+to_string(p.x));
        return p.z+g.height;
    };
    check(s.rig->rails.size()==4&&s.rig->cables.size()==4,"equipment");
    check(height({0,0,14})<10&&height({0,0,30})>25,"stacked decks");
    check(j.rig->launchCommand&&j.rig->actuatorCommands.count("J")&&j.rig->actuatorCommands.count("H"),"key bindings");
    if(bridgeTest){
        for(size_t i=0;i<s.rig->views.size();++i){
            s.rig->selectView(i);
            auto name=s.rig->views[i].name;
            scene.interact(world,camera);
            check(scene.driver()==&s,"Tab must not abandon station "+name);
            scene.interact(world,camera,true);
            if(scene.driver()==&s){
                cout<<"Blocked station "<<name<<endl;
                check(name=="Tower" || name=="CatchOperator" || name=="RearObservation","no aisle "+name);
                continue;
            }
            auto p=scene.shipLocal(s,scene.walker);
            check(scene.walkingOn==&s && abs(p.z-s.rig->seat.z)<.56,"station floor "+name);
            check(scene.deckStep(s,p,{},scene.eyeHeight).length()<.003,"station overlap "+name);
            scene.interact(world,camera,true);
            check(scene.driver()==&s && s.rig->view==i,"station return "+name);
        }
        s.rig->selectView(0);
    }
    scene.interact(world,camera,true);
    check(scene.walkingOn==&s,"walk from bridge");
    const double stops[]={2.66,0,-2.72,-6.08,-9.13,-12.15,-15.169,-18.18};
    auto alt=[&](int j){return (stops[j/2]+stops[(j+1)/2])*.5;};
    if(bridgeTest){
        auto start=scene.walker;
        // Recreate a partial footprint overlap at the first downward turn.
        // A 10 mm intrusion must still allow walking away from the rail.
        auto placeWalker=[&](double x,double y,double z){
            V local={-34.83864+y,-35.38057-x,40.492+z+scene.eyeHeight};
            auto pos=s.vehicle.body.attitude.rotate(local);
            scene.walker=start;
            scene.walker.lon=s.origin.lon;scene.walker.lat=s.origin.lat;
            scene.walker.translate(pos.x,pos.y);scene.walker.alt=s.origin.alt+pos.z;
            scene.walker.yaw=scene.bearingOf(s);
            scene.ground(world);
            check(scene.walkingOn==&s,"stair landing support");
        };
        auto foot=[&](){return scene.shipLocal(s,scene.walker);};
        placeWalker(1.99,-10.25,alt(3));
        V trapped=foot();
        for(int i=0;i<12;i++)scene.groundTravel({-.03,0,0},world);
        cout<<"Rail escape "<<trapped.x-foot().x<<" m"<<endl;
        check(trapped.x-foot().x>.30,"stuck at stair rail");
        auto level=s.vehicle.body.attitude;
        for(int landing=1;landing<14;landing++){
            int sign=landing%2?-1:1;
            double z=alt(landing);
            s.vehicle.body.attitude=level*Q::rotation(X*(sign*3*rad))*Q::rotation(Y*rad);
            placeWalker(1.76-sign*.23,sign<0?-10.25:-6.73,z);
            auto before=foot();
            for(int k=0;k<12;k++)scene.groundTravel({sign*.03,0,0},world);
            check(scene.walkingOn==&s && (foot().x-before.x)*sign>.29,"rolled stair escape");
            // Press diagonally against the long rail, then try to cross it.
            placeWalker(2.08,-8.49,z+(sign<0?.68:-.68));
            before=foot();
            for(int k=0;k<12;k++)scene.groundTravel({.035,.03,0},world);
            check(foot().x-before.x>.35 && foot().y< -37.37,"slide along center rail");
            check(scene.deckStep(s,foot(),Y*1.4,scene.eyeHeight).y<.04,"rail tunneling");
        }
        s.vehicle.body.attitude=level;
        placeWalker(2.945,-11.213,alt(3));
        auto corner=foot();
        for(int k=0;k<12;k++)scene.groundTravel({.02,.02,0},world);
        check(foot().x-corner.x>.21 && foot().y-corner.y>.21,"stair corner escape");
        scene.walker=start;scene.ground(world);
        auto walkTo=[&](double x,double y,double z){
            V target={-34.83864+y,-35.38057-x,40.492+z+scene.eyeHeight};
            auto here=[&](){return scene.shipLocal(s,scene.walker);};
            int count=int((target-here()).length()/.065)+1;
            for(int i=count;i;i--){
                V d=(target-here())*(1./i);
                scene.groundTravel({d.x,d.y,0},world);
            }
            if((target-here()).length()>.2)cout<<"Walk miss "<<x<<" "<<y<<" "<<z<<" error "<<(target-here()).length()<<endl;
            check(scene.walkingOn==&s && (target-here()).length()<.2,"walking route");
        };
        walkTo(-1.6,-.94,0);
        walkTo(-3.8,1.14,0);
        walkTo(-5.074,1.14,0);
        check(scene.deckStep(s,foot(),Y*1.2,scene.eyeHeight).y<.12,"port gallery rail");
        walkTo(-5.074,2.10,0);
        walkTo(-4.26,3.108,0);
        walkTo(8.44,3.108,0);
        walkTo(9.22,2.11,0);
        walkTo(9.22,-.46,0);
        walkTo(8,-.46,0);
        walkTo(9.22,-.46,0);
        walkTo(9.22,2.11,0);
        walkTo(8.44,3.108,0);
        walkTo(-4.26,3.108,0);
        walkTo(-5.074,2.10,0);
        walkTo(-5.074,1.14,0);
        walkTo(-3.8,1.14,0);
        // On a heeled ship, the open gallery must still stop a stride toward the sea.
        s.vehicle.body.attitude=level*Q::rotation(X*(3*rad))*Q::rotation(Y*rad);
        placeWalker(2,3.108,0);
        auto railStep=scene.deckStep(s,foot(),X*1.1+Y*.24,scene.eyeHeight);
        check(railStep.x<.24 && railStep.y>.22,"rolled gallery slide");
        s.vehicle.body.attitude=level;
        placeWalker(-3.8,1.14,0);
        walkTo(-1.08,-1.44,0);
        walkTo(-1.08,-3.1,0);
        walkTo(1.76,-3.1,0);
        walkTo(1.76,-6.1,0);
        auto flights=[&](int a,int b,double x,double y,auto elevation){
            int dir=b>a?1:-1;
            for(int i=a;i!=b;i+=dir){
                int k=min(i,i+dir);
                double xx=x+(k%2?-.69:.69);
                walkTo(xx,y-(i%2?4.7:0),elevation(i));
                walkTo(xx,y-((i+dir)%2?4.7:0),elevation(i+dir));
            }
            walkTo(x,y,elevation(b));
        };
        flights(2,0,1.76,-6.1,alt);
        walkTo(1.76,-2,2.66);
        walkTo(-3.45,-1.55,2.66);
        scene.interact(world,camera);
        check(!scene.driver(),"Tab cannot board bridge");
        scene.interact(world,camera,true);
        check(scene.driver()==&s && s.rig->views[s.rig->view].name=="Air Boss","take Air Boss from helm walk");
        scene.interact(world,camera,true);
        walkTo(-3.45,-1.55,2.66);
        walkTo(1.76,-1.55,2.66);
        walkTo(1.76,-6.1,2.66);
        walkTo(-.71,-6.1,2.66);
        walkTo(-.71,-11.85,5.245);
        walkTo(-.71,-12.7,5.245);
        walkTo(-.71,-6.1,2.66);
        walkTo(1.76,-6.1,2.66);
        for(int i=0;i<=14;i+=2){
            if(i)flights(i-2,i,1.76,-6.1,alt);
            if(i<14){
                walkTo(1.76,-2,alt(i));
                if(i==6){
                    double z=alt(i);
                    walkTo(1.76,-1.24,z);walkTo(-3.53,-1.24,z+.04);
                    walkTo(-3.53,-.26,z+.04);
                    scene.interact(world,camera,true);
                    check(scene.driver()==&s && s.rig->views[s.rig->view].name=="Weather Lookout","take weather lookout");
                    scene.interact(world,camera,true);
                    walkTo(-3.53,-1.24,z+.04);
                    walkTo(1.76,-1.24,z);
                }
                if(i==0 || i==4){
                    double y=i?.65:-.66,z=alt(i);
                    walkTo(1.76,-1.55,z);walkTo(-4.22,-1.55,z);
                    walkTo(-4.22,y,z);walkTo(i?-5.065:-5.96,y,z);
                    walkTo(-4.22,y,z);walkTo(-4.22,-1.55,z);walkTo(1.76,-1.55,z);
                }
                walkTo(1.76,-6.1,alt(i));
                double z=alt(i);
                auto aft=[&](double x,double y){walkTo(x,y,z+.042);};
                aft(4.5,-6.1);aft(4.5,-12.46);aft(-.74,-12.46);
                if(i==2 || i==4 || i==12){
                    double y=i==12?-11.15:-8.26;
                    aft(-.74,y);aft(i==12?-3.45:-2.38,y);aft(-.74,y);
                }
                if(i<=4 || i==12){
                    double y=i==12?-16.8:-17.1;
                    aft(-.74,y);aft(i==12?-3.45:-2.38,y);aft(-.74,y);
                }
                // Walk up the narrow side of the desk or conference table.
                // A valid station must be reachable from the door, even if
                // the stand/return test above succeeds in an isolated alcove.
                const char *titles[]={"Signal Office","Captain's Ready Room","Flag Conference",
                                      "Weather Analysis","Air Wing Planning","Radio Central","Deck Services"};
                double aisle=(i==4 || i==8)?.50:(i==0 || i==10)?2.72:2.37;
                aft(-.74,-14.68);aft(aisle,-14.68);aft(aisle,-17.95);
                int station=scene.nearbyStation();
                check(station>=0 && s.rig->views[station].name==titles[i/2],"aft aisle "+string(titles[i/2]));
                aft(aisle,-14.68);aft(4.5,-14.68);
                if(i<=4){
                    aft(4.5,-16.45);aft(7.28,-16.45);aft(7.28,-23);
                    if(i<4){
                        aft(7.28,-29.79);aft(6.48,-30.31);aft(3,-30.31);
                        check(scene.deckStep(s,foot(),X*(-2.),scene.eyeHeight).x> -1.53,"aft gallery rail");
                        aft(.15,-30.31);
                        aft(i?-.44:-.81,-27.5);aft(-2.38,-18.9);
                        aft(-2.38,-17.1);aft(-.74,-17.1);aft(-.74,-14.68);aft(4.5,-14.68);
                    }else{
                        aft(7.28,-16.45);aft(4.5,-16.45);
                        aft(4.5,-14.68);aft(-.74,-14.68);aft(-.74,-17.1);
                        aft(-2.38,-17.1);aft(-2.38,-19.4);aft(-.86,-24);
                        aft(-2.38,-19.4);aft(-2.38,-17.1);aft(-.74,-17.1);
                        aft(-.74,-14.68);aft(4.5,-14.68);
                    }
                }
                if(i==12){
                    aft(4.5,-20.36);aft(-3.45,-20.36);aft(4.5,-20.36);
                    aft(4.5,-22.45);aft(7.42,-22.45);aft(4.5,-22.45);
                }
                aft(4.5,-24.45);
                if(i==12){
                    aft(4.5,-8.47);aft(7.42,-8.47);aft(4.5,-8.47);
                }
                aft(4.5,-6.1);walkTo(1.76,-6.1,z);
            }
            if(i==12){
                walkTo(-.72,-6.1,alt(i));
                for(double x:{-.72,-4.3,-.72})walkTo(x,-5.515,alt(i));
                walkTo(-.72,-6.1,alt(i));
                walkTo(1.76,-6.1,alt(i));
            }
        }
        auto lower=[](int j){return -18.18-1.562*j;};
        walkTo(-19.84,-6.1,-18.18);walkTo(-19.84,-9.02,-18.18);walkTo(-22,-9.02,-18.18);
        flights(0,8,-22,-9.02,lower);
        walkTo(-26,-9.02,-30.675);walkTo(-22,-9.02,-30.675);
        flights(8,0,-22,-9.02,lower);
        walkTo(-19.84,-9.02,-18.18);walkTo(-19.84,-6.1,-18.18);walkTo(1.76,-6.1,-18.18);
        flights(14,2,1.76,-6.1,alt);
        walkTo(1.76,-3.1,0);
        scene.walker=start;
        scene.ground(world);
    }
    scene.interact(world,camera,true);
    check(scene.driver()==&s,"board bridge");
    run(180);
    if(bridgeTest){
        auto controls=j.u;
        auto lever=j.lever;
        bool parking=j.rig->parking;
        scene.interact(world,camera,true);
        auto helmAisle=scene.walker;
        scene.walker=scene.door(j,1);
        scene.ground(world);
        check(scene.walkingOn==&s,"aircraft entry on deck");
        scene.interact(world,camera,true);
        check(!scene.driver(),"U cannot board parked aircraft");
        scene.interact(world,camera);
        check(scene.driver()==&j && !scene.walkingOn,"Tab to board parked aircraft");
        scene.interact(world,camera);
        check(!scene.driver() && scene.walkingOn==&s,"Tab returns to flight deck");
        j.u=controls;j.lever=lever;j.rig->parking=parking;
        scene.walker=helmAisle;
        scene.ground(world);
        scene.interact(world,camera,true);
        check(scene.driver()==&s && s.atHelm(),"return to helm after aircraft");
    }
    check(abs(s.origin.alt+4)<.5&&s.immersion>.45&&s.vehicle.externalThrust>0,"displacement and propulsion");
    check(scene.stopped(j,world),"deck parking");
    auto target=gpu.make({D3D12_RESOURCE_DIMENSION_TEXTURE2D,0,1440,900,1,1,gpu.format,{1,0},
                        D3D12_TEXTURE_LAYOUT_UNKNOWN,D3D12_RESOURCE_FLAG_ALLOW_RENDER_TARGET},
                        D3D12_RESOURCE_STATE_COMMON);
    if(bridgeTest){
        V helm=s.rig->seat;
        cout<<"Helm "<<helm.x<<" "<<helm.y<<" "<<helm.z<<endl;
        check((helm-s.rig->vrSeat).length()<.01 && abs(helm.z-42.082)<.02,"helm eye");
        auto saved=s.u;
        auto pivot=[&](string name){
            for(auto &node:s.rig->nodes)if(node.name==name)return node.pivot;
            throw runtime_error("Missing helm binding "+name);
        };
        V wheel=pivot("HelmWheel"),lever=pivot("OrderLever");
        s.helmInput(helm,(wheel+Z*.19-helm).unit(),true,true);
        s.helmInput(helm,(wheel-Y*.19-helm).unit(),true,true);
        check(s.u.yaw<-.6,"right wheel drag");
        s.helmInput(helm,{},false,false);
        V aim=(lever+Z*.14-helm).unit();
        s.helmInput(helm,aim,true,true);
        s.helmInput(helm+X*.12,aim,true,true);
        check(abs(s.u.throttle-saved.throttle-.5)<.01,"power drag");
        s.helmInput(helm,{},false,false);
        s.holdYaw=s.holdPower=s.panelPulse=false;
        s.u=saved;s.lever=saved.throttle;
        for(int i=0;i<14;i++){
            int j=14-i;
            double rise=alt(j-1)-alt(j);
            for(int k=0;k<=30;k++){
                double t=k/30.,z=40.492+alt(j)+t*rise;
                V p={-34.83864-6.93-3.12*(i%2?1-t:t),-35.38057-(i%2?2.45:1.07),z+.12};
                check(abs(height(p)-z)<.14,"companionway flight "+to_string(i));
            }
        }
#include "tests/vehicles/carrier_visibility.inl"
        auto capture=[&](string name,double yaw,double pitch){
            scene.azimuth=yaw;scene.elevation=.28-pitch;
            if(profiling && (name=="helm" || name=="night-helm" || name=="hangar" || name=="hangar-night" ||
                             name=="passage" || name=="descent" || name=="ops" || name=="flag" ||
                             name=="ready" || name=="aft-passage" || name=="aft-turn" ||
                             name=="lookout" || name=="handler" || name=="island" || name=="lod0"))
                sampleVisibility(name);
            scene.draw(camera,gpu,world,false);
            gpu.render(target.Get(),camera.frame(world,1.6f,0));
            if(name=="helm" || name=="night-helm" || name=="hangar-night"){
                vector<double> times;
                for(int i=0;i<24;i++){
                    scene.draw(camera,gpu,world,false);
                    auto ms=gpu.render(target.Get(),camera.frame(world,1.6f,0));
                    if(i>=3)times.push_back(ms);
                }
                sort(times.begin(),times.end());
                size_t triangles=0;
                for(auto &m:gpu.meshes)triangles+=m.count/3;
                cout<<name<<" median GPU ms "<<times[10]<<" meshes "<<gpu.meshes.size()<<" triangles "<<triangles<<" sprites "<<gpu.sprites.size()<<endl;
            }
            dump(gpu,target,"build/bridge-"+name+".rgba");
        };
        if(GetEnvironmentVariableW(L"TRUMAN_REVIEW",nullptr,0)){
            auto prevHour=scene.hours;scene.hours=22.5;
            s.bridgeKey('L');s.bridgeKey('L');
            auto photo=[&](string name,double x,double y,double yaw,double pitch,double zoom=1,double h=1.62){
                s.rig->seat=V{-9*3.87096+y,-9.14*3.87096-x,10.4604*3.87096+h};
                scene.zoom=zoom;capture("polish-"+name,yaw,pitch);
            };
            photo("01",1.76,-4.6,-.27,.12);
            photo("02",0,-.73,0,.19);
            photo("03",-.16,-.87,.25,.53,1.7);
            photo("04",.24,-.84,.71,.27,2.1);
            photo("05",-3.86,1.87,1.9,.12);
            photo("06",2.52,-.72,.87,.18,1.25);
            photo("07",8.1,-3.8,-.96,.12);
            photo("08",-2.73,-1.48,-.62,.12);
            photo("09",.12,-2.96,-2.76,.25,1.45);
            photo("10",4.27,-3.0,-3.05,.27,1.36);
            photo("11",1.76,-2.28,3.14159,.26);
            photo("12",-.92,-2.53,.64,-.37);
            photo("13",-2.42,1.74,-.62,.16);
            photo("14",7.25,.43,-.22,.03,1,1.54);
            photo("15",-.91,-.88,.34,.25,2.18);
            photo("16",1.76,-5.82,0,.07);
            scene.hours=prevHour;s.rig->seat=helm;s.orders={};scene.zoom=1;
        }
        {
            // A clear patch at low sun should stay lit while objects still cast shadows.
            auto old=scene.walker;
            auto host=scene.walkingOn;
            int viewed=scene.viewed,occupied=scene.occupied;
            double hour=scene.hours;
            bool shadows=gpu.shadowsEnabled;
            scene.viewed=scene.occupied=-1;scene.walkingOn=&s;
            auto pos=s.vehicle.body.attitude.rotate({-10,-15,25.323+scene.eyeHeight});
            scene.walker.lon=s.origin.lon;scene.walker.lat=s.origin.lat;scene.walker.alt=s.origin.alt;
            scene.walker.translate(pos.x,pos.y);scene.walker.alt+=pos.z;
            scene.walker.mounted=false;scene.walker.yaw=scene.bearingOf(s);scene.walker.pitch=-.125;
            scene.hours=17.4;
            gpu.shadowsEnabled=true;capture("walk-shadow",0,0);
            gpu.shadowsEnabled=false;capture("walk-reference",0,0);
            gpu.shadowsEnabled=shadows;
            scene.walker=old;scene.walkingOn=host;scene.hours=hour;
            scene.viewed=viewed;scene.occupied=occupied;
            auto shaded=readFile("build/bridge-walk-shadow.rgba");
            auto reference=readFile("build/bridge-walk-reference.rgba");
            check(shaded.size()==1440*900*4 && reference.size()==shaded.size(),"walking capture size");
            int bands=0,cast=0;
            for(int y=0;y<900;y++)for(int x=0;x<1440;x++){
                int i=4*(1440*y+x)+1;
                int loss=(unsigned char)reference[i]-(unsigned char)shaded[i];
                if(y>=404 && y<620 && x>=408 && x<1032 && loss>=4)bands++;
                if(loss>12)cast++;
            }
            cout<<"Walking deck self-shadow pixels "<<bands<<" cast pixels "<<cast<<endl;
            check(bands<1350 && cast>30,"walking shadow quality");
        }
        capture("helm",0,.25);
        check(gpu.operations.size()==4*640*400,"island repeaters");
        s.bridgeKey('D');check(s.rig->deckDark,"deck lights");s.bridgeKey('D');
        s.bridgeKey('F');check(s.orders.flagRange==2 && s.orders.range==1,"flag range");s.orders={};
        if(GetEnvironmentVariableW(L"TRUMAN_LEVELS",nullptr,0)){
            double h=scene.hours;scene.hours=22.5;
            auto aftView=[&](string name,double x,double y,double z,double yaw,double pitch){
                s.rig->seat={-34.83864+y,-35.38057-x,42.124+z};capture(name,yaw,pitch);
            };
            for(auto [id,z]:vector<pair<string,double>>{{"signal-office",2.66},{"ready",0},{"conference",-2.72},{"analysis",-6.08},{"planning",-9.13},{"central",-12.15},{"services",-15.169}}){
                aftView(id,2.87,-18.76,z,-.43,.23);
                aftView(id+"-entry",2.82,-14.24,z,-2.78,.22);
            }
            aftView("aft-passage",4.37,-6.55,0,pi,.12);
            aftView("cross-aisle",5.44,-14.68,0,-pi/2,.12);
            aftView("switchboard",5.49,-20.58,0,-2.72,.14);
            aftView("aft-port",-2.38,-18.29,0,.05,.18);
            aftView("aft-starboard",7.65,-14.91,-2.72,-2.97,.14);
            aftView("aft-turn",.05,-30.27,0,1.74,.11);
            aftView("aft-upper",7.61,-30.96,2.66,-1.28,.17);
            aftView("aft-gate",-1.91,-21,-2.72,2.78,.18);
            aftView("aft-radio",2.94,-15.42,-12.15,-2.13,.2);
            aftView("aft-brief",2.92,-15.04,-9.13,-2.57,.15);
            aftView("aft-fire",4.27,-24.91,-15.169,-.67,.22);
            aftView("aft-landing",1.65,-6.03,-6.08,pi/2,.06);
            aftView("aft-access",-6.3,-18.6,-15.169,1.56,.08);
            scene.hours=9;aftView("ready-night",2.87,-18.76,0,-.43,.23);scene.hours=22.5;
            for(auto [id,z]:vector<pair<string,double>>{{"fly",2.66},{"flag",-2.72},{"weather",-6.08},{"ops",-9.13},{"radio",-12.15},{"handler",-15.169}}){
                s.rig->seat={-39.16,-37.14,42.10+z};
                capture(id,id=="fly"?-.65:0,.15);
                scene.hours=9;capture(id+"-night",0,.12);scene.hours=22.5;
            }
            s.rig->seat={-36.04,-34.57,36.04};capture("weather-entry",-pi/2,.05);
            s.rig->seat={-35.7,-32.72,36.04};capture("lookout",-1.24,.12);
            scene.hours=9;capture("lookout-night",-1.24,.12);scene.hours=22.5;
            s.rig->seat={-35.03,-32.76,39.36};capture("flag-corner",-.78,.16);
            scene.hours=19;capture("flag-morning",-.78,.16);scene.hours=22.5;
            s.rig->seat={-38.46,-42.51,42.08};capture("office",1.59,.035);
            s.rig->seat={-38.08,-44.53,42.08};capture("office-aft",3.05,.08);
            s.rig->seat={-40.94,-34,23.91};capture("passage",-pi/2,.09);
            s.rig->seat={-40.77,-35.78,26.93};capture("vestibule",-pi/2,.11);
            s.rig->seat={-43.86,-15.58,23.90};capture("threshold",-pi/2,.61);
            s.rig->seat={-45.8,-14.07,20.79};capture("landing-light",0,-.24);
            s.rig->seat={-43.92,-14.07,23.90};capture("descent",pi,.49);
            s.rig->seat={-44,-7,11.42};capture("hangar-access",pi/2,.05);
            s.rig->seat={-47.49,-34.65,47.33};capture("signal",-.78,.18);
            s.rig->seat={-35.57,-31.93,44.74};capture("boss",0,.14);
            s.rig->seat={-35.11,-35.10,39.36};capture("admiral",0,.15);
            s.rig->seat={-38.8,-39.91,26.92};capture("board",0,.61);
            scene.hours=h;s.rig->seat=helm;
        }
        if(GetEnvironmentVariableW(L"TRUMAN_ISLAND",nullptr,0)){
            double hour=scene.hours;
            auto exterior=[&](string name,double x,double y,double z,double zoom){
                s.rig->seat=V{-9*3.87096+y,-9.14*3.87096-x,10.4604*3.87096+z};
                scene.zoom=zoom;
                capture(name,atan2(2.15-x,-y),atan2(z-1.22,hypot(2.15-x,y)));
            };
            scene.hours=22.5;
            exterior("island",-15,21,-7,2.35);
            exterior("island-side",-30,-3,-5,2.6);
            for(auto [label,z]:{pair{"lookout-rail",-5.45},pair{"flag-rail",-2.12},pair{"bridge-rail",.64},pair{"fly-rail",3.23},pair{"signal-rail",5.87}}){
                s.rig->seat={-35.1,-24.38,40.492+z};
                scene.zoom=1.7;
                capture(label,pi/2,0);
            }
            exterior("island-bow",5,30,-11,2.3);
            exterior("island-starboard",31,-2,-4,2.45);
            exterior("island-stern",-23,-24,2,2.44);
            exterior("island-overhead",2.15,1,34,2.3);
            scene.zoom=1.65;
            s.rig->seat=V{-34.83864+9,-35.38057+2.25,40.492+1.18};
            capture("window-head",pi+.12,-.115);
            scene.zoom=1;
            s.rig->seat=V{-34.83864+1.85,-35.38057+2.25,40.492+1.64};
            capture("wiper-housing",0,-.32);
            for(int side:{-1,1}){
                double x=side<0?-10.2:14.45;
                s.rig->seat=V{-34.83864+(side<0?.45:-.17),-35.38057-x,40.492+1.36};
                scene.zoom=1.38;
                capture(side<0?"windows-port":"windows-starboard",-side*pi/2,-.045);
            }
            scene.zoom=1;
            s.rig->seat=V{-34.83864+3.095,-35.38057+4.22,40.492+1.63};
            capture("gallery",pi/2,.12);
            s.rig->seat=V{-34.83864+1.14,-35.38057+2.25,40.492+1.59};
            capture("port-door",-pi/2,.17);
            auto savedWalker=scene.walker;
            for(auto &node:s.rig->nodes)if(node.name=="GalleryPort" || node.name=="GalleryStarboard"){
                bool port=node.name=="GalleryPort";
                check(node.shift.length()<.001,"gallery door rest");
                auto p=node.pivot+Z*scene.eyeHeight+Y*(port?-.8:.8);
                auto pos=s.vehicle.body.attitude.rotate(p);
                scene.walker.lon=s.origin.lon;scene.walker.lat=s.origin.lat;scene.walker.alt=s.origin.alt;
                scene.walker.translate(pos.x,pos.y);scene.walker.alt+=pos.z;
                scene.walkingOn=&s;
                s.rig->seat=p;
                capture(port?"port-open":"starboard-open",port?-pi/2:pi/2,.28);
                check(node.shift.x< -1.02,"gallery door open");
                scene.walkingOn=nullptr;
            }
            int testedHatches=0;
            for(auto &node:s.rig->nodes)if(node.name.starts_with("AftHatch")){
                auto p=node.pivot+Z*scene.eyeHeight+Y*(node.pivot.y> -35?-.78:.78);
                auto pos=s.vehicle.body.attitude.rotate(p);
                scene.walker.lon=s.origin.lon;scene.walker.lat=s.origin.lat;scene.walker.alt=s.origin.alt;
                scene.walker.translate(pos.x,pos.y);scene.walker.alt+=pos.z;
                scene.walkingOn=&s;s.rig->seat=p;
                capture(node.name,node.pivot.y> -35?-pi/2:pi/2,.18);
                check(node.shift.x< -1.13,"open "+node.name);
                scene.walkingOn=nullptr;
                ++testedHatches;
            }
            check(testedHatches==13,"aft access hatch count");
            scene.walker=savedWalker;
            scene.hours=9;
            exterior("island-night",-15,21,-7,2.35);
            scene.hours=hour;scene.zoom=1;s.rig->seat=helm;
        }
        scene.zoom=3;
        capture("nav",.885,.20);
        check(gpu.navScreen.size()==640*400,"navigation chart");
        auto touch=[&](double x,double y){
            V target=s.navAt(x,y);
            s.helmInput(helm,(target-helm).unit(),true,true);
            s.helmInput(helm,{},false,false);
        };
        touch(.31,.93);touch(.44,.93);
        check(s.orders.course && s.orders.speed,"hold keys");
        touch(.38,.78);touch(.87,.78);touch(.06,.93);
        check(s.orders.page==1 && s.orders.knots>s.shipKnots(),"speed target and page");
        auto servo=s.bridgeCommand(1./60);
        check(servo.yaw<0 && servo.throttle>s.u.throttle,"hold correction");
        capture("conn",.885,.20);
        s.u.yaw=.25;s.u.throttle=.72;s.bridgeCommand(1./60);
        check(!s.orders.speed && !s.orders.course,"helm override");
        s.u=saved;s.orders={};scene.zoom=1;
        touch(.94,.93);capture("rain",0,0);
        touch(.81,.93);capture("wet",0,0);
        check(s.orders.wet && s.orders.wipers,"glass control keys");
        touch(.56,.93);touch(.69,.93);touch(.19,.93);
        check(s.orders.light==1 && s.orders.brightness()==.55 && s.orders.rangeNM()==24,"lighting and range keys");
        s.orders={};
        s.rig->seat=helm+Z*.06;capture("repeaters",0,-.31);
        s.rig->seat=helm;capture("plot",-.48,.21);
        capture("port",-1.1,.18);
        capture("aft",2.5,.12);
        auto cmd=s.u;
        cmd.yaw=-.55;cmd.throttle=.85;
        s.rig->evaluate(cmd,s.vehicle,s.origin,s.environment(),0);
        capture("orders",0,.47);
        s.rig->evaluate(s.u,s.vehicle,s.origin,s.environment(),0);
        check(s.rig->shipLamps.size()>100,"missing deck lights");
        s.rig->seat={-40.88,-37.83,42.08};
        capture("stairs",3.14,.6);
        s.rig->seat={-40.354, -27,27.05};
        capture("entry",1.57,-.08);
        auto oldWalker=scene.walker;
        auto oldHost=scene.walkingOn;
        scene.walkingOn=&s;
        scene.walker.lon=s.origin.lon;scene.walker.lat=s.origin.lat;scene.walker.alt=s.origin.alt;
        auto deltaDoor=s.vehicle.body.attitude.rotate(pivot("IslandHatch")-X*.576+Y*1.45+Z*scene.eyeHeight);
        scene.walker.translate(deltaDoor.x,deltaDoor.y);
        scene.walker.alt+=deltaDoor.z;
        capture("entry-open",1.57,-.08);
        scene.walker=oldWalker;scene.walkingOn=oldHost;
        for(auto [a,c]:s.rig->cables)
            check(abs(a.z-25.423)<.01 && abs(c.z-25.423)<.01,"wire standoff");
        s.rig->seat={-123.5,4,25.81};capture("wire",1.03,.18);
        s.rig->seat={-126,4,26.96};capture("wire-standing",.37,.46);
        s.rig->seat={110,11,26.96};capture("track",-.04,.44);
        s.rig->seat={-142,2.1,26.96};
        capture("nonskid",-.15,.78);
        s.rig->seat={-172,-3.1,27.0};
        capture("markings",-.15,.15);
        s.rig->seat={-120,4,85};
        capture("overhead",-.15,1.53);
        s.rig->seat={-305, -10,71};
        capture("deck",-.07,.19);
        auto day=scene.hours;
        scene.hours=9;
        capture("night",-.07,.19);
        s.rig->seat=helm;
        capture("night-helm",0,.28);
        s.bridgeKey('L');s.bridgeKey('L');capture("white",0,.28);
        s.orders={};
        scene.hours=day;
        s.rig->seat={55,3,11.4};
        capture("bay",1.57,-.22);
        s.rig->seat={-6.55,3,11.6};capture("bay2",1.57,-.14);
        s.rig->seat={-108.7,3,11.6};capture("bay3",1.57,-.14);
        s.rig->seat={-117,-1,11.6};capture("bay4",-1.57,-.14);
        s.rig->seat={-5.78,7.2,11.55};
        capture("mural",-1.570796,-.30);
        scene.hours=9;capture("mural-night",-1.570796,-.30);
        scene.hours=day;
        s.rig->seat={-134,2,11.55};capture("hangar",0,-.09);
        scene.hours=9;capture("hangar-night",0,-.09);
        s.rig->seat={-76,11,11.54};capture("shop",-.96,.09);
        check(gpu.hangarGrid && gpu.uploadedHangar==gpu.hangarGrid,"hangar lighting upload");
        auto grid=gpu.hangarGrid;
        for(int x=5;x<=125;x++)
            check((*grid)[x+133*(13+27)].z>.12f,"unlit hangar floor");
        s.rig->seat={86,2,11.55};capture("hangar-reverse",3.14159,-.09);
        check(gpu.hangarGrid==grid,"hangar lighting changed with viewpoint");
        scene.hours=day;
        if(GetEnvironmentVariableW(L"TRUMAN_LIFTS",nullptr,0)){
            int index=0;
            for(V p:{V{60,-35,30},V{-3,-35,30},V{-105,-35,30},V{-114,40,30}}){
                string id=to_string(++index);
                double start=height(p);
                for(int pass=0;pass<2;pass++){
                    double h=height(p);
                    string view="lift-"+id+(h>20?"-raised":"-lowered");
                    double side=p.y>0?1:-1;
                    s.rig->seat={p.x-5,p.y-side*4,h+1.62};
                    capture(view,-side*.66,.63);
                    s.rig->seat={p.x,p.y-side*13,h+3.7};
                    capture(view+"-edge",-side*pi*.5,.64);
                    s.rig->command("D"+id,"");
                    s.rig->animate(105);s.rig->evaluate(s.u,s.vehicle,s.origin,s.environment(),0);s.refreshDeck(0);
                    check(abs(abs(height(p)-h)-15.545)<.15,"inspection lift travel");
                }
                check(abs(height(p)-start)<.01,"restore lift");
            }
        }
        auto &lens=s.rig->landingLights;
        using Lens=fleet::Rig::LandingLights;
        check(lens.installed,"landing lens");
        auto path=[&](double range,double cells){
            return lens.target-lens.forward*range+Z*(lens.eyeHeight+range*tan(lens.slope+cells*lens.cell));
        };
        for(double d:{60.,260.,800.,1500.}){
            for(int n=-12;n<=12;n++){
                auto signal=lens.sample(path(d,n*.2));
                check(signal.visible && abs(signal.ball-clamp(n*.2,-2.,2.))<1e-6,"ball response");
            }
        }
        check(!lens.sample(path(200,0)+Y*350).visible && !lens.sample(path(-50,0)).visible,"lens sector");
        // Independent heave, pitch and roll, then a complete combined swell.
        // At fixed pilot height a rising target must move the indication down.
        V fixedEye=path(340,0);
        check(lens.stabilized && lens.sample(fixedEye-Z*.8).ball<-.45 &&
              lens.sample(fixedEye+Z*.8).ball>.45,"FLOLS heave direction");
        check(lens.sample(fixedEye,Q::rotation(Y*.01)).ball<-.5,"FLOLS pitch lever arm");
        check(lens.sample(fixedEye,Q::rotation(X*.03)).ball<-.1,"FLOLS roll lever arm");
        double minBall=2,maxBall=-2;
        for(int frame=0;frame<=360;frame++){
            double phase=frame*rad;
            V move=Z*(.65*sin(phase));
            Q q=Q::rotation(Y*(.009*sin(phase+.4)))*Q::rotation(X*(.025*cos(phase*2)));
            V aim=move+q.rotate(lens.target),axis=q.rotate(lens.forward);
            V level=V{axis.x,axis.y,0}.unit();
            V relative=aim-level*340+Z*(lens.eyeHeight+340*tan(lens.slope));
            auto steady=lens.sample(relative-move,q);
            check(steady.visible && abs(steady.ball)<1e-8,"stabilized aim tracking");
            auto signal=lens.sample(fixedEye-move,q);
            double expected=atan2(fixedEye.z-aim.z-lens.eyeHeight,(aim-fixedEye).dot(level));
            check(signal.visible && abs(signal.ball-(expected-lens.slope)/lens.cell)<1e-7,"swell response");
            minBall=min(minBall,signal.ball);maxBall=max(maxBall,signal.ball);
            lens.stabilized=false;
            check(abs(lens.sample(q.rotate(fixedEye),q).ball)<1e-7,"deck-relative tracking");
            lens.stabilized=true;
        }
        cout<<"FLOLS swell range "<<minBall<<" to "<<maxBall<<" cells"<<endl;
        check(minBall<-.65 && maxBall>.65,"swell excursion");
        for(auto state:{Lens::Fault,Lens::Off}){
            lens.mode=state;check(!lens.sample(path(200,0)).visible,"dark lens");
        }
        lens.mode=Lens::Normal;
        auto showLens=[&](string name,double cells){
            s.rig->seat=path(152,cells);
            V look=lens.center-s.rig->seat;
            scene.zoom=7;
            capture("lens-"+name,-atan2(look.y,look.x),-atan2(look.z,hypot(look.x,look.y)));
            scene.zoom=1;
        };
        showLens("low",-2);showLens("level",0);showLens("high",1.8);
        lens.mode=Lens::Cut;showLens("cut",0);
        auto originalTime=s.rig->time;
        s.rig->time=0;lens.mode=Lens::WaveOff;showLens("wave",0);
        s.rig->time=originalTime;lens.mode=Lens::Normal;
        auto &lod=s.rig->shipDetail;
        check(lod.thresholds.size()==3 && lod.masks.size()==s.rig->batches.size(),"ship detail setup");
        unsigned previous=UINT_MAX;
        for(int level=0;level<4;level++){
            double distance=array<double,4>{240,600,1800,4600}[level];
            s.rig->seat={0,distance,.16*distance+25};
            capture("lod"+to_string(level),1.57,.16);
            check(lod.tier==level,"LOD selection");
            unsigned triangles=0,draws=0;
            for(size_t i=0;i<lod.masks.size();i++)if(lod.masks[i]&(1u<<level)){
                triangles+=s.rig->batches[i].count/3;draws++;
            }
            cout<<"LOD "<<level<<" triangles "<<triangles<<" batches "<<draws<<endl;
            check(triangles>0 && triangles<previous,"LOD reduction");previous=triangles;
            if(level<3)check(lod.choose(lod.thresholds[level]*1.03)==level,"LOD hysteresis");
        }
        s.rig->seat=helm;
    }
    scene.setView("Follow",camera);scene.azimuth=.68;scene.elevation=.55;
    scene.draw(camera,gpu,world,false);
    check(gpu.wakeCount==1,"wake");
    gpu.render(target.Get(),camera.frame(world,1.6f,0));
    dump(gpu,target,"build/truman.rgba");
    auto &b=j.vehicle.body;
    auto &ship=s.vehicle.body;
    auto localJet=[&](){return ship.attitude.inverse().rotate(fleet::delta(s.origin,j.origin));};
    auto upDot=[&](){return b.attitude.rotate(Z).dot(ship.attitude.rotate(Z));};
    auto placeJet=[&](V p,Q attitude,V velocity){
        V arm=ship.attitude.rotate(p);
        j.origin=s.origin;j.origin.translate(arm.x,arm.y);j.origin.alt+=arm.z;
        b.attitude=ship.attitude*attitude;
        b.velocity=s.velocityAt(arm)+ship.attitude.rotate(velocity);
        b.L=b.force=b.torque={};j.u={};j.lever=0;j.rig->parking=false;j.tracking=false;j.hookLift=0;
        for(auto &e:j.rig->engines)e.spool=0;
        for(auto &w:j.vehicle.spec.wheels)w.rate=w.load=w.compression=0;
    };
    // Sample the actual collision query, including the cover between the
    // bow rails, at the landing area and along every shuttle path.
    auto steel=[&](V p){
        Ground g;
        p.z=25.6;
        if(!s.support(ship.attitude.rotate(p),g)||abs(p.z+g.height-25.32)>.2)
            throw runtime_error("Deck gap at "+to_string(p.x)+", "+to_string(p.y));
    };
    for(double x=-176;x<108;x+=.25)
        for(double y=-10;y<=10;y+=.25)steel({x,2.8+(x+122)*.145+y,0});
    for(double x=113;x<120;x+=.1)
        for(double y=-8;y< -3;y+=.1)steel({x,y,0});
    for(int i=0;i<4;i++){
        auto &cat=s.rig->rails[i];
        auto q=Q::rotation(Z*cat.angle);
        V p=cat.start-q.rotate(j.rig->launchBar);
        cout<<cat.name<<" height "<<height(p)<<endl;
        check(abs(height(p)-25.32)<.25,"station surface");
        for(double x=-8;x<=cat.length;x+=.25)
            for(double y=-2.7;y<2.8;y+=.3)steel(cat.start+q.rotate({x,y,0}));
        if(i){
            placeJet(p,q,{});j.rig->parking=true;
        }else{
            // Roll forward with the bar up, then engage while still rolling.
            j.rig->parking=false;
            b.velocity=b.velocity+b.attitude.rotate(X*.85);
            run(60);
            check((localJet()-p).dot(q.rotate(X))>.6,"pre-hookup drift");
            j.rig->command("J","");
            for(int k=0;k<180;k++){
                run(1);
                check(upDot()>.96 && localJet().z>27,"late launch bar stability");
                check((b.velocity-ship.velocity).dot(b.attitude.rotate(X))> -1.1,"hookup reversal");
            }
        }
        run(180);
        check(j.rail==i,"connect "+cat.name);
        check(abs((localJet()-p).dot(q.rotate(X)))<.2,"bar aligned");
        j.fire=true;j.u.throttle=1;run(195);
        double speed=(b.velocity-s.vehicle.body.velocity).length();
        cout<<"release "<<speed<<" m/s"<<endl;
        check(j.rail<0&&abs(speed-j.rig->launchSpeed)<5,"stroke");
    }
    j.rig->command("J","");j.rig->command("H","");j.rig->animate(3);
    Q lane=Q::rotation(Z*.145);
    // Miss above the deck, below it on the hangar level, and outside the
    // finite cable. None may reserve a wire or apply a braking force.
    auto [left,right]=s.rig->cables.front();
    V high=(left+right)*.5;
    high.z=height(high)+.35;
    for(V point:{high,high-Z*15,left+(left-right)*.1-Z}){
        V p=point-j.rig->tailHook;
        placeJet(p,{},X*65);
        j.deckForces(ship.attitude.rotate(p-X*.15),j.u);
        j.deckForces(ship.attitude.rotate(p+X*.15),j.u);
        // A trailing hook can press on steel outside the pendant span, but
        // there must be no arresting force along the landing area.
        V reaction=ship.attitude.inverse().rotate(b.force);
        check(j.wire<0 && s.occupiedWires.empty() && reaction.z>=0 &&
              hypot(reaction.x,reaction.y)<=1e-6*reaction.z,"false wire catch");
    }
    // The short, steeply banked entry skips the last wire with the
    // mesh-corrected tip. Confirm the miss before testing a longer entry.
    auto [lastA,lastB]=s.rig->cables.front();
    V late=(lastA+lastB)*.5-lane.rotate(X*7);
    late.z=29;
    placeJet(late,lane*Q::rotation(Y*(-.04))*Q::rotation(X*.39),{65,9.5,-4.2});
    run(35);
    check(j.wire<0 && s.occupiedWires.empty() && localJet().x>lastA.x+10,"banked hook skip");
    struct Approach { int wire; double bank; };
    for(auto [n,bank]:std::array<Approach,5>{{{0,-.12},{1,.12},{2,.06},{3,0},{0,.39}}}){
        bool strike=bank>.3;
        auto [a,c]=s.rig->cables[n];
        V p=(a+c)*.5-lane.rotate(X*(strike?28:7));
        p.z=strike?29:28.1;
        if(n==3)p={-156,-2,28.1};
        if(n==1)p=p+lane.rotate(Y*2);
        placeJet(p,lane*Q::rotation(Y*(-.04))*Q::rotation(X*bank),{65,9.5,strike?-4.2:-2.});
        if(n==2){
            j.u.throttle=j.lever=.7;
            for(auto &e:j.rig->engines)e.spool=.7;
        }
        bool caught=false,tip=false;
        for(int i=0;i<360;i++){
            run(1);
            tip|=j.vehicle.impactSpeed>0 && abs(j.vehicle.impactPoint.y)>9;
            if(j.wire>=0){
                check(j.wire==n,"wrong wire");caught=true;
                j.u.throttle=j.lever=0;
            }
            check(upDot()>(strike?.88:.96) && localJet().z>26.9,"banked arrest stability");
        }
        if(strike)check(tip,"wingtip strike during recovery");
        check(caught&&j.wire<0&&scene.stopped(j,world),"moving deck recovery");
        double travel=(localJet()-(a+c)*.5).dot(lane.rotate(X))+j.rig->tailHook.x;
        cout<<"wire "<<n<<" payout "<<travel<<endl;
        check(travel>65 && travel<105,"payout distance");
    }
    j.rig->command("H","");j.rig->gear();
    for(int i=0;i<600;i++)j.rig->animate(1./60);
    check(j.rig->amount(j.rig->gearName)>.99,"gear up");
    for(double bank:{.32,-.32,0.,pi}){
        placeJet({-156,-2,29},lane*Q::rotation(X*bank),{65,9.5,-5});
        bool tip=false;
        for(int i=0;i<240;i++){
            run(1);
            tip|=j.vehicle.impactSpeed>0 && abs(j.vehicle.impactPoint.y)>9;
            check(localJet().z>26.1 && (bank==pi?upDot()<-.8:upDot()>.8),"gear-up deck support");
            for(auto &w:j.vehicle.spec.wheels)check(w.load==0,"gear up wheel load");
        }
        cout<<"gear up "<<bank<<" height "<<localJet().z<<" up "<<upDot()<<" tip "<<tip<<endl;
        if(abs(bank)==.32)check(tip,"wingtip strike");
    }
    int id=0;
    for(V p:{V{60,-35,30},V{-3,-35,30},V{-105,-35,30},V{-114,40,30}}){

        double h=height(p);
        s.rig->command("D"+to_string(++id),"");
        s.rig->animate(105);s.rig->evaluate(s.u,s.vehicle,s.origin,s.environment(),0);s.refreshDeck(0);
        cout<<"lift "<<id<<" "<<h<<" to "<<height(p)<<endl;
        check(abs(abs(height(p)-h)-15.545)<.15,"elevator");
    }
    if(std::filesystem::exists("vehicles/Bavaria/Bavaria.veh")){
        config.selectScenario("TrumanElevator.xml");
        pilot::Scene lifts;
        lifts.init(config,world,actor);
        auto &shipSim=*lifts.units[0].sim;
        auto &car=*lifts.units[1].sim;
        auto local=[&](){return shipSim.vehicle.body.attitude.inverse().rotate(fleet::delta(shipSim.origin,car.origin));};
        auto driveFor=[&](int frames){
            for(int i=0;i<frames;i++){
                tickSea();
                shipSim.advance(1./60,world);shipSim.refreshDeck(1./60);
                car.advance(1./60,world);
            }
            auto p=local();cout<<"car "<<p.x<<" "<<p.y<<" "<<p.z<<endl;
        };
        driveFor(90);
        double high=local().z;
        shipSim.rig->findAct("Elevator-1")->rate=6;
        shipSim.rig->command("D1","");
        driveFor(600);
        check(abs(high-local().z-15.545)<.3,"car lift");
        for(double y=-28;y< -14;y+=.02){
            Ground g;
            check(shipSim.support(shipSim.vehicle.body.attitude.rotate({60,y,11}),g)&&g.height> -1.5,"lift sill");
        }
        car.rig->parking=false;
        car.vehicle.body.velocity=shipSim.vehicle.body.velocity+shipSim.vehicle.body.attitude.rotate(Y*6);
        for(auto &w:car.vehicle.spec.wheels)w.rate=6/w.radius;
        driveFor(240);
        check(local().z>9&&local().z<12&&local().y> -18,"hangar transition");
    }
    return 0;
}
