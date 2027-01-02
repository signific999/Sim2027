// Native Windows controls hosted by Editor. Keep XML selection separate from transient rig state.
enum PanelId
{
    Tab = 100,
    Tree = 105,
    FromNode,
    FocusNode,
    ControlsList,
    NewControl,
    CloneControl,
    DeleteControl,
    ControlXML,
    Slider,
    InputValue,
    TestValue,
    Lower,
    Upper,
    StartMotion,
    StopMotion,
    ResetMotion,
    Members,
    LinkMember,
    UnlinkMember,
    Readout,
    GridTitle,
    Grid,
    KeyLabel,
    PropertyValue,
    UpdateValue,
    RangeLabel,
    LinkLabel,
    NodeHint,
    Search,
    StepBack,
    StepNext,
    InCell,
    PausePlay,
    CommandTab,
    DefinitionTab,
    NavFind,
    NavNext,
    NavTree,
    NavNew,
    NavChild,
    NavCopy,
    NavDelete,
    ArgScope,
    ArgAdd,
    ArgDrop,
    NavXML,
    NavJump,
    NavStatus,
    ArgValue,
    PlacementTab, FloorList, SiteList, SurfaceList, AddFloor, AddSurface, AddSite, MoveSite,
    RemovePlace, PlacementHint, GuestList, FloorTitle, SurfaceTitle, GuestTitle, SiteTitle, RailList, AddRail, PlatformList
};

int &page = view.mode;
int selection[5] = {-1, -1, -1, -1, -1};
bool syncing = false, playing = false, paused = false;
double sample = 0, low = -1, high = 1;
ULONGLONG lastTick = 0;
Properties props;
vector<Node> controls;
vector<HTREEITEM> treeItems;
int property = -1;
wstring fieldName;
#include "browser.inl"
#include "placement.inl"
Node inspected()
{
    if(page==Placement)return placeNode();
    if (browsing())
        return browser.selected();
    if (page == Components)
        return current() ? current()->node : Node{};
    if (page >= Sections && selection[page] >= 0 && selection[page] < int(controls.size()))
        return controls[selection[page]];
    return {};
}
void makePanels()
{
    makeBrowser();
    makePlacement();
    int x = 10;
    for (int i = 0; i < 5; i++)
    {
        int width = std::array<int, 5>{46, 52, 70, 61, 75}[i];
        widget(Tab + i, L"BUTTON", pageNames[i], x, 177, width, 28, BS_PUSHLIKE | BS_AUTOCHECKBOX);
        x += width+2;
    }
    widget(Tree, WC_TREEVIEWW, L"", 12, 258, 307, 354,
           TVS_HASLINES | TVS_HASBUTTONS | TVS_LINESATROOT | TVS_SHOWSELALWAYS | WS_BORDER);
    widget(Search, L"EDIT", L"", 12, 224, 307, 27, WS_BORDER | ES_AUTOHSCROLL);
    SendMessageW(ctrl(Search), EM_SETCUEBANNER, TRUE, (LPARAM)L"Find a node by name");
    button(FromNode, L"Create section", 12, 622, 175);
    button(FocusNode, L"Frame node", 192, 622, 127);
    widget(NodeHint, L"STATIC",
           L"Click mesh geometry to select a node. Click again to cycle through overlapping parts.", 12, 667, 307, 80);
    widget(ControlsList, L"LISTBOX", L"", 12, 226, 307, 206,
           LBS_NOTIFY | LBS_NOINTEGRALHEIGHT | WS_BORDER | WS_VSCROLL | WS_HSCROLL);
    SendMessage(ctrl(ControlsList), LB_SETHORIZONTALEXTENT, 600, 0);
    button(NewControl, L"New", 12, 437, 66);
    button(CloneControl, L"Duplicate", 81, 437, 96);
    button(DeleteControl, L"Delete", 180, 437, 69);
    button(ControlXML, L"XML...", 252, 437, 67);
    widget(Slider, TRACKBAR_CLASSW, L"", 12, 473, 307, 33, TBS_NOTICKS);
    SendMessage(ctrl(Slider), TBM_SETRANGE, TRUE, MAKELPARAM(0, 2000));
    widget(RangeLabel, L"STATIC", L"Min              Input             Max", 12, 508, 305, 22);
    for (int i : {Lower, InputValue, Upper})
        widget(i, L"EDIT", L"", i == Lower ? 12 : i == Upper ? 170 : 89, 530, 74, 26, WS_BORDER | ES_AUTOHSCROLL);
    button(TestValue, L"Test", 248, 529, 71);
    button(StartMotion, L"Open", 12, 563, 55);
    button(StopMotion, L"Close", 69, 563, 55);
    button(ResetMotion, L"Reset", 255, 563, 64);
    button(PausePlay, L"Pause", 185, 563, 68);
    button(StepBack, L"<", 126, 563, 27);
    button(StepNext, L">", 155, 563, 27);
    widget(LinkLabel, L"STATIC", L"", 12, 600, 307, 21);
    widget(Members, L"COMBOBOX", L"", 12, 623, 190, 270, CBS_DROPDOWNLIST | WS_VSCROLL);
    SendMessage(ctrl(Members), CB_SETDROPPEDWIDTH, 330, 0);
    button(LinkMember, L"Link", 205, 622, 50);
    button(UnlinkMember, L"Unlink", 258, 622, 61);
    widget(Readout, L"STATIC", L"", 12, 662, 305, 105);
    widget(GridTitle, L"STATIC", L"PROPERTIES", 345, 56, 340, 24, SS_ENDELLIPSIS, true);
    auto grid =
        widget(Grid, WC_LISTVIEWW, L"", 345, 86, 341, 540, LVS_REPORT | LVS_SINGLESEL | LVS_SHOWSELALWAYS | WS_BORDER);
    ListView_SetExtendedListViewStyle(grid,
                                      LVS_EX_FULLROWSELECT | LVS_EX_DOUBLEBUFFER | LVS_EX_LABELTIP);
    for (int i = 0; i < 2; i++)
    {
        LVCOLUMNW col{};
        col.mask = LVCF_WIDTH | LVCF_TEXT;
        col.cx = i ? 132 : 187;
        col.pszText = const_cast<wchar_t *>(i ? L"Value" : L"Property");
        SendMessageW(grid, LVM_INSERTCOLUMNW, i, (LPARAM)&col);
    }
    widget(KeyLabel, L"STATIC", L"", 345, 650, 340, 46);
    widget(PropertyValue, L"EDIT", L"", 345, 700, 254, 29, WS_BORDER | ES_AUTOHSCROLL);
    button(UpdateValue, L"Apply", 605, 700, 80);
    auto cell = widget(InCell, L"EDIT", L"", 0, 0, 1, 1, WS_BORDER | ES_AUTOHSCROLL);
    ShowWindow(cell, SW_HIDE);
}
void beginCell()
{
    if (property < 0 || !props.fields.at(property).node)
        return;
    RECT rect{};
    auto list = ctrl(Grid);
    ListView_EnsureVisible(list, property, FALSE);
    if (!ListView_GetSubItemRect(list, property, 1, LVIR_BOUNDS, &rect))
        return;
    MapWindowPoints(list, w, (POINT *)&rect, 2);
    auto box = ctrl(InCell);
    SetWindowTextW(box, props.fields[property].value.c_str());
    SetWindowPos(box, HWND_TOP, rect.left, rect.top - 1, max(65L, rect.right - rect.left), rect.bottom - rect.top + 3,
                 SWP_SHOWWINDOW);
    SetFocus(box);
    SendMessage(box, EM_SETSEL, 0, -1);
}
void arrangePanels()
{
    ShowWindow(ctrl(InCell), SW_HIDE);
    sizeBrowser();
    const int h=height;
    auto moveControl=[&](int id,int x,int y,int width,int rows=29){
        MoveWindow(ctrl(id),x,y,width,rows,TRUE);
    };
    moveControl(GridTitle,split+12,62,342,21);
    moveControl(Grid,split+12,89,342,h-208);
    moveControl(KeyLabel,split+12,h-107,342,50);
    moveControl(PropertyValue,split+12,h-46,254);
    moveControl(UpdateValue,split+272,h-46,82);

    moveControl(80,12,59,307,18);
    for(int i=0;i<Types;i++)
        moveControl(Layers+i,12+155*(i%2),78+24*(i/2),152,22);
    moveControl(81,12,245,307,18);
    moveControl(Category,12,265,151,244);
    moveControl(Motor,168,265,151,215);
    moveControl(List,12,296,307,h-610);
    moveControl(Add,12,h-307,59);
    moveControl(Copy,75,h-307,92);
    moveControl(Remove,171,h-307,70);
    moveControl(Edit,245,h-307,74);
    moveControl(82,12,h-265,154,21);
    moveControl(Units,172,h-270,147,100);
    moveControl(83,12,h-241,307,18);
    for(int i=0;i<6;i++)
        moveControl(Values+i,12+i%3*104,h-201+i/3*48,99,25);
    moveControl(84,12,h-220,307,18);
    moveControl(85,12,h-172,307,18);
    moveControl(Apply,12,h-122,83);
    moveControl(Grab,99,h-122,102);
    moveControl(Rotate,205,h-122,114);
    moveControl(FrameItem,12,h-89,103);
    moveControl(Fields,119,h-89,200);
    moveControl(Status,12,h-54,307,52);

    moveControl(Search,12,245,307,27);
    moveControl(Tree,12,280,307,h-419);
    moveControl(FromNode,12,h-131,175);
    moveControl(FocusNode,192,h-131,127);
    moveControl(NodeHint,12,h-91,307,82);

    // Variable list height absorbs the resize. Playback and linking tools
    // stay anchored together below it on all three animation pages.
    moveControl(ControlsList,12,245,307,h-593);
    moveControl(NewControl,12,h-341,66);
    moveControl(CloneControl,81,h-341,96);
    moveControl(DeleteControl,180,h-341,69);
    moveControl(ControlXML,252,h-341,67);
    moveControl(Slider,12,h-305,307,33);
    moveControl(RangeLabel,12,h-270,307,20);
    moveControl(Lower,12,h-248,74,26);
    moveControl(InputValue,89,h-248,74,26);
    moveControl(Upper,170,h-248,74,26);
    moveControl(TestValue,248,h-249,71);
    moveControl(StartMotion,12,h-215,55);
    moveControl(StopMotion,69,h-215,55);
    moveControl(StepBack,126,h-215,27);
    moveControl(StepNext,155,h-215,27);
    moveControl(PausePlay,185,h-215,68);
    moveControl(ResetMotion,255,h-215,64);
    moveControl(LinkLabel,12,h-178,307,20);
    moveControl(Members,12,h-155,190,270);
    moveControl(LinkMember,205,h-156,50);
    moveControl(UnlinkMember,258,h-156,61);
    moveControl(Readout,12,h-116,307,108);
}
void showField(int i)
{
    ShowWindow(ctrl(InCell), SW_HIDE);
    property = i;
    bool valid = i >= 0 && i < int(props.fields.size());
    bool editable = valid && bool(props.fields[i].node);
    EnableWindow(ctrl(PropertyValue), editable);
    EnableWindow(ctrl(UpdateValue), editable);
    SetWindowTextW(ctrl(KeyLabel), valid ? props.fields[i].key.c_str() : L"Select a property to edit its value.");
    SetWindowTextW(ctrl(PropertyValue), valid ? props.fields[i].value.c_str() : L"");
}
bool showSourceCoordinates=false;

// Preserve non-coordinate fields on the selected object. XML axes are
// optional even when the selected node is the position element itself.
void positionFields(Item &point)
{
    auto source=point.coordinate;
    if(!source)return;
    bool attribute=source->nodeType==dom::NODE_ATTRIBUTE;
    vector<pair<Node,wstring>> raw;
    if(attribute)
        raw.push_back({source,L"XML @At (m, forward left up)"});
    else
        for(auto [axis,label]:{pair{L"X",L"XML X right (ft)"},pair{L"Y",L"XML Y up (ft)"},pair{L"Z",L"XML Z forward (ft)"}})
            if(auto child=get(source,axis))raw.push_back({child,label});
    erase_if(props.fields,[&](const auto &field){
        return field.edit==Properties::Field::Edit::Source &&
               any_of(raw.begin(),raw.end(),[&](const auto &entry){return entry.first==field.node;});
    });
    if(showSourceCoordinates)
        for(auto &[node,label]:raw)
            props.fields.push_back({node,label,str(node->text)});
}

void grid()
{
    bool was = syncing;
    syncing = true;
    auto list = ctrl(Grid);
    SendMessage(list, WM_SETREDRAW, FALSE, 0);
    ListView_DeleteAllItems(list);
    props.fields.clear();
    auto n = inspected();
    wstring title = L"PROPERTIES";
    if (n)
    {
        if (browsing())
        {
            if(page==Definition&&spatialItem()){
                auto v=spatialItem()->pos*displayUnits::length();
                using Edit = Properties::Field::Edit;
                auto add=[&](wstring label,double value,Edit kind){
                    auto unit=kind>=Edit::Pitch?L" (deg)":displayUnits::imperial?L" (ft)":L" (m)";
                    props.fields.push_back({canMove()?n:Node{},label+unit,fmt(value),L"",kind});
                };
                add(L"Vehicle X forward",v.x,Edit::Forward);
                add(L"Vehicle Y left",v.y,Edit::Left);
                add(L"Vehicle Z up",v.z,Edit::Up);
                auto point=spatialItem();
                if(canRotateMount()){
                    add(L"Pitch up",-point->angles.y,Edit::Pitch);
                    add(L"Yaw right",-point->angles.z,Edit::Yaw);
                    add(L"Roll",point->angles.x,Edit::Roll);
                }
            }
            browser.fields(props, n);
            if(page==Definition && spatialItem())positionFields(*spatialItem());
        }
        else
            props.scan(n);
        title += L"   /   " + str(n->nodeName);
    }
    else if (page == Hierarchy && d.doc && view.selectedNode >= 0)
    {
        int i = view.selectedNode;
        auto &rig = *d.model.native;
        auto &node = rig.nodes.at(i);
        auto field = [&](wstring name, wstring value) { props.fields.push_back({{}, name, value}); };
        auto dimensions = [](V v) {
            return fmt(round(v.x * 10000) / 10000) + L", " + fmt(round(v.y * 10000) / 10000) + L", " +
                   fmt(round(v.z * 10000) / 10000);
        };
        title += L"   /   FBX node";
        field(L"Name", wide(node.name));
        field(L"Mesh", d.meshes.at(node.mesh).filename().wstring());
        field(L"Mesh index", to_wstring(node.mesh));
        field(L"Parent", node.parent < 0 ? L"Root" : wide(rig.nodes.at(node.parent).name));
        field(L"Source vertices", to_wstring(node.vertices));
        field(L"Source faces", to_wstring(node.faces));
        size_t triangles = 0, children = 0;
        for (auto &b : rig.batches)
            if (b.node == i)
                triangles += b.count / 3;
        for (auto &other : rig.nodes)
            if (other.parent == i)
                children++;
        field(L"Triangles", to_wstring(triangles));
        field(L"Children", to_wstring(children));
        wstring lengthUnit = displayUnits::imperial ? L" (ft)" : L" (m)";
        field(L"Pivot XYZ" + lengthUnit, dimensions(node.pivot * displayUnits::length()));
        auto b = nodeBounds(d, i);
        if (b.valid())
        {
            V size = b.hi - b.lo;
            wstring units = node.mesh >= rig.bodyCount ? L" (normalized)" : lengthUnit;
            if (node.mesh < rig.bodyCount)
                size = size * displayUnits::length();
            field(L"Size X" + units, fmt(size.x));
            field(L"Size Y" + units, fmt(size.y));
            field(L"Size Z" + units, fmt(size.z));
        }
        for (auto &s : rig.sections)
            if (find(s.nodes.begin(), s.nodes.end(), i) != s.nodes.end())
                field(L"Bound section", wide(s.name));
    }
    else if (d.doc && page == Components)
    {
        title += L"   /   Vehicle";
        auto attrs = d.root()->attributes;
        for (long i = 0; i < attrs->length; i++)
        {
            Node a = attrs->item[i];
            auto k = str(a->nodeName);
            if (!k.starts_with(L"xmlns"))
                props.fields.push_back({a, k, str(a->text)});
        }
    }
    SetWindowTextW(ctrl(GridTitle), title.c_str());
    int row = props.fields.empty() ? -1 : 0;
    for (int i = 0; i < int(props.fields.size()); i++)
    {
        auto &f = props.fields[i];
        if (f.key == fieldName)
            row = i;
        LVITEMW item{};
        item.mask = LVIF_TEXT;
        item.iItem = i;
        item.pszText = f.key.data();
        SendMessageW(list, LVM_INSERTITEMW, 0, (LPARAM)&item);
        item.iSubItem = 1;
        item.pszText = f.value.data();
        SendMessageW(list, LVM_SETITEMTEXTW, i, (LPARAM)&item);
    }
    if (row >= 0)
    {
        ListView_SetItemState(list, row, LVIS_SELECTED | LVIS_FOCUSED, LVIS_SELECTED | LVIS_FOCUSED);
        ListView_EnsureVisible(list, row, FALSE);
    }
    showField(row);
    SendMessage(list, WM_SETREDRAW, TRUE, 0);
    InvalidateRect(list, nullptr, TRUE);
    syncing = was;
}
void nodeSelect(int index)
{
    view.selectedNode = index;
    EnableWindow(ctrl(FromNode), index >= 0 && d.model.native->nodes.at(index).mesh < d.model.native->bodyCount);
    EnableWindow(ctrl(FocusNode), index >= 0);
    syncing = true;
    auto handle = index < 0 ? nullptr : treeItems.at(index);
    TreeView_SelectItem(ctrl(Tree), handle);
    if (handle)
        TreeView_EnsureVisible(ctrl(Tree), handle);
    syncing = false;
    grid();
    redraw();
}
void fillTree()
{
    auto tree = ctrl(Tree);
    SendMessage(tree, WM_SETREDRAW, FALSE, 0);
    TreeView_DeleteAllItems(tree);
    treeItems.clear();
    auto insert = [&](HTREEITEM parent, wstring name, int id) {
        TVINSERTSTRUCTW item{};
        item.hParent = parent;
        item.hInsertAfter = TVI_LAST;
        item.item.mask = TVIF_TEXT | TVIF_PARAM;
        item.item.lParam = id;
        item.item.pszText = name.data();
        return (HTREEITEM)SendMessageW(tree, TVM_INSERTITEMW, 0, (LPARAM)&item);
    };
    if (d.doc)
    {
        vector<HTREEITEM> roots;
        for (auto &path : d.meshes)
            roots.push_back(insert(TVI_ROOT, path.filename().wstring(), -1));
        for (auto &n : d.model.native->nodes)
        {
            auto parent = n.parent < 0 ? roots.at(n.mesh) : treeItems.at(n.parent);
            treeItems.push_back(insert(parent, n.name.empty() ? L"(scene root)" : wide(n.name), int(treeItems.size())));
        }
        for (auto root : roots)
            TreeView_Expand(tree, root, TVE_EXPAND);
        for (size_t i = 0; i < treeItems.size(); i++)
            if (d.model.native->nodes[i].parent < 0)
                TreeView_Expand(tree, treeItems[i], TVE_EXPAND);
    }
    SendMessage(tree, WM_SETREDRAW, TRUE, 0);
    InvalidateRect(tree, nullptr, TRUE);
    if (view.selectedNode >= int(treeItems.size()))
        view.selectedNode = -1;
    nodeSelect(view.selectedNode);
}
bool canTest()
{
    return page >= Sections && page <= Actuators && d.doc && d.controlError.empty() && inspected();
}
void showTest(double dt = 0)
{
    if (!canTest())
    {
        SetWindowTextW(ctrl(Readout), d.controlError.empty() ? L"Select a control to begin." : d.controlError.c_str());
        return;
    }
    auto &r = *d.model.native;
    int i = selection[page];
    wstring summary;
    d.previewRig(page, i, sample, dt);
    if (page == Actuators)
    {
        auto &a = r.actuators.at(i);
        sample = a.value;
        for (auto &motion : r.actuators)
            if (motion.target != motion.value)
                summary += wide(motion.name) + L"  " + fmt(round(motion.value * 1000) / 1000) + L"   ";
        playing =
            any_of(r.actuators.begin(), r.actuators.end(), [](auto &a) { return a.rate > 0 && a.value != a.target; });
        if (!playing)
            summary = L"At rest   /   " + fmt(sample);
    }
    else if (page == Sections)
    {
        auto &s = r.sections.at(i);
        summary = wide(s.behavior) + L"   " + (s.active ? fmt(s.value * s.visualScale) : L"outside input range") +
                  L"\n" + to_wstring(s.nodes.size()) + L" bound nodes   /   " + wide(s.target);
    }
    else
    {
        auto &g = r.groups.at(i);
        summary = to_wstring(g.links.size()) + L" sections   /   " + wide(g.source) + L"\n";
        for (auto &link : g.links)
            summary += wide(r.sections.at(link.section).name) + L"   ";
    }
    SetWindowTextW(ctrl(Readout), summary.c_str());
    SetWindowTextW(ctrl(InputValue), fmt(sample).c_str());
    SendMessage(ctrl(Slider), TBM_SETPOS, TRUE, LPARAM(2000 * clamp((sample - low) / (high - low), 0., 1.)));
    redraw();
}
void sampleValue(double x)
{
    if (!canTest())
        return;
    sample = x;
    playing = false;
    if (page == Actuators)
    {
        auto &r = *d.model.native;
        for (auto &a : r.actuators)
            a.target = a.value;
        auto &a = r.actuators.at(selection[page]);
        a.target = a.value = x;
    }
    showTest();
}
void tester()
{
    paused = false;
    SetWindowTextW(ctrl(PausePlay), L"Pause");
    playing = false;
    low = -1;
    high = 1;
    sample = 0;
    if (d.doc)
        d.resetPose();
    if (canTest())
    {
        auto &r = *d.model.native;
        int i = selection[page];
        if (page == Actuators)
        {
            auto &a = r.actuators.at(i);
            sample = a.value;
            low = min(a.shut, a.open);
            high = max(a.shut, a.open);
            if (high == low)
                high = low + 1;
        }
        else if (page == Sections)
        {
            auto &s = r.sections.at(i);
            if (s.range && s.from < s.to)
            {
                low = s.from;
                high = s.to;
            }
            else if (s.gain != 0 && s.exponent == 1 && !s.squared)
            {
                double x = (s.low - s.offset) / s.gain - s.pre, y = (s.high - s.offset) / s.gain - s.pre;
                if (max(abs(x), abs(y)) <= 10000 && x != y)
                {
                    low = min(x, y);
                    high = max(x, y);
                }
            }
            sample = clamp(0., low, high);
        }
    }
    SetWindowTextW(ctrl(Lower), fmt(low).c_str());
    SetWindowTextW(ctrl(Upper), fmt(high).c_str());
    for (int id : {Lower, Upper, Slider, InputValue, TestValue, StartMotion, StopMotion, StepBack, StepNext,
                   ResetMotion, PausePlay})
        EnableWindow(ctrl(id), canTest());
    for (int id : {ControlXML, DeleteControl, CloneControl, LinkMember, UnlinkMember})
        EnableWindow(ctrl(id), bool(inspected()));
    SendMessage(ctrl(Members), CB_RESETCONTENT, 0, 0);
    if (page > Sections)
    {
        for (auto n : entries(d, page - 1))
        {
            auto name = controlName(n, page - 1);
            if (!name.empty())
                SendMessageW(ctrl(Members), CB_ADDSTRING, 0, (LPARAM)name.c_str());
        }
        SendMessage(ctrl(Members), CB_SETCURSEL, 0, 0);
    }
    showTest();
    grid();
    redraw();
}
void panelsRefresh()
{
    syncing = true;
    playing = false;
    for (int i = 0; i < 5; i++)
        SendMessage(ctrl(Tab + i), BM_SETCHECK, page == i, 0);
    SendMessage(ctrl(CommandTab), BM_SETCHECK, page == Commands, 0);
    SendMessage(ctrl(PlacementTab), BM_SETCHECK, page==Placement,0);
    SendMessage(ctrl(DefinitionTab), BM_SETCHECK, page == Definition, 0);
    for (int id : ids)
    {
        if (id==PlacementTab || id == CommandTab || id == DefinitionTab || id >= Layers && id < Layers + Types || id == 80 || id >= GridTitle && id <= UpdateValue ||
            id >= Tab && id < Tab + 5)
            continue;
        bool show = page == Components && id!=NavMove && id!=NavFrame && id!=NavRotate;
        if (id == Motor)
            show = show && category == Jet;
        if (id >= Tree)
        {
            show = (id <= FocusNode || id == Search || id == NodeHint) ? page == Hierarchy : page >= Sections;
            if (id == LinkLabel || id == Members || id == LinkMember || id == UnlinkMember)
                show = page > Sections;
            if (id == InCell)
                show = false;
            if (id == StartMotion || id == StopMotion || id == StepBack || id == StepNext || id == PausePlay)
                show = page == Actuators;
        }
        if(page==Placement || id>PlacementTab)show=page==Placement && id>PlacementTab;
        else if (id >= NavFind)
            show = browsing() && (page == Commands || id <= NavDelete || (id >= NavXML && id <= NavStatus));
        else if (browsing())
            show = false;
        ShowWindow(ctrl(id), show ? SW_SHOW : SW_HIDE);
    }
    if(page==Placement)refreshPlacement();
    else if (browsing())
        refreshBrowser();
    else if (page == Hierarchy)
        fillTree();
    else if (page >= Sections)
    {
        controls = entries(d, page);
        SendMessage(ctrl(ControlsList), LB_RESETCONTENT, 0, 0);
        for (auto n : controls)
        {
            auto name = controlName(n, page);
            if (name.empty())
                name = L"[" + text(n, L"@Source") + L"]";
            SendMessageW(ctrl(ControlsList), LB_ADDSTRING, 0, (LPARAM)name.c_str());
        }
        int &i = selection[page];
        i = controls.empty() ? -1 : clamp(i, 0, int(controls.size()) - 1);
        SendMessage(ctrl(ControlsList), LB_SETCURSEL, i, 0);
        SetWindowTextW(ctrl(LinkLabel), page == Groups ? L"Section membership" : L"Group membership");
        EnableWindow(ctrl(NewControl), d.doc && (page != Sections || view.selectedNode >= 0));
        tester();
    }
    else
        grid();
    syncing = false;
}

void switchPage(int index)
{
    if (tool)
        finish(false);
    if (pending)
        command(Apply, 0);
    if (d.doc)
        d.resetPose();
    controls.clear();
    placementTool=0;
    view.moveGizmo=false;view.hoverAxis=0;framing.since=0;
    page = index;
    fieldName.clear();
    refresh();
    if(page==Placement)framePlacement();
    SetFocus(w);
}
void editPanel(int id)
{
    if (!d.doc)
        return;
    int oldPage = page;
    int target = id == FromNode ? Sections : page;
    auto n = inspected();
    wstring xml;
    if (id == ControlXML)
    {
        if (!n)
            return;
        xml = str(n->xml);
        if (DialogBoxParamW(GetModuleHandleW(nullptr), MAKEINTRESOURCEW(101), w, xmlDialog, (LPARAM)&xml) != IDOK)
            return;
    }
    auto before = snapshot();
    auto previousError = d.controlError;
    try
    {
        auto oldName = n && page >= Sections && page<=Actuators ? controlName(n, page) : L"";
        if (id == UpdateValue)
        {
            auto &field = props.fields.at(property);
            if (!field.node)
                return;
            fieldName = field.key;
            auto v = windowText(ctrl(PropertyValue));
            if (field.value == v)
                return;
            field.node->text = v.c_str();
        }
        else if (id == DeleteControl)
        {
            if (MessageBoxW(w, L"Delete this control?", L"Delete", MB_OKCANCEL | MB_ICONWARNING) != IDOK)
                return;
            references(d, page, oldName, L"");
            n->parentNode->removeChild(n);
        }
        else if (id == ControlXML)
        {
            auto parsed = parse(xml);
            Node replacement = parsed->documentElement;
            if (str(n->nodeName) != str(replacement->nodeName))
                throw runtime_error("Keep the same element type.");
            n->parentNode->replaceChild(replacement, n);
            n = replacement;
        }
        else if (id == LinkMember || id == UnlinkMember)
        {
            auto key = windowText(ctrl(Members));
            if (key.empty())
                throw runtime_error("Select a named member first.");
            membership(n, page, key, id == LinkMember);
        }
        else
        {
            createControl(d, target, view.selectedNode, id == CloneControl ? n : Node{});
            selection[target] = int(entries(d, target).size()) - 1;
        }
        if ((id == UpdateValue || id == ControlXML) && page >= Sections && page<=Actuators)
            references(d, page, oldName, controlName(n, page));
        d.rebuild();
        if (previousError.empty() && !d.controlError.empty())
            throw runtime_error(fleet::utf8(d.controlError.c_str()));
        page = target;
        done(move(before));
    }
    catch (...)
    {
        page = oldPage;
        restore(before);
        refresh();
        throw;
    }
}
void panelCommand(int id, int event)
{
    if (syncing)
        return;
    if(id>=PlacementTab){placementAction(id,event);return;}
    if (id >= CommandTab || (id == UpdateValue && browsing()))
    {
        browserAction(id, event);
        return;
    }
    if (id >= Tab && id < Tab + 5)
    {
        switchPage(id - Tab);
        return;
    }
    if (id == InCell)
    {
        if (event == EN_KILLFOCUS)
            ShowWindow(ctrl(InCell), SW_HIDE);
        return;
    }
    if (id == Search && event == EN_CHANGE && d.doc)
    {
        auto search = windowText(ctrl(Search));
        if (search.empty())
            return;
        for (int i = 0; i < int(treeItems.size()); i++)
            if (StrStrIW(wide(d.model.native->nodes[i].name).c_str(), search.c_str()))
            {
                nodeSelect(i);
                break;
            }
    }
    if (id == UpdateValue || id == FromNode || (id >= NewControl && id <= ControlXML) || id == LinkMember ||
        id == UnlinkMember)
    {
        editPanel(id);
        return;
    }
    if (id == FocusNode && view.selectedNode >= 0)
    {
        auto b = nodeBounds(d, view.selectedNode);
        if (b.valid() && d.model.native->nodes.at(view.selectedNode).mesh < d.model.native->bodyCount)
        {
            frame((b.lo+b.hi)*.5,max(.25,(b.hi-b.lo).length()*1.65));
        }
    }
    if (id == ControlsList && event == LBN_SELCHANGE)
    {
        selection[page] = int(SendMessage(ctrl(id), LB_GETCURSEL, 0, 0));
        fieldName.clear();
        tester();
    }
    if (!canTest())
        return;
    if (id == ResetMotion)
        tester();
    if (id == PausePlay)
    {
        paused = !paused;
        lastTick = GetTickCount64();
        SetWindowTextW(ctrl(PausePlay), paused ? L"Resume" : L"Pause");
    }
    if (id == TestValue)
    {
        auto read = [&](int key) {
            return fleet::legacy::number(fleet::utf8(windowText(ctrl(key)).c_str()), "test value");
        };
        double a = read(Lower), b = read(Upper), x = read(InputValue);
        if (!(a < b))
            throw runtime_error("Maximum must exceed minimum.");
        low = a;
        high = b;
        sampleValue(x);
    }
    if (page == Actuators && (id == StartMotion || id == StopMotion || id == StepBack || id == StepNext))
    {
        auto &a = d.model.native->actuators.at(selection[page]);
        paused = false;
        SetWindowTextW(ctrl(PausePlay), L"Pause");
        a.command(id == StartMotion  ? "ActuatorOpenTrigger"
                  : id == StopMotion ? "ActuatorCloseTrigger"
                  : id == StepNext   ? "ActuatorNextTrigger"
                                     : "ActuatorPreviousTrigger");
        lastTick = GetTickCount64();
        showTest();
    }
}
void tickPlayback()
{
    if (!playing || paused || page != Actuators || !canTest())
        return;
    auto now = GetTickCount64();
    double dt = min(.1, (now - lastTick) * .001);
    lastTick = now;
    if (dt > 0)
        showTest(dt);
}
void notifyPanel(NMHDR *header)
{
    if (syncing || !header)
        return;
    if(header->code==NM_DBLCLK&&((header->idFrom==NavTree&&page==Definition&&canMove())||
                                  (header->idFrom==Tree&&page==Hierarchy))){
        frameSelection();return;
    }
    if (header->idFrom == NavTree && browsing() &&
        (header->code == TVN_ITEMEXPANDINGW || header->code == TVN_ITEMEXPANDINGA))
    {
        auto *info = (NMTREEVIEWW *)header;
        if (info->action == TVE_EXPAND)
            insertChildren(int(info->itemNew.lParam));
        return;
    }
    if (header->idFrom == NavTree && browsing() && (header->code == TVN_SELCHANGEDW || header->code == TVN_SELCHANGEDA))
    {
        auto *info = (NMTREEVIEWW *)header;
        navSelect(int(info->itemNew.lParam));
        return;
    }
    if (header->idFrom == Tree && page == Hierarchy &&
        (header->code == TVN_SELCHANGEDW || header->code == TVN_SELCHANGEDA))
    {
        auto *info = (NMTREEVIEWW *)header;
        nodeSelect(int(info->itemNew.lParam));
    }
    if (header->idFrom == Grid)
    {
        if (header->code == LVN_ITEMCHANGED)
        {
            auto *info = (NMLISTVIEW *)header;
            if (info->uNewState & LVIS_SELECTED)
                showField(info->iItem);
        }
        else if (header->code == NM_DBLCLK)
        {
            beginCell();
        }
    }
}
