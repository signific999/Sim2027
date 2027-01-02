if(mode=="--actor-test"){
    auto check=[](bool ok,const char *why){if(!ok)throw runtime_error(why);};
    pilot::Actor actor;
    actor.load("actors/Actor1.XML");
    input::actorDefaults=actor.mapped;
    auto profile=input::defaults();
    auto context=input::contextFor("F14B");
    auto active=input::routed(context,profile);
    check(active[input::SeatNext][0].empty() && active[input::StoreRelease][0]=="k191" &&
          active[input::SeatPrevious][0]=="mod1:k191","Slash precedence");
    profile[input::StoreRelease]={"xr5"};
    active=input::routed(context,profile);
    check(active[input::SeatNext][0]=="k191","Slash should cycle with independent release");
    {
        using namespace input;
        pilot::Actor second;
        second.load("actors/Actor2.XML");
        check(second.mapped[NormalHatUp-SeatNext][0].empty() &&
              second.mapped[OrbitHatUp-SeatNext][0]=="anyhatp0","Actor 2 POV contexts");
        check(profile[ActorWalkForward][0]=="k38" && profile[ActorWalkForward][1].empty() &&
              profile[ActorLookUp][0]=="k36" && profile[ActorLookUp][1].empty(),"Shift motion aliases");
        pilot::Actor::Keys keys{};
        keys[VK_UP]=true;
        check(!actor.evaluate(keys,"Normal",.02,false,0,0,true).has("ActorWalkForward"),"No XML fallback");
        bindings=profile;
        sticks.emplace_back();
        auto &stick=sticks.back();
        stick.live=true;
        stick.prefix="joy{test}/";
        stick.hats={DIJOFS_POV(0)};
        stick.state.rgdwPOV[0]=4500;
        stick.state.rgbButtons[0]=128;
        auto button=stick.prefix+to_string(DIJOFS_BUTTON(0));
        for(int a:{ActorWalkForward,ViewExternalAngleUp,ViewFollow,ViewZoomIn,ViewExternalCloser})
            bindings[a]={button};
        auto frame=[&](string_view mode){
            mapActions(true,nullptr,mode);
            pilot::Actions out;
            actor.mappedActions(out,value);
            return out;
        };
        auto first=frame("Normal");
        check(first.has("ActorWalkForward") && first.has("ViewFollow") && first.has("ViewZoomIn") &&
              !first.has("ViewExternalAngleUp") && abs(first.hatX-.70710678)<1e-6 &&
              abs(first.hatY-.70710678)<1e-6,"Normal diagonal and button");
        auto next=frame("Normal");
        check(next.has("ActorWalkForward") && !next.has("ViewFollow"),"Hold and edge");
        for(auto mode:{"External","Follow"}){
            auto orbit=frame(mode);
            check(!orbit.has("ActorWalkForward") && orbit.has("ViewExternalAngleUp") &&
                  orbit.has("ViewExternalCloser") && !orbit.has("ViewZoomIn") && orbit.hatX>.7,"Orbit override");
        }
        bindings[NormalHatUp]={};
        bindings[NormalHatRight]={stick.prefix+to_string(DIJOFS_POV(0))+"p1"};
        auto custom=frame("Normal");
        check(custom.hatY==0 && custom.hatX>.7 && frame("Fixed").hatX==0,"Explicit and cleared hat");
        sticks.pop_back();
        value={};
    }
    input::loadProfiles();
    auto user=input::routed(context,input::profiles.resolve(context));
    for(int i=input::SeatNext;i<=input::AddWorldEntry;++i)
        cout<<input::actions[i].name<<" "<<user[i][0]<<endl;
    World world;
    Camera c;
    c.enter(0,world,0);
    c.alt=world.startSurface(c.lon,c.lat,false)+123;
    c.pitch=-.25;
    auto entry=actorEntry::capture(c,world,"UTC");
    check(abs(entry.clearance-123)<1e-6 && abs(entry.pitch*rad-c.pitch)<1e-6,"Location capture");
    // Exercise the actual entry dialog against an isolated working directory.
    namespace fs=std::filesystem;
    auto before=fs::current_path();
    auto scratch=before/"build"/("entry-test-"+to_string(GetCurrentProcessId())+"-"+to_string(GetTickCount64()));
    check(fs::create_directory(scratch),"Entry test folder");
    struct RestorePath{fs::path old;~RestorePath(){fs::current_path(old);}} restore{before};
    fs::current_path(scratch);
    actorEntry::Prompt prompt{entry,{}};
    auto window=CreateDialogParamA(GetModuleHandle(nullptr),MAKEINTRESOURCEA(107),nullptr,
                                   actorEntry::Prompt::dialog,LPARAM(&prompt));
    check(window!=nullptr,"Entry dialog");
    SetDlgItemTextA(window,101,"Test location");
    SendMessage(window,WM_COMMAND,IDOK,0);
    DestroyWindow(window);
    auto result=entries::parse(entries::readText());
    check(result.size()==1 && result.front().name=="Test location" &&
          result.front().id==entry.id && result.front().lon==entry.lon,"Entry round trip");
    bool stale=false;
    try{entries::writeRecords(result,"");}catch(const runtime_error &){stale=true;}
    check(stale,"Expected stale catalogue guard");
    cout<<"Actor shortcuts, location capture, entry save and stale-write protection passed"<<endl;
    return 0;
}
