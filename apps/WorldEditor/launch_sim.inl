// Entries are shared, including saved user entries. Never commit the draft
// or use the current flying camera as a substitute for the selected start.
string simulatorSettings(int index,const entries::Record *point=nullptr){
    auto c=environment;
    c.editor.active=true;
    c.editor.fog=previewFog;
    c.editor.clouds=previewClouds;
    c.editor.ozone=previewOzone;
    c.editor.orbit=previewOrbit;
    c.editor.tone=previewTone;
    c.editor.ev=previewEV;
    c.editor.meltOffset=v.c.hour-v.c.startHour+gpu->waterTime/3600.;
    c.editor.buildings=int(previewDetail);
    c.density[1]=gpu->density[1];
    if(!previewClouds)c.clouds=0;
    return editorLaunch::encode(c,index,v.c.hour,{scenarioWater,sea::swell},point);
}
void openSimulator(int index,const entries::Record *point=nullptr){
    wchar_t path[32768];
    DWORD count=GetModuleFileNameW(nullptr,path,DWORD(size(path)));
    if(!count || count>=size(path))throw runtime_error("Cannot locate World Editor.");
    auto exe=filesystem::path(path).parent_path()/L"Sim2027.exe";
    if(!filesystem::is_regular_file(exe))
        throw runtime_error("Sim2027.exe is missing beside WorldEditor.exe. Install or build both applications together.");
    auto data=simulatorSettings(index,point);
    wstring command=L"\""+exe.wstring()+L"\" --earth-renderer ";
    command+=planet::earth::shared ? L"shared" : L"classic";
    command+=L" --from-world-editor ";
    command.append(data.begin(),data.end());
    const auto root=filesystem::current_path();
    STARTUPINFOW startup{sizeof(STARTUPINFOW)};
    PROCESS_INFORMATION child{};
    if(!CreateProcessW(exe.c_str(),command.data(),nullptr,nullptr,FALSE,CREATE_NO_WINDOW,nullptr,
                       root.c_str(),&startup,&child))
        throw system_error(int(GetLastError()),system_category(),"Cannot open Sim2027");
    CloseHandle(child.hThread);
    CloseHandle(child.hProcess);
}
INT_PTR CALLBACK launchSimDialog(HWND h,UINT msg,WPARAM key,LPARAM selection)
try{
    HWND list=GetDlgItem(h,101);
    if(msg==WM_INITDIALOG){
        for(int i=0;i<int(places.size());++i){
            auto label=string(bodyNames[int(places[i].body)])+"  /  "+entryLabel(i);
            auto row=SendMessageA(list,CB_ADDSTRING,0,LPARAM(label.c_str()));
            if(row<0)throw runtime_error("Cannot load the entry list.");
            SendMessage(list,CB_SETITEMDATA,row,i);
        }
        int selected=selection?int(selection)-1:v.c.homeIndex;
        for(int row=0;row<int(places.size());++row)
            if(SendMessage(list,CB_GETITEMDATA,row,0)==selected)
                SendMessage(list,CB_SETCURSEL,row,0);
        auto utc=Astronomy_UtcFromTime(Astronomy_AddDays(Astronomy_MakeTime(2026,6,21,0,0,0),v.c.hour/24+1e-9));
        char summary[160];
        sprintf_s(summary,"%04d-%02d-%02d   %02d:%02d UTC      Clouds %s      Fog and haze %s",
            utc.year,utc.month,utc.day,utc.hour,utc.minute,previewClouds && environment.clouds?"on":"off",previewFog?"on":"off");
        SetDlgItemTextA(h,102,summary);
        return TRUE;
    }
    if(msg!=WM_COMMAND)return FALSE;
    if(LOWORD(key)==IDCANCEL){EndDialog(h,0);return TRUE;}
    if(LOWORD(key)!=IDOK)return FALSE;
    auto row=SendMessage(list,CB_GETCURSEL,0,0);
    int index=int(SendMessage(list,CB_GETITEMDATA,row,0));
    if(unsigned(index)>=places.size())throw runtime_error("Choose a start entry.");
    openSimulator(index);
    EndDialog(h,1);
    return TRUE;
}catch(const exception &e){
    MessageBoxA(h,e.what(),"Launch Sim2027",MB_ICONWARNING);
    if(msg==WM_INITDIALOG)EndDialog(h,0);
    return TRUE;
}

entries::Record pointStart(V hit){
    entries::Record point{"picked_point","Picked point",int(v.c.planet),latitude(hit),longitude(hit),
                           2,wrap(v.c.yaw/rad),0,"UTC"};
    point.roadDeck=world->picksRoadDeck(point.lon,point.lat,v.c.alt);
    if(v.c.planet==Body::Earth)
        if(auto zone=ui::pointZone(point.lon,point.lat))point.zone=zone->name;
    return point;
}
// Use a local tangent frame at the pin, independent of camera yaw and zoom.
// The horizontal components of the chord give the initial great-circle bearing.
optional<double> startBearing(const entries::Record &pin,V target){
    Chart basis(pin.lon,pin.lat);
    double east=target.dot(basis.east),north=target.dot(basis.north);
    if(hypot(east,north)<.01)return {};
    return fmod(atan2(east,north)/rad+360.,360.);
}
bool selectStart(POINT mouse,double x,double y){
    int index=live::entryHit(mouse);
    pickingStart=true;
    v.zoom=0;
    live::follow=-1;
    if(index>=0){
        startPreview={};
        startPreview.entry=index;
        return true;
    }
    if(int(v.c.planet)>=3 && !localWorld(v.c.planet)){
        startPreview.hint="Orbital view only. Choose an entry marker.";
        return false;
    }
    auto hit=v.pick(*world,x,y);
    if(!hit){
        startPreview.hint="Aim at the surface to set a start.";
        return false;
    }
    startPreview={};
    startPreview.point=pointStart(*hit);
    return true;
}
void startGesture(HWND h,POINT mouse,double x,double y){
    auto &s=startPreview;
    bool handle=s.point && s.tip && hypot(double(mouse.x-s.tip->x),double(mouse.y-s.tip->y))<14;
    if(!handle && !selectStart(mouse,x,y))return;
    if(!s.point)return;
    s.down=mouse;
    s.dragging=true;
    s.aimed=false;
    SetCapture(h);
}
void aimStart(POINT mouse,double x,double y){
    auto &s=startPreview;
    if(!s.point || (!s.aimed && hypot(double(mouse.x-s.down.x),double(mouse.y-s.down.y))<6))return;
    auto target=v.pick(*world,x,y);
    if(!target){
        s.hint="Drag back onto the surface to aim.";
        return;
    }
    if(auto bearing=startBearing(*s.point,*target)){
        s.point->heading=*bearing;
        s.target=target;
        s.aimed=true;
        s.hint.clear();
    }
}
void launchPreview(HWND h){
    auto &s=startPreview;
    if(!s.selected() || s.dragging)return;
    try{
        openSimulator(s.entry,s.point?&*s.point:nullptr);
        pickingStart=false;
        s={};
    }catch(const exception &e){MessageBoxA(h,e.what(),"Launch Sim2027",MB_ICONWARNING);}
}
void startDetails(HWND h){
    if(!startPreview.point)return;
    EntryDialog d{*startPreview.point,-1,true};
    auto result=DialogBoxParamA(GetModuleHandle(nullptr),MAKEINTRESOURCEA(206),h,entryDialog,LPARAM(&d));
    if(result==-1)throw runtime_error("Cannot open start details.");
    if(result==IDOK){
        startPreview={};
        startPreview.point=d.row;
    }
}
void drawStartPreview(HDC dc,int w,int h){
    if(w<80 || h<60)return;
    auto &s=startPreview;
    s.tip.reset();
    const int saved=SaveDC(dc);
    const COLORREF dark=RGB(9,26,39),aqua=RGB(82,247,214),gold=RGB(255,209,85);
    SelectObject(dc,GetStockObject(DC_BRUSH));
    SelectObject(dc,GetStockObject(DC_PEN));
    SetBkMode(dc,TRANSPARENT);
    auto badge=[&](int x,int y,string text,COLORREF color){
        SIZE sz{};GetTextExtentPoint32A(dc,text.c_str(),int(text.size()),&sz);
        x=clamp(x,3,max(3,w-int(sz.cx)-23));y=clamp(y,3,max(3,h-int(sz.cy)-17));
        SetDCPenColor(dc,color);SetDCBrushColor(dc,dark);
        RoundRect(dc,x,y,x+sz.cx+20,y+sz.cy+14,10,10);
        SetTextColor(dc,color);TextOutA(dc,x+10,y+7,text.c_str(),int(text.size()));
    };
    auto ring=[&](POINT p,int radius,COLORREF color){
        SetDCPenColor(dc,dark);SetDCBrushColor(dc,color);
        Ellipse(dc,p.x-radius,p.y-radius,p.x+radius+1,p.y+radius+1);
        SetDCBrushColor(dc,dark);Ellipse(dc,p.x-3,p.y-3,p.x+4,p.y+4);
    };
    auto project=[&](V pos,POINT &screen){
        telemetry::Vehicle marker{};
        marker.body=int(v.c.planet);marker.lon=longitude(pos);marker.lat=latitude(pos);
        marker.alt=pos.length()-v.radius();
        return live::project(marker,w,h,screen);
    };
    string help=s.hint;
    if(!s.selected()){
        POINT cursor{};GetCursorPos(&cursor);ScreenToClient(GetParent(live::overlay),&cursor);
        if(cursor.x>=0 && cursor.x<w && cursor.y>=0 && cursor.y<h){
            int index=live::entryHit(cursor);
            if(index>=0)badge(cursor.x+16,cursor.y+18,places[index].name,gold);
            else if(v.pick(*world,(2.*cursor.x-w)/h,1.-2.*cursor.y/h))ring(cursor,8,aqua);
        }
        if(help.empty())help="Click a marker or drag on the ground to set position and heading";
    }else{
        bool named=s.entry>=0;
        const auto *entry=named?&places.at(s.entry):nullptr;
        double lon=named?entry->lon:s.point->lon,lat=named?entry->lat:s.point->lat;
        double angle=named?entry->heading:s.point->heading;
        Chart pin(lon,lat);
        double alt=named && entry->body!=Body::Venus ? world->ground(lon,lat)+entry->clearance :
            !named && s.point->roadDeck ? world->startSurface(lon,lat,true) : world->surfaceAt(lon,lat,v.c.alt);
        V origin=pin.up*(v.radius()+alt);
        POINT base{};
        bool visible=project(origin,base);
        if(named)for(auto &t:live::entryTargets)if(t.index==s.entry){base=t.pin;visible=true;break;}
        if(visible){
            V forward=pin.east*sin(angle*rad)+pin.north*cos(angle*rad);
            double metres=2.*(v.map?v.span:(v.eye()-origin).length()*.62)/h;
            POINT to{};
            double dx=sin(angle*rad-v.c.yaw),dy=-cos(angle*rad-v.c.yaw);
            if((s.target && project(*s.target,to)) || project(origin+forward*(metres*55),to)){
                if(hypot(double(to.x-base.x),double(to.y-base.y))>=2){dx=to.x-base.x;dy=to.y-base.y;}
            }
            double norm=hypot(dx,dy);dx/=norm;dy/=norm;
            double len=clamp(norm,68.,155.);
            for(double d=len;d>24;d-=4){
                if(base.x+d*dx>=12 && base.x+d*dx<w-12 && base.y+d*dy>=12 && base.y+d*dy<h-12)break;
                len=d-4;
            }
            auto at=[&](double along,double side){
                return POINT{LONG(lround(base.x+along*dx-side*dy)),LONG(lround(base.y+along*dy+side*dx))};
            };
            POINT tip=at(len,0);
            for(int pass:{0,1}){
                auto pen=CreatePen(PS_SOLID,pass?4:8,pass?gold:dark);
                auto old=SelectObject(dc,pen);
                POINT shaft[]={base,tip},head[]={at(len-14,9),tip,at(len-14,-9)};
                Polyline(dc,shaft,2);Polyline(dc,head,3);
                SelectObject(dc,old);DeleteObject(pen);
            }
            ring(base,10,aqua);
            if(!named){s.tip=tip;ring(tip,6,gold);}
            char heading[32];sprintf_s(heading,"HDG %03d deg",(int(lround(angle))+360)%360);
            badge(base.x+14,base.y+(dy>.1?-42:14),named?string(entry->name)+"   "+heading:
                  s.point->roadDeck?string("Bridge deck   ")+heading:heading,aqua);
        }else if(help.empty())help="Start outside view. Click terrain to reposition.";
        if(help.empty())help=named?"Entry selected   /   Enter to open simulator":
            s.dragging?"Drag toward the direction of travel":"Drag the gold tip to aim   /   Click to move   /   Enter to launch";
    }
    badge(12,h-46,help,RGB(235,249,255));
    RestoreDC(dc,saved);
}
