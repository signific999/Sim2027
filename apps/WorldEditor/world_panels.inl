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
    if(inspectorPage==0 && live::inspecting()){
        int i=live::inspected;
        auto &sample=live::tape.frame;
        auto &unit=sample.units[i];
        auto metric=[&](string key,string value){
            if(!visibleRow())return;
            label(x,y,w*40/100,30,key,muted);
            label(x+w*40/100,y,w*60/100,30,value,ink);
            y+=35;
        };
        auto length=[](double n){return shortNum(n*displayUnits::length(),1)+" "+displayUnits::unit();};
        auto speed=[](double n){return shortNum(n*displayUnits::speed(),1)+" "+displayUnits::speedUnit();};
        headingRow(i==sample.player?"RECORDING   /   PLAYER":"RECORDING   /   VEHICLE");
        actionRow(live::follow==i?"Stop following":"Follow vehicle",live::toggleTracking,live::follow==i);
        pairRow("Frame   F",live::frameRecording,"Vehicles",[]{browseRecording();});
        metric("ID",unit.id);
        metric("Type",unit.type);
        metric("Time",shortNum(sample.time)+" s");
        metric("State",unit.parked?"Parked":unit.contact?"Wheel contact":"Active");
        metric("Altitude",length(unit.alt));
        metric("Speed",speed(unit.speed));
        metric("Vertical",speed(unit.velocity.z));
        metric("Heading",shortNum(fmod(unit.heading/rad+360.,360.),1)+" deg");
        if(live::playback && live::lastSample==live::tape.current){
            auto &sim=*live::playback->units[i].sim;
            auto q=sim.vehicle.body.attitude;
            metric("Pitch",shortNum(asin(clamp(q.rotate(dyn::X).z,-1.,1.))/rad,1)+" deg");
            metric("Bank",shortNum(atan2(q.rotate(dyn::Y).z,q.rotate(dyn::Z).z)/rad,1)+" deg");
        }
        metric("Latitude",shortNum(unit.lat,6));
        metric("Longitude",shortNum(unit.lon,6));
        if(unsigned(unit.host)<sample.units.size())metric("Host",sample.units[unit.host].id);
        if(unit.approach){
            metric("Lineup",length(unit.lineup));
            metric("Glide",length(unit.glide));
            metric("Sink",speed(unit.sink));
        }
        if(unit.wire>=0)metric("Wire",to_string(unit.wire+1));
    }else if(inspectorPage==0){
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
        if(auto pilot=expertNode(e);pilot && e.attr("state")=="airborne" && pilot->attrs.contains("airspeed")){
            headingRow("EXPERT PILOT");
            auto objective=pilot->attr("objective",pilot->attrs.contains("caution") || pilot->attrs.contains("commitment")?"route":"cruise");
            auto subject=pilot->attr("subject");
            bool landing=any_of(pilot->children.begin(),pilot->children.end(),[](auto &p){return p.tag=="land";});
            if(!landing)actionRow("Objective   /   "+objective+(subject.empty()?"":" "+subject)+"   >",[=]{
                auto &aircraft=doc.root.children.at(index);
                auto node=expertNode(aircraft);
                if(!node)return;
                vector<pair<string,string>> choices={{"route",""}};
                if(node->children.size()>=2)choices.emplace_back("patrol","");
                for(auto &other:doc.root.children){
                    if(other.tag!="vehicle" || other.attr("state")!="airborne" || other.attr("id")==aircraft.attr("id"))continue;
                    if(auto sim=unitById(other.attr("id"));sim && sim->canHold())choices.emplace_back("escort",other.attr("id"));
                }
                HMENU menu=CreatePopupMenu();
                for(size_t i=0;i<choices.size();++i){
                    auto &[goal,id]=choices[i];
                    string label=goal=="route"?"Follow route":goal=="patrol"?"Repeat patrol":"Escort "+id;
                    AppendMenu(menu,MF_STRING | (goal==objective && subject==id?MF_CHECKED:0),i+1,label.c_str());
                }
                POINT p;
                GetCursorPos(&p);
                int choice=TrackPopupMenu(menu,TPM_RETURNCMD|TPM_NONOTIFY,p.x,p.y,0,frame,nullptr);
                DestroyMenu(menu);
                if(!choice)return;
                auto &[goal,id]=choices[choice-1];
                if(goal!=objective || id!=subject)editExpert(index,"objective",goal,id);
            });
            double scale=displayUnits::speed();
            valueRow(string("TAS ")+displayUnits::speedUnit(),number(fleet::Attributes{pilot->attrs}.num("airspeed")*scale),
                     [index,scale](string text){
                editExpert(index,"airspeed",number(fleet::Attributes{{{"speed",text}}}.num("speed")/scale));
            });
            auto motivation=[&](string label,string key){
                if(!visibleRow())return;
                rangeField(x,y,w,label,fleet::Attributes{pilot->attrs}.num(key,"0.5"),0,1,[index,key](string value){
                    editExpert(index,key,value);
                },false);
                y+=35;
            };
            if(!landing){
                motivation("Caution","caution");
                motivation("Commitment","commitment");
            }
            if(pilot->children.empty())
                actionRow("+ Create circular patrol",[index]{createPatrol(index);});
            else headingRow(to_string(pilot->children.size())+" route points"+(landing?" including landing":""));
            actionRow("Remove expert pilot",[index]{
                if(MessageBoxA(frame,"Remove the pilot and its route? Undo restores both.","Expert pilot",
                               MB_YESNO|MB_ICONQUESTION|MB_DEFBUTTON2)==IDYES)removeExpert(index);
            });
            headingRow("POSITION AND MOTION");
        }else if(auto sim=unitById(e.attr("id"));sim && !sim->expert && sim->canHold() && !sim->recovery.active && e.attr("state")=="airborne"){
            const auto &hold=sim->hold;
            auto toggle=[&](string label,string key,bool on){
                actionRow(label+(on?"   /   On":"   /   Off"),[index,key,on]{
                    setFlightControl(index,key,on?"0":"1");
                },on);
            };
            headingRow("FLIGHT CONTROL");
            bool engaged=hold.enabled || hold.legacySteering;
            if(sim->vehicle.spec.kind==dyn::Kind::Wing && !hold.legacySteering){
                if(!hold.configured)actionRow("+ Add expert pilot",[index]{addExpert(index);});
                else headingRow("Expert needs no drone or profile hold");
            }
            toggle("Drone autopilot","enabled",engaged);
            if(engaged){
                toggle("Heading hold","headingHold",hold.headingHold);
                if(hold.headingHold){
                    bool current=hold.heading<0;
                    double initial=fmod(heading(e)/rad+360.,360.);
                    actionRow(current?"Heading   /   Current":"Heading   /   Selected",[index,current,initial]{
                        setFlightControl(index,"heading",current?number(initial):"current");
                    });
                    if(!current && visibleRow()){
                        rangeField(x,y,w,"HDG deg",hold.heading,0,360,[index](string s){
                            setFlightControl(index,"heading",number(SkyWeather::number(s,0,360)));
                        },false);
                        y+=35;
                    }
                }
                toggle("Altitude hold","altitudeHold",hold.altitudeHold);
                if(hold.altitudeHold){
                    bool current=!hold.altitude;
                    actionRow(current?"Altitude   /   Current":"Altitude   /   Selected",[index,current,initial=e.attr("altitude")]{
                        setFlightControl(index,"altitude",current?initial:"current");
                    });
                    if(!current){
                        double scale=displayUnits::length();
                        valueRow(string("MSL ")+displayUnits::unit(),number(*hold.altitude*scale),[index,scale](string s){
                            fleet::Attributes target{{{"altitude",s}}};
                            setFlightControl(index,"altitude",number(target.num("altitude")/scale));
                        });
                    }
                }
            }
            bool rotor=sim->vehicle.spec.kind==dyn::Kind::Rotor;
            if(!rotor)toggle("Auto-trim","autoTrim",hold.autoTrim);
            bool automatic=hold.throttle<0;
            string powerLabel=rotor?"Collective":"Throttle";
            actionRow(powerLabel+(automatic?"   /   Automatic":"   /   Set at start"),[index,automatic,power=sim->lever]{
                setFlightControl(index,"throttle",automatic?number(clamp(power,0.,1.)):"automatic");
            });
            if(!automatic && visibleRow()){
                rangeField(x,y,w,powerLabel+" %",hold.throttle*100,0,100,[index](string s){
                    setFlightControl(index,"throttle",number(SkyWeather::number(s,0,100)/100.));
                },false);
                y+=35;
            }
            if(!hold.warning.empty())actionRow("Flight setup warning   >",[warning=hold.warning]{
                MessageBoxA(frame,warning.c_str(),"Flight control",MB_ICONWARNING);
            });
            if(any_of(e.children.begin(),e.children.end(),[](auto &n){return n.tag=="autopilot";}))
                actionRow("Reset flight overrides",[index]{resetFlightControls(index);});
            headingRow("POSITION AND MOTION");
        }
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
            auto applyValue=[=](string text){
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
                if(key=="lon" || key=="lat")setRoadSurface(element,v.c.alt);
                scenario::apply(move(next));
            };
            if(hi-lo<=720){
                if(visibleRow()){
                    rangeField(x,y,w,label,value*scale,lo*scale,hi*scale,applyValue,false);
                    y+=35;
                }
            }else valueRow(label,number(value*scale),applyValue);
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
                if(e.attr("state","parked")=="parked" && world->picksRoadDeck(c.lon,c.lat,1e6)){
                    bool raised=e.attr("roadDeck")=="1";
                    actionRow(raised?"Bridge deck   /   On":"Bridge deck   /   Off",[index,raised]{
                        auto next=doc;
                        auto &attrs=next.root.children.at(index).attrs;
                        if(raised)attrs.erase("roadDeck");
                        else attrs["roadDeck"]="1";
                        scenario::apply(move(next));
                    },raised);
                }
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
        pairRow("Deselect",clearSelection,"Remove",[]{run(48);});
    }else if(inspectorPage==2){
        if(here())actionRow("Capture time and weather",[]{captureConditions();});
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
                bool paused=doc.root.attr("startPaused")=="1";
                actionRow(paused?"Start paused   /   On":"Start paused   /   Off",[]{toggleStartPaused();},paused);
                actionRow("+ Add vehicle or scenery",[]{switchTo(1);},true);
                if(!preview)headingRow("Pick a model, then click ground");
            }
            auto attrs=node->attrs;
            if(node==&doc.root){
                attrs.try_emplace("description","");
                attrs.erase("startPaused");
            }
            if(!attrs.empty())headingRow("XML ATTRIBUTES   /   FILE UNITS");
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
        headingRow("OPEN SCENARIO   /   "+to_string(files.size()));
        for(auto file:files)actionRow(file,[file]{
            if(discard(frame)){
                cancelPlacement();
                scenario::open(filesystem::path("scenarios")/file);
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
            if((weatherPage==5 || weatherPage==6) && here())storeSurfaceWeather();
        };
        struct Measure { string suffix; double factor=1.; };
        const Measure length{string(" ")+displayUnits::unit(),displayUnits::length()};
        const Measure distance{displayUnits::imperial?" mi":" km",displayUnits::distanceKm()};
        const Measure speed{string(" ")+displayUnits::speedUnit(),displayUnits::speed()};
        const Measure wind{speed.suffix,speed.factor*1852./3600.}; // stored in knots
        auto numeric=[&](string name,double n,float lo,float hi,auto setter,Measure unit={}){
            name+=unit.suffix;
            float low=float(lo*unit.factor), high=float(hi*unit.factor);
            if(!visibleRow())return;
            rangeField(x,y,w,name,float(n*unit.factor),low,high,[=](string s){
                float f=SkyWeather::number(s,low,high);
                float nativeValue=f==low?lo:f==high?hi:clamp(float(f/unit.factor),lo,hi);
                change([=](Launch &next){setter(next,nativeValue);});
            },true);
            y+=35;
        };
        auto cycle=[&](string name,int index,vector<string> choices,auto setter){
            actionRow(name+"   /   "+choices.at(index),[=]{
                change([=](Launch &next){setter(next,(index+1)%int(choices.size()));});
            });
        };
        auto toggle=[&](string name,bool state,auto setter){
            actionRow(name+(state?"   On":"   Off"),[=]{change([=](Launch &next){setter(next,!state);});},state);
        };
        auto placeRegion=[&](string text,WeatherBrush::Target target){
            if(v.c.planet!=Body::Earth || live::tape.active())return;
            bool active=weatherBrush.target==target;
            actionRow(active?"Cancel placement":text,[=]{
                cancelPlacement();
                if(!active)weatherBrush.begin(target,regionSlot);
                SetFocus(view);
            },active);
        };
        const char *groups[]={"Sky","Air","Wind","Area","Zones","Ground","Dynamic","Temp","Keys","Local"};
        constexpr int pages[]={0,1,2,3,4,5,7,11,8,9};
        for(int i=0;i<int(size(groups));++i){
            constexpr int offsets[]={0,31,54,76,100};
            int page=pages[i],start=i<6?(i%3)*w/3:offsets[i-6]*w/100;
            int end=i<6?(i%3+1)*w/3:offsets[i-5]*w/100;
            button(x+start,y+min(i/3,2)*32,end-start-2,29,groups[i],
                   [page]{weatherTab(page);},page==weatherPage || (page==5 && weatherPage==6) ||
                   (page==7 && weatherPage==10) || (page==11 && weatherPage==12));
        }
        y+=102;
        capacity=max(1,capacity-3);
        if(v.map)actionRow("Switch to perspective",[]{run(1);});
        else if(here())actionRow("Capture time and weather",[]{captureConditions();});
        else headingRow(v.c.planet==Body::Earth?"LIVE PREVIEW   /   EARTH":"EARTH WEATHER PREVIEW ONLY");
        if(weatherPage==0){
            cycle("Pattern",a.mode,{"Global","Local","Natural"},[](Launch &n,int i){n.weather.mode=i;});
            cycle("Cloud quality",previewClouds?c.clouds:0,{"Off","Low","Medium","High"},[](Launch &n,int i){
                previewClouds=i!=0;
                if(i)n.clouds=i;
            });
            cycle("Layer",a.custom?(c.cloudCover==0?5:6):c.cloudPreset,
                  {"Partly cloudy","Few clouds","Broken","Overcast","Low ceiling","Clear","Custom"},
                  [](Launch &n,int i){
                      if(i<5)n.preset(i);
                      if(i==5)n.cloudCover=0;
                      n.weather.custom=i>=5;
                      if(n.weather.mode==2)n.weather.mode=1;
                  });
            auto layer=[&](string name,float Launch::*member,float low,float high,Measure unit={}){
                numeric(name,c.*member,low,high,[member](Launch &n,float f){
                    n.*member=f;
                    n.weather.custom=true;
                    if(n.weather.mode==2)n.weather.mode=1;
                },unit);
            };
            layer("Base",&Launch::cloudBase,0,min(16000.f,c.cloudTop-100),length);
            layer("Top",&Launch::cloudTop,c.cloudBase+100,20000,length);
            layer("Cover 0-1",&Launch::cloudCover,0,1);
            layer("Density",&Launch::cloudDensity,.05f,5);
            layer("East",&Launch::cloudEast,-150,150,speed);
            layer("North",&Launch::cloudNorth,-150,150,speed);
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
            headingRow(displayUnits::imperial?"FULL ORBITAL EFFECT ABOVE 40.4 MI":"FULL ORBITAL EFFECT ABOVE 65 KM");
            actionRow(string("Tone / ")+toneNames[previewTone],[]{previewTone=(previewTone+1)%ToneCount;});
            if(previewTone!=Unmapped && visibleRow()){
                rangeField(x,y,w,previewTone==Manual?"Fixed EV":"EV offset",previewEV,-8,8,[](string s){
                    previewEV=SkyWeather::number(s,-8,8);
                },true);
                y+=35;
            }
            if(previewOrbit==1)
                actionRow(previewOzone?"Ozone absorption on":"Ozone absorption off",[]{run(88);},previewOzone);
            cycle("Clarity",a.clarity,{"Off","Exceptional","Clear","Standard","Hazy"},[](Launch &n,int i){n.weather.clarity=i;});
            cycle("Air",a.airPreset,{"None","Inversion","Mist","Fog","Haze","Custom"},[](Launch &n,int i){n.weather.presetAir(i);});
            auto air=[&](string name,float SkyWeather::*member,float low,float high,Measure unit={}){
                numeric(name,a.*member,low,high,[member](Launch &n,float f){
                    n.weather.*member=f;
                    n.weather.airPreset=5;
                },unit);
            };
            air("Sight",&SkyWeather::visibilityKm,.1f,250,distance);
            air("Ceiling",&SkyWeather::ceilingM,0,10000,length);
            air("Depth",&SkyWeather::depthM,max(10.f,a.featherM),4000,length);
            air("Fade",&SkyWeather::featherM,2,min(2000.f,a.depthM),length);
            toggle("Valleys",a.confined,[](Launch &n,bool b){n.weather.confined=b;n.weather.airPreset=5;});
        }else if(weatherPage==2){
            cycle("Ocean",c.seaState,{"Calm","Moderate","Choppy","Rough","Storm"},[](Launch &n,int i){n.seaState=i;});
            toggle("Whitecaps",c.whitecaps,[](Launch &n,bool b){n.whitecaps=b;});
            cycle("Wind",a.windMode,{"Dynamic","Steady","Uniform"},[](Launch &n,int i){n.weather.windMode=i;});
            toggle("Manual wind",a.windKts>=0,[](Launch &n,bool b){n.weather.windKts=b?15:-1;});
            if(a.windKts>=0){
                numeric("Speed",a.windKts,0,200,[](Launch &n,float f){n.weather.windKts=f;},wind);
                numeric("From deg",a.windFrom,0,360,[](Launch &n,float f){n.weather.windFrom=f;});
                headingRow("Wind can override sea state");
            }
            #include "weather_wind.inl"
        }else if(weatherPage==3){
            numeric("Radius",a.region,1,10000,[](Launch &n,float f){n.weather.region=f;},distance);
            numeric("Fade",a.fade,1,10000,[](Launch &n,float f){n.weather.fade=f;},distance);
            valueRow("Seed",to_string(a.seed),[=](string s){change([=](Launch &n){n.weather.seed=SkyWeather::integer(s,99999999);});});
            actionRow("Randomize seed",[=]{
                change([](Launch &n){n.weather.seed=int(GetTickCount64()%100000000);});
            });
            numeric("Evolution",a.rate,0,20,[](Launch &n,float f){n.weather.rate=f;});
            toggle("Seasonal",a.seasonal,[](Launch &n,bool b){n.weather.seasonal=b;});
            toggle("Motion",a.motion,[](Launch &n,bool b){n.weather.motion=b;});
            toggle("Layers",a.layers,[](Launch &n,bool b){n.weather.layers=b;});
        }else if(weatherPage==5){
            auto &g=a.ground;
            cycle("Ground",g.mode,{"Off","Calendar","Fixed line"},[](Launch &n,int i){n.weather.ground.mode=i;});
            actionRow(g.airport.enabled?"Airport surfaces   /   Override":"Airport surfaces   /   Inherit",
                      []{weatherPage=6;scroll[2]=0;},g.airport.enabled);
            placeRegion("Draw ground area",WeatherBrush::Surface);
            using G=SkyWeather::Ground;
            auto setting=[&](string name,float G::*member,float lo,float hi,Measure unit={}){
                numeric(name,g.*member,lo,hi,[=](Launch &n,float f){
                    auto &ground=n.weather.ground;
                    ground.*member=f;
                    if(member==&G::wet && f>0 && !ground.mode){
                        ground.mode=1;
                        ground.snow=0;
                    }
                    if(member==&G::radius && f>0){
                        ground.radius=max(.1f,f);
                        ground.fade=min(ground.fade,ground.radius);
                    }
                },unit);
            };
            if(g.mode==2)setting("Line MSL",&G::line,-1000,10000,length);
            setting("Snow width",&G::width,1,10000,length);
            setting("Melt rise",&G::rise,0,3000,length);
            setting("Melt hours",&G::meltHours,.1f,168);
            setting("Snow",&G::snow,0,1);
            setting("Wetness",&G::wet,0,1);
            setting("Plowing",&G::cleared,0,1);
            setting("Latitude",&G::lat,-90,90);
            setting("Longitude",&G::lon,-180,180);
            setting("Radius",&G::radius,0,10000,distance);
            setting("Fade",&G::fade,.1f,g.radius>0?g.radius:10000,distance);
            headingRow("Radius 0 covers Earth");
            if(here())headingRow("Ground edits included in scenario");
        }else if(weatherPage==6){
            using P=SkyWeather::Ground::Paving;
            auto &ap=a.ground.airport;
            actionRow("< Ground   /   Airport surfaces",[]{weatherPage=5;scroll[2]=0;});
            toggle("Override ground",ap.enabled,[](Launch &n,bool value){n.weather.ground.airport.enabled=value;});
            if(!ap.enabled)headingRow("Runways and taxiways follow ground");
            else{
                static int selectedRule=0;
                selectedRule=min(selectedRule,ap.count-1);
                int slot=selectedRule;
                auto &rule=ap.rule(slot);
                const auto &catalog=airfield::catalog();
                auto below=v.c.planet==Body::Earth?catalog.at(v.c.lon,v.c.lat):nullptr;
                auto used=[&](const string &id){
                    for(int i=0;i<ap.count;++i)if(ap.rule(i).id==id)return i;
                    return -1;
                };
                if(ap.count>1)
                    actionRow("Rule "+to_string(slot+1)+" of "+to_string(ap.count)+"   /   Next",
                              [next=(slot+1)%ap.count]{selectedRule=next;});
                if(ap.count<ap.capacity){
                    string add;
                    if(below && used(below->id)<0)add=below->id;
                    else for(const auto &s:catalog.sites)if(used(s.id)<0){add=s.id;break;}
                    if(!add.empty())actionRow("+ Add airport   /   "+add,[change,add,slot]{
                        change([&](Launch &n){
                            auto &rules=n.weather.ground.airport;
                            auto &added=rules.rule(rules.count++);
                            added=rules.rule(slot);
                            added.id=add;
                        });
                        selectedRule=environment.weather.ground.airport.count-1;
                    });
                }
                if(ap.count>1)actionRow("- Remove rule   /   "+rule.id,[change,slot]{
                    change([&](Launch &n){
                        auto &rules=n.weather.ground.airport;
                        for(int i=slot;i+1<rules.count;++i)rules.rule(i)=rules.rule(i+1);
                        rules.rule(--rules.count)={};
                    });
                });
                valueRow("Airport ID",rule.id,[change,slot](string id){
                    change([&](Launch &n){n.weather.ground.airport.rule(slot).id=id;});
                });
                if(!catalog.sites.empty()){
                    for(int i=0;i<int(catalog.sites.size());++i){
                        const auto &target=catalog.sites[(max(rule.site,0)+i)%catalog.sites.size()];
                        if(used(target.id)>=0)continue;
                        actionRow("Next airport   /   "+target.id,[change,slot,id=target.id]{
                            change([&](Launch &n){n.weather.ground.airport.rule(slot).id=id;});
                        });
                        break;
                    }
                }
                if(rule.site<0)headingRow("Unavailable: "+rule.id);
                if(rule.id=="*")headingRow("All other airports");
                else if(used("*")<0)actionRow("Apply to all other airports",[change,slot]{
                    change([&](Launch &n){n.weather.ground.airport.rule(slot).id="*";});
                });
                if(below && used(below->id)<0)
                    actionRow("Use airport below   /   "+below->id,[change,slot,id=below->id]{
                        change([&](Launch &n){n.weather.ground.airport.rule(slot).id=id;});
                    });
                else if(below && used(below->id)!=slot)
                    actionRow("Edit airport below   /   "+below->id,[index=used(below->id)]{selectedRule=index;});
                auto profile=[&](bool taxi){
                    auto &p=taxi?rule.taxi:rule.runway;
                    auto field=[&](string name,float P::*member,float limit){
                        numeric(name,p.*member,0,limit,[=](Launch &n,float value){
                            auto &airport=n.weather.ground.airport.rule(slot);
                            (taxi?airport.taxi:airport.runway).*member=value;
                        });
                    };
                    headingRow(taxi?"TAXIWAYS + APRONS":"RUNWAYS");
                    field("Wetness",&P::wet,1);
                    field("Water (mm)",&P::water,25);
                    field("Snow",&P::snow,1);
                    field("Ice",&P::ice,1);
                    cycle("Treatment",p.treatment,{"Untreated","Plowed","Treated"},[taxi,slot](Launch &n,int i){
                        auto &airport=n.weather.ground.airport.rule(slot);
                        (taxi?airport.taxi:airport.runway).treatment=i;
                    });
                };
                profile(false);
                cycle("Taxi + apron",rule.taxiMode,{"Match runway","Ground","Custom"},
                      [slot](Launch &n,int i){n.weather.ground.airport.rule(slot).taxiMode=i;});
                if(rule.taxiMode==2)profile(true);
            }
        }else if(weatherPage==11 || weatherPage==12){
            #include "weather_temperature.inl"
        }else if(weatherPage>=7){
            #include "weather_dynamic.inl"
        }else{
            auto &r=a.regions[regionSlot];
            actionRow("Region "+to_string(regionSlot+1)+" of 4",[]{weatherBrush={};regionSlot=(regionSlot+1)%4;});
            placeRegion("Draw fog area",WeatherBrush::Fog);
            cycle("Location",r.mode,{"Off","Departure","Fixed","Basin"},[](Launch &n,int i){
                auto &slot=n.weather.regions[regionSlot];
                slot.mode=i;
                if(i==3){slot.radiusKm=min(slot.radiusKm,90.f);slot.fadeKm=min(slot.fadeKm,slot.radiusKm);}
            });
            using R=SkyWeather::Region;
            auto zone=[&](string name,float R::*member,float low,float high,Measure unit={}){
                numeric(name,r.*member,low,high,[member](Launch &n,float f){n.weather.regions[regionSlot].*member=f;},unit);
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
            zone("Radius",&R::radiusKm,max(2.f,r.fadeKm),r.mode==3?90:500,distance);
            zone("Fade",&R::fadeKm,.1f,r.radiusKm,distance);
            zone("Sight",&R::visibility,.1f,250,distance);
            zone("Ceiling",&R::ceiling,0,10000,length);
            zone("Depth",&R::depth,max(10.f,r.transition),4000,length);
            zone("Edge",&R::transition,2,min(2000.f,r.depth),length);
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
