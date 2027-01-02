// A private profile and virtual devices exercise the complete proposal and migration path.
{
    using namespace input;
    auto check=[](bool ok,const char *message){if(!ok)throw runtime_error(message);};
    struct Fixture {
        vector<Joystick> saved=move(sticks);
        ~Fixture(){sticks=move(saved);}
    } devices;
    sticks.clear();
    auto device=[](string prefix,string product,string name,vector<DWORD> axes){
        Joystick j;
        j.name=name;j.prefix=prefix;j.product=product;j.axes=move(axes);
        sticks.push_back(move(j));
    };
    device("joy{first}/","A011:BA01","Flight stick",{0,4,20,24});
    device("joy{second}/","A011:BA02","USB Throttle",{8});
    device("joy{third}/","A011:BA03","Rudder pedals",{0,4,20});
    ControllerRegistry registry;
    Profiles p;
    auto proposed=registry.plan(0,p);
    auto wants=[](const ControllerPlan &plan,int action){
        return any_of(plan.suggestions.begin(),plan.suggestions.end(),[&](auto &s){return s.action==action && s.selected;});
    };
    check(wants(proposed,PrimaryX) && wants(proposed,PrimaryY) && !wants(proposed,Rudder) &&
          !wants(proposed,PowerLever),"Dedicated hardware precedence");
    check(registry.unseen(0,p),"Missing initial setup");
    registry.apply(0,p,proposed.suggestions);
    check(!registry.unseen(0,p) && registry.automatic.contains(PrimaryX),"Setup not remembered");
    auto fallback=registry;
    auto previous=p;
    previous.global[PowerLever][0]="joy{first}/24reverse";
    fallback.automatic[PowerLever]=previous.global[PowerLever][0];
    auto replacement=fallback.plan(1,previous);
    check(wants(replacement,PowerLever) && !replacement.suggestions.front().conflict.empty(),
          "Dedicated throttle did not offer to replace an earlier automatic slider");
    fallback.apply(1,previous,replacement.suggestions);
    check(previous.global[PowerLever][0]=="joy{second}/8reverse" && previous.global[PowerLever][1].empty(),
          "Automatic levers would compete");
    auto power=registry.plan(1,p);
    check(wants(power,PowerLever),"Dedicated throttle missing");
    registry.apply(1,p,power.suggestions);
    auto code=p.global[PowerLever][0];
    registry.manual(PowerLever);
    ControllerSuggestion other{PowerLever,"joy{first}/24full","test",true};
    check(!registry.canApply(0,p,other),"Manual throttle overwritten");
    bool blocked=false;
    try{registry.apply(0,p,{other});}catch(const runtime_error&){blocked=true;}
    check(blocked && p.global[PowerLever][0]==code,"Rejected proposal mutated profile");
    registry.ignore(2);
    registry.calibrations["joy{second}/8"]={-9800,0,9300,3,false};
    p.layers["Family:test"][PowerLever][1]="mod1:"+code;
    auto file=filesystem::path("build")/("controller-test-"+to_string(GetCurrentProcessId())+"-"+to_string(GetTickCount64())+".txt");
    save(p.global,file,p.layers,registry.serialize());
    Profiles restored;
    auto before=bindings;
    bindings=defaults();
    load(file,&restored.layers);
    restored.global=bindings;
    bindings=before;
    ControllerRegistry copy;
    copy.load(file,restored);
    filesystem::remove(file);
    check(copy.serialize()==registry.serialize() && p.layers==restored.layers &&
          p.global==restored.global && !copy.unseen(2,restored),"Controller profile round trip");
    sticks[1].prefix="joy{new}/";
    check(copy.canReconnect(1),"Port migration missing");
    device("joy{duplicate}/","A011:BA02","USB Throttle",{8});
    check(!copy.canReconnect(1),"Ambiguous controller identity");
    sticks.pop_back();
    copy.reconnect(1,restored);
    check(restored.global[PowerLever][0].starts_with("joy{new}/") &&
          restored.layers.at("Family:test").at(PowerLever)[1].starts_with("mod1:joy{new}/") &&
          copy.calibrations.contains("joy{new}/8") && !copy.canReconnect(1),"Port migration incomplete");
    sticks.clear();
    device("joy{other}/","AAAA:EEEE","USB controller",{4});
    device("joy{wheel}/","06A3:FF04","R440 Force Wheel",{0,4,8});
    for(int n=0;n<6;++n)sticks.back().buttons.push_back(DIJOFS_BUTTON(n));
    ControllerRegistry autoSetup;
    Profiles current;
    current.global[Steering]={"joy{other}/4reverse"};
    current.global[Accelerator]={"joy{pedals}/12full"};
    current.global[CarBrake]={"joy{pedals}/16full"};
    auto original=current.global;
    autoSetup.detect(current);
    auto driving=current.global;
    selectConnectedAxes(driving);
    check(driving[Steering][0]=="joy{wheel}/0full" && driving[Steering][1].empty() &&
          driving[Accelerator]==original[Accelerator] && driving[CarBrake]==original[CarBrake] &&
          current.savedGlobal()==original,"Silent wheel selection or preservation failed");
    auto savedInputs=bindings;
    auto savedValues=value;
    sticks[0].live=sticks[1].live=true;
    sticks[0].state.lY=8000;
    sticks[1].state.lX=5000;
    bindings=driving;
    mapActions(true);
    check(abs(value[SteerRight]-.5)<.001 && value[SteerLeft]==0,"Fallback competed with wheel");
    auto wheel=move(sticks.back());
    sticks.pop_back();
    autoSetup.detect(current);
    check(current.global[Steering]==original[Steering],"Previous steering did not return");
    bindings=current.global;
    mapActions(true);
    check(abs(value[SteerLeft]-.8)<.001 && value[SteerRight]==0,"Reversed steering fallback not used");
    bindings=savedInputs;
    value=savedValues;
    sticks.push_back(move(wheel));
    autoSetup.detect(current);
    check(current.global[Steering][1]=="joy{other}/4reverse","Fallback not recovered on reconnection");
    Context car;
    car.scopes[2]="Family:Corvette";
    current.set(car,2,Steering,original[Steering]);
    check(current.resolve(car)[Steering]==original[Steering],"Vehicle override lost");
    autoSetup.manual(Steering);
    current.set(car,0,Steering,original[Steering]);
    autoSetup.detect(current);
    check(current.global[Steering]==original[Steering],"Manual steering lost");
    current.set(car,0,Steering,{"joy{wheel}/0full","joy{other}/4reverse"});
    auto paired=current.global;
    sticks.pop_back();
    selectConnectedAxes(paired);
    check(paired[Steering][0].empty() && paired[Steering][1]=="joy{other}/4reverse","Manual axis fallback failed");
    cout<<"Silent steering selection, fallback, pedal isolation and overrides passed"<<endl;
    cout<<"Controller priority, protection, profile persistence and port migration passed"<<endl;
}
