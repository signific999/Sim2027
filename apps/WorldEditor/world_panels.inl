// Inspector pages share the existing inline editor, including Enter/Escape.
void specialPanel(int x,int y,int w)
{
    using namespace scenario;
    int count=0, capacity=max(1,(bottom-y)/35);
    auto visibleRow=[&]{
        int row=count++-scroll[2];
        return row>=0 && row<capacity;
    };
    auto actionRow=[&](string name,Fn fn,bool on=false){
        if(visibleRow()){
            button(x,y,w,30,name,move(fn),on);
            y+=35;
        }
    };
    auto valueRow=[&](string name,string value,function<void(string)> fn){
        if(visibleRow()){
            field(x,y,w,name,value,move(fn));
            y+=35;
        }
    };
    auto headingRow=[&](string name){
        if(visibleRow()){
            label(x,y,w,30,name,teal,captionFont);
            y+=35;
        }
    };
    auto pairRow=[&](string left,Fn a,string right,Fn b){
        if(visibleRow()){
            button(x,y,w/2-2,30,left,move(a));
            button(x+w/2+2,y,w/2-2,30,right,move(b));
            y+=35;
        }
    };
    if(inspectorPage==0){
        int index=doc.selected;
        auto &e=doc.root.children.at(index);
        auto c=location(e);
        bool deck=onDeck(e), fixed=pinned(e);
        headingRow(e.attr("id")+"   /   "+e.attr("type"));
        if(!visible[0] || locked[0]){
            actionRow("Unlock or show Vehicles in Layers",[]{switchTo(3);});
            scroll[2]=limit[2]=0;
            return;
        }
        actionRow("Edit vehicle   /   "+e.attr("state","parked")+"   >",[]{run(46);},true);
        actionRow("Profile   /   "+e.attr("profile","Automatic")+"   >",[index]{
            auto &item=doc.root.children.at(index);
            auto info=fleet::startInfo(item.attr("type"));
            HMENU options=CreatePopupMenu();
            vector<string> names={""};
            names.insert(names.end(),info.names.begin(),info.names.end());
            for(size_t i=0;i<names.size();++i)
                AppendMenu(options,MF_STRING | (names[i]==item.attr("profile")?MF_CHECKED:0),
                           i+1,i?names[i].c_str():"Automatic");
            POINT p;
            GetCursorPos(&p);
            int choice=TrackPopupMenu(options,TPM_RETURNCMD|TPM_NONOTIFY,p.x,p.y,0,frame,nullptr);
            DestroyMenu(options);
            if(!choice || names[choice-1]==item.attr("profile"))return;
            auto next=doc;
            auto &attrs=next.root.children.at(index).attrs;
            if(choice==1)attrs.erase("profile");
            else attrs["profile"]=names[choice-1];
            scenario::apply(move(next));
        });
        bool pilotHere=doc.pilotNode().attr("vehicle")==e.attr("id");
        actionRow(pilotHere?"[x]   Pilot starts here":"[  ]   Pilot starts here",[index,pilotHere]{
            auto next=doc;
            auto &pilot=next.pilotNode();
            if(pilotHere)pilot.attrs.erase("vehicle");
            else pilot.attrs["vehicle"]=next.root.children.at(index).attr("id");
            scenario::apply(move(next));
        },pilotHere);
        pairRow("Frame   F",[]{run(49);},"Duplicate",[]{duplicateVehicle();});
        if(auto ship=unitById(e.attr("id"));ship && ship->rig && !ship->rig->levels.empty()){
            auto host=e.attr("id");
            headingRow("Deck layouts");
            for(auto &level:ship->rig->levels){
                auto key=level.id;
                bool active=layoutHost==host && layoutLevel==key;
                actionRow(level.name+(active?"   /   Exit layout":"   >"),[=]{
                    if(active)leaveLayout();else editLevel(host,key);
                },active);
                if(!active)continue;
                auto center=(level.low+level.high)*.5;
                actionRow("+ Add vehicle here",[=]{
                    E item;
                    item.tag="vehicle";
                    item.attrs={{"id",uniqueId("Vehicle")},{"type","F14B"},{"state","deck"},{"host",host},
                                {"level",key},{"forward",number(center.x)},{"port",number(center.y)},{"heading","0"}};
                    if(scenario::form(frame,{false,true,item}))revealSelection();
                });
                if(!level.actuator.empty()){
                    string initial="vehicle default";
                    for(auto &a:e.children)if(a.tag=="platform" && a.attr("level")==key)initial=a.attr("position");
                    headingRow("Initial position   /   "+initial);
                    auto stop=[=](string position){
                        auto next=doc;
                        auto &items=next.root.children.at(index).children;
                        erase_if(items,[&](auto &a){return a.tag=="platform" && a.attr("level")==key;});
                        E platform;
                        platform.tag="platform";
                        platform.attrs={{"level",key},{"position",position}};
                        items.push_back(move(platform));
                        scenario::apply(move(next));
                    };
                    pairRow("Start upper",[=]{stop("upper");},"Start lower",[=]{stop("lower");});
                }
            }
        }
        auto numeric=[&](string label,string key,double value,double lo,double hi,double scale=1.){
            valueRow(label,number(value*scale),[=](string text){
                istringstream in(text);
                double value;
                string extra;
                if(!(in>>value) || in>>extra || !(value>=lo*scale && value<=hi*scale))
                    throw runtime_error("Expected "+number(lo*scale)+" to "+number(hi*scale));
                auto next=doc;
                auto &element=next.root.children.at(index);
                if(key=="lat" || key=="lon"){
                    auto pos=location(element);
                    element.attrs.erase("east");
                    element.attrs.erase("north");
                    element.attrs["lat"]=number(pos.lat);
                    element.attrs["lon"]=number(pos.lon);
                }
                element.attrs[key]=number(value/scale);
                scenario::apply(move(next));
            });
        };
        auto val=[&](string key){return fleet::Attributes{e.attrs}.num(key,"0");};
        auto distance=[&](string label,string key,double lo,double hi){
            numeric(label+" "+displayUnits::unit(),key,val(key),lo,hi,displayUnits::length());
        };
        if(deck){
            auto host=e.attr("host"),key=e.attr("level");
            auto ship=unitById(host);
            auto l=ship?ship->rig->level(key):nullptr;
            auto site=l?l->station(e.attr("station")):nullptr;
            actionRow(host+"   /   "+(site?site->name:e.attr("catapult","Free on deck"))+"   >",[]{run(46);});
            if(l){
                bool active=host==layoutHost && key==layoutLevel;
                actionRow(active?"Exit deck layout":"View "+l->name,[=]{
                    if(active)leaveLayout();else editLevel(host,key);
                },active);
                actionRow("Select "+host,[=]{
                    for(int i=0;i<int(doc.root.children.size());i++)if(doc.root.children[i].attr("id")==host){
                        doc.selected=i;revealSelection();break;
                    }
                });
            }
        }
        if(auto warning=deckWarnings.find(e.attr("id"));warning!=deckWarnings.end())headingRow(warning->second);
        if(fixed)actionRow("Release station to move freely",[index]{releaseStation(index);});
        else{
            numeric(deck?"Relative deg":"Heading","heading",heading(e)/rad,-360,360);
            if(deck){
                distance("Forward","forward",-10000,10000);
                distance("Port","port",-10000,10000);
            }else{
                numeric("Latitude","lat",c.lat,-90,90);
                numeric("Longitude","lon",c.lon,-180,180);
            }
            headingRow("Drag center to move, ring to turn");
            if(flying(e)){
                headingRow("Drag side arrow for altitude");
                distance("MSL","altitude",-50000,50000000);
                double ground=world->ground(c.lon,c.lat);
                valueRow(string("AGL ")+displayUnits::unit(),number((val("altitude")-ground)*displayUnits::length()),[index,ground](string text){
                    auto next=doc;
                    double altitude=ground+SkyWeather::number(text,0,1e9f)/displayUnits::length();
                    if(altitude>50000000)throw runtime_error("Altitude too high.");
                    next.root.children.at(index).attrs["altitude"]=number(altitude);
                    scenario::apply(move(next));
                });
                numeric("Pitch","pitch",val("pitch"),-90,90);
                numeric("Bank","bank",val("bank"),-180,180);
                numeric(string("Climb ")+displayUnits::speedUnit(),"verticalSpeed",val("verticalSpeed"),-100000,100000,displayUnits::speed());
            }
            if(e.attr("state")=="airborne"){
                string speed=e.attrs.contains("speed")?number(val("speed")*displayUnits::speed()):"Automatic";
                valueRow(string("Speed ")+displayUnits::speedUnit(),speed,[index](string text){
                    auto next=doc;
                    auto &a=next.root.children.at(index).attrs;
                    if(text.empty() || text=="Automatic")a.erase("speed");
                    else a["speed"]=number(SkyWeather::number(text,0,100000*float(displayUnits::speed()))/displayUnits::speed());
                    scenario::apply(move(next));
                });
            }else if(flying(e) || e.attr("state")=="floating")
                numeric(string("Speed ")+displayUnits::speedUnit(),"speed",val("speed"),0,100000,displayUnits::speed());
            if(e.attr("state")=="floating")numeric("Throttle","throttle",val("throttle"),0,1);
            if(!deck && v.focus)actionRow("Move to selected point",[]{run(47);});
        }
        pairRow("Deselect",[]{doc.selected=-1;toolMode=0;scroll[2]=0;},"Remove",[]{run(48);});
    }else if(inspectorPage==2){
        if(!active())actionRow("New at current entry",[]{run(40);});
        else{
            auto node=&doc.root;
            for(auto i:pathInScene){
                if(i>=node->children.size()){
                    pathInScene.clear();
                    scroll[2]=0;
                    return;
                }
                node=&node->children[i];
            }
            if(!pathInScene.empty())
                actionRow("<  Parent   /   "+node->tag,[]{pathInScene.pop_back();scroll[2]=0;});
            else {
                headingRow("SCENARIO   /   "+doc.root.attr("entry"));
                actionRow("+ Add vehicle or scenery",[]{switchTo(1);},true);
                if(!preview)headingRow("Pick a model, then click ground");
            }
            auto attrs=node->attrs;
            if(node==&doc.root)attrs.try_emplace("description","");
            for(auto &[key,value]:attrs){
                auto name=key;
                valueRow(key,value,[name](string text){
                    auto next=doc;
                    auto target=&next.root;
                    for(auto i:pathInScene)target=&target->children.at(i);
                    target->attrs[name]=text;
                    next.selected=-1;
                    scenario::apply(move(next));
                });
            }
            for(size_t i=0;i<node->children.size();++i){
                auto &child=node->children[i];
                if(child.tag=="vehicle"){
                    pairRow(child.attr("id"),[i]{
                        doc.selected=int(i);
                        revealSelection();
                    },"Attributes >",[i]{pathInScene.push_back(i);scroll[2]=0;});
                    continue;
                }
                actionRow(child.tag+"   "+child.attr("id",child.attr("type"))+"   >",[i]{
                    pathInScene.push_back(i);
                    scroll[2]=0;
                });
            }
        }
        headingRow("OPEN AS COPY   /   "+to_string(files.size()));
        for(auto file:files)actionRow(file,[file]{
            if(discard(frame)){
                cancelPlacement();
                scenario::open(E::read(filesystem::path("scenarios")/file));
                scroll[2]=0;
            }
        });
    }else{
        auto &c=environment;
        auto &a=c.weather;
        auto change=[](auto setter){
            auto next=environment;
            setter(next);
            updateEnvironment(move(next),true);
            previewClouds=previewFog=true;
        };
        auto numeric=[&](string name,double n,float lo,float hi,auto setter){
            ostringstream out;
            out<<setprecision(8)<<n;
            valueRow(name,out.str(),[=](string s){
                float f=SkyWeather::number(s,lo,hi);
                change([=](Launch &next){setter(next,f);});
            });
        };
        auto cycle=[&](string name,int index,vector<string> choices,auto setter){
            actionRow(name+"   /   "+choices.at(index),[=]{
                change([=](Launch &next){setter(next,(index+1)%int(choices.size()));});
            });
        };
        auto toggle=[&](string name,bool state,auto setter){
            actionRow(name+(state?"   On":"   Off"),[=]{change([=](Launch &next){setter(next,!state);});},state);
        };
        const char *groups[]={"Sky","Air","Wind","Area","Zones"};
        for(int i=0;i<5;++i)
            button(x+i*w/5,y,w/5-2,29,groups[i],[i]{weatherPage=i;scroll[2]=0;},i==weatherPage);
        y+=35;
        --capacity;
        if(v.map)actionRow("Switch to perspective",[]{run(1);});
        else headingRow(v.c.planet==Body::Earth?"LIVE PREVIEW   /   EARTH":"EARTH WEATHER PREVIEW ONLY");
        if(weatherPage==0){
            cycle("Pattern",a.mode,{"Global","Local","Natural"},[](Launch &n,int i){n.weather.mode=i;});
            cycle("Clouds",c.clouds,{"Off","Low","Medium","High"},[](Launch &n,int i){n.clouds=i;});
            cycle("Layer",a.custom?(c.cloudCover==0?5:6):c.cloudPreset,
                  {"Partly cloudy","Few clouds","Broken","Overcast","Low ceiling","Clear","Custom"},
                  [](Launch &n,int i){
                      if(i<5)n.preset(i);
                      if(i==5)n.cloudCover=0;
                      n.weather.custom=i>=5;
                      if(n.weather.mode==2)n.weather.mode=1;
                  });
            auto layer=[&](string name,float Launch::*member,float low,float high){
                numeric(name,c.*member,low,high,[member](Launch &n,float f){
                    n.*member=f;
                    n.weather.custom=true;
                    if(n.weather.mode==2)n.weather.mode=1;
                });
            };
            layer("Base m",&Launch::cloudBase,0,min(16000.f,c.cloudTop-100));
            layer("Top m",&Launch::cloudTop,c.cloudBase+100,20000);
            layer("Cover 0-1",&Launch::cloudCover,0,1);
            layer("Density",&Launch::cloudDensity,.05f,5);
            layer("East m/s",&Launch::cloudEast,-150,150);
            layer("North m/s",&Launch::cloudNorth,-150,150);
            if(here())actionRow("Write cloud layer to scenario",[]{storeCloudLayer();});
            headingRow("QUICK PRESETS");
            const char *names[]={"Clear","Few clouds","Partly cloudy","Broken","Overcast",
                                 "Ground fog","Valley mist","Inversion","Haze","Low ceiling"};
            for(int i=0;i<10;++i)actionRow(names[i],[=]{
                change([i](Launch &n){
                    constexpr int sky[]={5,1,0,2,3,5,1,0,5,4};
                    constexpr int air[]={0,0,0,0,0,3,2,1,4,0};
                    if(n.weather.mode==2)n.weather.mode=1;
                    if(sky[i]==5)n.cloudCover=0;
                    else n.preset(sky[i]);
                    n.weather.custom=sky[i]==5;
                    n.weather.presetAir(air[i]);
                    n.weather.clarity=3;
                });
            });
        }else if(weatherPage==1){
            actionRow(string("Orbit / ")+orbitNames[previewOrbit],[]{previewOrbit=(previewOrbit+1)%3;});
            headingRow("FULL ORBITAL EFFECT ABOVE 65 KM");
            actionRow(string("Tone / ")+toneNames[previewTone],[]{previewTone=(previewTone+1)%ToneCount;});
            if(previewTone!=Unmapped){
                ostringstream ev;
                ev<<setprecision(4)<<previewEV;
                valueRow(previewTone==Manual?"Fixed EV":"EV offset",ev.str(),[](string s){
                    previewEV=SkyWeather::number(s,-8,8);
                });
            }
            pairRow(previewFog?"Haze on":"Haze off",[]{run(81);},
                    previewClouds?"Clouds on":"Clouds off",[]{run(82);});
            if(previewOrbit==1)
                actionRow(previewOzone?"Ozone absorption on":"Ozone absorption off",[]{run(88);},previewOzone);
            cycle("Clarity",a.clarity,{"Off","Exceptional","Clear","Standard","Hazy"},[](Launch &n,int i){n.weather.clarity=i;});
            cycle("Air",a.airPreset,{"None","Inversion","Mist","Fog","Haze","Custom"},[](Launch &n,int i){n.weather.presetAir(i);});
            auto air=[&](string name,float SkyWeather::*member,float low,float high){
                numeric(name,a.*member,low,high,[member](Launch &n,float f){
                    n.weather.*member=f;
                    n.weather.airPreset=5;
                });
            };
            air("Sight km",&SkyWeather::visibilityKm,.1f,250);
            air("Ceiling m",&SkyWeather::ceilingM,0,10000);
            air("Depth m",&SkyWeather::depthM,10,4000);
            air("Fade m",&SkyWeather::featherM,2,2000);
            toggle("Valleys",a.confined,[](Launch &n,bool b){n.weather.confined=b;n.weather.airPreset=5;});
        }else if(weatherPage==2){
            cycle("Ocean",c.seaState,{"Calm","Moderate","Choppy","Rough","Storm"},[](Launch &n,int i){n.seaState=i;});
            toggle("Whitecaps",c.whitecaps,[](Launch &n,bool b){n.whitecaps=b;});
            cycle("Wind",a.windMode,{"Dynamic","Steady","Uniform"},[](Launch &n,int i){n.weather.windMode=i;});
            toggle("Manual wind",a.windKts>=0,[](Launch &n,bool b){n.weather.windKts=b?15:-1;});
            if(a.windKts>=0){
                numeric("Knots",a.windKts,0,200,[](Launch &n,float f){n.weather.windKts=f;});
                numeric("From deg",a.windFrom,0,360,[](Launch &n,float f){n.weather.windFrom=f;});
                headingRow("Wind can override sea state");
            }
        }else if(weatherPage==3){
            numeric("Radius km",a.region,1,10000,[](Launch &n,float f){n.weather.region=f;});
            numeric("Fade km",a.fade,1,10000,[](Launch &n,float f){n.weather.fade=f;});
            valueRow("Seed",to_string(a.seed),[=](string s){change([=](Launch &n){n.weather.seed=SkyWeather::integer(s,99999999);});});
            actionRow("Randomize seed",[=]{
                change([](Launch &n){n.weather.seed=int(GetTickCount64()%100000000);});
            });
            numeric("Evolution",a.rate,0,20,[](Launch &n,float f){n.weather.rate=f;});
            toggle("Seasonal",a.seasonal,[](Launch &n,bool b){n.weather.seasonal=b;});
            toggle("Motion",a.motion,[](Launch &n,bool b){n.weather.motion=b;});
            toggle("Layers",a.layers,[](Launch &n,bool b){n.weather.layers=b;});
        }else{
            auto &r=a.regions[regionSlot];
            actionRow("Region "+to_string(regionSlot+1)+" of 4",[]{regionSlot=(regionSlot+1)%4;});
            cycle("Location",r.mode,{"Off","Departure","Fixed","Basin"},[](Launch &n,int i){
                auto &slot=n.weather.regions[regionSlot];
                slot.mode=i;
                if(i==3){slot.radiusKm=min(slot.radiusKm,90.f);slot.fadeKm=min(slot.fadeKm,slot.radiusKm);}
            });
            using R=SkyWeather::Region;
            auto zone=[&](string name,float R::*member,float low,float high){
                numeric(name,r.*member,low,high,[member](Launch &n,float f){n.weather.regions[regionSlot].*member=f;});
            };
            actionRow("Use entry coordinates",[=]{
                change([](Launch &n){
                    auto &slot=n.weather.regions[regionSlot];
                    slot.lat=float(places[v.c.homeIndex].lat);
                    slot.lon=float(places[v.c.homeIndex].lon);
                });
            });
            zone("Latitude",&R::lat,-90,90);
            zone("Longitude",&R::lon,-180,180);
            zone("Radius km",&R::radiusKm,2,500);
            zone("Fade km",&R::fadeKm,.1f,500);
            zone("Sight km",&R::visibility,.1f,250);
            zone("Ceiling m",&R::ceiling,0,10000);
            zone("Depth m",&R::depth,10,4000);
            zone("Edge m",&R::transition,2,2000);
            toggle("Valleys",r.valleys,[](Launch &n,bool b){n.weather.regions[regionSlot].valleys=b;});
        }
        if(here())actionRow("Restore scenario weather",[]{
            scenario::apply(doc,false,true);
            previewFog=previewClouds=true;
        });
        actionRow("Reload startup settings",[]{
            Launch defaults;
            defaults.loadDensity();
            defaults.scenarioClouds();
            updateEnvironment(move(defaults));
            previewClouds=previewFog=true;
        });
    }
    limit[2]=max(0,count-capacity);
    scroll[2]=min(scroll[2],limit[2]);
    if(limit[2])fill(x+w+4,top+130+(bottom-top-165)*scroll[2]/limit[2],3,28,teal);
}
