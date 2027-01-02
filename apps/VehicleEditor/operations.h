#pragma once
#include "viewport.h"
namespace studio
{
wstring message()
{
    try
    {
        throw;
    }
    catch (const _com_error &e)
    {
        auto s = str(e.Description());
        return s.empty() ? wstring(L"XML operation failed ") + to_wstring(e.Error()) : s;
    }
    catch (const exception &e)
    {
        return wide(e.what());
    }
    catch (...)
    {
        return L"Editor operation failed.";
    }
}
wstring templateFor(int t)
{
    switch (t)
    {
    case Wheel:
        return LR"(<XMLWheel MeshFile="MainWheel.fbx" Steer="false" Drive="false" Radius="12" Width="6" Offset="0" ParentObject=""><SuspensionStiffness>40000</SuspensionStiffness><SuspensionDamping>4000</SuspensionDamping><BrakeMainMax>1500</BrakeMainMax><RollingResistance>0.015</RollingResistance><RollAxis><X>1</X><Y>0</Y><Z>0</Z></RollAxis><SteerAxis><X>0</X><Y>1</Y><Z>0</Z></SteerAxis></XMLWheel>)";
    case Seat:
        return LR"(<XMLOperatorPosition Name="New operator"><ZoomFactor>1</ZoomFactor></XMLOperatorPosition>)";
    case Foil:
        return LR"(<XMLAirfoil Name="New airfoil" Width="6" Chord="2" Area="12" K="0.08" Cd="0.03" AR="3" Ignore="false"/>)";
    case Jet:
        return LR"(<XMLJetNozzle Name="New nozzle" Percent="100" Diameter="1"/>)";
    case Camera:
        return LR"(<XMLCamera Name="New camera"><AspectRatio>1.77778</AspectRatio><Zoom>1</Zoom><Materials/><Size><Width>512</Width><Height>288</Height></Size></XMLCamera>)";
    case Light:
        return LR"(<XMLLightArray Name="New light" Intensity="1" ColorRGB="255,255,255" Size="1"><Illumination Type="Spot" RangeFt="30" OuterConeDeg="25" InnerConeDeg="15"/></XMLLightArray>)";
    default:
        return LR"(<XMLGroundContactPointVertex SubmeshName="" Index="-1"/>)";
    }
}
void removeItem(Item &a)
{
    auto parent = a.node->parentNode;
    // Repair direct zero-based links, and reject deletions with a live consumer.
    wstring query;
    if (a.type == Wheel)
        query = L"//Affects[Target='Wheel']/Index | //WheelIndex | //@WheelIndex | //WheelLeft | //WheelRight";
    if (a.type == Foil)
        query = L"//Affects[Target='Airfoil']/Index | //AirfoilIndex | //@AirfoilIndex";
    if (!query.empty())
    {
        auto refs = a.node->ownerDocument->selectNodes(query.c_str());
        vector<pair<Node, int>> fix;
        for (long j = 0; j < refs->length; j++)
        {
            Node node = refs->item[j];
            int n = int(number(node, L".", -1));
            if (n == a.index)
                throw runtime_error("Referenced component. Remove or redirect its XML links before deleting.");
            if (n > a.index)
                fix.emplace_back(node, n - 1);
        }
        for (auto &[node, i] : fix)
            node->text = fmt(i).c_str();
    }
    parent->removeChild(a.node);
}
Node addItem(Document &d, int type, Item *clone, int motor, wstring mesh = L"")
{
    Node parent;
    if (type == Jet)
    {
        auto selected = get(d.root(), L"Motors/Motors/*[" + to_wstring(motor + 1) + L"]");
        if (!selected)
            throw runtime_error("Select a motor for this nozzle.");
        parent = ensure(selected, L"Nozzles");
    }
    else
        parent = ensure(d.root(), paths[type]);
    Node n;
    if (clone)
    {
        n = clone->node->cloneNode(VARIANT_TRUE);
        if (get(n, L"@Name"))
            setText(n, L"@Name", text(n, L"@Name") + L" copy");
    }
    else
    {
        auto temp = parse(templateFor(type));
        n = temp->documentElement;
        if (type == Wheel)
            setText(n, L"@MeshFile", mesh);
        Item item{n, type, 0};
        item.write();
    }
    parent->appendChild(d.doc->createTextNode(L"\r\n      "));
    return parent->appendChild(n);
}
struct History
{
    struct State
    {
        wstring xml;
        int selected;
        wstring treePath, commandPath;
    };
    vector<State> past, future;
    wstring clean;
    void record(State s)
    {
        if (past.size() >= 32)
            past.erase(past.begin());
        past.push_back(move(s));
        future.clear();
    }
};
inline wstring windowText(HWND h)
{
    wstring value(GetWindowTextLengthW(h) + 1, 0);
    GetWindowTextW(h, value.data(), int(value.size()));
    value.pop_back();
    return value;
}
INT_PTR CALLBACK xmlDialog(HWND w, UINT msg, WPARAM wp, LPARAM lp)
{
    if (msg == WM_INITDIALOG)
    {
        auto s = (wstring *)lp;
        SetWindowLongPtrW(w, GWLP_USERDATA, lp);
        SendDlgItemMessageW(w, 501, EM_SETLIMITTEXT, 32000000, 0);
        SetDlgItemTextW(w, 501, s->c_str());
        return TRUE;
    }
    if (msg == WM_SIZE)
    {
        int width = LOWORD(lp), height = HIWORD(lp);
        MoveWindow(GetDlgItem(w, 501), 10, 10, width - 20, height - 64, TRUE);
        MoveWindow(GetDlgItem(w, IDOK), width - 212, height - 44, 94, 32, TRUE);
        MoveWindow(GetDlgItem(w, IDCANCEL), width - 108, height - 44, 98, 32, TRUE);
    }
    if (msg == WM_COMMAND && (LOWORD(wp) == IDOK || LOWORD(wp) == IDCANCEL))
    {
        if (LOWORD(wp) == IDOK)
        {
            auto s = windowText(GetDlgItem(w, 501));
            try
            {
                parse(s);
            }
            catch (...)
            {
                MessageBoxW(w, message().c_str(), L"XML error", MB_ICONERROR);
                return TRUE;
            }
            *(wstring *)GetWindowLongPtrW(w, GWLP_USERDATA) = move(s);
        }
        EndDialog(w, LOWORD(wp));
        return TRUE;
    }
    return FALSE;
}
} // namespace studio

namespace studio
{
struct Properties
{
    struct Field
    {
        Node node;
        wstring key, value, path;
        enum class Edit { Source, Forward, Left, Up, Pitch, Yaw, Roll };
        Edit edit = Edit::Source;
    };
    vector<Field> fields;
    int row = -1;
    void scan(Node n, wstring path = L"")
    {
        auto attrs = n->attributes;
        if (attrs)
            for (long k = 0; k < attrs->length; k++)
            {
                Node a = attrs->item[k];
                auto name = str(a->nodeName);
                if (!name.starts_with(L"xmlns"))
                    fields.push_back({a, path + L"@" + name, str(a->text)});
            }
        auto children = n->selectNodes(L"*");
        if (!children->length && !path.empty() && !attrs->length)
        {
            fields.push_back({n, path.substr(0, path.size() - 3), str(n->text)});
        }
        map<wstring, int> seen;
        for (long k = 0; k < children->length; k++)
        {
            Node child = children->item[k];
            wstring name = str(child->nodeName);
            int count = ++seen[name];
            scan(child, path + name + (count > 1 ? L" [" + to_wstring(count) + L"]" : L"") + L" / ");
        }
    }
    void add(HWND w, int i, bool update)
    {
        auto &f = fields.at(i);
        wstring line = f.key + L"\t" + f.value;
        if (update)
            SendDlgItemMessageW(w, 510, LB_DELETESTRING, i, 0);
        SendDlgItemMessageW(w, 510, LB_INSERTSTRING, i, (LPARAM)line.c_str());
    }
    void show(HWND w, int i)
    {
        row = i;
        SendDlgItemMessageW(w, 510, LB_SETCURSEL, i, 0);
        auto &f = fields.at(i);
        SetDlgItemTextW(w, 511, f.key.c_str());
        SetDlgItemTextW(w, 512, f.value.c_str());
    }
    static INT_PTR CALLBACK proc(HWND w, UINT msg, WPARAM wp, LPARAM lp)
    {
        auto self = (Properties *)GetWindowLongPtrW(w, GWLP_USERDATA);
        if (msg == WM_INITDIALOG)
        {
            self = (Properties *)lp;
            SetWindowLongPtrW(w, GWLP_USERDATA, lp);
            int tab = 220;
            SendDlgItemMessageW(w, 510, LB_SETTABSTOPS, 1, (LPARAM)&tab);
            SendDlgItemMessageW(w, 510, LB_SETHORIZONTALEXTENT, 1200, 0);
            for (int i = 0; i < int(self->fields.size()); i++)
                self->add(w, i, false);
            self->show(w, 0);
            return TRUE;
        }
        if (msg != WM_COMMAND || !self)
            return FALSE;
        int id = LOWORD(wp);
        if (id == IDCANCEL)
        {
            EndDialog(w, id);
            return TRUE;
        }
        if (id == 510 && HIWORD(wp) == LBN_DBLCLK)
        {
            SetFocus(GetDlgItem(w, 512));
            SendDlgItemMessageW(w, 512, EM_SETSEL, 0, -1);
            return TRUE;
        }
        if (id == IDOK || (id == 510 && HIWORD(wp) == LBN_SELCHANGE))
        {
            int next = int(SendDlgItemMessageW(w, 510, LB_GETCURSEL, 0, 0));
            auto &field = self->fields.at(self->row);
            auto value = windowText(GetDlgItem(w, 512));
            if (field.value != value)
            {
                field.value = value;
                self->add(w, self->row, true);
            }
            if (id == IDOK)
                EndDialog(w, id);
            else if (next >= 0)
                self->show(w, next);
            return TRUE;
        }
        return FALSE;
    }
    bool edit(HWND w, Node n)
    {
        scan(n);
        if (fields.empty())
            return false;
        if (DialogBoxParamW(GetModuleHandleW(nullptr), MAKEINTRESOURCEW(102), w, proc, (LPARAM)this) != IDOK)
            return false;
        for (auto &f : fields)
            if (str(f.node->text) != f.value)
                f.node->text = f.value.c_str();
        return true;
    }
};
} // namespace studio