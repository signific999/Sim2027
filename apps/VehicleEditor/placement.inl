// Placement authoring uses the same support triangles as scenario starts.
int placementTool=0;
vector<fs::path> guestFiles;
void makePlacement()
{
    auto combo=[&](int id,int y,int width=307){
        widget(id,L"COMBOBOX",L"",12,y,width,240,CBS_DROPDOWNLIST|WS_VSCROLL);
    };
    widget(FloorTitle,L"STATIC",L"LEVEL",12,245,307,19);
    combo(FloorList,265);
    widget(SurfaceTitle,L"STATIC",L"UNASSIGNED SUPPORT SURFACE",12,298,307,19);
    combo(SurfaceList,318);
    button(AddFloor,L"+ New level",12,351,150);
    button(AddSurface,L"Add to level",166,351,153);
    widget(SiteTitle,L"STATIC",L"STATION",12,389,307,19);
    combo(SiteList,409);
    button(AddSite,L"+ Place",12,442,97);
    button(MoveSite,L"Move",114,442,95);
    button(RemovePlace,L"Remove",214,442,105);
    combo(RailList,478,197);
    button(AddRail,L"+ Catapult",214,477,105);
    widget(GuestTitle,L"STATIC",L"PREVIEW VEHICLE",12,515,307,19);
    combo(GuestList,535);
    combo(PlatformList,568);
    widget(PlacementHint,L"STATIC",L"",12,601,307,46);
}
Node placeNode(bool levelOnly=false)
{
    if(!d.doc || view.levelIndex<0)return {};
    auto path=L"Placement/Level["+to_wstring(view.levelIndex+1)+L"]";
    if(!levelOnly && view.siteIndex>=0)path+=L"/Station["+to_wstring(view.siteIndex+1)+L"]";
    return get(d.root(),path);
}
void framePlacement()
{
    if(!d.doc || view.levelIndex<0)return;
    auto &l=d.model.native->levels.at(view.levelIndex);
    view.center=(l.low+l.high)*.5;
    view.yaw=-pi/2;
    view.elevation=pi/2;
    auto size=l.high-l.low;
    view.distance=max(3.,max(size.x,size.y)*1.38);
    InvalidateRect(w,nullptr,FALSE);
}
void refreshPlacement()
{
    auto add=[&](int id,wstring name){
        SendMessageW(ctrl(id),CB_ADDSTRING,0,(LPARAM)name.c_str());
    };
    for(int id:{FloorList,SiteList,GuestList,SurfaceList,RailList,PlatformList})SendMessage(ctrl(id),CB_RESETCONTENT,0,0);
    if(!d.doc){view.levelIndex=-1;grid();return;}
    auto &r=*d.model.native;
    set<int> available;
    set<string> rails;
    for(auto &face:r.deckFaces)available.insert(face.node);
    for(auto &rail:r.rails)rails.insert(rail.name);
    for(auto &l:r.levels){
        add(FloorList,wide(l.name));
        for(int i:l.surfaces)available.erase(i);
        for(auto &s:l.stations)rails.erase(s.catapult);
    }
    for(int i:available)add(SurfaceList,wide(r.nodes.at(i).name));
    for(auto &name:rails)add(RailList,wide(name));
    for(int id:{SurfaceList,RailList})SendMessage(ctrl(id),CB_SETCURSEL,0,0);
    int &li=view.levelIndex,&si=view.siteIndex;
    li=r.levels.empty()?-1:clamp(li,0,int(r.levels.size())-1);
    SendMessage(ctrl(FloorList),CB_SETCURSEL,li,0);
    si=li<0?-1:clamp(si,-1,int(r.levels[li].stations.size())-1);
    if(li>=0){
        add(SiteList,L"Level properties");
        for(auto &s:r.levels[li].stations)add(SiteList,wide(s.name));
        SendMessage(ctrl(SiteList),CB_SETCURSEL,si+1,0);
    }
    add(PlatformList,L"Fixed surface");
    int selectedAct=0;
    for(auto &a:r.actuators){
        add(PlatformList,L"Platform actuator  /  "+wide(a.name));
        if(li>=0 && a.name==r.levels[li].actuator)selectedAct=int(&a-r.actuators.data())+1;
    }
    EnableWindow(ctrl(PlatformList),li>=0);
    SendMessage(ctrl(PlatformList),CB_SETCURSEL,selectedAct,0);
    add(GuestList,L"No vehicle");
    guestFiles.clear();
    int guestIndex=0;
    if(li>=0 && fs::exists("vehicles"))for(auto &folder:fs::directory_iterator("vehicles"))
    for(auto &file:fleet::definitions(folder.path())){
        if(!fs::is_regular_file(file) || fs::absolute(file)==d.file)continue;
        add(GuestList,file.stem().wstring());
        guestFiles.push_back(file);
        if(view.guest && fs::absolute(file)==view.guest->file)guestIndex=int(guestFiles.size());
    }
    SendMessage(ctrl(GuestList),CB_SETCURSEL,guestIndex,0);
    EnableWindow(ctrl(AddFloor),!available.empty());
    EnableWindow(ctrl(AddSurface),li>=0 && !available.empty());
    EnableWindow(ctrl(AddSite),li>=0);
    EnableWindow(ctrl(AddRail),li>=0 && !rails.empty());
    EnableWindow(ctrl(MoveSite),si>=0 && r.levels[li].stations[si].catapult.empty());
    EnableWindow(ctrl(RemovePlace),li>=0);
    EnableWindow(ctrl(GuestList),si>=0);
    SetWindowTextW(ctrl(RemovePlace),si>=0?L"Remove":L"Drop level");
    SetWindowTextW(ctrl(PlacementHint),r.deckFaces.empty()?L"No platform surfaces defined for this vehicle.":
        placementTool?L"Click the surface to position the station. Esc cancels.":
        L"Edit metres and heading in Properties. F frames the level.");
    grid();
}
template<class Change> void changePlacement(Change change)
{
    auto before=snapshot();
    try{
        change();
        d.rebuild();
        placementTool=0;
        done(move(before));
    }catch(...){
        restore(before);
        placementTool=0;
        refresh();
        throw;
    }
}
void newStation(V p,wstring rail=L"")
{
    auto level=placeNode(true);
    int n=1;
    auto key=[&]{return L"Parking"+to_wstring(n);};
    while(get(level,L"Station[@Id='"+key()+L"']"))++n;
    auto node=level->appendChild(d.doc->createElement(L"Station"));
    setText(node,L"@Id",rail.empty()?key():rail);
    setText(node,L"@Name",rail.empty()?L"Parking "+to_wstring(n):rail);
    if(!rail.empty())setText(node,L"@Catapult",rail);
    else{
        setText(node,L"@Forward",fmt(p.x));
        setText(node,L"@Port",fmt(p.y));
        setText(node,L"@Heading",L"0");
    }
    view.siteIndex=int(d.model.native->levels.at(view.levelIndex).stations.size());
}
void placeClick(int x,int y)
{
    if(view.levelIndex<0)return;
    auto &r=*d.model.native;
    auto &l=r.levels.at(view.levelIndex);
    if(!placementTool){
        for(int i=0;i<int(l.stations.size());i++){
            P p;
            if(view.project(l.stations[i].point,p) && hypot(p.X-x,p.Y-y)<18){
                view.siteIndex=i;
                refresh();
                return;
            }
        }
        return;
    }
    auto p=view.surface(x,y);
    if(!r.floorAt(l,p.x,p.y))throw runtime_error("Choose a point on the selected support surface.");
    changePlacement([&]{
        if(placementTool==AddSite)newStation(p);
        else{
            auto n=placeNode();
            setText(n,L"@Forward",fmt(p.x));
            setText(n,L"@Port",fmt(p.y));
        }
    });
}
void placementAction(int id,int event)
{
    if(id==PlacementTab){switchPage(Placement);return;}
    if(!d.doc || page!=Placement)return;
    if(id==FloorList || id==SiteList || id==GuestList){
        if(event!=CBN_SELCHANGE)return;
        placementTool=0;
        int i=int(SendMessage(ctrl(id),CB_GETCURSEL,0,0));
        if(id==FloorList){view.levelIndex=i;view.siteIndex=-1;framePlacement();}
        if(id==SiteList)view.siteIndex=i-1;
        if(id==GuestList){
            view.guest.reset();
            if(i>0){
                auto guest=make_unique<Document>();
                guest->open(guestFiles.at(i-1));
                view.guest=move(guest);
            }
        }
        refresh();
    }else if(id==PlatformList && event==CBN_SELCHANGE){
        int i=int(SendMessage(ctrl(id),CB_GETCURSEL,0,0));
        changePlacement([&]{
            auto level=placeNode(true);
            if(i>0)setText(level,L"@Actuator",wide(d.model.native->actuators.at(i-1).name));
            else if(get(level,L"@Actuator"))level->attributes->removeNamedItem(L"Actuator");
        });
    }else if(id==MoveSite || id==AddSite){
        placementTool=id;
        refresh();
        SetFocus(w);
    }else if(id==AddFloor || id==AddSurface){
        auto surface=windowText(ctrl(SurfaceList));
        changePlacement([&]{
            auto level=placeNode(true);
            if(id==AddFloor){
                auto parent=ensure(d.root(),L"Placement");
                setText(parent,L"@Version",L"1");
                setText(parent,L"@Units",L"Meters");
                int i=1;
                while(d.model.native->level("Level"+to_string(i)))++i;
                level=parent->appendChild(d.doc->createElement(L"Level"));
                setText(level,L"@Id",L"Level"+to_wstring(i));
                setText(level,L"@Name",surface);
                view.levelIndex=int(d.model.native->levels.size());
            }
            auto ref=level->appendChild(d.doc->createElement(L"SurfaceRef"));
            setText(ref,L"@Node",surface);
            view.siteIndex=-1;
        });
        framePlacement();
    }else if(id==AddRail){
        changePlacement([&]{newStation({},windowText(ctrl(RailList)));});
    }else if(id==RemovePlace && placeNode()){
        if(MessageBoxW(w,view.siteIndex<0?L"Remove this level and all its stations?":L"Remove this station?",
                       L"Placement",MB_OKCANCEL|MB_ICONWARNING)!=IDOK)return;
        changePlacement([&]{
            auto node=placeNode();
            node->parentNode->removeChild(node);
            view.siteIndex=-1;
        });
    }
}
