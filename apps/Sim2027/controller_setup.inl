// Included in namespace launcher. The dialog works on a snapshot until Apply.
#pragma comment(lib,"Comdlg32.lib")
struct ControllerSetup {
    int device;
    input::ControllerRegistry registry;
    input::Profiles profiles;
    input::ControllerPlan plan;
    input::Calibrations calibration;
    vector<int> targets;
    set<int> guided;
    vector<string> readings;
    HWND list=nullptr;
    bool rebuilding=false,reconnected=false;
    map<int,string> replacements;
    // Offer a deliberate swap for a driving axis, preserving all other rows.
    // Only the dialog's copy can release the old slot, after confirmation.
    void offerSwap(input::ControllerSuggestion &s){
        using namespace input;
        if(plan.role!="RacingWheel" || registry.canApply(device,profiles,s) ||
           !(s.action==Steering || s.action==Accelerator || s.action==CarBrake || s.action==Clutch))return;
        const auto &row=profiles.global[s.action];
        string old;
        for(auto &id:row)if(baseBinding(id).starts_with("joy")){
            if(!old.empty() || !id.starts_with("joy") || (!id.ends_with("full") && !id.ends_with("reverse")))return;
            old=id;
        }
        if(old.empty())return;
        string label=sourceName(old);
        for(int i=0;i<int(sticks.size());++i)if(old.starts_with(sticks[i].prefix))
            label=groups.at(i+2).name+" / "+label;
        replacements[s.action]=old;
        s.selected=false;
        s.conflict="Check to replace "+label+" for this global action. Other bindings stay unchanged.";
    }
    bool allowed(const input::ControllerSuggestion &s)const{
        return replacements.contains(s.action) || registry.canApply(device,profiles,s);
    }
    void releaseSelected(input::Profiles &target)const{
        for(auto &s:plan.suggestions)if(s.selected && replacements.contains(s.action)){
            auto &row=target.global.at(s.action);
            auto it=find(row.begin(),row.end(),replacements.at(s.action));
            if(it==row.end())throw runtime_error("Previous assignment changed. Reopen setup.");
            it->clear();
        }
    }
    void applyState(HWND w){
        int n=int(count_if(plan.suggestions.begin(),plan.suggestions.end(),[](auto &s){return s.selected;}));
        EnableWindow(GetDlgItem(w,IDOK),n>0 || reconnected);
        SetDlgItemTextA(w,IDOK,(!n && reconnected?"Transfer":"Apply ("+to_string(n)+")").c_str());
    }

    explicit ControllerSetup(int index,const input::ControllerRegistry &r,const input::Profiles &p)
        :device(index),registry(r),profiles(p){}

    const input::Joystick &stick()const{return input::sticks.at(device);}
    static bool axisTarget(int a){
        for(auto &entry:input::catalog::axisActions)if(entry.second==a)return true;
        return false;
    }
    // Shared pedals may serve different vehicle types. A shared throttle may
    // also provide a fallback alongside independent left and right levers.
    static bool competes(const input::ControllerSuggestion &a,const input::ControllerSuggestion &b){
        using namespace input;
        if(!axisTarget(a.action) || !axisTarget(b.action) ||
           !ControllerRegistry::sameSource(a.code,b.code))return false;
        auto toe=[](int x){return x==LeftToe || x==RightToe;};
        auto pedal=[](int x){return x==Accelerator || x==CarBrake || x==Clutch;};
        auto engine=[](int x){return x==PropLeftPower || x==PropRightPower;};
        if((toe(a.action) && pedal(b.action)) || (toe(b.action) && pedal(a.action)))return false;
        if((a.action==PowerLever && engine(b.action)) || (b.action==PowerLever && engine(a.action)))return false;
        return true;
    }
    bool selectable(int index)const{
        auto &s=plan.suggestions.at(index);
        for(int i=0;i<int(plan.suggestions.size());++i){
            auto &other=plan.suggestions[i];
            if(i!=index && other.selected && competes(s,other))return false;
        }
        return true;
    }
    void setCell(int row,int column,const string &text){
        LVITEMA item{};
        item.iSubItem=column;
        item.pszText=const_cast<char*>(text.c_str());
        SendMessageA(list,LVM_SETITEMTEXTA,row,(LPARAM)&item);
    }
    void explain(HWND w){
        int index=ListView_GetNextItem(list,-1,LVNI_SELECTED);
        if(unsigned(index)>=plan.suggestions.size()){
            SetDlgItemTextA(w,1503,"No suitable suggestions. Use Guide me to assign an axis or configure the device manually in Controls.");
            return;
        }
        auto &s=plan.suggestions[index];
        string line=s.reason;
        if(!s.conflict.empty())line+="\r\n"+s.conflict;
        SetDlgItemTextA(w,1503,line.c_str());
        auto target=find(targets.begin(),targets.end(),s.action);
        if(target!=targets.end())choose(w,1504,int(target-targets.begin()));
    }
    void rows(HWND w,int selected){
        rebuilding=true;
        SendMessage(list,WM_SETREDRAW,FALSE,0);
        ListView_DeleteAllItems(list);
        readings.assign(plan.suggestions.size(),"");
        for(int i=0;i<int(plan.suggestions.size());++i){
            auto &s=plan.suggestions[i];
            auto label=sourceName(s.code);
            LVITEMA item{};
            item.mask=LVIF_TEXT;
            item.iItem=i;
            item.pszText=label.data();
            SendMessageA(list,LVM_INSERTITEMA,0,(LPARAM)&item);
            setCell(i,1,input::actions[s.action].name);
            if(!allowed(s))s.selected=false;
            setCell(i,3,replacements.contains(s.action)?"Replace...":!allowed(s)?"Protected":!s.conflict.empty()?"Review":"Ready");
            ListView_SetCheckState(list,i,s.selected);
        }
        if(unsigned(selected)<plan.suggestions.size()){
            ListView_SetItemState(list,selected,LVIS_SELECTED|LVIS_FOCUSED,LVIS_SELECTED|LVIS_FOCUSED);
            ListView_EnsureVisible(list,selected,FALSE);
        }
        SendMessage(list,WM_SETREDRAW,TRUE,0);
        InvalidateRect(list,nullptr,FALSE);
        rebuilding=false;
        applyState(w);
        explain(w);
    }
    void init(HWND w){
        list=GetDlgItem(w,1502);
        ListView_SetExtendedListViewStyle(list,LVS_EX_CHECKBOXES|LVS_EX_FULLROWSELECT|LVS_EX_DOUBLEBUFFER|LVS_EX_LABELTIP);
        RECT client{};
        GetClientRect(list,&client);
        int width=client.right-GetSystemMetrics(SM_CXVSCROLL)-4;
        int n=0;
        for(auto [label,percent]:{pair{"Input",33},pair{"Action",37},pair{"Live",12},pair{"Status",18}}){
            LVCOLUMNA c{};
            c.mask=LVCF_WIDTH|LVCF_TEXT;
            c.cx=width*percent/100;
            c.pszText=const_cast<char*>(label);
            SendMessageA(list,LVM_INSERTCOLUMNA,n++,(LPARAM)&c);
        }
        SetDlgItemTextA(w,1500,(stick().name+"    /    "+stick().product).c_str());
        if(registry.canReconnect(device)){
            string prompt="A disconnected controller matches "+stick().name+
                ". Is this the same device on a different port?\n\nChoose Yes to transfer its assignments when you click Apply.";
            if(MessageBoxA(w,prompt.c_str(),"Reconnect controller",MB_YESNO|MB_ICONQUESTION|MB_DEFBUTTON2)==IDYES)
                {registry.reconnect(device,profiles);reconnected=true;}
        }
        calibration=registry.calibrations;
        plan=registry.plan(device,profiles);
        for(auto &s:plan.suggestions)offerSwap(s);
        auto info=plan.role+"    /    Confidence  "+plan.confidence+"    /    "+
                  to_string(stick().axes.size())+" axes, "+to_string(stick().buttons.size())+" buttons, "+
                  to_string(stick().hats.size())+" POV hats";
        SetDlgItemTextA(w,1501,info.c_str());
        for(auto &entry:input::catalog::axisActions){
            append(w,1504,input::actions[entry.second].name);
            targets.push_back(entry.second);
        }
        choose(w,1504,int(find(targets.begin(),targets.end(),input::PrimaryX)-targets.begin()));
        for(int id:{1504,1505})EnableWindow(GetDlgItem(w,id),!stick().axes.empty());
        rows(w,0);
        if(stick().device){
            input::activate(w,true);
            SetTimer(w,1,50,nullptr);
        }
    }
    string reading(const input::ControllerSuggestion &s)const{
        if(!stick().live)return "--";
        auto key=input::baseBinding(s.code);
        if(!key.ends_with("full") && !key.ends_with("reverse"))
            return input::actionReading(s.action,s.code,true)>.5?"On":"Off";
        if(!key.starts_with(stick().prefix))return "--";
        auto offset=strtoul(key.c_str()+stick().prefix.size(),nullptr,10);
        if(offset>sizeof(stick().state)-sizeof(LONG) ||
           find(stick().axes.begin(),stick().axes.end(),offset)==stick().axes.end())return "--";
        LONG raw;
        memcpy(&raw,reinterpret_cast<const unsigned char*>(&stick().state)+offset,sizeof(raw));
        auto x=calibratedReading(calibration,key,s.action,raw);
        return to_string(lround(100*x))+"%";
    }
    void preview(HWND w){
        if(!IsWindowEnabled(w))return;
        input::pollDevices(GetForegroundWindow()==w);
        for(int i=0;i<int(plan.suggestions.size());++i){
            auto next=reading(plan.suggestions[i]);
            if(readings[i]!=next)setCell(i,2,readings[i]=next);
        }
    }
    void guide(HWND w){
        int target=targets.at(sel(w,1504));
        string code;
        auto pending=calibration;
        if(!guideAxis(w,device,target,pending,code))return;
        input::ControllerSuggestion suggestion{};
        suggestion.action=target;
        suggestion.code=code;
        suggestion.reason="Identified by guided setup. Check the live value at both ends of travel.";
        registry.review(device,profiles,suggestion);
        replacements.erase(target);
        offerSwap(suggestion);
        suggestion.selected=allowed(suggestion);
        if(suggestion.selected){
            calibration=move(pending);
            guided.insert(target);
        }
        auto &items=plan.suggestions;
        auto existing=find_if(items.begin(),items.end(),[&](const auto &s){return s.action==target;});
        int index=int(existing-items.begin());
        if(existing!=items.end())*existing=suggestion;
        else items.push_back(suggestion);
        // A guessed axis must not remain checked when the user identifies it for another action.
        for(int i=0;i<int(items.size());++i)
            if(suggestion.selected && i!=index && competes(items[i],suggestion))
                items[i].selected=false;
        rows(w,index);
    }
    bool confirm(HWND w)const{
        for(int i=0;i<int(plan.suggestions.size());++i)if(plan.suggestions[i].selected && !selectable(i))
            throw runtime_error("Select one assignment per axis. Use Guide me to identify another axis.");
        string conflicts;
        for(auto &s:plan.suggestions)if(s.selected && !s.conflict.empty())
            conflicts+=string(input::actions[s.action].name)+"\n"+s.conflict+"\n\n";
        return conflicts.empty() || MessageBoxA(w,(conflicts+"Use the checked assignments?").c_str(),
            "Review controller conflicts",MB_ICONQUESTION|MB_YESNO|MB_DEFBUTTON2)==IDYES;
    }
    void apply(){
        auto next=profiles;
        releaseSelected(next);
        registry.apply(device,next,plan.suggestions);
        profiles=move(next);
        for(auto &s:plan.suggestions)if(s.selected && replacements.contains(s.action))registry.manual(s.action);
        for(auto &s:plan.suggestions)if(s.selected && guided.contains(s.action)){
            registry.manual(s.action);
            auto key=input::calibrationKey(s.code);
            auto entry=calibration.find(key);
            if(entry!=calibration.end())registry.calibrations[entry->first]=entry->second;
        }
    }
    void exportTemplate(HWND w)const{
        if(!confirm(w))return;
        auto copy=profiles;
        auto draft=registry;
        releaseSelected(copy);
        draft.apply(device,copy,plan.suggestions);
        auto base=input::profile().parent_path()/L"controllers";
        filesystem::create_directories(base);
        wchar_t path[MAX_PATH]{};
        OPENFILENAMEW info{sizeof(info)};
        info.hwndOwner=w;
        info.lpstrFilter=L"Controller template (*.xml)\0*.xml\0\0";
        info.lpstrTitle=L"Export global assignments and checked suggestions";
        info.lpstrDefExt=L"xml";
        info.lpstrInitialDir=base.c_str();
        info.lpstrFile=path;
        info.nMaxFile=MAX_PATH;
        info.Flags=OFN_OVERWRITEPROMPT|OFN_PATHMUSTEXIST|OFN_NOCHANGEDIR;
        if(!GetSaveFileNameW(&info)){
            if(CommDlgExtendedError())throw runtime_error("Could not open template save dialog");
            return;
        }
        input::exportControllerTemplate(stick(),copy.global,path);
        SetDlgItemTextA(w,1503,"Template exported. The simulator reads templates from the user controllers folder at startup.");
    }
    static INT_PTR CALLBACK proc(HWND w,UINT msg,WPARAM wp,LPARAM lp)try{
        auto self=(ControllerSetup*)GetWindowLongPtr(w,DWLP_USER);
        if(msg==WM_INITDIALOG){
            SetWindowLongPtr(w,DWLP_USER,lp);
            ((ControllerSetup*)lp)->init(w);
            return TRUE;
        }
        if(!self)return FALSE;
        if(msg==WM_TIMER){self->preview(w);return TRUE;}
        if(msg==WM_NOTIFY && wp==1502 && !self->rebuilding){
            auto &change=*(NMLISTVIEW*)lp;
            if(change.hdr.code==LVN_ITEMCHANGING && (change.uChanged&LVIF_STATE) &&
               (change.uNewState&LVIS_STATEIMAGEMASK)==INDEXTOSTATEIMAGEMASK(2) &&
               (change.uOldState&LVIS_STATEIMAGEMASK)!=INDEXTOSTATEIMAGEMASK(2) &&
               unsigned(change.iItem)<self->plan.suggestions.size()){
                auto &s=self->plan.suggestions[change.iItem];
                if(!self->selectable(change.iItem)){
                    SetDlgItemTextA(w,1503,"This axis already has a checked assignment. Uncheck it before assigning it here.");
                    SetWindowLongPtr(w,DWLP_MSGRESULT,TRUE);
                    return TRUE;
                }
                if(!self->allowed(s)){
                    SetDlgItemTextA(w,1503,("Protected assignment. "+s.conflict+" Edit it in Controls.").c_str());
                    SetWindowLongPtr(w,DWLP_MSGRESULT,TRUE);
                    return TRUE;
                }
            }
            if(change.hdr.code==LVN_ITEMCHANGED && (change.uChanged&LVIF_STATE) &&
               unsigned(change.iItem)<self->plan.suggestions.size()){
                self->plan.suggestions[change.iItem].selected=ListView_GetCheckState(self->list,change.iItem)!=0;
                self->applyState(w);
                self->explain(w);
            }
        }
        if(msg!=WM_COMMAND)return FALSE;
        switch(LOWORD(wp)){
        case 1505:self->guide(w);break;
        case 1506:self->exportTemplate(w);break;
        case 1507:EndDialog(w,1507);break;
        case IDCANCEL:EndDialog(w,IDCANCEL);break;
        case IDOK:
            if(IsWindowEnabled(GetDlgItem(w,IDOK)) && self->confirm(w)){
                self->apply();
                EndDialog(w,IDOK);
            }
            break;
        default:return FALSE;
        }
        return TRUE;
    }catch(const exception &e){
        MessageBoxA(w,e.what(),"Controller setup",MB_ICONERROR);
        if(msg==WM_INITDIALOG)EndDialog(w,IDCANCEL);
        return TRUE;
    }
};

inline void controllerSetupClasses(){
    INITCOMMONCONTROLSEX controls{sizeof(controls),ICC_LISTVIEW_CLASSES|ICC_PROGRESS_CLASS};
    if(!InitCommonControlsEx(&controls))throw runtime_error("Cannot initialize controller setup list");
}
inline bool setupController(HWND parent,int deviceIndex,input::ControllerRegistry &registry,input::Profiles &pending){
    controllerSetupClasses();
    ControllerSetup setup(deviceIndex,registry,pending);
    auto result=DialogBoxParamA(GetModuleHandle(nullptr),MAKEINTRESOURCEA(109),parent,ControllerSetup::proc,(LPARAM)&setup);
    if(result==-1)throw runtime_error("Controller setup dialog is unavailable");
    if(result==1507)registry.ignore(deviceIndex);
    else if(result==IDOK){
        registry=move(setup.registry);
        pending=move(setup.profiles);
    }else return false;
    return true;
}

inline void controllerSetupTest(HWND owner){
    controllerSetupClasses();
    GuidedAxis wizard(0,input::PrimaryX,"joy{fixture}/");
    auto dialog=CreateDialogParamA(GetModuleHandle(nullptr),MAKEINTRESOURCEA(110),owner,
                                    GuidedAxis::proc,(LPARAM)&wizard);
    bool ready=dialog && GetDlgItem(dialog,1404) && GetDlgItem(dialog,1406);
    if(dialog)DestroyWindow(dialog);
    input::activate(owner,true);
    if(!ready)throw runtime_error("Guided calibration dialog controls missing");
    input::ControllerRegistry registry{};
    input::Profiles profiles{};
    profiles.global={};
    ControllerSetup setup(int(input::sticks.size()),registry,profiles);
    input::sticks.emplace_back();
    struct Cleanup{
        HWND dialog=nullptr;
        ~Cleanup(){
            if(dialog)DestroyWindow(dialog);
            input::sticks.pop_back();
            input::groups.pop_back();
        }
    } cleanup;
    auto &test=input::sticks.back();
    test.name="Setup test";
    test.product="FFFF:1234";
    test.prefix="joy{setup-test}/";
    test.axes={DIJOFS_X};
    test.live=true;
    test.state.lX=-10000;
    string code=test.prefix+"0reverse";
    input::groups.push_back({test.name,{{code,"X reverse"}}});
    cleanup.dialog=CreateDialogParamA(GetModuleHandle(nullptr),MAKEINTRESOURCEA(109),owner,
                                      ControllerSetup::proc,(LPARAM)&setup);
    if(!cleanup.dialog || !setup.list)throw runtime_error("Controller setup dialog missing");
    input::ControllerSuggestion row{};
    row.action=input::PrimaryX;
    row.code=code;
    row.reason="Fixture";
    row.selected=true;
    setup.plan.suggestions={row};
    setup.rows(cleanup.dialog,0);
    if(!ListView_GetCheckState(setup.list,0) || setup.reading(row)!="100%")
        throw runtime_error("Setup checkbox or reverse preview failed");
    ListView_SetCheckState(setup.list,0,FALSE);
    if(setup.plan.suggestions[0].selected)throw runtime_error("Unchecked setup assignment retained");
    ListView_SetCheckState(setup.list,0,TRUE);
    if(!setup.plan.suggestions[0].selected)throw runtime_error("Checked setup assignment lost");
    string key(input::calibrationKey(code));
    setup.calibration[key]={-9000,0,9000,5,true};
    setup.guided.insert(row.action);
    auto duplicate=row;
    duplicate.action=input::PrimaryY;
    setup.plan.suggestions.push_back(duplicate);
    if(setup.selectable(1))throw runtime_error("Duplicate axis proposal accepted");
    setup.plan.suggestions.pop_back();
    setup.apply();
    auto &assigned=setup.profiles.global[row.action];
    if(find(assigned.begin(),assigned.end(),code)==assigned.end() ||
       !setup.registry.calibrations.contains(key) || !setup.registry.edited.contains(row.action) || profiles.global[row.action]!=input::Slots{} ||
       registry.calibrations.contains(key))
        throw runtime_error("Controller preview failed to isolate assignments and calibration");
    setup.plan.role="RacingWheel";
    setup.profiles.global[input::Steering]={"joy{stick}/0full"};
    setup.profiles.global[input::Roll]={"joy{stick}/0full"};
    setup.plan.suggestions={{input::Steering,code,"Wheel"}};
    setup.offerSwap(setup.plan.suggestions.front());
    setup.rows(cleanup.dialog,0);
    if(!setup.replacements.contains(input::Steering) || IsWindowEnabled(GetDlgItem(cleanup.dialog,IDOK)))
        throw runtime_error("Empty wheel setup should not apply");
    ListView_SetCheckState(setup.list,0,TRUE);
    setup.apply();
    if(setup.profiles.global[input::Steering][0]!=code || !setup.registry.edited.contains(input::Steering) ||
       setup.profiles.global[input::Roll][0]!="joy{stick}/0full")
        throw runtime_error("Explicit steering replacement affected other functions");
}
