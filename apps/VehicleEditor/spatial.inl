// Definition selection is independent of the Components list selection.
int spatialSelection=-1;
bool draggingAxis=false;
int spatialIndex() const {
    return page==Definition?spatialSelection:page==Components?selected:-1;
}
Item *spatialItem(){
    int i=spatialIndex();
    return unsigned(i)<d.items.size()?&d.items[i]:nullptr;
}
bool canMove(){
    auto a=spatialItem();
    return a&&!a->unresolved;
}
bool canRotateMount(){
    return page==Definition && canMove() && spatialItem()->storeIndex>=0;
}
void spatialInfo(){
    auto a=spatialItem();
    if(!a)return;
    if(page==Definition){
        auto scale=displayUnits::length();
        wstring unit=displayUnits::imperial?L"ft":L"m";
        wstring info=L"Vehicle ("+unit+L")   X forward   Y left   Z up\n";
        for(int j=0;j<3;++j){
            double v=j==0?a->pos.x:j==1?a->pos.y:a->pos.z;
            wstring value=fmt(round(v*scale*10000)/10000);
            info+=wstring(1,L"XYZ"[j])+L" "+value+L"   ";
            if(tool==Grab&&j<int(props.fields.size())){
                LVITEMW entry{}; entry.iSubItem=1;entry.pszText=value.data();
                SendMessageW(ctrl(Grid),LVM_SETITEMTEXTW,j,(LPARAM)&entry);
            }
        }
        if(canRotateMount()){
            auto angle=[](double v){return fmt(round(v*1000)/1000);};
            info+=L"\nRoll "+angle(a->angles.x)+L"   Pitch "+angle(-a->angles.y)+L"   Yaw "+angle(-a->angles.z);
        }
        if(tool==Rotate) info+=L"\nX roll, Y pitch, Z yaw. Click to apply.";
        else if(a->unresolved)info+=L"\nUnresolved reference. Inspect source XML.";
        else if(!d.storeError.empty()&&a->type==Mount)info+=L"\n"+d.storeError;
        else if(a->type==Contact&&!text(a->node,L"@SubmeshName").empty())
            info+=L"\nMoving converts this mesh reference to a fixed point.";
        else if(tool==Grab)info+=L"\nRelease to apply. Esc cancels.";
        else info+=view.moveGizmo?L"\nDrag an arrow or the center. Esc exits Move.":L"\nG to move. F to center and orbit this point.";
        SetWindowTextW(ctrl(NavStatus),info.c_str());
    }else if(page==Components&&view.moveGizmo)
        status(L"Drag an axis or the center. Release to apply.\nEsc cancels. F centers the selected point.");
}
void setMove(bool active){
    view.moveGizmo=active&&canMove();
    view.hoverAxis=0;
    SetWindowTextW(ctrl(NavMove),view.moveGizmo?L"Done  G":L"Move  G");
    SetWindowTextW(ctrl(Grab),view.moveGizmo?L"Done  G":L"Move  G");
    if(page==Components&&!view.moveGizmo)status();
    spatialInfo();
    redraw();
}
void spatialSelect(){
    spatialSelection=page==Definition&&d.doc?d.positionIndex(browser.selected()):-1;
    bool spatial=page==Definition&&spatialItem();
    ShowWindow(ctrl(NavRotate),canRotateMount()?SW_SHOW:SW_HIDE);
    RECT rect{};
    GetWindowRect(ctrl(NavXML),&rect);
    SetWindowPos(ctrl(NavXML),nullptr,0,0,spatial?74:115,rect.bottom-rect.top,SWP_NOMOVE|SWP_NOZORDER);
    ShowWindow(ctrl(NavMove),spatial?SW_SHOW:SW_HIDE);
    ShowWindow(ctrl(NavFrame),spatial?SW_SHOW:SW_HIDE);
    ShowWindow(ctrl(NavJump),spatial?SW_HIDE:SW_SHOW);
    EnableWindow(ctrl(NavMove),canMove());
    EnableWindow(ctrl(NavFrame),canMove());
    setMove(view.moveGizmo);
}

struct Framing {
    ULONGLONG since=0;
    V from,to;
    double distance=0,goal=0;
} framing;
void frame(V center,double distance){
    framing={GetTickCount64(),view.center,center,view.distance,max(.09,distance)};
    redraw();
}
void stepFrame(){
    if(!framing.since)return;
    auto &f=framing;
    double t=min(1.,double(GetTickCount64()-f.since)/160.);
    if(t>=1)f.since=0;
    t=t*t*(3-2*t);
    view.center=f.from+(f.to-f.from)*t;
    view.distance=f.distance+(f.goal-f.distance)*t;
    redraw();
}
void frameSelection(bool all=false){
    if(!d.doc)return;
    if(!all){
        if(page==Hierarchy&&view.selectedNode>=0){panelCommand(FocusNode,0);return;}
        if(page==Placement){framePlacement();return;}
        if(auto a=spatialItem();a&&!a->unresolved){
            double distance=view.distance;
            if(page==Components){
                if(a->type==Wheel)distance=max(.5,5*d.vehicle->spec.wheels.at(a->index).radius);
                else if(a->type==Foil)distance=max(.5,3*ft*hypot(number(a->node,L"@Width",1),number(a->node,L"@Chord",1)));
                else distance=min(distance,max(1.,view.radius*.65));
            }
            frame(a->pos,distance);
            return;
        }
    }
    frame({},view.radius*2.55);
}
bool beginAxis(int x,int y){
    if(!view.moveGizmo||!canMove())return false;
    int axis=view.pickAxis(spatialItem()->pos,x-leftWidth,y-barHeight);
    if(!axis)return false;
    start(Grab);
    draggingAxis=true;
    sx=x;sy=y;
    mask=axis==7?0:axis;
    view.hoverAxis=axis;
    spatialInfo();
    return true;
}
