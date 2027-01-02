#pragma once
#include "rig_tools.h"

namespace studio
{
const wchar_t *eventsXML[] = {L"Onpress", L"Onheld", L"Onrelease"};
const wchar_t *argPaths[] = {L"Arguments", L"OnpressFunc/Arguments", L"OnheldFunc/Arguments",
                             L"OnreleaseFunc/Arguments"};
const wchar_t *argLabels[] = {L"Shared", L"Press", L"Held", L"Release"};
bool isCommand(Node n)
{
    return n && str(n->nodeName) == L"XMLCmd";
}
Node addCommand(Document &doc, Node parent, Node duplicate = {})
{
    Node cmd;
    if (duplicate)
    {
        cmd = duplicate->cloneNode(VARIANT_TRUE);
        setText(cmd, L"@Id", L"Unknown");
        auto name = text(cmd, L"@Name");
        if (!name.empty())
            setText(cmd, L"@Name", name + L" copy");
    }
    else
    {
        cmd =
            parse(
                LR"(<XMLCmd Id="Unknown" Name="" Option="Any" Data="0" Onpress="" Onheld="" Onrelease=""><OnreleaseFunc Function=""><Arguments/></OnreleaseFunc><OnheldFunc Function=""><Arguments/></OnheldFunc><OnpressFunc Function=""><Arguments/></OnpressFunc><Arguments/><Cmds/><OperatorPos/></XMLCmd>)")
                ->documentElement;
    }
    auto list = ensure(parent ? parent : ensure(doc.root(), L"Commands"), L"Cmds");
    list->appendChild(doc.doc->createTextNode(L"\r\n      "));
    return list->appendChild(cmd);
}
void setCommandField(Node cmd, wstring path, wstring value)
{
    if (path == L"@Data")
        fleet::legacy::number(fleet::utf8(value.c_str()), "command Data");
    if (path == L"@Id" && value.empty())
        throw runtime_error("Enter a command ID or Unknown.");
    if (path == L"Modifiers" && value.empty())
        value = L"None";
    if (path == L"Modifiers")
    {
        wistringstream input(value);
        wstring part;
        while (input >> part)
            if (part != L"Shift" && part != L"Control" && part != L"Alt" && part != L"None")
                throw runtime_error("Use None or space-separated Shift, Control and Alt.");
    }
    for (wstring event : eventsXML)
        if (path == L"@" + event || path == event + L"Func/@Function")
        {
            setText(cmd, L"@" + event, value);
            setText(cmd, event + L"Func/@Function", value);
            ensure(cmd, event + L"Func/Arguments");
            return;
        }
    setText(cmd, path, value);
}
wstring commandLabel(Node cmd)
{
    auto mod = text(cmd, L"Modifiers");
    auto label = (mod.empty() || mod == L"None" ? L"" : mod + L"+") + text(cmd, L"@Id");
    auto name = text(cmd, L"@Name");
    if (!name.empty())
        label += L"   " + name;
    set<wstring> seen;
    for (wstring event : eventsXML)
    {
        auto fn = text(cmd, L"@" + event);
        if (fn.empty())
            fn = text(cmd, event + L"Func/@Function");
        if (!fn.empty() && seen.insert(fn).second)
            label += L"   " + fn;
    }
    return label;
}
// Paths are sibling ordinals, so edits to names and keys do not move the selection.
struct VehicleTree
{
    struct Row
    {
        Node node;
        wstring path, label, search;
        int parent;
        HTREEITEM handle = nullptr;
        vector<int> children;
    };
    vector<Row> rows;
    int active = -1;
    bool commands = false;
    wstring path[2], query[2];
    set<wstring> expanded[2];
    Node selected() const
    {
        return active >= 0 && active < int(rows.size()) ? rows[active].node : Node{};
    }
    void choose(int i)
    {
        active = i;
        path[commands] = rows.at(i).path;
    }
    // Learn the element type from the current document, including single-item XML collections.
    map<wstring, wstring> emptyTemplates;
    static wstring listKey(Node n)
    {
        wstring key;
        for (; n && n->nodeType == dom::NODE_ELEMENT; n = n->parentNode)
            key = L"/" + str(n->nodeName) + key;
        return key;
    }
    bool collection(Node n) const
    {
        if (!n || n->nodeType != dom::NODE_ELEMENT)
            return false;
        if (str(n->nodeName)==L"InputActions") return true;
        auto items = n->selectNodes(L"*");
        if (!items->length)
            return str(n->nodeName) == L"GearRatios" || emptyTemplates.contains(listKey(n));
        auto tag = str(items->item[0]->nodeName);
        for (long j = 1; j < items->length; ++j)
            if (str(items->item[j]->nodeName) != tag)
                return false;
        static const set<wstring> scalar = {L"int", L"string", L"float", L"double", L"boolean", L"unsignedShort"};
        return items->length > 1 || tag.starts_with(L"XML") || scalar.contains(tag) ||
               emptyTemplates.contains(listKey(n));
    }
    static void numberGears(Node list)
    {
        if (str(list->nodeName) != L"GearRatios")
            return;
        auto gears = list->selectNodes(L"XMLGearRatio");
        for (long j = 0; j < gears->length; ++j)
            setText(gears->item[j], L"@Gear", to_wstring(j + 1));
    }
    enum class Action
    {
        Add,
        Up,
        Down,
        Remove
    };
    Node editList(Node n, Action action)
    {
        bool container = action == Action::Add && collection(n);
        Node list = container ? n : n->parentNode;
        if (!collection(list))
            throw runtime_error("Select a list or list item.");
        if (action == Action::Add)
        {
            Node source = container ? get(list, L"*[last()]") : n;
            Node item;
            if (source)
                item = source->cloneNode(VARIANT_TRUE);
            else if (auto it = emptyTemplates.find(listKey(list)); it != emptyTemplates.end())
                item = parse(it->second)->documentElement;
            else
                item = parse(LR"(<XMLGearRatio Gear="1" Ratio="1"/>)")->documentElement;
            Node next = source ? get(source, L"following-sibling::*[1]") : Node{};
            n = next ? list->insertBefore(item, _variant_t((IDispatch *)next.GetInterfacePtr()))
                     : list->appendChild(item);
        }
        else if (action == Action::Remove)
        {
            Node next = get(n, L"following-sibling::*[1]");
            if (!next)
                next = get(n, L"preceding-sibling::*[1]");
            if (list->selectNodes(L"*")->length <= 2)
                emptyTemplates[listKey(list)] = str(n->xml);
            list->removeChild(n);
            n = next ? next : list;
        }
        else
        {
            bool up = action == Action::Up;
            Node other = get(n, up ? L"preceding-sibling::*[1]" : L"following-sibling::*[1]");
            if (other)
            {
                Node first = up ? n : other, second = up ? other : n;
                list->insertBefore(first, _variant_t((IDispatch *)second.GetInterfacePtr()));
            }
        }
        numberGears(list);
        return n;
    }
    void append(Node n, int parent, wstring key, int ordinal = 0)
    {
        auto tag = str(n->nodeName);
        wstring label = tag, search = tag;
        auto attrs = n->attributes;
        for (long i = 0; i < attrs->length; i++)
        {
            Node a = attrs->item[i];
            auto k = str(a->nodeName), v = str(a->text);
            search += L" " + k + L" " + v;
            if (!v.empty() && (k == L"Name" || k == L"Filename" || k == L"SectionName" || k == L"MeshFile"))
                label += L"   " + v;
        }
        if (tag==L"InputActions"){
            label=L"Input actions";
            search+=L" Input actions";
        }
        if (tag==L"Action" && str(n->parentNode->nodeName)==L"InputActions"){
            label=text(n,L"@Name")+L"   →   "+text(n,L"@Function");
            if(auto target=text(n,L"@Target");!target.empty())label+=L"   "+target;
        }
        if (isCommand(n))
        {
            label = (commands ? L"" : L"XMLCmd   ") + commandLabel(n);
            search += L" " + label;
            if (commands)
            {
                auto args =
                    n->selectNodes(L"Arguments/string | OnpressFunc/Arguments/string | OnheldFunc/Arguments/string | "
                                   L"OnreleaseFunc/Arguments/string | OperatorPos");
                for (long j = 0; j < args->length; j++)
                    search += L" " + str(args->item[j]->text);
            }
        }
        bool list = !commands && collection(n);
        auto children = n->selectNodes(commands ? L"Cmds/XMLCmd" : L"*");
        vector<long> branches;
        for (long j = 0; j < children->length; ++j)
        {
            Node child = children->item[j];
            if (commands || list || child->attributes->length || get(child, L"*") || collection(child))
                branches.push_back(j);
            else
                search += L" " + str(child->nodeName) + L" " + str(child->text);
        }
        if (ordinal)
        {
            if (tag == L"XMLGearRatio")
                label = L"Gear " + text(n, L"@Gear") + L"   " + text(n, L"@Ratio");
            else
                label = L"[" + to_wstring(ordinal) + L"] " + label;
            if (!children->length)
            {
                auto value = str(n->text);
                search += L" " + value;
                label += L"   " + value.substr(0, 68);
            }
            search += L" " + label;
        }
        if (!isCommand(n))
        {
            if (auto name = get(n, L"Name"))
                label += L"   " + str(name->text);
            if (!branches.empty())
                label += L"  (" + to_wstring(branches.size()) + L")";
        }
        int i = int(rows.size());
        rows.push_back({n, key, label, search, parent});
        if (parent >= 0)
            rows[parent].children.push_back(i);
        for (long j : branches)
            append(children->item[j], i, key + L"/" + to_wstring(j), list ? int(j + 1) : 0);
    }
    void build(Document &d, bool cmd, Node focus = {})
    {
        rows.clear();
        active = -1;
        commands = cmd;
        if (!d.doc)
            return;
        Node root = commands ? get(d.root(), L"Commands") : d.root();
        if (!root)
            return;
        append(root, -1, L"0");
        int fallback = commands && rows.size() > 1 ? 1 : 0;
        for (int i = 0; i < int(rows.size()); i++)
        {
            if (focus && rows[i].node == focus)
            {
                choose(i);
                return;
            }
            if (rows[i].path == path[commands])
                fallback = i;
        }
        choose(fallback);
    }
    int findNext(bool next) const
    {
        const auto &term = query[commands];
        for (int j = 0; j < int(rows.size()); j++)
        {
            int i = next ? (active + 1 + j) % int(rows.size()) : j;
            if (StrStrIW(rows[i].search.c_str(), term.c_str()))
                return i;
        }
        return -1;
    }
    // A collection can contain thousands of objects. Keep each object's scalar fields local.
    void fields(Properties &props, Node n) const
    {
        auto add = [&](Node field, wstring label, wstring path = L"", wstring fallback = L"") {
            props.fields.push_back({field ? field : n, label, field ? str(field->text) : fallback, path});
        };
        if (isCommand(n))
        {
            for (wstring k : {L"Id", L"Name", L"Option", L"Data", L"Onpress", L"Onheld", L"Onrelease"})
                add(get(n, L"@" + k), L"@" + k, L"@" + k);
            add(get(n, L"Modifiers"), L"Modifiers", L"Modifiers", L"None");
            add(get(n, L"OperatorPos"), L"OperatorPos", L"OperatorPos");
            auto attrs = n->attributes;
            for (long i = 0; i < attrs->length; i++)
            {
                Node a = attrs->item[i];
                wstring path = L"@" + str(a->nodeName);
                if (none_of(props.fields.begin(), props.fields.end(), [&](auto &f) { return f.path == path; }))
                    add(a, path, path);
            }
            for (int scope = 0; scope < 4; scope++)
            {
                auto args = n->selectNodes((wstring(argPaths[scope]) + L"/string").c_str());
                for (long i = 0; i < args->length; i++)
                    add(args->item[i], wstring(argLabels[scope]) + L" argument " + to_wstring(i + 1));
            }
            return;
        }
        auto attrs = n->attributes;
        for (long i = 0; i < attrs->length; i++)
        {
            Node a = attrs->item[i];
            wstring key = str(a->nodeName);
            if (!key.starts_with(L"xmlns"))
                add(a, L"@" + key);
        }
        auto children = n->selectNodes(L"*");
        if (!commands && collection(n))
            return;
        if (!children->length && (!attrs->length || get(n, L"text()")))
            add(n, L"Value");
        map<wstring, int> names;
        for (long i = 0; i < children->length; i++)
        {
            Node child = children->item[i];
            wstring tag = str(child->nodeName);
            if (get(child, L"*") || child->attributes->length || collection(child) || tag == L"Cmds")
                continue;
            int index = ++names[tag];
            add(child, index == 1 ? tag : tag + L" [" + to_wstring(index) + L"]");
        }
    }
    void change(Properties::Field &field, const wstring &value)
    {
        Node n = selected();
        if (str(n->nodeName) == L"XMLGearRatio" && (field.key == L"@Gear" || field.key == L"@Ratio"))
        {
            double v = fleet::legacy::number(fleet::utf8(value.c_str()), "Gear ratio");
            if (field.key == L"@Gear")
            {
                auto gears = n->parentNode->selectNodes(L"XMLGearRatio");
                if (!(v >= 1 && v <= gears->length && v == floor(v)))
                    throw runtime_error("Enter an existing gear position or use Add for another gear.");
                int position = int(n->selectNodes(L"preceding-sibling::XMLGearRatio")->length) + 1;
                while (position != int(v))
                {
                    editList(n, position < v ? Action::Down : Action::Up);
                    position += position < v ? 1 : -1;
                }
                return;
            }
            if (!(v > 0))
                throw runtime_error("A forward gear ratio must be positive.");
        }
        if (!field.path.empty())
        {
            setCommandField(n, field.path, value);
            return;
        }
        if (field.key == L"@Function" && isCommand(n->parentNode))
        {
            setCommandField(n->parentNode, str(n->nodeName) + L"/@Function", value);
            return;
        }
        field.node->text = value.c_str();
    }
};
} // namespace studio
