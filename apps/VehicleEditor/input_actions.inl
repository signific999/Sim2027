// Vehicle overrides choose named functions. Device IDs stay in operator profiles.
struct ActionChoice {
    wstring name, function, target;
};

bool actionRow(Node n) const
{
    return n && (str(n->nodeName)==L"InputActions" ||
                 (str(n->nodeName)==L"Action" && str(n->parentNode->nodeName)==L"InputActions"));
}

Node findAction(const wstring &name) const
{
    auto rows=d.root()->selectNodes(L"InputActions/Action");
    for(long i=0;i<rows->length;++i)
        if(text(rows->item[i],L"@Name")==name)return rows->item[i];
    return {};
}

void applyAction(const ActionChoice &choice)
{
    auto before=snapshot();
    try {
        Node row=findAction(choice.name);
        if(!row){
            auto section=ensure(d.root(),L"InputActions");
            row=section->appendChild(d.doc->createElement(L"Action"));
            setText(row,L"@Name",choice.name);
        }
        setText(row,L"@Function",choice.function);
        if(!choice.target.empty())setText(row,L"@Target",choice.target);
        else if(get(row,L"@Target"))row->attributes->removeNamedItem(L"Target");
        d.rebuild();
        navFocus=row;
        selected=-1;
        fieldName=L"@Function";
        done(move(before));
    } catch(...) {
        navFocus=nullptr;
        restore(before);
        refresh();
        throw;
    }
}

void inputActionMenu()
{
    if(!d.doc)return;
    if(auto base=text(d.root(),L"@CarrierBase");!base.empty())
        throw runtime_error("Open the base definition to edit inherited actions: "+fleet::utf8(base.c_str()));
    if(page!=Definition)switchPage(Definition);
    HMENU menu=CreatePopupMenu();
    vector<ActionChoice> choices;
    for(auto &[key,functions]:input::actionChoices()){
        auto name=wide(key);
        auto row=findAction(name);
        auto current=row?text(row,L"@Function"):wstring{};
        auto selectedTarget=row?text(row,L"@Target"):wstring{};
        auto group=CreatePopupMenu();
        for(auto &fn:functions){
            auto function=wide(fn);
            auto add=[&](HMENU parent,const wstring &target){
                choices.push_back({name,function,target});
                bool chosen=current==function && selectedTarget==target;
                auto &caption=target.empty()?function:target;
                AppendMenuW(parent,MF_STRING|(chosen?MF_CHECKED:0),choices.size(),caption.c_str());
            };
            if(fn=="ToggleActuator" || fn=="ToggleAccessory"){
                auto targets=d.root()->selectNodes(fn=="ToggleActuator"?
                    L"Avionics/Actuators/*/Name":
                    L"Commands/Cmds/XMLCmd[@Onpress='ToggleAccessory' or (not(string(@Onpress)) and @Onheld='ToggleAccessory')]/Arguments/string[1]");
                set<wstring> names;
                for(long i=0;i<targets->length;++i){
                    auto label=str(targets->item[i]->text);
                    if(!label.empty())names.insert(label);
                }
                if(names.empty())continue;
                auto submenu=CreatePopupMenu();
                for(auto &target:names)add(submenu,target);
                AppendMenuW(group,MF_POPUP,UINT_PTR(submenu),function.c_str());
            }else add(group,L"");
        }
        auto title=name+(row?L"   ("+current+L")":wstring{});
        AppendMenuW(menu,MF_POPUP,UINT_PTR(group),title.c_str());
    }
    POINT cursor{};
    GetCursorPos(&cursor);
    UINT id=TrackPopupMenu(menu,TPM_RETURNCMD|TPM_NONOTIFY,cursor.x,cursor.y,0,w,nullptr);
    DestroyMenu(menu);
    if(id)applyAction(choices.at(id-1));
}
