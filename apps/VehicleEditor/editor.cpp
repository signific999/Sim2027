#include "vehicle_tree.h"
#include <commctrl.h>
#include "test.h"
#include "store_preview_test.h"
#include "src/core/display_units.h"
#include "apps/Sim2027/flight_lab.h"
#include <commdlg.h>
#include <dwmapi.h>
#include <uxtheme.h>
#pragma comment(lib,"dwmapi.lib")
#pragma comment(lib,"uxtheme.lib")
#include <windowsx.h>
#include <shellapi.h>
#pragma comment(                                                                                                       \
    linker,                                                                                                            \
    "\"/manifestdependency:type='win32' name='Microsoft.Windows.Common-Controls' version='6.0.0.0' processorArchitecture='*' publicKeyToken='6595b64144ccf1df' language='*'\"")
namespace studio
{
enum Id
{
    Open = 10,
    Save,
    SaveAs,
    Undo,
    Redo,
    AllXML,
    HomeView,
    Sun,
    SunRotate,
    NormalMaps,
    FlightLab,
    Toolbar, CloseFile, ExitApp, NavMove, NavFrame, FrameAll, NavRotate, SourceCoordinates, InputActionsMenu,
    Layers = 30,
    Category = 40,
    List,
    Add,
    Copy,
    Remove,
    Edit,
    Grab,
    Rotate,
    Apply,
    Motor,
    FrameItem,
    Status,
    Fields,
    Units,
    Values = 60
};
struct Editor
{
    HWND w{};
    static constexpr int leftWidth=332, rightWidth=366, barHeight=50;
    static constexpr COLORREF bg=RGB(18,24,33), panelColor=RGB(26,34,46), raised=RGB(40,52,68),
        edge=RGB(52,66,83), activeColor=RGB(33,76,92), accent=RGB(83,224,201),
        ink=RGB(228,235,243), muted=RGB(151,168,189);
    HFONT font{}, bold{}, icons{};
    HBRUSH panel=CreateSolidBrush(panelColor), inputBrush=CreateSolidBrush(bg);
    Document d;
    History history;
    Viewport view;
    ~Editor()
    {
        DeleteObject(font);
        DeleteObject(bold);
        DeleteObject(panel);
        DeleteObject(inputBrush);
        DeleteObject(icons);
    }
    int selected = -1, category = Wheel, split = 0, height = 0, tool = 0, mask = 0;
    int sx = 0, sy = 0;
    bool orbit = false;
    V original, angles;
    double startSun, startAlt;
    bool dirty = false, failed = false, writing = false, pending = false;
    wstring notice;
    vector<int> rows;
    vector<int> ids;
    HWND ctrl(int id)
    {
        return GetDlgItem(w, id);
    }
    HWND widget(int id, const wchar_t *kind, const wstring &name, int x, int y, int width, int h, DWORD style = 0,
                bool title = false)
    {
        if(!_wcsicmp(kind,L"COMBOBOX"))style|=CBS_OWNERDRAWFIXED|CBS_HASSTRINGS;
        HWND c = CreateWindowExW(0, kind, name.c_str(), WS_VISIBLE | WS_CHILD | style, x, y, width, h, w,
                                 (HMENU)INT_PTR(id), nullptr, nullptr);
        SendMessageW(c, WM_SETFONT, (WPARAM)(title ? bold : font), FALSE);
        if (id >= Layers || id == NavMove || id == NavFrame || id == NavRotate)
            ids.push_back(id);
        return c;
    }
    void button(int id, const wchar_t *name, int x, int y, int width)
    {
        widget(id, L"BUTTON", name, x, y, width, 29, BS_PUSHBUTTON);
    }
#include "inspector.inl"
#include "workbench.inl"
#include "spatial.inl"
#include "spatial_test.inl"
    void init()
    {
        makeWorkbench();
        widget(80, L"STATIC", L"VIEWPORT LAYERS", 16, 56, 295, 22, 0, true);
        for (int i = 0; i < Types; i++)
        {
            auto c = widget(Layers + i, L"BUTTON", labels[i], 16 + (i % 2) * 154, 80 + 26 * (i / 2), 145, 24,
                            BS_AUTOCHECKBOX);
            SendMessage(c, BM_SETCHECK, view.visible[i], 0);
        }
        widget(81, L"STATIC", L"COMPONENTS", 16, 197, 295, 22, 0, true);
        auto cat = widget(Category, L"COMBOBOX", L"", 16, 222, 148, 244, CBS_DROPDOWNLIST | WS_VSCROLL);
        for (auto label : labels)
            SendMessageW(cat, CB_ADDSTRING, 0, (LPARAM)label);
        SendMessage(cat, CB_SETCURSEL, 0, 0);
        widget(Motor, L"COMBOBOX", L"", 169, 222, 145, 215, CBS_DROPDOWNLIST | WS_VSCROLL);
        widget(List, L"LISTBOX", L"", 16, 256, 298, 134, LBS_NOTIFY | LBS_NOINTEGRALHEIGHT | WS_VSCROLL | WS_BORDER);
        button(Add, L"Add", 16, 398, 59);
        button(Copy, L"Duplicate", 79, 398, 90);
        button(Remove, L"Delete", 173, 398, 64);
        button(Edit, L"XML...", 241, 398, 73);
        widget(82, L"STATIC", L"BODY TRANSFORM", 16, 442, 155, 23, 0, true);
        auto units = widget(Units, L"COMBOBOX", L"", 173, 438, 140, 100, CBS_DROPDOWNLIST);
        for (auto name : {L"Units: Metric", L"Units: Imperial"})
            SendMessageW(units, CB_ADDSTRING, 0, (LPARAM)name);
        SendMessage(units, CB_SETCURSEL, displayUnits::imperial, 0);
        widget(83, L"STATIC", L"X forward       Y left              Z up", 16, 467, 300, 20);
        for (int i = 0; i < 6; i++)
            widget(Values + i, L"EDIT", L"", 16 + i % 3 * 101, 510 + i / 3 * 57, 96, 26, WS_BORDER | ES_AUTOHSCROLL);
        widget(84, L"STATIC", L"Position  /  metres", 16, 489, 300, 20);
        widget(85, L"STATIC", L"Rotation  /  degrees", 16, 546, 300, 20);
        button(Apply, L"Apply", 16, 603, 84);
        button(Grab, L"Move  G", 104, 603, 96);
        button(Rotate, L"Rotate  R", 204, 603, 110);
        button(FrameItem, L"Frame    F", 16, 641, 105);
        button(Fields, L"Properties...", 125, 641, 189);
        widget(Status, L"STATIC", L"", 16, 685, 298, 94);
        makePanels();
        themePanels();
        SetTimer(w, 1, 16, nullptr);
        layout();
        refresh();
    }
    void layout()
    {
        RECT rc;
        GetClientRect(w, &rc);
        split = rc.right-rightWidth;
        height = rc.bottom;
        fitToolbar(rc.right);
        arrangePanels();
        InvalidateRect(w,nullptr,TRUE);
    }
    void redraw()
    {
        RECT r{leftWidth,barHeight,split,height};
        InvalidateRect(w, &r, FALSE);
    }
    Item *current()
    {
        return selected >= 0 && selected < int(d.items.size()) && d.items[selected].type < Types ? &d.items[selected] : nullptr;
    }
    void status(wstring msg = L"")
    {
        if (msg.empty())
        {
            if (auto a = current())
            {
                if (a->type == Light && a->unresolved)
                    msg = L"Mesh-bound light. Edit its node or vertices using XML.";
                else if (a->unresolved)
                    msg = L"Unresolved mesh reference. Inspect XML or Shift-click the model to place a fixed contact.";
                else if (a->type == Foil)
                {
                    auto dimension = [&](const wchar_t *attr) {
                        return fmt(number(a->node, attr, 1) * ft * displayUnits::length()) +
                               (displayUnits::imperial ? L" ft" : L" m");
                    };
                    msg = L"Span " + dimension(L"@Width") + L"   Chord " + dimension(L"@Chord") +
                          L"\nSweep " + text(a->node, L"@Sweep") + L"   AOI " + text(a->node, L"@AOI") +
                          L"   Dihedral " + text(a->node, L"@Dihedral");
                }
                else if (a->type == Contact && !text(a->node, L"@SubmeshName").empty())
                    msg = L"FBX vertex reference. Moving this point converts it to a fixed body point.";
                else
                    msg = L"G move    R rotate    X Y Z constrain\nShift + axis selects a plane.\nClick or Enter to "
                          L"accept. Esc to cancel.";
            }
            else
                msg = L"Select a marker or component. Use Add to create one.";
        }
        SetWindowTextW(ctrl(Status), msg.c_str());
    }
    void values()
    {
        SetWindowTextW(ctrl(84), displayUnits::imperial ? L"Position  /  feet" : L"Position  /  metres");
        writing = true;
        auto a = current();
        double v[6] = {};
        if (a)
        {
            v[0] = a->pos.x;
            v[1] = a->pos.y;
            v[2] = a->pos.z;
            v[3] = a->angles.x;
            v[4] = a->angles.y;
            v[5] = a->angles.z;
        }
        for (int j = 0; j < 6; j++)
        {
            EnableWindow(ctrl(Values + j), a != nullptr);
            SetWindowTextW(ctrl(Values + j), a ? fmt(j < 3 ? v[j] * displayUnits::length() : v[j]).c_str() : L"");
        }
        writing = pending = false;
    }
    void refresh()
    {
        syncLiveries();
        if(page==Components&&!canMove())view.moveGizmo=false;
        auto a = current();
        if (a)
            category = a->type;
        SendMessage(ctrl(Category), CB_SETCURSEL, category, 0);
        SendMessage(ctrl(List), LB_RESETCONTENT, 0, 0);
        rows.clear();
        for (int i = 0; i < int(d.items.size()); i++)
            if (d.items[i].type == category)
            {
                SendMessageW(ctrl(List), LB_ADDSTRING, 0, (LPARAM)d.items[i].label.c_str());
                if (i == selected)
                    SendMessage(ctrl(List), LB_SETCURSEL, rows.size(), 0);
                rows.push_back(i);
            }
        auto m = ctrl(Motor);
        SendMessage(m, CB_RESETCONTENT, 0, 0);
        int motor = 0;
        if (d.doc)
        {
            auto list = d.root()->selectNodes(L"Motors/Motors/*");
            for (long i = 0; i < list->length; ++i)
            {
                auto n = list->item[i];
                wstring name = L"Motor " + to_wstring(i + 1) + L"  " + text(n, L"@Name");
                SendMessageW(m, CB_ADDSTRING, 0, (LPARAM)name.c_str());
                if (a && category == Jet && get(a->node, L"../..") == n)
                    motor = i;
            }
        }
        SendMessage(m, CB_SETCURSEL, motor, 0);
        ShowWindow(m, category == Jet ? SW_SHOW : SW_HIDE);
        for (int id : {Copy, Remove, Edit, Grab, Rotate, Apply, FrameItem, Fields})
            EnableWindow(ctrl(id), a != nullptr);
        EnableWindow(ctrl(Add),bool(d.doc));
        EnableWindow(ctrl(FrameItem),bool(d.doc));
        if(page==Components)EnableWindow(ctrl(Grab),canMove());
        syncCommands();
        wstring title = L"Vehicle Editor   /   Sim2027";
        if (d.doc)
            title += L"     " + d.file.filename().wstring() + (dirty ? L"   *" : L"");
        SetWindowTextW(w, title.c_str());
        values();
        status();
        panelsRefresh();
        if(page==Components)setMove(view.moveGizmo);
        redraw();
    }
    void reveal(int t)
    {
        if (t < 0 || t >= Types) return;
        view.visible[t] = true;
        SendMessage(ctrl(Layers + t), BM_SETCHECK, 1, 0);
    }
    void choose(int i)
    {
        if (pending)
            command(Apply, 0);
        selected = i;
        if (auto a = current())
            reveal(a->type);
        refresh();
    }
    fs::path dialog(bool saving = false, bool wheel = false)
    {
        wchar_t path[32768]{};
        if (saving)
            wcscpy_s(path, d.file.c_str());
        OPENFILENAMEW of{sizeof(of)};
        of.hwndOwner = w;
        of.lpstrFile = path;
        of.nMaxFile = 32768;
        of.lpstrFilter = wheel ? L"Wheel mesh (*.fbx)\0*.fbx\0" : L"PCFS vehicle (*.veh)\0*.veh\0All files\0*.*\0";
        auto folder = d.doc ? d.file.parent_path() : fs::absolute("vehicles");
        of.lpstrInitialDir = folder.c_str();
        of.Flags = OFN_NOCHANGEDIR | OFN_PATHMUSTEXIST | (saving ? OFN_OVERWRITEPROMPT : OFN_FILEMUSTEXIST);
        of.lpstrDefExt = L"veh";
        if (!(saving ? GetSaveFileNameW(&of) : GetOpenFileNameW(&of)))
            return {};
        return path;
    }
    bool save(bool as)
    {
        if (!d.doc)
            return false;
        if (pending)
            command(Apply, 0);
        auto dest = as ? dialog(true) : d.file;
        if (dest.empty())
            return false;
        if (!fs::equivalent(dest.parent_path(), d.file.parent_path()) &&
            MessageBoxW(w, L"Assets are relative to the vehicle folder. Save the XML here without copying assets?",
                        L"New vehicle folder", MB_OKCANCEL | MB_ICONWARNING) != IDOK)
            return false;
        d.save(dest);
        history.clean = d.xml();
        dirty = false;
        refresh();
        status(L"Saved " + dest.filename().wstring());
        return true;
    }
    bool leave()
    {
        if (pending)
            command(Apply, 0);
        if (!dirty)
            return true;
        int q = MessageBoxW(w, L"Save changes to this vehicle?", L"Vehicle Editor", MB_YESNOCANCEL | MB_ICONQUESTION);
        return q == IDNO || (q == IDYES && save(false));
    }
    void open(fs::path path)
    {
        if (path.empty() || !leave())
            return;
        SetCursor(LoadCursor(nullptr, IDC_WAIT));
        Document next;
        next.open(path);
        d = move(next);
        failed = dirty = false;
        selected = -1;
        category = Wheel;
        view.moveGizmo=false;framing={};spatialSelection=-1;
        history = {};
        history.clean = d.xml();
        view.selectedNode = -1;
        page = Components;
        browser = {};
        navFocus = nullptr;
        fill_n(selection, 5, -1);
        view.reset(d.model.spec.bodyRadius);
        refresh();
        SetCursor(LoadCursor(nullptr, IDC_ARROW));
    }
    History::State snapshot()
    {
        return {d.xml(), selected, browser.path[0], browser.path[1]};
    }
    void restore(const History::State &s)
    {
        Document next;
        next.file = d.file;
        next.livery = d.livery;
        next.doc = parse(s.xml);
        next.rebuild();
        d = move(next);
        selected = s.selected;
        browser.path[0] = s.treePath;
        browser.path[1] = s.commandPath;
        dirty = s.xml != history.clean;
        failed = false;
    }
    void stepHistory(bool redo)
    {
        if (pending)
            command(Apply, 0);
        auto &from = redo ? history.future : history.past;
        auto &to = redo ? history.past : history.future;
        if (from.empty())
            return;
        auto current = snapshot();
        restore(from.back());
        to.push_back(move(current));
        from.pop_back();
        refresh();
    }
    void done(History::State before)
    {
        auto after = d.xml();
        if (after != before.xml)
            history.record(move(before));
        dirty = after != history.clean;
        refresh();
    }
    void structure(int id)
    {
        if (!d.doc)
            return;
        if (pending)
            command(Apply, 0);
        auto a = current();
        if (!a && id != Add && id != AllXML)
            return;
        wstring mesh, xml;
        if (id == Remove &&
            MessageBoxW(w, L"Delete the selected component? Check any named or indexed references before saving.",
                        L"Delete component", MB_OKCANCEL | MB_ICONWARNING) != IDOK)
            return;
        if (id == Edit || id == AllXML)
        {
            xml = id == Edit ? str(a->node->xml) : d.xml();
            if (DialogBoxParamW(GetModuleHandleW(nullptr), MAKEINTRESOURCEW(101), w, xmlDialog, (LPARAM)&xml) != IDOK)
                return;
        }
        if (id == Add && category == Wheel)
        {
            auto file = dialog(false, true);
            if (file.empty())
                return;
            if (!fs::equivalent(file.parent_path(), d.file.parent_path()))
                throw runtime_error("Choose an FBX in this vehicle folder.");
            mesh = file.filename().wstring();
        }
        auto before = snapshot();
        try
        {
            Node target;
            if (id == Fields)
            {
                Properties props;
                if (!props.edit(w, a->node))
                    return;
                target = a->node;
            }
            if (id == Remove)
            {
                removeItem(*a);
                selected = -1;
            }
            if (id == Add || id == Copy)
                target = addItem(d, category, id == Copy ? a : nullptr,
                                 int(SendMessage(ctrl(Motor), CB_GETCURSEL, 0, 0)), mesh);
            if (id == Edit)
            {
                auto doc = parse(xml);
                target = doc->documentElement;
                if (str(target->nodeName) != tags[category])
                    throw runtime_error("Component type must remain unchanged.");
                a->node->parentNode->replaceChild(target, a->node);
            }
            if (id == AllXML)
            {
                d.doc = parse(xml);
                selected = -1;
            }
            d.rebuild();
            failed = false;
            if (target)
                for (int i = 0; i < int(d.items.size()); i++)
                    if (d.items[i].node == target)
                    {
                        selected = i;
                        reveal(category);
                        break;
                    }
            done(move(before));
        }
        catch (...)
        {
            restore(before);
            refresh();
            throw;
        }
    }
    void preview()
    {
        auto a = spatialItem();
        if (a && a->type == Wheel)
        {
            auto &wheel = d.vehicle->spec.wheels.at(a->index);
            wheel.mount = a->pos;
            wheel.alignment = a->rotation();
        }
        if(page==Definition)spatialInfo();else values();
        redraw();
    }
    void commit(V pos, V rotation)
    {
        auto a = spatialItem();
        if (!a)
            return;
        auto before = snapshot();
        try
        {
            bool moved = (a->pos - pos).length() > 1e-8, turned = (a->angles - rotation).length() > 1e-8;
            if (a->type == Light && a->unresolved && moved)
                throw runtime_error("Use XML to detach a mesh-bound light before moving it.");
            a->write(moved, turned);
            // Seats and light arrays can update multiple tree positions in one edit.
            if (moved && (a->type == Seat || a->type == Light || a->type == Spatial))
                for (auto &other : d.items)
                    if (&other != a && other.coordinate &&
                        ((other.type == Spatial && (other.node == a->node ||
                          (a->type == Light && other.node == a->coordinate->parentNode))) ||
                         (other.type == Light && other.coordinate == a->coordinate)))
                        other.pos = body(xyz(other.coordinate)) + other.base;
            preview();
            done(move(before));
        }
        catch (...)
        {
            restore(before);
            refresh();
            throw;
        }
    }
    void finish(bool accept)
    {
        int mode = tool;
        draggingAxis=false;view.hoverAxis=0;
        tool = mask = 0;
        if (GetCapture() == w)
            ReleaseCapture();
        if (mode == SunRotate)
        {
            if (!accept)
            {
                view.sunYaw = startSun;
                view.sunAlt = startAlt;
            }
        }
        else if (mode && spatialItem())
        {
            if (accept)
                commit(original, angles);
            else
            {
                spatialItem()->pos = original;
                spatialItem()->angles = angles;
                preview();
            }
        }
        if (mode == SunRotate || !accept)status();
        if(mode==Grab && !accept && page==Definition) grid();
        if(mode==Grab || mode==Rotate)spatialInfo();
        redraw();
    }
    void start(int mode)
    {
        if (tool)
            finish(false);
        if (pending)
            command(Apply, 0);
        framing.since=0;
        if (mode != SunRotate)
        {
            auto a = spatialItem();
            if (!a)
                return;
            original = a->pos;
            angles = a->angles;
            if(page==Components)reveal(a->type);
        }
        else
        {
            startSun = view.sunYaw;
            startAlt = view.sunAlt;
        }
        POINT p;
        GetCursorPos(&p);
        ScreenToClient(w, &p);
        if (mode!=Grab && (p.x < leftWidth || p.x >= split || p.y < barHeight))
        {
            p = {(leftWidth+split)/2,(barHeight+height)/2};
            POINT cursor = p;
            ClientToScreen(w, &cursor);
            SetCursorPos(cursor.x, cursor.y);
        }
        tool = mode;
        mask = 0;
        sx = p.x;
        sy = p.y;
        SetCapture(w);
        status(mode == SunRotate ? L"Drag to rotate the sun. Click to accept."
                                 : L"X / Y / Z axis   Shift + axis plane\nLeft click accepts. Esc cancels.");
        redraw();
    }
    void motion(int x, int y)
    {
        double dx = x - sx, dy = y - sy;
        auto &v = view;
        if (orbit)
        {
            if (GetKeyState(VK_SHIFT) < 0)
                v.center = v.center - v.right * (dx * v.distance / v.focal) + v.up * (dy * v.distance / v.focal);
            else if (GetKeyState(VK_CONTROL) < 0)
                v.center = v.center + Z * (dy * v.distance / v.focal);
            else
            {
                v.yaw -= dx * .008;
                v.elevation += dy * .008;
            }
            sx = x;
            sy = y;
            redraw();
        }
        else if (tool == SunRotate)
        {
            v.sunYaw = startSun + dx * .012;
            v.sunAlt = clamp(startAlt - dy * .009, .02, 1.56);
            status(L"Sun azimuth " + to_wstring(int(v.sunYaw / degree)) + L"    elevation " +
                   to_wstring(int(v.sunAlt / degree)));
            redraw();
        }
        else if (tool && spatialItem())
        {
            auto a = spatialItem();
            double depth = max(.1, (original - v.eye).dot(v.forward));
            auto delta = (v.right * dx - v.up * dy) * (depth / v.focal);
            V allowed{double(bool(mask & 1)), double(bool(mask & 2)), double(bool(mask & 4))};
            if (tool == Grab)
            {
                if (mask == 1 || mask == 2 || mask == 4)
                {
                    delta = v.axisDrag(original,mask,dx,dy);
                }
                else if (mask)
                {
                    V normal = V{1, 1, 1} - allowed;
                    if (abs(normal.dot(v.forward)) > .08)
                        delta = delta - v.forward * (delta.dot(normal) / normal.dot(v.forward));
                    else
                        delta = delta - normal * normal.dot(delta);
                }
                a->pos = original + delta;
            }
            else
                a->angles = angles + (mask ? allowed * (dx - dy) : V{0, dy, dx}) * (canRotateMount()?.025:.5);
            preview();
        }
        else if(view.moveGizmo&&canMove()){
            int axis=view.pickAxis(spatialItem()->pos,x-leftWidth,y-barHeight);
            if(axis!=view.hoverAxis){view.hoverAxis=axis;redraw();}
        }
    }
    void command(int id, int event)
    {
        if(id>=paintBase && id<=paintBase+40000){
            int index=id-paintBase-1;
            if(!d.doc || index>=int(d.liveries.size()))return;
            string choice=index<0?"":d.liveries[index].first;
            if(choice==d.livery)return;
            if(tool)finish(false);
            if(pending)command(Apply,0);
            Document next;
            next.file=d.file;
            next.doc=d.doc;
            next.livery=choice;
            next.rebuild();
            d=move(next);
            failed=false;
            refresh();
            status(L"Livery preview only. Vehicle default unchanged.");
            return;
        }
        if(id==ExitApp){SendMessage(w,WM_CLOSE,0,0);return;}
        if(id==CloseFile){
            if(tool)finish(false);
            if(!d.doc || !leave())return;
            d=Document{};
            history={};
            browser={};
            navFocus=nullptr;
            view.selectedNode=selected=-1;
            category=Wheel;
            page=Components;
            fill_n(selection,5,-1);
            failed=dirty=false;
            controls.clear();
            fieldName.clear();
            refresh();
            SetFocus(w);
            return;
        }
        if (id >= Tab)
        {
            panelCommand(id, event);
            return;
        }
        if (id >= Values && id < Values + 6)
        {
            if (event == EN_CHANGE && !writing)
            {
                pending = true;
                status(L"Enter or Apply to update the transform.");
            }
            return;
        }
        if (id == Units)
        {
            if (event == CBN_SELCHANGE)
            {
                bool feet = SendMessage(ctrl(Units), CB_GETCURSEL, 0, 0) == 1;
                SendMessage(ctrl(Units), CB_SETCURSEL, displayUnits::imperial, 0);
                if (tool) finish(false);
                if (pending) command(Apply, 0);
                displayUnits::select(w, feet);
                SendMessage(ctrl(Units), CB_SETCURSEL, feet, 0);
                refresh();
            }
            return;
        }
        if (id == Category && event != CBN_SELCHANGE)
            return;
        if (id == List && event != LBN_SELCHANGE && event != LBN_DBLCLK)
            return;
        if (id == Motor)
            return;
        if (tool)
            finish(false);
        if (pending && id != Apply)
        {
            int index = int(SendMessage(ctrl(List), LB_GETCURSEL, 0, 0));
            int kind = int(SendMessage(ctrl(Category), CB_GETCURSEL, 0, 0));
            command(Apply, 0);
            if (id == Category)
                SendMessage(ctrl(Category), CB_SETCURSEL, kind, 0);
            if (id == List)
                SendMessage(ctrl(List), LB_SETCURSEL, index, 0);
        }
        SetFocus(w);
        if (id >= Layers && id < Layers + Types)
        {
            view.visible[id - Layers] = SendMessage(ctrl(id), BM_GETCHECK, 0, 0) != 0;
            redraw();
            return;
        }
        switch (id)
        {
        case InputActionsMenu:
            inputActionMenu();
            break;
        case FlightLab:
            openFlightLab(w,d.doc?d.file:fs::path{});
            if(dirty)status(L"FlightLab uses the saved vehicle. Save here and reload there to test edits.");
            break;
        case Open:
            open(dialog());
            break;
        case Save:
        case SaveAs:
            save(id == SaveAs);
            break;
        case Undo:
        case Redo:
            stepHistory(id == Redo);
            break;
        case SourceCoordinates:
            showSourceCoordinates=!showSourceCoordinates;
            CheckMenuItem(GetMenu(w),SourceCoordinates,MF_BYCOMMAND|(showSourceCoordinates?MF_CHECKED:MF_UNCHECKED));
            if(page==Definition)grid();
            break;
        case NormalMaps:
            view.gpu.normalStrength = view.gpu.normalStrength ? 0.f : 1.f;
            syncCommands();
            redraw();
            break;
        case Sun:
            view.shadows = !view.shadows;
            syncCommands();
            redraw();
            break;
        case Category:
            category = int(SendMessage(ctrl(Category), CB_GETCURSEL, 0, 0));
            selected = -1;
            reveal(category);
            refresh();
            break;
        case List: {
            int k = int(SendMessage(ctrl(List), LB_GETCURSEL, 0, 0));
            if (k >= 0)
                choose(rows.at(k));
            if (event == LBN_DBLCLK)
                structure(Fields);
            break;
        }
        case Apply:
            if (auto a = current())
            {
                double values[6];
                for (int i = 0; i < 6; i++)
                {
                    auto s = windowText(ctrl(Values + i));
                    wchar_t *end;
                    values[i] = wcstod(s.c_str(), &end);
                    if (end == s.c_str() || *end || !isfinite(values[i]))
                        throw runtime_error("Enter six numeric transform values.");
                }
                V pos = a->pos, r = a->angles;
                a->pos = V{values[0], values[1], values[2]} * (1 / displayUnits::length());
                a->angles = {values[3], values[4], values[5]};
                commit(pos, r);
            }
            break;
        case HomeView:
            framing.since=0;
            view.reset(view.radius);
            redraw();
            break;
        case FrameAll: frameSelection(true); break;
        case NavFrame:
        case FrameItem: frameSelection(); break;
        case NavRotate:
            if(canRotateMount()){setMove(false);start(Rotate);spatialInfo();}
            break;
        case NavMove:
        case Grab: setMove(!view.moveGizmo); break;
        case SunRotate:
        case Rotate:
            start(id);
            break;
        case Fields:
        case Copy:
        case Add:
        case Remove:
        case Edit:
        case AllXML:
            structure(id);
            break;
        }
    }
    void fly()
    {
        if (!d.doc || tool || orbit || GetForegroundWindow() != w || GetFocus() != w || GetKeyState(VK_CONTROL) < 0)
            return;
        auto axis = [](int a, int b) { return (GetAsyncKeyState(a) < 0) - (GetAsyncKeyState(b) < 0); };
        auto delta = view.forward * axis('W', 'S') + view.right * axis('D', 'A') + Z * axis('E', 'Q');
        if (delta.length() > 0)
        {
            view.center = view.center + delta * (view.distance * (GetKeyState(VK_SHIFT) < 0 ? .044 : .009));
            redraw();
        }
    }
    void key(int k)
    {
        bool shift = GetKeyState(VK_SHIFT) < 0;
        if(!tool&&k==VK_ESCAPE&&view.moveGizmo){setMove(false);return;}
        if(!tool&&k=='F'&&GetKeyState(VK_CONTROL)>=0){frameSelection(shift);return;}
        if(!tool&&k=='R'&&canRotateMount()&&GetKeyState(VK_CONTROL)>=0){command(NavRotate,0);return;}
        if(!tool&&k=='G'&&page==Definition&&GetKeyState(VK_CONTROL)>=0){command(NavMove,0);return;}
        if(page==Placement){
            if(k==VK_ESCAPE){placementTool=0;refresh();return;}
            if(k=='F'){framePlacement();return;}
            if(k==VK_DELETE){placementAction(RemovePlace,0);return;}
        }
        if (page != Components && k == VK_DELETE)
        {
            if (browsing() && IsWindowEnabled(ctrl(NavDelete)))
                editBrowser(NavDelete);
            else if (page>=Sections && page<=Actuators && inspected())
                editPanel(DeleteControl);
            return;
        }
        if (page != Components && (k == 'G' || k == 'R' || k == 'F'))
        {
            if (page == Hierarchy && k == 'F')
                panelCommand(FocusNode, 0);
            return;
        }
        if (tool)
        {
            if (k == VK_ESCAPE)
                finish(false);
            else if (k == VK_RETURN)
                finish(true);
            else if (k >= 'X' && k <= 'Z')
            {
                mask = (1 << (k - 'X')) ^ (shift ? 7 : 0);
                POINT p;
                GetCursorPos(&p);
                ScreenToClient(w, &p);
                motion(p.x, p.y);
            }
            return;
        }
        if (GetKeyState(VK_CONTROL) < 0)
        {
            if (k == 'W')command(CloseFile,0);
            if (k == 'S')
                command(shift ? SaveAs : Save, 0);
            if (k == 'O')
                command(Open, 0);
            if (k == 'Z')
                stepHistory(shift);
            if (k == 'Y')
                stepHistory(true);
            if (k == 'D')
            {
                if (page == Components)
                    structure(Copy);
                else if (browsing() && IsWindowEnabled(ctrl(NavDelete)))
                    editBrowser(NavCopy);
                else if (page>=Sections && page<=Actuators && inspected())
                    editPanel(CloneControl);
            }
        }
        else if (k == 'G')
            command(Grab,0);
        else if (k == 'R')
            start(Rotate);
        else if (k == 'F')
            command(FrameItem, 0);
        else if (k == VK_DELETE)
            structure(Remove);
        else if (k == VK_HOME)
            command(HomeView, 0);
    }
    void paint()
    {
        PAINTSTRUCT ps;
        auto dc = BeginPaint(w, &ps);
        if (ps.rcPaint.left < split && ps.rcPaint.right > leftWidth && ps.rcPaint.bottom > barHeight)
        {
            IntersectClipRect(dc,leftWidth,barHeight,split,height);
            try
            {
                if (d.doc && !failed && split > leftWidth && height > barHeight)
                {
                    view.render(d, split-leftWidth, height-barHeight);
                    view.paint(dc, d, spatialIndex(), mask,leftWidth,barHeight);
                }
                else
                {
                    gd::Graphics g(dc);
                    g.TranslateTransform(float(leftWidth),float(barHeight));
                    gd::SolidBrush bg(Color(0xff121821)), fg(Color(0xffebf4ff)), hint(Color(0xff9eb5ce));
                    g.FillRectangle(&bg, 0, 0, split, height);
                    gd::Font title(L"Segoe UI", 28, gd::FontStyleBold, gd::UnitPixel),
                        hintFont(L"Segoe UI", 16, 0, gd::UnitPixel);
                    g.DrawString(failed ? L"Preview unavailable" : L"Vehicle Editor", -1, &title, P(24, height * .4f),
                                 &fg);
                    g.DrawString(failed ? notice.c_str() : L"Open a .veh file or drop it here.", -1,
                                 &hintFont, P(25, height * .4f + 49), &hint);
                }
            }
            catch (...)
            {
                failed = true;
                notice = message();
                redraw();
            }
        }
        EndPaint(w, &ps);
    }
};
} // namespace studio

namespace studio
{
// rcNormalPosition is in workspace coordinates. Use SetWindowPlacement for
// the round trip so a taskbar at the top or left does not introduce drift.
fs::path placementFile()
{
    wchar_t testDir[MAX_PATH]{};
    auto n=GetEnvironmentVariableW(L"SIM2027_VEHICLE_EDITOR_TEST_DIR",testDir,MAX_PATH);
    auto dir=n && n<MAX_PATH ? fs::path(testDir) : displayUnits::preference().parent_path();
    return dir.empty()?fs::path{}:dir/L"vehicle-editor-window.txt";
}
void rememberWindow(HWND w)
{
    WINDOWPLACEMENT wp{sizeof(wp)};
    auto file=placementFile();
    if(file.empty() || !GetWindowPlacement(w,&wp))return;
    auto &r=wp.rcNormalPosition;
    bool maximized=wp.showCmd==SW_SHOWMAXIMIZED || (wp.flags&WPF_RESTORETOMAXIMIZED);
    std::error_code ec;
    fs::create_directories(file.parent_path(),ec);
    if(ec)return;
    auto tmp=file;
    tmp+=L"."+to_wstring(GetCurrentProcessId())+L".tmp";
    ofstream out(tmp);
    out<<"VE1 "<<r.left<<' '<<r.top<<' '<<r.right<<' '<<r.bottom<<' '<<maximized<<'\n';
    out.close();
    if(!out || !MoveFileExW(tmp.c_str(),file.c_str(),MOVEFILE_REPLACE_EXISTING))
        fs::remove(tmp,ec);
}
bool restoreWindow(HWND w)
{
    ifstream in(placementFile());
    WINDOWPLACEMENT wp{sizeof(wp)};
    auto &r=wp.rcNormalPosition;
    string version;
    bool maximized;
    if(!(in>>version>>r.left>>r.top>>r.right>>r.bottom>>maximized) || version!="VE1")return false;
    auto width=int64_t(r.right)-r.left, height=int64_t(r.bottom)-r.top;
    if(width<300 || height<200 || width>32768 || height>32768)return false;

    MONITORINFO m{sizeof(m)};
    if(!GetMonitorInfoW(MonitorFromRect(&r,MONITOR_DEFAULTTONEAREST),&m))return false;
    // Convert the monitor work area to the same coordinates as the saved rect.
    RECT bounds=m.rcWork;
    OffsetRect(&bounds,m.rcMonitor.left-bounds.left,m.rcMonitor.top-bounds.top);
    LONG cx=min(LONG(width),bounds.right-bounds.left),cy=min(LONG(height),bounds.bottom-bounds.top);
    r.left=clamp(r.left,bounds.left,bounds.right-cx);
    r.top=clamp(r.top,bounds.top,bounds.bottom-cy);
    r.right=r.left+cx;
    r.bottom=r.top+cy;
    wp.showCmd=maximized?SW_SHOWMAXIMIZED:SW_SHOWNORMAL;
    return SetWindowPlacement(w,&wp)!=FALSE;
}
LRESULT CALLBACK events(HWND w, UINT msg, WPARAM wp, LPARAM lp)
{
    auto app = (Editor *)GetWindowLongPtrW(w, GWLP_USERDATA);
    if (msg == WM_CREATE)
    {
        app = (Editor *)((CREATESTRUCT *)lp)->lpCreateParams;
        app->w = w;
        SetWindowLongPtrW(w, GWLP_USERDATA, (LONG_PTR)app);
        app->init();
        DragAcceptFiles(w, TRUE);
        return 0;
    }
    if (!app)
        return DefWindowProcW(w, msg, wp, lp);
    auto &e = *app;
    int x = GET_X_LPARAM(lp), y = GET_Y_LPARAM(lp);
    try
    {
        switch (msg)
        {
        case WM_ERASEBKGND: {
            RECT r;
            GetClientRect(w,&r);
            FillRect((HDC)wp,&r,e.panel);
            return 1;
        }
        case WM_MEASUREITEM:
            if(auto item=(MEASUREITEMSTRUCT*)lp; item->CtlType==ODT_COMBOBOX){
                item->itemHeight=20;
                return TRUE;
            }
            break;
        case WM_DRAWITEM:
            if(auto item=(DRAWITEMSTRUCT*)lp; item->CtlType==ODT_COMBOBOX){
                e.drawCombo(*item);
                return TRUE;
            }
            break;
        case WM_CTLCOLORSTATIC:
        case WM_CTLCOLORBTN:
        case WM_CTLCOLOREDIT:
        case WM_CTLCOLORLISTBOX:
            return e.controlColor(msg,(HDC)wp,(HWND)lp);
        case WM_GETMINMAXINFO:
            { RECT minimum{0,0,1060,650};
              AdjustWindowRectEx(&minimum,WS_OVERLAPPEDWINDOW,TRUE,0);
              ((MINMAXINFO *)lp)->ptMinTrackSize={minimum.right-minimum.left,minimum.bottom-minimum.top}; }
            return 0;
        case WM_SIZE:
            if (wp != SIZE_MINIMIZED && !e.ids.empty())
                e.layout();
            return 0;
        case WM_DROPFILES: {
            wchar_t path[32768]{};
            DragQueryFileW((HDROP)wp, 0, path, 32768);
            DragFinish((HDROP)wp);
            e.open(path);
            return 0;
        }
        case WM_NOTIFY:
            if(auto draw=(NMCUSTOMDRAW*)lp; draw->hdr.code==NM_CUSTOMDRAW)
                return e.customDraw(draw);
            e.notifyPanel((NMHDR *)lp);
            return 0;
        case WM_HSCROLL:
            if ((HWND)lp == e.ctrl(Editor::Slider) && e.canTest())
            {
                double f = SendMessage((HWND)lp, TBM_GETPOS, 0, 0) / 2000.;
                e.sampleValue(lerp(e.low, e.high, f));
            }
            return 0;
        case WM_COMMAND:
            e.command(LOWORD(wp), HIWORD(wp));
            return 0;
        case WM_PAINT:
            e.paint();
            return 0;
        case WM_MBUTTONDOWN:
            if (!e.tool && x >= Editor::leftWidth && x < e.split && y>=Editor::barHeight)
            {
                SetFocus(w);
                e.framing.since=0;
                e.orbit = true;
                e.sx = x;
                e.sy = y;
                SetCapture(w);
            }
            return 0;
        case WM_MBUTTONUP:
            if (e.orbit)
            {
                e.orbit = false;
                ReleaseCapture();
            }
            return 0;
        case WM_MOUSEMOVE:
            e.motion(x, y);
            return 0;
        case WM_MOUSEWHEEL:
            if (!e.tool)
            {
                e.framing.since=0;
                e.view.distance = clamp(e.view.distance * pow(.85, GET_WHEEL_DELTA_WPARAM(wp) / 120.), .09, 1e6);
                e.redraw();
            }
            return 0;
        case WM_LBUTTONDOWN:
            SetFocus(w);
            if (e.tool)
                e.finish(true);
            else if (x >= Editor::leftWidth && x < e.split && y >= Editor::barHeight && e.d.doc)
            {
                if (e.pending)
                    e.command(Apply, 0);
                if(e.beginAxis(x,y))return 0;
                if(e.page==Placement){
                    e.placeClick(x-Editor::leftWidth,y-Editor::barHeight);
                    return 0;
                }
                if (e.page == Hierarchy)
                {
                    e.nodeSelect(e.view.pickMesh(e.d, x-Editor::leftWidth, y-Editor::barHeight, e.view.selectedNode));
                    return 0;
                }
                if (e.page != Components)
                    return 0;
                if ((wp & MK_SHIFT) && e.current())
                {
                    auto a = e.current();
                    V old = a->pos;
                    a->pos = e.view.surface(x-Editor::leftWidth, y-Editor::barHeight);
                    e.commit(old, a->angles);
                }
                else
                    e.choose(e.view.pick(e.d, x-Editor::leftWidth, y-Editor::barHeight, e.selected));
            }
            return 0;
        case WM_LBUTTONUP:
            if(e.draggingAxis){e.motion(x,y);e.finish(true);}
            return 0;
        case WM_RBUTTONDOWN:
            if (e.tool)
                e.finish(false);
            return 0;
        case WM_CAPTURECHANGED:
            e.orbit = false;
            if (e.tool)
                e.finish(false);
            return 0;
        case WM_KEYDOWN:
            if (!(lp & (1 << 30)))
                e.key(int(wp));
            return 0;
        case WM_TIMER:
            e.stepFrame();
            e.tickPlayback();
            e.fly();
            return 0;
        case WM_CLOSE:
            if (e.tool)
                e.finish(false);
            if (e.leave()){
                rememberWindow(w);
                DestroyWindow(w);
            }
            return 0;
        case WM_DESTROY:
            PostQuitMessage(0);
            return 0;
        }
    }
    catch (...)
    {
        MessageBoxW(w, message().c_str(), L"Vehicle Editor", MB_OK | MB_ICONERROR);
        return 0;
    }
    return DefWindowProcW(w, msg, wp, lp);
}
int run(HINSTANCE instance)
{
    wchar_t exe[32768];
    GetModuleFileNameW(nullptr, exe, 32768);
    auto root = fs::path(exe).parent_path().parent_path().parent_path();
    // An out-of-tree build may be deeper than the installed build/Release layout.
    // CTest and the IDE set the working directory to the content root.
    if (!fs::is_directory(root / "vehicles") && fs::is_directory("vehicles"))
        root = fs::current_path();
    int argc;
    auto args = CommandLineToArgvW(GetCommandLineW(), &argc);
    if(argc>1 && wstring(args[1])==L"--store-preview-test"){
        LocalFree(args);fs::current_path(root);return storePreviewTest();
    }
    const bool testSpatial=argc>1&&wstring(args[1])==L"--spatial-test";
    const bool paintTest=argc>1 && wstring(args[1])==L"--p38-paint-test";
    const bool apachePreview = argc > 1 && wstring(args[1]) == L"--ah64-preview-test";
    if (apachePreview || (argc > 1 && wstring(args[1]) == L"--preview-test"))
    {
        LocalFree(args);
        fs::current_path(root);
        ofstream log("build/editor-preview.log");
        try {
            Document doc;
            doc.open(fs::absolute(apachePreview ? "vehicles/AH64/AH64.veh" : "vehicles/Kestrel/Kestrel.veh"));
            if (apachePreview && (!doc.controlError.empty() || doc.triangles.empty()))
                throw runtime_error("Apache controls or geometry missing");
            auto view = make_unique<Viewport>();
            view->reset(doc.model.spec.bodyRadius);
            view->render(doc, 960, 540);
            auto &pixels=view->pixels;
            if(pixels.size()!=960*540*4 || doc.vehicle->spec.wheels.size()!=(apachePreview ? 3 : 6))
                throw runtime_error("Vehicle preview incomplete");
            size_t changed=0;
            for(size_t i=4;i<pixels.size();i+=4)
                if(memcmp(pixels.data()+i,pixels.data(),3))++changed;
            if(changed<960*540/100)throw runtime_error("Empty preview");
            ofstream(apachePreview ? "build/editor-ah64.bgra" : "build/editor-kestrel.bgra",ios::binary).write(
                reinterpret_cast<const char*>(pixels.data()), pixels.size());
            log<<(apachePreview ? "AH64" : "Kestrel")<<" preview rendered";
            return 0;
        } catch(...) {log<<"Preview failed"; wofstream("build/editor-preview-error.log")<<message();return 1;}
    }
    if (argc > 1 && wstring(args[1]) == L"--test")
    {
        LocalFree(args);
        fs::current_path(root);
        return selfTest();
    }
    fs::path path;
    if (!paintTest && !testSpatial && argc > 1)
        path = fs::absolute(args[1]);
    LocalFree(args);
    fs::current_path(root);
    INITCOMMONCONTROLSEX ic{sizeof(ic), ICC_WIN95_CLASSES};
    InitCommonControlsEx(&ic);
    WNDCLASSW cls{};
    cls.lpszClassName = L"VehicleStudio";
    cls.lpfnWndProc = events;
    cls.hInstance = instance;
    cls.hCursor = LoadCursor(nullptr, IDC_ARROW);
    cls.style = CS_HREDRAW | CS_VREDRAW;
    RegisterClassW(&cls);
    auto editor = make_unique<Editor>();
    RECT work{};
    SystemParametersInfoW(SPI_GETWORKAREA,0,&work,0);
    HWND w = CreateWindowW(cls.lpszClassName, L"Vehicle Editor", WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN, CW_USEDEFAULT,
                           CW_USEDEFAULT, min(1580L,work.right-work.left), min(930L,work.bottom-work.top), nullptr, nullptr, instance, editor.get());
    if (!w)
        throw runtime_error("Cannot create editor window");
    if(testSpatial){
        int result=editor->spatialTest();
        DestroyWindow(w);
        return result;
    }
    if(paintTest){
        ofstream log("build/editor-paint.log");
        try{
            editor->open(fs::absolute("vehicles/P38/P-38.veh"));
            auto &doc=editor->d;
            auto &view=editor->view;
            auto xml=doc.xml();
            auto menu=editor->paintMenu;
            if(GetMenuItemCount(menu)!=19)throw runtime_error("Livery menu count");
            view.yaw=view.elevation=0;
            view.center={3,0,0};
            view.distance=2.25;
            vector<unsigned char> initial;
            for(string id:{"","yippee","USAAFBF",""}){
                int pos=0;
                if(!id.empty()){
                    for(auto &choice:doc.liveries){++pos;if(choice.first==id)break;}
                }
                editor->command(GetMenuItemID(menu,pos),0);
                log<<id<<" "<<doc.model.native->folder<<endl;
                if(doc.xml()!=xml || doc.livery!=id || editor->dirty ||
                   !(GetMenuState(menu,pos,MF_BYPOSITION)&MF_CHECKED))
                    throw runtime_error("Preview selection");
                view.render(doc,960,540);
                auto &pixels=view.pixels;
                if(initial.empty())initial=pixels;
                if(id!="yippee" && initial!=pixels)throw runtime_error("Default preview changed");
                for(int x:{460,500}){
                    int p=4*(320*960+x);
                    int blue=int(pixels.at(p))-pixels.at(p+2);
                    if(id=="yippee"?blue>-50:blue<15)throw runtime_error("Nose paint mismatch");
                }
                ofstream("build/editor-paint-"+id+".bgra",ios::binary).write(
                    reinterpret_cast<const char*>(pixels.data()),pixels.size());
            }
            DestroyWindow(w);
            return 0;
        }catch(...){wofstream("build/editor-paint-error.log")<<message();return 1;}
    }
    if(!restoreWindow(w))ShowWindow(w, SW_SHOW);
    if (!path.empty())
        try
        {
            editor->open(path);
        }
        catch (...)
        {
            MessageBoxW(w, message().c_str(), L"Cannot open vehicle", MB_ICONERROR);
        }
    MSG msg{};
    while (GetMessageW(&msg, nullptr, 0, 0) > 0)
    {
        if (msg.message == WM_KEYDOWN && msg.hwnd != w)
        {
            int id = GetDlgCtrlID(msg.hwnd);
            if (id == Editor::InCell && (msg.wParam == VK_ESCAPE || msg.wParam == VK_RETURN))
            {
                wstring value = windowText(msg.hwnd);
                SetFocus(editor->ctrl(Editor::Grid));
                if (msg.wParam == VK_RETURN)
                {
                    SetWindowTextW(editor->ctrl(Editor::PropertyValue), value.c_str());
                    SendMessageW(w, WM_COMMAND, Editor::UpdateValue, 0);
                }
                continue;
            }
            if (id == Editor::Grid && (msg.wParam == VK_F2 || msg.wParam == VK_RETURN))
            {
                editor->beginCell();
                continue;
            }
            bool edit = id == Editor::InCell || (id >= Values && id < Values + 6) || id == Editor::PropertyValue ||
                        id == Editor::ArgValue || id == Editor::NavFind || id == Editor::Search ||
                        id == Editor::InputValue || id == Editor::Lower || id == Editor::Upper;
            if(!edit&&(id==Editor::NavTree||id==Editor::Tree||id==List||id==Editor::Grid)&&
                (msg.wParam=='F'||msg.wParam=='G'||msg.wParam=='R'||msg.wParam==VK_HOME||msg.wParam==VK_ESCAPE)){
                SendMessageW(w,WM_KEYDOWN,msg.wParam,msg.lParam);
                continue;
            }
            if (edit && msg.wParam == VK_RETURN)
            {
                if (id == Editor::ArgValue)
                    SendMessageW(w, WM_COMMAND, Editor::ArgAdd, 0);
                else if (id == Editor::NavFind)
                    SendMessageW(w, WM_COMMAND, Editor::NavNext, 0);
                else if (id != Editor::Search)
                    SendMessageW(w, WM_COMMAND,
                                 id == Editor::PropertyValue ? int(Editor::UpdateValue)
                                 : id >= Editor::InputValue  ? int(Editor::TestValue)
                                                             : int(Apply),
                                 0);
                continue;
            }
            if ((!edit || msg.wParam == 'S' || msg.wParam == 'O' || msg.wParam == 'W') && GetKeyState(VK_CONTROL) < 0)
            {
                SendMessageW(w, msg.message, msg.wParam, msg.lParam);
                continue;
            }
        }
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    return 0;
}
} // namespace studio
int WINAPI wWinMain(HINSTANCE instance, HINSTANCE, PWSTR, int)
{
    SetProcessDPIAware();
    CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    Gdiplus::GdiplusStartupInput input;
    ULONG_PTR token;
    Gdiplus::GdiplusStartup(&token, &input, nullptr);
    int code = 1;
    try
    {
        code = studio::run(instance);
    }
    catch (...)
    {
        MessageBoxW(nullptr, studio::message().c_str(), L"Vehicle Editor", MB_ICONERROR);
    }
    Gdiplus::GdiplusShutdown(token);
    CoUninitialize();
    return code;
}
