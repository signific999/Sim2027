// Included in Mapper. Searching and reverse lookup never write to pending.
string located;
bool filtering=false;
static constexpr const char *categories[]={"All categories","Operator","Weapons","Radar","Flight controls",
    "Engines","Lights","Driving","Spacecraft","Avionics","View and movement","World and time","Actor"};
static int category(int a){
    using namespace input;
    if(a>=SeatNext && a<Count)return 12;
    if(a==PrimaryTrigger || a==SecondaryTrigger || (a>=PrimaryX && a<=Auxiliary2))return 1;
    if(a>=GunSafety && a<=ArmSwitch)return 2;
    if(a>=RadarMode && a<=RadarCourseDown)return 3;
    if(a==Throttle || a==EngineLever || (a>=PropLeftPower && a<=PropPanel))return 5;
    if(a>=AircraftMaster && a<=AircraftRefuel)return 6;
    if((a>=Clutch && a<=SteerRight)||(a>=ShiftUp && a<=CarBrake)||(a>=CarSignalLeft && a<=CarHazards))return 7;
    if((a>=ShipUp && a<=ShipTerrain)||(a>=ShipLights && a<=ShipPreset)||(a>=ShipExterior && a<=ShipEntry))return 8;
    if(a>=FalconLeft && a<=FalconClear)return 9;
    if((a>=HourUp && a<=Region))return 11;
    if(a<Roll || a==Recenter || a==EnterExit || a==Cockpit)return 10;
    return 4;
}
static string physical(const string &binding){
    auto code=input::baseBinding(binding);
    if(code.starts_with("joy") || code.starts_with("xr")){
        for(string_view suffix:{"full","reverse","+","-"})
            if(code.ends_with(suffix)){code.resize(code.size()-suffix.size());break;}
    }
    return code;
}
bool shadowed(int a,const input::Mapping &effective)const{
    int dest=context.route[a];
    if(dest>=0 && dest!=a && (input::centered(a)||a==input::PowerLever))
        return !effective[dest][0].empty()||!effective[dest][1].empty();
    return a==input::GunSafety && any_of(effective[input::ArmSwitch].begin(),effective[input::ArmSwitch].end(),
                                        [](auto &s){return !s.empty();});
}
string effect(int a)const{
    if(vehicle.empty()||!available[a])return context.function(a);
    if(a==input::PrimaryTrigger && context.route[a]==a && available[input::StoreSelect]){
        string text="Selected weapon: guns";
        if(available[input::SelectInfrared])text+=", infrared";
        if(available[input::SelectRadar])text+=", radar";
        return text;
    }
    return context.function(a);
}
static bool matchesInput(const string &binding,const string &target){
    auto code=physical(binding);
    return code==target || (code.starts_with("anyhatp") && target.starts_with("joy") &&
            target.ends_with("/"+to_string(DIJOFS_POV(0))+code.substr(6)));
}
int match(const input::Slots &slots)const{
    for(int i=0;i<int(slots.size());++i)
        if(!slots[i].empty()){
            if(matchesInput(slots[i],located))return i;
        }
    return -1;
}
static string lower(string text){
    for(char &ch:text)ch=char(tolower(static_cast<unsigned char>(ch)));
    return text;
}
void clearFilters(HWND w,string code={}){
    filtering=true;
    located=physical(code);
    choose(w,1119,0);choose(w,1120,0);
    CheckDlgButton(w,1114,BST_UNCHECKED);
    SetDlgItemTextA(w,1117,"");
    filtering=false;
    list(w);
    update(w);
}
void list(HWND w){
    monitorDirty=true;
    auto box=GetDlgItem(w,1100);
    int index=int(SendMessage(box,LB_GETCURSEL,0,0));
    int old=unsigned(index)<rows.size()?rows[index]:-1;
    SendMessage(box,WM_SETREDRAW,FALSE,0);
    SendMessage(box,LB_RESETCONTENT,0,0);
    rows.clear();
    auto effective=pending.resolve(context);
    bool filter=IsDlgButtonChecked(w,1114)==BST_CHECKED;
    int group=sel(w,1119),state=sel(w,1120);
    char query[256]{};
    GetDlgItemTextA(w,1117,query,sizeof(query));
    istringstream words(lower(query));
    vector<string> terms;
    for(string term;words>>term;)terms.push_back(term);
    for(int cat=1;cat<int(size(categories));++cat){
        if(group>0 && group!=cat)continue;
        for(int i=0;i<input::Count;++i){
            if(category(i)!=cat || (filter&&!available[i]))continue;
            const auto &slots=effective[i];
            auto first=find_if(slots.begin(),slots.end(),[](auto &s){return !s.empty();});
            bool bound=first!=slots.end();
            if((state==1&&!bound)||(state==2&&bound))continue;
            int hit=located.empty()?-1:match(slots);
            int local=located.empty()?-1:match(draft[i]);
            if(!located.empty() && hit<0 && local<0)continue;
            string label=i==input::Brake?"Vehicle / Shared brake":input::actions[i].name;
            if(input::centered(i))label+=" (axis)";
            if(!terms.empty()){
                auto haystack=label+" "+categories[cat]+" "+effect(i);
                for(auto &id:slots)if(!id.empty())haystack+=" "+sourceName(id);
                haystack=lower(haystack);
                if(any_of(terms.begin(),terms.end(),[&](auto &term){return haystack.find(term)==string::npos;}))continue;
            }
            if(!located.empty()){
                string kind=!available[i]?"Inactive":hit<0||shadowed(i,effective)?"Overridden":local<0?"Override":"Match";
                label=kind+"  /  "+label;
            }else if(!bound)label+="   (unassigned)";
            rows.push_back(i);
            SendMessageA(box,LB_ADDSTRING,0,(LPARAM)label.c_str());
        }
    }
    auto selected=find(rows.begin(),rows.end(),old);
    if(!located.empty() && (selected==rows.end() || !available[old] || match(effective[old])<0))
        selected=find_if(rows.begin(),rows.end(),[&](int a){
            return available[a] && !shadowed(a,effective) && match(effective[a])>=0;
        });
    if(!rows.empty())SendMessage(box,LB_SETCURSEL,selected==rows.end()?0:selected-rows.begin(),0);
    SendMessage(box,WM_SETREDRAW,TRUE,0);
    InvalidateRect(box,nullptr,TRUE);
    string summary=to_string(rows.size())+(rows.size()==1?" action":" actions");
    if(!located.empty()){
        auto title=sourceName(located);
        if(located.starts_with("joy") && title=="Device disconnected")title=sourceName(located+"full");
        for(size_t i=0;i<input::sticks.size();++i)
            if(located.starts_with(input::sticks[i].prefix))title+="   /   "+input::groups.at(i+2).name;
        summary=(rows.empty()?"Unassigned":summary)+"   /   "+title;
    }else if(rows.empty())summary="No matches. Try clearing filters.";
    SetDlgItemTextA(w,1121,summary.c_str());
}
void selectMatch(HWND w){
    if(rows.empty() || located.empty())return;
    auto i=match(draft[action(w)]);
    if(i>=0)choose(w,1101,i);
}
struct Locator {
    map<string,double> start;
    string code;
    // Sample signed hardware counts before dead zones. A newly acquired
    // controller needs its own baseline, including any maintained buttons.
    string movement(){
        string best;
        double largest=.06;
        auto observe=[&](const string &id,double value,bool axis){
            auto [it,first]=start.try_emplace(id,value);
            if(first)return;
            double amount=axis?abs(value-it->second):value-it->second;
            if(!axis && !value)it->second=0;
            if(amount>largest){largest=amount;best=id;}
        };
        for(auto &stick:input::sticks){
            if(!stick.live){
                erase_if(start,[&](const auto &item){return item.first.starts_with(stick.prefix);});
                continue;
            }
            auto bytes=reinterpret_cast<const unsigned char*>(&stick.state);
            // Some wheels initially report zero for every axis. The first
            // packet takes both unplugged pedals straight to the same stop.
            // Rebase those synchronized jumps, retaining smaller steering motion.
            auto axisValue=[&](DWORD off){
                LONG raw;
                memcpy(&raw,bytes+off,sizeof(raw));
                return raw/10000.;
            };
            auto jumped=[&](DWORD off){
                auto it=start.find(stick.prefix+to_string(off)+"full");
                return it!=start.end() && it->second==0 && abs(axisValue(off))==1;
            };
            vector<DWORD> stops;
            for(auto off:stick.axes)if(jumped(off))stops.push_back(off);
            for(auto off:stick.axes){
                auto id=stick.prefix+to_string(off)+"full";
                double value=axisValue(off);
                if(stops.size()>=2 && jumped(off) && any_of(stops.begin(),stops.end(),
                   [&](DWORD other){return other!=off && axisValue(other)==value;}))start[id]=value;
                observe(id,value,true);
            }
            for(auto off:stick.buttons)
                observe(stick.prefix+to_string(off),bool(bytes[off]&128),false);
            for(auto off:stick.hats)for(int d=0;d<4;++d){
                auto id=stick.prefix+to_string(off)+"p"+to_string(d);
                observe(id,input::read(id,true),false);
            }
        }
        for(auto &g:input::groups)for(auto &source:g.controls)
            if(source.code.starts_with("xr"))observe(source.code,input::read(source.code,true),
                source.code.ends_with("+") || source.code.ends_with("-"));
        return best;
    }
    static LRESULT CALLBACK keys(HWND b,UINT msg,WPARAM wp,LPARAM lp,UINT_PTR,DWORD_PTR){
        if(msg==WM_GETDLGCODE)return DLGC_WANTALLKEYS;
        if((msg==WM_KEYUP||msg==WM_SYSKEYUP) && (wp==VK_SHIFT||wp==VK_CONTROL||wp==VK_MENU)){
            SendMessage(GetParent(b),msg,wp,lp);
            return 0;
        }
        if(msg==WM_KEYDOWN || msg==WM_SYSKEYDOWN){
            if(!(lp&(1<<30)))SendMessage(GetParent(b),msg,wp,lp);
            return 0;
        }
        return DefSubclassProc(b,msg,wp,lp);
    }
    static INT_PTR CALLBACK proc(HWND w,UINT msg,WPARAM wp,LPARAM lp){
        auto p=(Locator*)GetWindowLongPtr(w,DWLP_USER);
        if(msg==WM_INITDIALOG){
            p=(Locator*)lp;
            SetWindowLongPtr(w,DWLP_USER,lp);
            SetWindowSubclass(GetDlgItem(w,IDCANCEL),keys,1,0);
            input::activate(w,true);
            SetTimer(w,1,20,nullptr);
            return TRUE;
        }
        if(!p)return FALSE;
        if(msg==WM_COMMAND && LOWORD(wp)==IDCANCEL){EndDialog(w,0);return TRUE;}
        if(msg==WM_KEYUP || msg==WM_SYSKEYUP){
            if(wp!=VK_SHIFT && wp!=VK_CONTROL && wp!=VK_MENU)return FALSE;
            p->code="k"+to_string(wp);
        }else if(msg==WM_KEYDOWN || msg==WM_SYSKEYDOWN){
            if(wp==VK_ESCAPE){EndDialog(w,0);return TRUE;}
            if(wp==VK_SHIFT || wp==VK_CONTROL || wp==VK_MENU)return TRUE;
            p->code="k"+to_string(wp);
        }else if(msg==WM_LBUTTONDOWN)p->code="k1";
        else if(msg==WM_RBUTTONDOWN)p->code="k2";
        else if(msg==WM_MBUTTONDOWN)p->code="k4";
        else if(msg==WM_XBUTTONDOWN)p->code=HIWORD(wp)==XBUTTON1?"k5":"k6";
        else if(msg==WM_MOUSEWHEEL)p->code=GET_WHEEL_DELTA_WPARAM(wp)>0?"wheel+":"wheel-";
        else if(msg==WM_TIMER && GetForegroundWindow()==w){
            input::pollDevices(true);
            p->code=p->movement();
        }else return FALSE;
        if(!p->code.empty())EndDialog(w,1);
        return TRUE;
    }
};
void locate(HWND w){
    stop(w);
    Locator capture;
    auto result=DialogBoxParamA(GetModuleHandle(nullptr),MAKEINTRESOURCEA(106),w,Locator::proc,(LPARAM)&capture);
    input::activate(w,true);
    if(result<0)throw runtime_error("Cannot open input locator");
    if(!capture.code.empty())clearFilters(w,capture.code);
}
