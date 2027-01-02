// Shared command IDs keep the native menus, toolbar and shortcuts in sync.
struct ToolButton {
    int id, width;
    const wchar_t *title;
    wchar_t glyph;
};
inline static constexpr ToolButton tools[]={
    {Open,82,L"Open",0xe8e5},{Save,80,L"Save",0xe74e},{SaveAs,98,L"Save as",0xe792},
    {0,7},{Undo,80,L"Undo",0xe7a7},{Redo,80,L"Redo",0xe7a6},
    {0,7},{FrameAll,106,L"Frame all",0xe9a6},{Sun,104,L"Shadows",0xe706},
    {SunRotate,120,L"Rotate sun",0xe7ad},{NormalMaps,138,L"Normal maps",0xe81e},
    {0,7},{AllXML,126,L"Vehicle XML",0xe943},{FlightLab,112,L"FlightLab",0xe709}
};
HMENU paintMenu{};
static constexpr int paintBase=20000;
void syncLiveries()
{
    while(GetMenuItemCount(paintMenu)>0)DeleteMenu(paintMenu,0,MF_BYPOSITION);
    AppendMenuW(paintMenu,MF_STRING|(d.livery.empty()?MF_CHECKED:0),paintBase,L"Vehicle default");
    for(size_t i=0;i<d.liveries.size() && i<40000;++i){
        auto &[id,title]=d.liveries[i];
        wstring label;
        for(auto c:title){label+=c;if(c==L'&')label+=c;}
        AppendMenuW(paintMenu,MF_STRING|(id==d.livery?MF_CHECKED:0),paintBase+i+1,label.c_str());
    }
    EnableMenuItem(GetMenu(w),3,MF_BYPOSITION|(d.liveries.empty()?MF_GRAYED:MF_ENABLED));
    DrawMenuBar(w);
}
void makeWorkbench()
{
    auto makeFont=[](int size,int weight,const wchar_t *name){
        return CreateFontW(-size,0,0,0,weight,0,0,0,DEFAULT_CHARSET,0,0,CLEARTYPE_QUALITY,0,name);
    };
    font=makeFont(14,400,L"Segoe UI");
    bold=makeFont(14,600,L"Segoe UI");
    icons=makeFont(15,400,L"Segoe MDL2 Assets");
    BOOL dark=TRUE;
    DwmSetWindowAttribute(w,20,&dark,sizeof(dark));
    HMENU bar=CreateMenu();
    auto menu=[&](const wchar_t *name){
        auto sub=CreatePopupMenu();
        AppendMenuW(bar,MF_POPUP,UINT_PTR(sub),name);
        return sub;
    };
    auto item=[](HMENU sub,int id,const wchar_t *name){
        AppendMenuW(sub,id?MF_STRING:MF_SEPARATOR,id,name);
    };
    auto file=menu(L"&File");
    item(file,Open,L"&Open...\tCtrl+O");
    item(file,CloseFile,L"&Close\tCtrl+W");
    item(file,0,nullptr);
    item(file,Save,L"&Save\tCtrl+S");
    item(file,SaveAs,L"Save &As...\tCtrl+Shift+S");
    item(file,0,nullptr);
    item(file,ExitApp,L"E&xit\tAlt+F4");
    auto edit=menu(L"&Edit");
    item(edit,Undo,L"&Undo\tCtrl+Z");
    item(edit,Redo,L"&Redo\tCtrl+Y");
    item(edit,0,nullptr);
    item(edit,AllXML,L"Vehicle &XML...");
    auto display=menu(L"&View");
    item(display,FrameItem,L"&Frame selection\tF");
    item(display,FrameAll,L"Frame &all\tShift+F");
    item(display,HomeView,L"&Default view\tHome");
    item(display,0,nullptr);
    item(display,SourceCoordinates,L"Show &XML coordinates in vehicle tree");
    item(display,0,nullptr);
    item(display,Sun,L"&Shadows");
    item(display,NormalMaps,L"&Normal maps");
    item(display,SunRotate,L"&Rotate sun");
    paintMenu=menu(L"&Livery");
    auto work=menu(L"&Tools");
    item(work,InputActionsMenu,L"&Input actions...");
    item(work,FlightLab,L"&FlightLab...");
    SetMenu(w,bar);

    auto tb=widget(Toolbar,TOOLBARCLASSNAMEW,L"",0,0,1060,barHeight,
        TBSTYLE_FLAT|TBSTYLE_TOOLTIPS|CCS_NORESIZE|CCS_NOPARENTALIGN|CCS_NODIVIDER);
    SendMessage(tb,TB_BUTTONSTRUCTSIZE,sizeof(TBBUTTON),0);
    SendMessage(tb,TB_SETBUTTONSIZE,0,MAKELPARAM(80,barHeight));
    SendMessage(tb,TB_SETINDENT,6,0);
    for(auto &tool:tools){
        TBBUTTON b{};
        b.idCommand=tool.id;
        b.iBitmap=tool.id?I_IMAGENONE:tool.width;
        b.fsState=TBSTATE_ENABLED;
        b.fsStyle=tool.id?BTNS_BUTTON:BTNS_SEP;
        b.iString=tool.id?INT_PTR(tool.title):0;
        if(!SendMessageW(tb,TB_ADDBUTTONSW,1,LPARAM(&b)))throw runtime_error("Cannot add toolbar command");
        if(tool.id){
            TBBUTTONINFOW info{};
            info.cbSize=sizeof(info);
            info.dwMask=TBIF_SIZE;
            info.cx=WORD(tool.width);
            SendMessageW(tb,TB_SETBUTTONINFOW,tool.id,LPARAM(&info));
        }
    }
}
void fitToolbar(int width)
{
    int total=6;
    for(auto &item:tools)total+=item.width;
    // Keep the primary commands in one row. Save As is always in File.
    SendMessage(ctrl(Toolbar),TB_HIDEBUTTON,SaveAs,width<total);
    MoveWindow(ctrl(Toolbar),0,0,width,barHeight,TRUE);
}
void syncCommands()
{
    auto update=[&](int id,bool enabled){
        EnableMenuItem(GetMenu(w),id,MF_BYCOMMAND|(enabled?MF_ENABLED:MF_GRAYED));
        if(id!=CloseFile)SendMessage(ctrl(Toolbar),TB_ENABLEBUTTON,id,enabled);
    };
    for(int id:{Save,SaveAs,CloseFile,AllXML,FrameItem,FrameAll,HomeView,SunRotate})update(id,bool(d.doc));
    EnableMenuItem(GetMenu(w),InputActionsMenu,MF_BYCOMMAND|(d.doc?MF_ENABLED:MF_GRAYED));
    update(Undo,!history.past.empty());
    update(Redo,!history.future.empty());
    for(int id:{Sun,NormalMaps}){
        bool on=id==Sun?view.shadows:view.gpu.normalStrength!=0;
        CheckMenuItem(GetMenu(w),id,MF_BYCOMMAND|(on?MF_CHECKED:MF_UNCHECKED));
        SendMessage(ctrl(Toolbar),TB_CHECKBUTTON,id,on);
    }
    InvalidateRect(ctrl(Toolbar),nullptr,TRUE);
}
static LRESULT CALLBACK propertyHeader(HWND h,UINT msg,WPARAM wp,LPARAM lp,UINT_PTR,DWORD_PTR)
{
    if(msg==WM_PAINT || msg==WM_PRINTCLIENT){
        PAINTSTRUCT ps{};
        HDC dc=msg==WM_PAINT?BeginPaint(h,&ps):(HDC)wp;
        int saved=SaveDC(dc);
        RECT bounds;
        GetClientRect(h,&bounds);
        SetDCBrushColor(dc,raised);
        FillRect(dc,&bounds,(HBRUSH)GetStockObject(DC_BRUSH));
        SelectObject(dc,(HFONT)SendMessage(h,WM_GETFONT,0,0));
        SetBkMode(dc,TRANSPARENT);
        SetTextColor(dc,ink);
        for(int i=0;i<Header_GetItemCount(h);++i){
            RECT r;
            Header_GetItemRect(h,i,&r);
            r.left+=6;
            DrawTextW(dc,i?L"Value":L"Property",-1,&r,DT_SINGLELINE|DT_VCENTER|DT_END_ELLIPSIS);
        }
        RestoreDC(dc,saved);
        if(msg==WM_PAINT)EndPaint(h,&ps);
        return 0;
    }
    return DefSubclassProc(h,msg,wp,lp);
}
void themePanels()
{
    for(int id:{Tree,NavTree}){
        TreeView_SetBkColor(ctrl(id),bg);
        TreeView_SetTextColor(ctrl(id),ink);
        TreeView_SetLineColor(ctrl(id),edge);
    }
    auto list=ctrl(Grid);
    SetWindowSubclass(ListView_GetHeader(list),propertyHeader,1,0);
    ListView_SetBkColor(list,bg);
    ListView_SetTextBkColor(list,bg);
    ListView_SetTextColor(list,ink);
    for(int id:std::array<int,10>{List,ControlsList,Tree,NavTree,Grid,Category,Units,Motor,Members,ArgScope})
        SetWindowTheme(ctrl(id),L"DarkMode_Explorer",nullptr);

}
void drawCombo(const DRAWITEMSTRUCT &item)
{
    auto dc=item.hDC;
    int saved=SaveDC(dc);
    bool hover=item.itemState&ODS_SELECTED;
    SetDCBrushColor(dc,hover?activeColor:bg);
    FillRect(dc,&item.rcItem,(HBRUSH)GetStockObject(DC_BRUSH));
    if(item.itemID!=UINT(-1)){
        auto n=SendMessageW(item.hwndItem,CB_GETLBTEXTLEN,item.itemID,0);
        if(n>0){
            wstring value(n+1,0);
            SendMessageW(item.hwndItem,CB_GETLBTEXT,item.itemID,LPARAM(value.data()));
            SetTextColor(dc,item.itemState&ODS_DISABLED?muted:hover?accent:ink);
            SetBkMode(dc,TRANSPARENT);
            auto r=item.rcItem;
            r.left+=4;
            DrawTextW(dc,value.c_str(),-1,&r,DT_END_ELLIPSIS|DT_VCENTER|DT_SINGLELINE|DT_NOPREFIX);
        }
    }
    RestoreDC(dc,saved);
}
LRESULT controlColor(UINT msg,HDC dc,HWND child)
{
    int id=GetDlgCtrlID(child);
    bool input=msg==WM_CTLCOLOREDIT || msg==WM_CTLCOLORLISTBOX || (id>=Values && id<Values+6) ||
               id==InputValue || id==Lower || id==Upper || id==PropertyValue;
    bool title=id==80 || id==81 || id==82 || id==GridTitle;
    SetTextColor(dc,!IsWindowEnabled(child)?muted:title?accent:input?ink:muted);
    SetBkColor(dc,input?bg:panelColor);
    return LRESULT(input?inputBrush:panel);
}
LRESULT customDraw(NMCUSTOMDRAW *draw)
{
    int id=int(draw->hdr.idFrom);
    HDC dc=draw->hdc;
    RECT r=draw->rc;
    auto fill=[&](RECT rect,COLORREF color){
        SetDCBrushColor(dc,color);
        FillRect(dc,&rect,(HBRUSH)GetStockObject(DC_BRUSH));
    };
    if(id==Grid){
        if(draw->dwDrawStage==CDDS_PREPAINT)return CDRF_NOTIFYITEMDRAW;
        if(draw->dwDrawStage==CDDS_ITEMPREPAINT){
            auto cell=reinterpret_cast<NMLVCUSTOMDRAW*>(draw);
            bool selected=ListView_GetItemState(draw->hdr.hwndFrom,draw->dwItemSpec,LVIS_SELECTED)!=0;
            cell->clrText=selected?accent:ink;
            cell->clrTextBk=selected?activeColor:bg;
            draw->uItemState&=~(CDIS_SELECTED|CDIS_FOCUS);
        }
        return CDRF_DODEFAULT;
    }
    if(id==Toolbar){
        if(draw->dwDrawStage==CDDS_PREPAINT){
            RECT bounds;
            GetClientRect(ctrl(Toolbar),&bounds);
            fill(bounds,panelColor);
            return CDRF_NOTIFYITEMDRAW;
        }
        if(draw->dwDrawStage!=CDDS_ITEMPREPAINT)return CDRF_DODEFAULT;
        for(auto &tool:tools)if(tool.id && tool.id==draw->dwItemSpec){
            int saved=SaveDC(dc);
            bool enabled=SendMessage(ctrl(Toolbar),TB_ISBUTTONENABLED,tool.id,0)!=0;
            bool on=tool.id==Sun?view.shadows:tool.id==NormalMaps && view.gpu.normalStrength!=0;
            bool hot=(draw->uItemState&(CDIS_HOT|CDIS_SELECTED))!=0;
            r.top=9;r.bottom=40;
            InflateRect(&r,-2,0);
            fill(r,on?activeColor:hot?edge:panelColor);
            if(on)fill({r.left,r.bottom-2,r.right,r.bottom},accent);
            SetTextColor(dc,!enabled?muted:on?accent:ink);
            SetBkMode(dc,TRANSPARENT);
            SelectObject(dc,icons);
            RECT icon={r.left+4,r.top,r.left+26,r.bottom};
            DrawTextW(dc,&tool.glyph,1,&icon,DT_CENTER|DT_VCENTER|DT_SINGLELINE);
            SelectObject(dc,bold);
            r.left+=29;
            DrawTextW(dc,tool.title,-1,&r,DT_SINGLELINE|DT_VCENTER|DT_END_ELLIPSIS);
            RestoreDC(dc,saved);
            return CDRF_SKIPDEFAULT;
        }
        return CDRF_SKIPDEFAULT;
    }
    if(draw->dwDrawStage!=CDDS_PREPAINT)return CDRF_DODEFAULT;
    wchar_t kind[32]{};
    GetClassNameW(draw->hdr.hwndFrom,kind,32);
    if(_wcsicmp(kind,L"Button"))return CDRF_DODEFAULT;
    int saved=SaveDC(dc);
    bool tab=(id>=Tab && id<Tab+5) || id==CommandTab || id==DefinitionTab || id==PlacementTab;
    bool layer=id>=Layers && id<Layers+Types;
    bool checked=(tab || layer) && SendMessage(draw->hdr.hwndFrom,BM_GETCHECK,0,0)==BST_CHECKED;
    bool hot=(draw->uItemState&(CDIS_HOT|CDIS_SELECTED))!=0;
    bool enabled=IsWindowEnabled(draw->hdr.hwndFrom);
    bool primary=enabled && (id==UpdateValue || id==Apply);
    fill(r,hot?edge:checked && !layer?activeColor:primary?activeColor:layer||tab?panelColor:raised);
    if(tab && checked)fill({r.left,r.bottom-2,r.right,r.bottom},accent);
    SetBkMode(dc,TRANSPARENT);
    if(layer){
        SelectObject(dc,icons);
        SetTextColor(dc,checked?accent:muted);
        RECT icon={r.left,r.top,r.left+21,r.bottom};
        DrawTextW(dc,checked?L"\xe73d":L"\xe739",1,&icon,DT_SINGLELINE|DT_CENTER|DT_VCENTER);
        r.left+=26;
    }
    SelectObject(dc,layer?font:bold);
    SetTextColor(dc,!enabled?muted:primary || (tab && checked)?accent:layer && !checked?muted:ink);
    auto text=windowText(draw->hdr.hwndFrom);
    DrawTextW(dc,text.c_str(),-1,&r,DT_SINGLELINE|DT_VCENTER|DT_END_ELLIPSIS|(layer?DT_LEFT:DT_CENTER));
    if(draw->uItemState&CDIS_FOCUS)DrawFocusRect(dc,&draw->rc);
    RestoreDC(dc,saved);
    return CDRF_SKIPDEFAULT;
}
