// Included by Mapper. The monitor reads DirectInput snapshots and the current draft only.
HWND monitor=nullptr,monitorFocus=nullptr;
bool monitorDirty=true,monitorLive=false;
string monitorPrefix,monitorText,monitorHeading,monitorHistory;
enum class Kind { Axis, Hat, Button };
struct Tile {
    Kind kind;
    DWORD offset;
    string code,label,details;
    RECT rect{};
    int direction=0,raw=0,anchor=0,low=0,high=0,jitter=0;
    bool active=false;
    ULONGLONG last=0,window=0;
};
vector<Tile> tiles;
vector<int> recent;
int latest=-1;

void monitorSelect(){
    tiles.clear();
    recent.clear();
    latest=-1;
    monitorLive=false;
    monitorPrefix.clear();
    monitorDirty=true;
    monitorText.clear();
    int i=sel(monitor,1200);
    if(unsigned(i)>=input::sticks.size())return;
    auto &j=input::sticks[i];
    monitorPrefix=j.prefix;
    auto title="Device monitor   /   "+input::controllerSummary(j)+"   /   "+input::controllerPlan(j).role;
    SetWindowTextA(monitor,title.c_str());
    for(auto off:j.axes){
        auto key=j.prefix+to_string(off);
        auto name=sourceName(key+"+");
        if(name.ends_with(" +"))name.resize(name.size()-2);
        tiles.push_back({Kind::Axis,off,key,name});
    }
    for(auto off:j.hats){
        int d=0;
        for(auto dir:{"Up","Right","Down","Left"}){
            auto code=j.prefix+to_string(off)+"p"+to_string(d);
            tiles.push_back({Kind::Hat,off,code,"POV "+to_string(1+(off-DIJOFS_POV(0))/4)+" "+dir});
            tiles.back().direction=d++;
        }
    }
    for(auto off:j.buttons)
        tiles.push_back({Kind::Button,off,j.prefix+to_string(off),to_string(1+off-DIJOFS_BUTTON(0))});
}
void monitorDevices(){
    clear(monitor,1200);
    int selected=0;
    for(int i=0;i<int(input::sticks.size());++i){
        append(monitor,1200,input::groups.at(i+2).name);
        if(input::sticks[i].prefix==monitorPrefix)selected=i;
    }
    if(input::sticks.empty()){
        append(monitor,1200,"No controllers connected");
        SetWindowTextA(monitor,"Device monitor");
    }
    choose(monitor,1200,selected);
    monitorSelect();
    monitorSample();
}
void monitorBindings(){
    auto effective=pending.resolve(context);
    for(auto &t:tiles){
        t.details.clear();
        for(int a=0;a<input::Count;++a){
            int top=3;
            while(top && !pending.overridden(context,top,a))--top;
            int local=level;
            while(local && !pending.overridden(context,local,a))--local;
            auto add=[&](const input::Slots &row,int scope,bool replaced){
                for(auto &binding:row){
                    if(binding.empty() || !matchesInput(binding,t.code))continue;
                    string line=scopeNames[scope];
                    line+="  /  ";
                    if(int mask=bindingMask(binding))line+=string(modifiers[mask])+" + ";
                    line+=input::actions[a].name;
                    auto key=input::baseBinding(binding);
                    if(t.kind==Kind::Axis)line+=" ("+key.substr(t.code.size())+")";
                    if(!available[a])line+="  [unavailable]";
                    else if(replaced || shadowed(a,effective))line+="  [overridden]";
                    else if(!vehicle.empty()){
                        auto function=effect(a);
                        if(!function.empty() && function!=input::actions[a].name)line+="  /  "+function;
                    }
                    if(!t.details.empty())t.details+="\r\n";
                    t.details+=line;
                }
            };
            add(effective[a],top,false);
            if(top>level && draft[a]!=effective[a])add(draft[a],local,true);
        }
    }
    monitorDirty=false;
}
void rememberInput(int i){
    latest=i;
    if(recent.empty() || recent.front()!=i){
        recent.insert(recent.begin(),i);
        if(recent.size()>6)recent.pop_back();
    }
}
string tileName(int index)const{
    auto &t=tiles[index];
    return t.kind==Kind::Button?"Button "+t.label:t.label;
}
void monitorSample(){
    if(monitorDirty)monitorBindings();
    int device=sel(monitor,1200);
    bool live=unsigned(device)<input::sticks.size() && input::sticks[device].live;
    auto now=GetTickCount64();
    int hit=-1;
    for(int i=0;i<int(tiles.size());++i){
        auto &t=tiles[i];
        if(!live){t.active=false;continue;}
        auto &state=input::sticks[device].state;
        auto data=reinterpret_cast<const unsigned char*>(&state)+t.offset;
        if(t.kind==Kind::Axis){
            LONG raw;
            memcpy(&raw,data,sizeof(raw));
            t.raw=clamp(int(raw),-10000,10000);
            if(!monitorLive){
                t.anchor=t.low=t.high=t.raw;
                t.window=now;
                t.jitter=0;
            }
            t.low=min(t.raw,t.low);
            t.high=max(t.raw,t.high);
            if(now-t.window>=500){
                t.jitter=t.high-t.low;
                t.low=t.high=t.raw;
                t.window=now;
            }
            // Resting throttles and pedals need not sit at the midpoint.
            if(abs(t.raw-t.anchor)>=350){
                t.anchor=t.raw;
                t.last=now;
                hit=i;
            }
            t.active=t.last && now-t.last<180;
        }else{
            bool down=(*data&128)!=0;
            if(t.kind==Kind::Hat){
                DWORD angle;
                memcpy(&angle,data,sizeof(angle));
                int delta=abs(int(LOWORD(angle))-9000*t.direction);
                down=angle<36000 && min(delta,36000-delta)<6750;
            }
            if(down && !t.active)hit=i;
            t.active=down;
            if(down)t.last=now;
        }
    }
    monitorLive=live;
    if(hit>=0)rememberInput(hit);
    string heading=live?"Move an axis, press a button or click a tile": "Input paused or controller unavailable";
    string details="No assignments to display.";
    if(latest>=0){
        auto &t=tiles[latest];
        if(live)heading=tileName(latest)+(t.kind==Kind::Axis?"":t.active?"   /   Pressed":"   /   Released");
        details=t.details.empty()?"Unassigned in the selected scope and vehicle.":t.details;
    }
    if(!vehicle.empty())heading+="     /     "+vehicle;
    if(heading!=monitorHeading)SetDlgItemTextA(monitor,1204,(monitorHeading=heading).c_str());
    if(details!=monitorText)SetDlgItemTextA(monitor,1205,(monitorText=details).c_str());
    EnableWindow(GetDlgItem(monitor,1202),latest>=0);
    string history="Recent";
    for(auto i:recent)history+="     "+tileName(i);
    if(history!=monitorHistory)SetDlgItemTextA(monitor,1206,(monitorHistory=history).c_str());
    InvalidateRect(GetDlgItem(monitor,1203),nullptr,FALSE);
}
void monitorDraw(const DRAWITEMSTRUCT &draw){
    int width=draw.rcItem.right,height=draw.rcItem.bottom;
    if(width<=0 || height<=0)return;
    auto dc=CreateCompatibleDC(draw.hDC);
    auto bitmap=CreateCompatibleBitmap(draw.hDC,width,height);
    auto prev=SelectObject(dc,bitmap);
    SelectObject(dc,(HFONT)SendMessage(monitor,WM_GETFONT,0,0));
    SetBkMode(dc,TRANSPARENT);
    auto fill=[&](RECT r,COLORREF color){
        SetDCBrushColor(dc,color);
        FillRect(dc,&r,(HBRUSH)GetStockObject(DC_BRUSH));
    };
    constexpr COLORREF ink=RGB(26,44,63),gray=RGB(229,234,240),blue=RGB(189,220,255),
                       green=RGB(93,222,171),amber=RGB(255,194,86);
    auto label=[&](RECT r,const string &s,UINT align=DT_CENTER){
        SetTextColor(dc,ink);
        DrawTextA(dc,s.c_str(),-1,&r,align|DT_VCENTER|DT_SINGLELINE|DT_NOPREFIX|DT_END_ELLIPSIS);
    };
    fill(draw.rcItem,RGB(255,255,255));
    TEXTMETRICA tm{};
    GetTextMetricsA(dc,&tm);
    int unit=tm.tmHeight+7;
    int col=0;
    for(auto [name,color]:{pair{"Unassigned",gray},pair{"Mapped",blue},pair{"Active / mapped",green},pair{"Active / free",amber}}){
        RECT r{col*width/4+1,0,(col+1)*width/4-1,unit};
        fill(r,color);label(r,name);++col;
    }
    bool only=IsDlgButtonChecked(monitor,1201)==BST_CHECKED;
    int count[3]{};
    for(auto &t:tiles){
        t.rect={};
        if(!only || !t.details.empty())++count[int(t.kind)];
    }
    int columns[]={2,8,16};
    int rowsNeeded=0;
    for(int i=0;i<3;++i)if(count[i])rowsNeeded+=1+(count[i]+columns[i]-1)/columns[i];
    if(!rowsNeeded)label(draw.rcItem,only?"No mapped controls on this device":"Connect a controller to inspect its inputs");
    int row=min(unit+7,(height-unit)/max(1,rowsNeeded));
    int y=unit;
    auto now=GetTickCount64();
    for(int group=0;group<3;++group){
        if(!count[group])continue;
        label({6,y,width,y+row},group==0?"AXES     raw / position / calibrated or default response / 0.5 s spread":
              group==1?"POV HATS":"BUTTONS",DT_LEFT);
        y+=row;
        int n=0,cols=columns[group];
        for(int i=0;i<int(tiles.size());++i){
            auto &t=tiles[i];
            bool bound=!t.details.empty();
            if(int(t.kind)!=group || (only&&!bound))continue;
            int top=y+row*(n/cols),left=width*(n%cols)/cols,right=width*(n%cols+1)/cols;
            RECT r{left+1,top+1,right-1,top+row-1};
            ++n;
            t.rect=r;
            auto base=bound?blue:gray,bright=bound?green:amber;
            double f=t.active?1.:t.last?max(0.,1.-double(now-t.last)/2000.):0.;
            auto mix=[&](int a,int b){return int(a+(b-a)*f);};
            fill(r,RGB(mix(GetRValue(base),GetRValue(bright)),mix(GetGValue(base),GetGValue(bright)),mix(GetBValue(base),GetBValue(bright))));
            if(i==latest)FrameRect(dc,&r,(HBRUSH)GetStockObject(BLACK_BRUSH));
            if(group==0){
                double x=t.raw/10000.;
                int end=r.right-tm.tmAveCharWidth*31;
                label({left+5,top,end,top+row-5},t.label,DT_LEFT);
                char text[100];
                double response=registry.calibrations.contains(t.code)?
                    input::calibratedAxis(registry.calibrations,t.code,t.raw):input::axis(x)-input::axis(-x);
                sprintf_s(text,"%+d   %+.1f%%   %+.1f%%   %.2f%%",t.raw,x*100,response*100,t.jitter*.01);
                label({left+4,top,right-6,top+row-5},monitorLive?text:"--",DT_RIGHT);
                if(monitorLive){
                    int p=left+5+int((right-left-10)*(.5+.5*x));
                    fill({left+4,r.bottom-5,right-4,r.bottom-2},RGB(150,165,180));
                    fill({p-2,r.bottom-7,p+2,r.bottom-1},ink);
                }
            }else label(r,t.label);
        }
        y+=row*((n+cols-1)/cols);
    }
    BitBlt(draw.hDC,0,0,width,height,dc,0,0,SRCCOPY);
    SelectObject(dc,prev);DeleteObject(bitmap);DeleteDC(dc);
}
void monitorLayout(){
    RECT client{},scale{0,0,488,398};
    GetClientRect(monitor,&client);
    MapDialogRect(monitor,&scale);
    int dx=client.right-scale.right,dy=client.bottom-scale.bottom;
    auto position=[&](int id,LONG x,LONG y,LONG w,LONG h,int shift,int stretch,int bottom,int tall){
        RECT r{x,y,x+w,y+h};
        MapDialogRect(monitor,&r);
        MoveWindow(GetDlgItem(monitor,id),r.left+shift*dx,r.top+bottom*dy,
                   r.right-r.left+stretch*dx,r.bottom-r.top+tall*dy,TRUE);
    };
    position(1200,10,10,270,140,0,1,0,0);
    position(1201,290,10,80,16,1,0,0,0);
    position(1202,380,9,98,18,1,0,0,0);
    position(1203,10,34,468,252,0,1,0,1);
    position(1204,10,292,468,14,0,1,1,0);
    position(1205,10,308,468,54,0,1,1,0);
    position(1206,10,368,468,20,0,1,1,0);
}
static INT_PTR CALLBACK monitorProc(HWND w,UINT msg,WPARAM wp,LPARAM lp){
    auto self=(Mapper*)GetWindowLongPtr(w,DWLP_USER);
    if(msg==WM_INITDIALOG){
        self=(Mapper*)lp;
        SetWindowLongPtr(w,DWLP_USER,lp);
        self->monitor=w;
        self->monitorDevices();
        return TRUE;
    }
    if(!self)return FALSE;
    auto parent=GetWindow(w,GW_OWNER);
    if(msg==WM_GETMINMAXINFO){
        RECT r{0,0,488,398};
        MapDialogRect(w,&r);
        AdjustWindowRectEx(&r,GetWindowLong(w,GWL_STYLE),FALSE,GetWindowLong(w,GWL_EXSTYLE));
        ((MINMAXINFO*)lp)->ptMinTrackSize={r.right-r.left,r.bottom-r.top};
        return TRUE;
    }
    if(msg==WM_SIZE && wp!=SIZE_MINIMIZED){self->monitorLayout();return TRUE;}
    if(msg==WM_DRAWITEM && wp==1203){self->monitorDraw(*(DRAWITEMSTRUCT*)lp);return TRUE;}
    if(msg==WM_ACTIVATE && LOWORD(wp)!=WA_INACTIVE && self->ticks){
        self->stop(parent);
        self->update(parent);
    }
    if(msg==WM_DESTROY){
        self->monitor=nullptr;
        self->monitorFocus=nullptr;
        self->monitorHeading.clear();
        self->monitorHistory.clear();
        if(IsWindow(parent) && IsWindowVisible(parent)){
            input::activate(parent,true);
            SetTimer(parent,2,50,nullptr);
        }
        return FALSE;
    }
    if(msg==WM_CLOSE || (msg==WM_COMMAND && LOWORD(wp)==IDCANCEL)){
        DestroyWindow(w);
        return TRUE;
    }
    if(msg!=WM_COMMAND)return FALSE;
    int id=LOWORD(wp);
    if(id==1200 && HIWORD(wp)==CBN_SELCHANGE)self->monitorSelect();
    else if(id==1203 && HIWORD(wp)==STN_CLICKED){
        POINT p;
        GetCursorPos(&p);
        ScreenToClient(GetDlgItem(w,1203),&p);
        for(int i=0;i<int(self->tiles.size());++i)
            if(PtInRect(&self->tiles[i].rect,p))self->rememberInput(i);
    }else if(id==1202 && self->latest>=0){
        self->stop(parent);
        self->clearFilters(parent,self->tiles[self->latest].code);
        RECT window{},listBounds{},overlap{};
        GetWindowRect(w,&window);
        GetWindowRect(GetDlgItem(parent,1100),&listBounds);
        bool obscuresList=IsWindowVisible(w) && IntersectRect(&overlap,&window,&listBounds);
        if(obscuresList)DestroyWindow(w);
        SetForegroundWindow(parent);
        SetFocus(GetDlgItem(parent,1100));
        return TRUE;
    }else if(id!=1201)return FALSE;
    self->monitorSample();
    return TRUE;
}
void openMonitor(HWND parent,bool show=true){
    if(!monitor){
        if(!CreateDialogParamA(GetModuleHandle(nullptr),MAKEINTRESOURCEA(108),parent,monitorProc,(LPARAM)this))
            throw runtime_error("Could not open device monitor");
        SetTimer(parent,2,25,nullptr);
        RECT owner{},bounds{};
        GetWindowRect(parent,&owner);
        GetWindowRect(monitor,&bounds);
        MONITORINFO display{sizeof(display)};
        if(GetMonitorInfo(MonitorFromWindow(parent,MONITOR_DEFAULTTONEAREST),&display)){
            auto area=display.rcWork;
            int width=bounds.right-bounds.left;
            int x=owner.right+10;
            if(x+width>area.right)x=owner.left-width-10;
            if(x>=area.left && x+width<=area.right)
                SetWindowPos(monitor,nullptr,x,bounds.top,0,0,SWP_NOSIZE|SWP_NOZORDER|SWP_NOACTIVATE);
        }
    }
    if(show){
        // Start on the selected slot, including scoped assignments and chords.
        if(!rows.empty()){
            auto key=physical(slot(parent));
            for(int n=0;n<int(input::sticks.size());++n){
                if(!key.starts_with(input::sticks[n].prefix))continue;
                if(sel(monitor,1200)!=n){
                    choose(monitor,1200,n);
                    monitorSelect();
                }
                for(int i=0;i<int(tiles.size());++i)if(tiles[i].code==key){
                    latest=i;
                    CheckDlgButton(monitor,1201,BST_UNCHECKED);
                    break;
                }
                monitorSample();
                break;
            }
        }
        ShowWindow(monitor,SW_SHOWNORMAL);
        SetForegroundWindow(monitor);
    }
}
