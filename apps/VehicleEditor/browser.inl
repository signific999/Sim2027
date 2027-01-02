// Inspector extensions for the command-only and whole-document trees.
VehicleTree browser;
Node navFocus;
#include "input_actions.inl"
bool browsing() const
{
    return page == Commands || page == Definition;
}
void makeBrowser()
{
    for (int i = 0; i < 3; i++)
    {
        widget(i==2?PlacementTab:CommandTab + i, L"BUTTON", i==2 ? L"Placement" : i ? L"Vehicle tree" : L"Commands", 12 + 104*i, 208, 99, 28,
               BS_PUSHLIKE | BS_AUTOCHECKBOX);
    }
    widget(NavFind, L"EDIT", L"", 12, 225, 244, 27, WS_BORDER | ES_AUTOHSCROLL);
    SendMessageW(ctrl(NavFind), EM_SETCUEBANNER, TRUE, (LPARAM)L"Find name, key, function or value");
    button(NavNext, L"Next", 259, 224, 60);
    widget(NavTree, WC_TREEVIEWW, L"", 12, 259, 307, 310,
           TVS_HASLINES | TVS_HASBUTTONS | TVS_LINESATROOT | TVS_SHOWSELALWAYS | WS_BORDER);
    button(NavNew, L"New", 12, 575, 61);
    button(NavChild, L"Second key", 77, 575, 100);
    button(NavCopy, L"Copy", 181, 575, 63);
    button(NavDelete, L"Delete", 248, 575, 71);
    widget(ArgValue, L"EDIT", L"", 12, 610, 307, 27, WS_BORDER | ES_AUTOHSCROLL);
    SendMessageW(ctrl(ArgValue), EM_SETCUEBANNER, TRUE, (LPARAM)L"New argument value");
    widget(ArgScope, L"COMBOBOX", L"", 12, 611, 105, 170, CBS_DROPDOWNLIST);
    for (auto label : argLabels)
        SendMessageW(ctrl(ArgScope), CB_ADDSTRING, 0, (LPARAM)label);
    SendMessage(ctrl(ArgScope), CB_SETCURSEL, 0, 0);
    button(ArgAdd, L"+ Argument", 121, 610, 103);
    button(ArgDrop, L"Remove", 228, 610, 91);
    button(NavXML, L"Edit XML...", 12, 647, 115);
    button(NavJump, L"Show in vehicle tree", 131, 647, 188);
    button(NavRotate,L"Rotate R",88,647,77);
    button(NavMove,L"Move  G",131,647,91);
    button(NavFrame,L"Frame  F",228,647,91);
    widget(NavStatus, L"STATIC", L"", 12, 686, 307, 90);
}
void sizeBrowser()
{
    int y = height - 216;
    int offset = page == Commands ? 34 : -35;
    SetWindowTextW(ctrl(NavNew), page == Commands ? L"New" : L"Add");
    SetWindowTextW(ctrl(NavChild), page == Commands ? L"Second key" : L"Move up");
    SetWindowTextW(ctrl(NavCopy), page == Commands ? L"Copy" : L"Down");
    MoveWindow(ctrl(NavFind),12,245,244,27,TRUE);
    MoveWindow(ctrl(NavNext),259,244,60,29,TRUE);
    MoveWindow(ctrl(NavTree),12,280,307,y-offset-287,TRUE);
    for (auto [id, x, width] :
         {array<int, 3>{NavNew, 12, 61}, {NavChild, 77, 100}, {NavCopy, 181, 63}, {NavDelete, 248, 71}})
        MoveWindow(ctrl(id), x, y - offset, width, 29, TRUE);
    MoveWindow(ctrl(ArgValue), 12, y + 1, 307, 27, TRUE);
    MoveWindow(ctrl(ArgScope), 12, y + 36, 105, 170, TRUE);
    MoveWindow(ctrl(ArgAdd), 121, y + 35, 103, 29, TRUE);
    MoveWindow(ctrl(ArgDrop), 228, y + 35, 91, 29, TRUE);
    MoveWindow(ctrl(NavXML), 12, y + 71, spatialItem() ? 74 : 115, 29, TRUE);
    MoveWindow(ctrl(NavJump), 131, y + 71, 188, 29, TRUE);
    MoveWindow(ctrl(NavRotate),163,y+71,78,29,TRUE);
    MoveWindow(ctrl(NavMove),89,y+71,71,29,TRUE);
    MoveWindow(ctrl(NavFrame),244,y+71,75,29,TRUE);
    MoveWindow(ctrl(NavStatus), 12, y + 109, 307, 99, TRUE);
}
void navDetails()
{
    Node n = browser.selected();
    bool cmd = isCommand(n);
    EnableWindow(ctrl(NavNew), bool(d.doc));
    for (int id : {NavChild, NavCopy, NavDelete, ArgScope, ArgAdd, ArgDrop, ArgValue})
        EnableWindow(ctrl(id), cmd);
    bool item = page == Definition && n && browser.collection(n->parentNode);
    bool list = page == Definition && browser.collection(n);
    if (page == Definition)
    {
        EnableWindow(ctrl(NavNew), item || list);
        EnableWindow(ctrl(NavChild), item && get(n, L"preceding-sibling::*[1]"));
        EnableWindow(ctrl(NavCopy), item && get(n, L"following-sibling::*[1]"));
        EnableWindow(ctrl(NavDelete), item);
    }
    EnableWindow(ctrl(NavXML), bool(n));
    bool inCommands = n && get(n, L"ancestor-or-self::Commands");
    EnableWindow(ctrl(NavJump), page == Commands || inCommands);
    SetWindowTextW(ctrl(NavJump), page == Commands ? L"Show in vehicle tree" : L"Show in commands");
    wstring info;
    if (!n)
        info = d.doc ? L"No commands. Use New to add the first binding." : L"Open a .veh file.";
    else
    {
        for (int i = browser.active; i >= 0; i = browser.rows[i].parent)
        {
            auto &row = browser.rows[i];
            wstring part = isCommand(row.node) ? text(row.node, L"@Id") : str(row.node->nodeName);
            info = part + (info.empty() ? L"" : L" / " + info);
        }
        if (item || list)
            info += str(n->nodeName) == L"XMLGearRatio" || str(n->nodeName) == L"GearRatios"
                        ? L"\nAdd copies a ratio. Moving or deleting gears renumbers them in order."
                        : L"\nAdd copies the selected or last item. Review names and references after editing.";
        else if (cmd)
        {
            info += L"\nModifiers: None, Shift, Control, Alt (space separated). Select an argument row to remove it.";
        }
        else if (page == Commands)
            info += L"\nSelect a command to edit its binding and arguments.";
        else
            info += L"\nExpand to inspect children. Edit XML for nested or structural changes.";
    }
    if(page==Definition && n && (n==d.root() || actionRow(n))){
        SetWindowTextW(ctrl(NavJump),L"Input actions...");
        EnableWindow(ctrl(NavJump),TRUE);
        if(actionRow(n))
            info=L"Choose Input actions to assign a function. Delete removes an override. None disables an action. Physical bindings belong to the pilot.";
    }
    SetWindowTextW(ctrl(NavStatus), info.c_str());
    spatialSelect();
    grid();
}
void insertRow(int i)
{
    auto &r = browser.rows.at(i);
    if (r.handle)
        return;
    TVINSERTSTRUCTW t{};
    t.hInsertAfter = TVI_LAST;
    t.hParent = r.parent < 0 ? TVI_ROOT : browser.rows[r.parent].handle;
    t.item.mask = TVIF_TEXT | TVIF_PARAM | TVIF_CHILDREN;
    t.item.pszText = r.label.data();
    t.item.lParam = i;
    t.item.cChildren = !r.children.empty();
    r.handle = (HTREEITEM)SendMessageW(ctrl(NavTree), TVM_INSERTITEMW, 0, (LPARAM)&t);
}
void insertChildren(int i)
{
    for (int k : browser.rows.at(i).children)
        insertRow(k);
}
void restoreBranches(int i)
{
    auto &r = browser.rows.at(i);
    if (!r.children.empty() && (r.parent < 0 || browser.expanded[browser.commands].count(r.path)))
    {
        insertChildren(i);
        TreeView_Expand(ctrl(NavTree), r.handle, TVE_EXPAND);
        for (int child : r.children)
            restoreBranches(child);
    }
}
void navSelect(int i)
{
    if (i < 0 || i >= int(browser.rows.size()))
        return;
    if (i != browser.active)
    {
        fieldName.clear();
        SetWindowTextW(ctrl(ArgValue), L"");
    }
    browser.choose(i);
    vector<int> ancestors;
    for (int j = browser.rows[i].parent; j >= 0; j = browser.rows[j].parent)
        ancestors.push_back(j);
    for (auto it = ancestors.rbegin(); it != ancestors.rend(); ++it)
    {
        insertChildren(*it);
        TreeView_Expand(ctrl(NavTree), browser.rows[*it].handle, TVE_EXPAND);
    }
    auto h = browser.rows[i].handle;
    bool was = syncing;
    syncing = true;
    TreeView_SelectItem(ctrl(NavTree), h);
    TreeView_EnsureVisible(ctrl(NavTree), h);
    syncing = was;
    navDetails();
}
void navigateFind(bool next)
{
    browser.query[browser.commands] = windowText(ctrl(NavFind));
    if (browser.query[browser.commands].empty())
    {
        navDetails();
        return;
    }
    int i = browser.findNext(next);
    if (i >= 0)
    {
        navSelect(i);
        if (page == Definition)
        {
            auto term = browser.query[0].c_str();
            for (int row = 0; row < int(props.fields.size()); ++row)
            {
                auto &field = props.fields[row];
                if (StrStrIW(field.value.c_str(), term) || StrStrIW(field.key.c_str(), term))
                {
                    auto list = ctrl(Grid);
                    ListView_SetItemState(list, row, LVIS_SELECTED | LVIS_FOCUSED, LVIS_SELECTED | LVIS_FOCUSED);
                    ListView_EnsureVisible(list, row, FALSE);
                    showField(row);
                    break;
                }
            }
        }
    }
    else
        SetWindowTextW(ctrl(NavStatus), L"No matches. Try another search.");
}
void refreshBrowser()
{
    sizeBrowser();
    auto tree = ctrl(NavTree);
    SendMessage(tree, WM_SETREDRAW, FALSE, 0);
    auto &old = browser.expanded[browser.commands];
    if (!browser.rows.empty())
    {
        old.clear();
        for (auto &r : browser.rows)
            if (r.handle && !r.children.empty() && TreeView_GetItemState(tree, r.handle, TVIS_EXPANDED) & TVIS_EXPANDED)
                old.insert(r.path);
    }
    TreeView_DeleteAllItems(tree);
    browser.build(d, page == Commands, navFocus);
    navFocus = nullptr;
    SetWindowTextW(ctrl(NavFind), browser.query[browser.commands].c_str());
    if (!browser.rows.empty())
    {
        insertRow(0);
        restoreBranches(0);
    }
    if (browser.active >= 0)
        navSelect(browser.active);
    else
        navDetails();
    SendMessage(tree, WM_SETREDRAW, TRUE, 0);
    SendMessage(tree, WM_HSCROLL, SB_LEFT, 0);
    InvalidateRect(tree, nullptr, TRUE);
}
// Keep bindings and the station name in the same undo transaction.
void renameStation(Node mount,const wstring &oldName)
{
    auto name=text(mount,L"@Name");
    if(name==oldName)return;
    if(name.find_first_not_of(L" \t\r\n")==wstring::npos)
        throw runtime_error("Enter a nonempty mount name.");
    auto mounts=mount->parentNode->selectNodes(L"XMLMountPoint");
    bool stillUsed=false;
    for(long i=0;i<mounts->length;++i){
        Node other=mounts->item[i];
        if(other==mount)continue;
        auto existing=text(other,L"@Name");
        if(existing==name)throw runtime_error("That mount name is already in use.");
        if(existing==oldName)stillUsed=true;
    }
    // When renaming a copied mount, leave the original's references alone.
    if(stillUsed || oldName.empty())return;
    auto refs=mount->parentNode->parentNode->selectNodes(L".//@MountName");
    for(long i=0;i<refs->length;++i){
        Node ref=refs->item[i];
        if(str(ref->text)==oldName)ref->text=name.c_str();
    }
}

void changePoint(Properties::Field::Edit kind,const wstring &input)
{
    using Edit=Properties::Field::Edit;
    auto point=spatialItem();
    if(!canMove() || (kind>=Edit::Pitch && !canRotateMount()))
        throw runtime_error("Select an editable point first.");
    wchar_t *end=nullptr;
    double value=wcstod(input.c_str(),&end);
    bool parsed=end!=input.c_str();
    while(iswspace(*end))++end;
    if(!parsed || *end || !isfinite(value))throw runtime_error("Enter a finite number.");
    const bool rotate=kind>=Edit::Pitch;
    if(!rotate)value/=displayUnits::length();
    switch(kind){
    case Edit::Forward: point->pos.x=value;break;
    case Edit::Left: point->pos.y=value;break;
    case Edit::Up: point->pos.z=value;break;
    case Edit::Pitch: point->angles.y=-value;break;
    case Edit::Yaw: point->angles.z=-value;break;
    case Edit::Roll: point->angles.x=value;break;
    default: throw runtime_error("Unknown coordinate.");
    }
    point->write(!rotate,rotate);
}

void editBrowser(int id)
{
    if (!d.doc)
        return;
    auto n = browser.selected();
    if (!n && id != NavNew)
        return;
    bool listEdit = page == Definition && id >= NavNew && id <= NavDelete;
    if (listEdit && !IsWindowEnabled(ctrl(id)))
        return;
    if (!listEdit && (id == ArgAdd || id == ArgDrop || id == NavChild || id == NavCopy || id == NavDelete) &&
        !isCommand(n))
        return;
    wstring xml;
    if (id == NavXML)
    {
        xml = str(n->xml);
        if (DialogBoxParamW(GetModuleHandleW(nullptr), MAKEINTRESOURCEW(101), w, xmlDialog, (LPARAM)&xml) != IDOK)
            return;
    }
    if (id == NavDelete &&
        MessageBoxW(w,
                    listEdit ? L"Delete the selected list item and its children?"
                             : L"Delete this binding and all of its second keys?",
                    listEdit ? L"Delete list item" : L"Delete command", MB_OKCANCEL | MB_ICONWARNING) != IDOK)
        return;
    auto before = snapshot();
    auto prev = d.controlError;
    try
    {
        bool station=page==Definition && n && str(n->nodeName)==L"XMLMountPoint";
        auto priorName=station?text(n,L"@Name"):wstring{};
        bool hadPreview=!d.model.native->stores.empty();
        int rigPage = -1;
        Node owner = n;
        if (n && str(n->nodeName) == L"Name" && str(n->parentNode->nodeName) == L"XMLActuator")
            owner = n->parentNode;
        if (owner)
            for (int i = Sections; i <= Actuators; i++)
                if (owner->parentNode == get(d.root(), rigPaths[i]))
                    rigPage = i;
        auto oldName = rigPage >= 0 ? controlName(owner, rigPage) : L"";
        if (id == UpdateValue)
        {
            if (property < 0)
                return;
            auto &f = props.fields.at(property);
            auto value = windowText(ctrl(PropertyValue));
            if (f.value == value)
                return;
            if(!f.node)return;
            if(f.edit==Properties::Field::Edit::Source)browser.change(f, value);
            else changePoint(f.edit,value);
            fieldName = f.key;
        }
        else if (listEdit)
        {
            using Action = VehicleTree::Action;
            n = browser.editList(n, id == NavNew     ? Action::Add
                                    : id == NavChild ? Action::Up
                                    : id == NavCopy  ? Action::Down
                                                     : Action::Remove);
            fieldName = str(n->nodeName) == L"XMLGearRatio" ? L"@Ratio" : L"";
            rigPage = -1;
        }
        else if (id == NavNew || id == NavChild || id == NavCopy)
        {
            Node parent;
            if (id == NavChild)
                parent = n;
            if (id == NavCopy)
            {
                auto ancestor = get(n, L"../..");
                if (isCommand(ancestor))
                    parent = ancestor;
            }
            n = addCommand(d, parent, id == NavCopy ? n : Node{});
            fieldName = L"@Id";
        }
        else if (id == NavDelete)
        {
            auto p = n->parentNode;
            p->removeChild(n);
            n = p->parentNode;
        }
        else if (id == ArgAdd)
        {
            int i = int(SendMessage(ctrl(ArgScope), CB_GETCURSEL, 0, 0));
            auto list = ensure(n, argPaths[i]);
            Node argument = list->appendChild(d.doc->createElement(L"string"));
            argument->text = windowText(ctrl(ArgValue)).c_str();
            fieldName = wstring(argLabels[i]) + L" argument " + to_wstring(list->selectNodes(L"string")->length);
        }
        else if (id == ArgDrop)
        {
            if (property < 0)
                return;
            auto v = props.fields.at(property).node;
            if (!v || str(v->nodeName) != L"string" || str(v->parentNode->nodeName) != L"Arguments")
                throw runtime_error("Select an argument in the property grid first.");
            v->parentNode->removeChild(v);
        }
        else if (id == NavXML)
        {
            auto parsed = parse(xml);
            Node replacement = parsed->documentElement;
            if (str(n->nodeName) != str(replacement->nodeName))
                throw runtime_error("Keep the selected element type.");
            n->parentNode->replaceChild(replacement, n);
            if (owner == n)
                owner = replacement;
            n = replacement;
        }
        else
            return;
        if(station && (id==UpdateValue || id==NavXML))renameStation(n,priorName);
        if (rigPage >= 0)
            references(d, rigPage, oldName, controlName(owner, rigPage));
        d.rebuild();
        if(hadPreview && !d.storeError.empty())
            throw runtime_error(fleet::utf8(d.storeError.c_str()));
        if (prev.empty() && !d.controlError.empty())
            throw runtime_error(fleet::utf8(d.controlError.c_str()));
        navFocus = n;
        selected = -1;
        done(move(before));
        if (id == ArgAdd)
            SetWindowTextW(ctrl(ArgValue), L"");
    }
    catch (...)
    {
        navFocus = nullptr;
        restore(before);
        refresh();
        throw;
    }
}
void browserAction(int id, int event)
{
    if (id == CommandTab || id == DefinitionTab)
    {
        switchPage(id == CommandTab ? Commands : Definition);
        return;
    }
    if (!browsing())
        return;
    if (id == NavFind)
    {
        if (event == EN_CHANGE)
            navigateFind(false);
        return;
    }
    if (id == NavNext)
    {
        navigateFind(true);
        return;
    }
    if(page==Definition && ((id==NavNew && actionRow(browser.selected())) ||
       (id==NavJump && (actionRow(browser.selected()) || browser.selected()==d.root())))){
        command(InputActionsMenu,0);
        return;
    }
    if (id == NavJump)
    {
        auto n = browser.selected();
        if (page == Definition && n)
            n = get(n, L"ancestor-or-self::*[self::XMLCmd or self::Commands][1]");
        navFocus = n;
        switchPage(page == Commands ? Definition : Commands);
        return;
    }
    if (id == NavTree || id == ArgScope || id == ArgValue)
        return;
    editBrowser(id);
}
