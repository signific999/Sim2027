// Native workbench. All coordinates in this file belong to the outer window.
// The renderer, mouse solver and live overlay always use viewport-local pixels.
namespace ui
{
using namespace std;
using Fn = function<void()>;
HWND frame = nullptr, view = nullptr, input = nullptr;
WNDPROC editProc;
HFONT regular, bold, captionFont, icons;
HBRUSH editBrush;
constexpr COLORREF ink = RGB(228, 235, 243), muted = RGB(151, 168, 189), bg = RGB(18, 24, 33), panel = RGB(26, 34, 46),
                   raised = RGB(40, 52, 68), line = RGB(52, 66, 83), blue = RGB(33, 76, 92), teal = RGB(83, 224, 201),
                   paper = RGB(9, 20, 30);
struct Hit
{
    RECT r;
    Fn fn;
};
vector<Hit> hits;
int inspectorPage=0,weatherPage=0,regionSlot=0;

int width, height, top, bottom, left, right, drag, hotX = -1, hotY = -1;
int extent[2] = {266, 276}, tab[2] = {0, 2}, side[4] = {0, 0, 1, 1}, scroll[4] = {}, limit[4] = {};
constexpr int worldGroup=21; // 9 fixed groups and 12 regional shortcuts
bool collapsed[2] = {}, full = false, expanded[worldGroup+worldCount] = {true, false, true, false, true, true, true, true, true};
bool timeline = true;
int rulerStart, rulerEnd;
double midnight = 0, rate = 0;
// Prefer the nearest catalogued civil zone within 150 km. Else use mean solar time.
const Zone *viewZone()
{
    static auto zones = timeZones();
    double best = 150000;
    const char *id = nullptr;
    V here = Chart(v.c.lon,v.c.lat).up;
    for (auto &p : places)
    {
        if (p.body != Body::Earth) continue;
        double distance = (Chart(p.lon,p.lat).up-here).length()*v.radius();
        if (distance < best || (distance == best && &p == &places[v.c.homeIndex]))
        {
            best = distance;
            id = p.zoneId;
        }
    }
    if (id)
        for (auto &z : zones)
            if (z.name == id) return &z;
    return nullptr;
}
double civilHour(SYSTEMTIME t)
{
    return (Astronomy_MakeTime(t.wYear,t.wMonth,t.wDay,t.wHour,t.wMinute,0).ut -
            Astronomy_MakeTime(2026,6,21,0,0,0).ut)*24;
}
string query[2], asset = "Trainer", previewId, previewError;
vector<string> catalog, files;
bool placing=false;
optional<scenario::E> copySource;
void cancelPlacement(){
    placing=false;
    copySource.reset();
}
bool vehicleSelected(){
    using namespace scenario;
    return here() && doc.selected>=0 && doc.root.children.at(doc.selected).tag=="vehicle";
}
vector<unsigned char> pixels;
constexpr int thumbW = 384, thumbH = 216;
function<void(string)> commit;
int searching = -1;
optional<V> hover;
string shortNum(double x, int precision = 2)
{
    ostringstream s;
    s << fixed << setprecision(precision) << x;
    return s.str();
}
void refresh()
{
    if (frame)
        InvalidateRect(frame, nullptr, FALSE);
}
void warn(const exception &e)
{
    MessageBox(frame, e.what(), "World Editor", MB_ICONWARNING);
}
void hideEdit()
{
    searching = -1;
    commit = {};
    if (input)
        ShowWindow(input, SW_HIDE);
}
void layout()
{
    if (!view)
        return;
    RECT r;
    GetClientRect(frame, &r);
    width = r.right;
    height = r.bottom;
    top = full ? 0 : 50;
    bottom = full ? height : height - (timeline ? 88 : 28);
    int cap = max(200, (width - 320) / 2);
    left = full || collapsed[0] ? 0 : min(extent[0], cap);
    right = full || collapsed[1] ? 0 : min(extent[1], cap);
    MoveWindow(view, left, top, max(1, width - left - right), max(1, bottom - top), TRUE);
    hideEdit();
    refresh();
}
void showPage(int page){
    inspectorPage=page;
    scroll[2]=0;
}
void switchTo(int t)
{
    tab[side[t]] = t;
    collapsed[side[t]] = false;
    layout();
}
void dock(int t)
{
    int from = side[t];
    int replacement = -1;
    for (int i = 0; i < 4; i++)
        if (i != t && side[i] == from)
        {
            replacement = i;
            break;
        }
    if (replacement == -1)
    {
        replacement = tab[1 - from];
        side[replacement] = from;
    }
    tab[from] = replacement;
    side[t] = 1 - from;
    switchTo(t);
}
void revealSelection(){
    cancelPlacement();
    showPage(0);
    scenario::toolMode=0;
    if(!full)switchTo(2);
}
void duplicateVehicle(){
    if(!vehicleSelected() || !scenario::visible[0] || scenario::locked[0])return;
    auto &e=scenario::doc.root.children[scenario::doc.selected];
    if(scenario::onDeck(e)){
        auto copy=e;
        copy.attrs["id"]=scenario::uniqueId(e.attr("type"));
        copy.attrs.erase("catapult");copy.attrs.erase("station");
        if(scenario::form(frame,{false,true,copy}))revealSelection();
        return;
    }
    copySource=e;
    placing=true;
    refresh();
}
void run(int id)
{
    if (!world)
        return;
    if(id==84){
        full=false;
        showPage(1);
        switchTo(2);
        return;
    }
    if (id == 67 || id == 68)
    {
        displayUnits::select(frame, id == 68);
        CheckMenuRadioItem(GetSubMenu(GetSubMenu(GetMenu(frame), 0), 0), 67, 68, id, MF_BYCOMMAND);
        refresh();
        return;
    }
    if (id >= 60 && id <= 66)
    {
        if (id == 65)
            full = !full;
        else
        {
            full = false;
            if (id < 64)
            {
                switchTo(id - 60);
                return;
            }
            if (id == 64)
                timeline = !timeline;
            if (id == 66)
            {
                side[0] = side[1] = 0;
                side[2] = side[3] = 1;
                tab[0] = 0;
                tab[1] = 2;
                extent[0] = 266;
                extent[1] = 276;
                timeline = true;
                collapsed[0] = collapsed[1] = false;
            }
        }
        layout();
        return;
    }
    if (id == 31 || (id >= 5 && id <= 11))
        rate = 0;
    if(id==40 || id==44 || id==50 || id==51 || id>=100)cancelPlacement();
    action(frame, id);
    if(id==40 && scenario::active() && !scenario::preview){
        showPage(2);
        switchTo(2);
        switchTo(1);
    }
    if((id==45 || id==46 || id>=35000 && id<40000) && scenario::doc.selected>=0)revealSelection();
    if(id==48 || id==50 || id==51){
        scroll[2]=0;
        scenario::pathInScene.clear();
    }
    if (id == 41 || id == 42 || id == 43 || id >= 30000)
        files = pilot::scenarios();
    refresh();
}
LRESULT CALLBACK editKeys(HWND h, UINT m, WPARAM w, LPARAM l)
{
    if (m == WM_KEYDOWN && w == VK_F11)
    {
        hideEdit();
        SetFocus(view);
        run(65);
        return 0;
    }
    if (m == WM_KEYDOWN && (w == VK_ESCAPE || w == VK_RETURN))
    {
        auto cb = commit;
        string s = scenario::field(frame, 900);
        if (w == VK_ESCAPE && searching >= 0)
            query[searching].clear();
        hideEdit();
        SetFocus(view);
        try
        {
            if (cb && w == VK_RETURN)
                cb(s);
        }
        catch (const exception &e)
        {
            warn(e);
        }
        refresh();
        return 0;
    }
    if (m == WM_CHAR && (w == 13 || w == 27))
        return 0;
    return CallWindowProc(editProc, h, m, w, l);
}
void edit(RECT r, string value, function<void(string)> fn, int search = -1)
{
    searching = search;
    commit = move(fn);
    SetWindowText(input, value.c_str());
    SetWindowPos(input, HWND_TOP, r.left + 2, r.top + 2, r.right - r.left - 4, r.bottom - r.top - 4, SWP_SHOWWINDOW);
    SetFocus(input);
    SendMessage(input, EM_SETSEL, 0, -1);
}
void loadThumb()
{
    if (!world || asset == previewId)
        return;
    static map<string, vector<unsigned char>> cache;
    previewId = asset;
    pixels.clear();
    previewError.clear();
    if (asset == "Box" || asset == "Point light")
        return;
    if (cache.contains(asset))
    {
        pixels = cache.at(asset);
        return;
    }
    try
    {
        Camera camera = v.c;
        camera.alt = world->ground(camera.lon, camera.lat);
        camera.yaw = 0;
        auto model = make_unique<fleet::Session>(asset, camera, *world);
        auto studio = make_unique<fleet::VehicleViewport>();
        studio->reset(max(.5, double(model->model.spec.bodyRadius)));
        studio->distance *= .82;
        studio->renderFrame([&]() { model->append(studio->gpu, studio->eye, false, 1e6); }, thumbW, thumbH);
        pixels = move(studio->pixels);
        if (cache.size() >= 24)
            cache.erase(cache.begin());
        cache[asset] = pixels;
    }
    catch (const exception &e)
    {
        previewError = e.what();
    }
}
void insert(optional<Ray> cursor={})
{
    if(!scenario::active())run(40);
    if(!scenario::here() || !v.focus)
        throw runtime_error("Choose a ground point on the scenario planet.");
    auto source=copySource;
    cancelPlacement();
    if(!source && (asset=="Box" || asset=="Point light")){
        run(asset=="Box"?52:53);
        return;
    }
    if(!scenario::visible[0] || scenario::locked[0])
        throw runtime_error("Show and unlock Vehicles in Layers before placing a vehicle.");
    scenario::E e=source.value_or(scenario::E{});
    e.tag="vehicle";
    if(!source)e.attrs["type"]=asset;
    e.attrs["id"]=scenario::uniqueId(e.attr("type"));
    scenario::place(e,*v.focus);
    if(!source && cursor)scenario::pickDeck(e,*cursor);
    if(source){
        auto next=scenario::doc;
        next.selected=int(next.root.children.size());
        next.root.children.push_back(e);
        scenario::apply(move(next));
    }else if(!scenario::form(frame,{false,true,e}))return;
    revealSelection();
    if(scenario::flying(scenario::doc.root.children[scenario::doc.selected]))scenario::focus();
}
void chooseAsset(string name){
    cancelPlacement();
    asset=move(name);
    placing=true;
    SetFocus(view);
}
void tick(double dt)
{
    if (live::clockSync)
        rate = 0;
    if (rate && !live::clockSync && world && drag != 3)
        v.c.hour += dt * rate / 3600.;
    if (!full && !collapsed[side[1]] && tab[side[1]] == 1 && !scenario::gesture.mode)
        loadThumb();
    if (world)
    {
        static ULONGLONG last = 0;
        if (GetTickCount64() - last < 100)
            return;
        last = GetTickCount64();
        POINT p;
        GetCursorPos(&p);
        ScreenToClient(view, &p);
        RECT r;
        GetClientRect(view, &r);
        hover.reset();
        if (PtInRect(&r, p) && r.bottom > 0)
            hover = v.pick(*world, (2. * p.x - r.right) / r.bottom, 1. - 2. * p.y / r.bottom);
        refresh();
    }
}
void tool(int mode)
{
    scenario::toolMode = mode;
    cancelPlacement();
    if (mode && scenario::here() && scenario::doc.selected >= 0)
    {
        auto &e = scenario::doc.root.children.at(scenario::doc.selected);
        if (mode == 3 && !scenario::box(e))
            throw runtime_error("Select a scenery box to scale it.");
        if (mode == 2 && e.tag == "area" && !scenario::box(e))
            throw runtime_error("Point lights have no heading.");
    }
}
string lower(string s)
{
    for (char &c : s)
        c = char(tolower((unsigned char)c));
    return s;
}
struct Painter
{
    HDC dc;
    void fill(int x, int y, int w, int h, COLORREF c)
    {
        RECT r{x, y, x + w, y + h};
        SetDCBrushColor(dc, c);
        FillRect(dc, &r, (HBRUSH)GetStockObject(DC_BRUSH));
    }
    void label(int x, int y, int w, int h, string s, COLORREF color = ink, HFONT font = nullptr, bool center = false)
    {
        RECT r{x, y, x + w, y + h};
        SetTextColor(dc, color);
        SelectObject(dc, font ? font : regular);
        DrawTextA(dc, s.c_str(), -1, &r,
                  DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS | DT_NOPREFIX | (center ? DT_CENTER : 0));
    }
    bool hit(int x, int y, int w, int h, Fn cb)
    {
        RECT r{x, y, x + w, y + h};
        hits.push_back({r, move(cb)});
        return PtInRect(&r, {hotX, hotY});
    }
    void button(int x, int y, int w, int h, string s, Fn cb, bool on = false, bool enabled = true)
    {
        bool hover = enabled && hit(x, y, w, h, move(cb));
        bool launch = enabled && s == "Run   F5";
        fill(x, y, w, h, launch ? teal : !enabled ? panel : on ? blue : hover ? line : raised);
        if (launch)
        {
            label(x, y, w, h, s, paper, bold, true);
            return;
        }
        if (on && y == 9)
            fill(x, y + h - 2, w, 2, teal);
        label(x + 3, y, w - 6, h, s, !enabled ? muted : on ? teal : ink, bold, true);
    }
    void field(int x, int y, int w, string name, string value, function<void(string)> fn)
    {
        int split = w * 42 / 100;
        label(x, y, split, 30, name, muted);
        RECT r{x + split, y, x + w, y + 30};
        bool over = hit(r.left, y, w - split, 30, [=] { edit(r, value, fn); });
        fill(r.left, y, w - split, 30, over ? line : bg);
        label(r.left + 8, y, w - split - 14, 30, value, ink);
    }
    void toolbar()
    {
        fill(0, 0, width, 49, panel);
        fill(0, 49, width, 1, line);
        int x = 10;
        auto b = [&](string text, int w, Fn cb, bool active = false, bool enabled = true) {
            static const map<string, wchar_t> glyphs = {
                {"New", 0xe710},    {"Save", 0xe74e},     {"Move", 0xe7c2},     {"Rotate", 0xe7ad},
                {"Scale", 0xe740},  {"Select", 0xe8b0},   {"Undo", 0xe7a7},     {"Redo", 0xe7a6},
                {"Layers", 0xe81e}, {"Explorer", 0xe774}, {"Timeline", 0xe823}, {"Inspector", 0xe90f}};
            if (width >= 1370 && glyphs.contains(text))
            {
                w += 23;
                bool over = enabled && hit(x, 9, w, 31, cb);
                fill(x, 9, w, 31, active ? blue : over ? line : panel);
                if (active)
                    fill(x, 38, w, 2, teal);
                RECT area{x + 3, 9, x + 25, 40};
                SetTextColor(dc, !enabled ? muted : active ? teal : ink);
                SelectObject(dc, icons);
                auto icon = glyphs.at(text);
                if (text == "Move")
                {
                    auto pen = CreatePen(PS_SOLID, 1, GetTextColor(dc));
                    auto oldPen = SelectObject(dc, pen);
                    for (auto d : array<POINT, 4>{{{1, 0}, {0, 1}, {-1, 0}, {0, -1}}})
                    {
                        int a = x + 14 + 7 * d.x, b = 24 + 7 * d.y;
                        MoveToEx(dc, x + 14, 24, nullptr);
                        LineTo(dc, a, b);
                        LineTo(dc, a - 3 * d.x + 3 * d.y, b - 3 * d.y + 3 * d.x);
                        MoveToEx(dc, a, b, nullptr);
                        LineTo(dc, a - 3 * d.x - 3 * d.y, b - 3 * d.y - 3 * d.x);
                    }
                    SelectObject(dc, oldPen);
                    DeleteObject(pen);
                }
                else
                    DrawTextW(dc, &icon, 1, &area, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
                label(x + 27, 9, w - 28, 31, text, !enabled ? muted : active ? teal : ink, bold);
            }
            else
                button(x, 9, w, 31, text, cb, active, enabled);
            x += w + 4;
        };
        b(
            "Explorer", 72,
            [] {
                if (collapsed[side[0]] || tab[side[0]] != 0)
                    switchTo(0);
                else
                {
                    collapsed[side[0]] = true;
                    layout();
                }
            },
            !collapsed[side[0]] && tab[side[0]] == 0);
        b(width>=1000?"New scenario":"New",width>=1000?100:48, [] { run(40); });
        b("Save", 48, [] { run(41); }, false, scenario::active());
        int selected = scenario::doc.selected;
        bool ok = scenario::here() && selected >= 0;
        if (ok)
        {
            int layer = scenario::kind(scenario::doc.root.children[selected]);
            ok = scenario::visible[layer] && !scenario::locked[layer];
        }
        auto *e = ok ? &scenario::doc.root.children[selected] : nullptr;
        if(e && scenario::pinned(*e)){ok=false;e=nullptr;}
        x += 7;
        b("Select", 55, [] { tool(0); }, scenario::toolMode == 0);
        b("Move", 52, [] { tool(1); }, scenario::toolMode == 1, ok);
        b("Rotate", 60, [] { tool(2); }, scenario::toolMode == 2, e && (e->tag == "vehicle" || scenario::box(*e)));
        b("Scale", 52, [] { tool(3); }, scenario::toolMode == 3, e && scenario::box(*e));
        x += 7;
        b("+ Add", 66, [] { cancelPlacement();switchTo(1); }, !collapsed[side[1]] && tab[side[1]] == 1);
        if (width >= 1110)
        {
            b("Undo", 50, [] { run(50); }, false, !scenario::undo.empty());
            b("Redo", 50, [] { run(51); }, false, !scenario::redo.empty());
        }
        x += 8;
        b(v.map ? "Satellite" : "Perspective", 94, [] { run(1); }, v.map);
        b("Layers", 57, [] { switchTo(3); }, !collapsed[side[3]] && tab[side[3]] == 3);
        b(
            "Inspector", 78,
            [] {
                if (!collapsed[side[2]] && tab[side[2]] == 2)
                {
                    collapsed[side[2]] = true;
                    layout();
                }
                else
                    switchTo(2);
            },
            !collapsed[side[2]] && tab[side[2]] == 2);
        if (width - x > 185)
            b(
                "Timeline", 76,
                [] {
                    timeline = !timeline;
                    layout();
                },
                timeline);
        if (width - x >= 85)
            button(width - 85, 9, 75, 31, "Run   F5", [] { run(43); }, scenario::active(), scenario::active());
    }
    void browse(int t, int x, int y, int w)
    {
        RECT r{x, y, x + w, y + 31};
        fill(x, y, w, 31, bg);
        label(x + 9, y, w - 35, 31, query[t].empty() ? "Search..." : query[t], query[t].empty() ? muted : ink);
        hit(x, y, w - 28, 31, [=] { edit(r, query[t], {}, t); });
        if (!query[t].empty())
            button(x + w - 26, y + 3, 23, 25, "x", [=] {
                query[t].clear();
                scroll[t] = 0;
            });
        y += 42;
        if (t == 1)
        {
            int h = min(145, w * 9 / 16);
            fill(x, y, w, h, paper);
            if (!pixels.empty() && previewId == asset)
            {
                BITMAPINFO info{};
                auto &b = info.bmiHeader;
                b.biSize = sizeof(b);
                b.biWidth = thumbW;
                b.biHeight = -thumbH;
                b.biPlanes = 1;
                b.biBitCount = 32;
                int dw = min(w, h * 16 / 9);
                SetStretchBltMode(dc, HALFTONE);
                StretchDIBits(dc, x + (w - dw) / 2, y, dw, h, 0, 0, thumbW, thumbH, pixels.data(), &info,
                              DIB_RGB_COLORS, SRCCOPY);
            }
            else if (asset == "Box" || asset == "Point light")
            {
                int a = x + w / 2, b = y + h / 2;
                auto pen = CreatePen(PS_SOLID, 2, teal);
                auto old = SelectObject(dc, pen);
                auto brush = SelectObject(dc, GetStockObject(DC_BRUSH));
                SetDCBrushColor(dc, blue);
                if (asset == "Box")
                {
                    POINT face[] = {{a - 42, b - 14}, {a, b - 35}, {a + 42, b - 14},
                                    {a + 42, b + 17}, {a, b + 38}, {a - 42, b + 17}};
                    Polygon(dc, face, 6);
                    MoveToEx(dc, a - 42, b - 14, nullptr);
                    LineTo(dc, a, b + 7);
                    LineTo(dc, a + 42, b - 14);
                    MoveToEx(dc, a, b + 7, nullptr);
                    LineTo(dc, a, b + 38);
                }
                else
                {
                    for (int i = 0; i < 8; i++)
                    {
                        double angle = i * 45 * rad;
                        MoveToEx(dc, a + int(27 * cos(angle)), b + int(27 * sin(angle)), nullptr);
                        LineTo(dc, a + int(37 * cos(angle)), b + int(37 * sin(angle)));
                    }
                    Ellipse(dc, a - 19, b - 19, a + 20, b + 20);
                }
                SelectObject(dc, brush);
                SelectObject(dc, old);
                DeleteObject(pen);
            }
            else
                label(x + 5, y, w - 10, h, previewError.empty() ? "Loading preview..." : previewError, muted,
                      captionFont, true);
            y += h + 6;
            label(x, y, w, 24, asset, ink, bold);
            y += 28;
            if(placing){
                label(x,y,w-68,30,"Click in viewport",teal,bold);
                button(x+w-68,y,68,30,"Cancel",[]{cancelPlacement();});

            }else button(x,y,w,30,"Place in viewport",[]{chooseAsset(asset);},true);
            y+=35;
            if(v.focus){
                button(x,y,w,27,"Use selected point",[]{insert();});
                y+=32;
            }
            y+=5;
        }
        struct Row
        {
            string text;
            Fn cb;
            bool header, on;
        };
        vector<Row> rows;
        string q = lower(query[t]);
        auto group = [&](int index, string title, auto generate) {
            vector<Row> list;
            auto add = [&](string s, Fn fn, bool on = false, string more = "") {
                if (q.empty() || lower(s + " " + more).find(q) != string::npos)
                    list.push_back({s, fn, false, on});
            };
            generate(add);
            if (list.empty())
                return;
            bool open = !q.empty() || expanded[index];
            rows.push_back({string(open ? "-   " : "+   ") + title + "   " + to_string(list.size()),
                            [=] {
                                expanded[index] = !expanded[index];
                                scroll[t] = 0;
                            },
                            true, false});
            if (open)
                rows.insert(rows.end(), list.begin(), list.end());
        };
        if (!t)
        {
            if (scenario::active())
                group(5, "SCENE", [&](auto add) {
                    for (int i = 0; i < int(scenario::doc.root.children.size()); ++i)
                    {
                        auto &e = scenario::doc.root.children[i];
                        if(!scenario::manipulable(e)){
                            add(e.tag+"   /   "+e.attr("id"),[i]{
                                scenario::pathInScene={size_t(i)};
                                showPage(2);
                                switchTo(2);
                            });
                            continue;
                        }
                        int kind = scenario::kind(e);
                        add(
                            e.attr("id") + "   /   " + (kind ? e.children[0].tag : e.attr("type")),
                            [=] {
                                if (!scenario::visible[kind] || scenario::locked[kind])
                                    throw runtime_error("Show and unlock this layer first.");
                                cancelPlacement();
                                showPage(0);
                                scenario::doc.selected = i;
                                scenario::toolMode = 0;
                                switchTo(2);
                            },
                            i == scenario::doc.selected);
                    }
                });
            if (live::connected())
                group(8, live::tape.active()?"RECORDED VEHICLES":"LIVE VEHICLES", [&](auto add) {
                    for (unsigned i = 0; i < live::frame.count; i++)
                    {
                        auto &u = live::frame.vehicles[i];
                        add(string(u.id) + "   /   " + u.type, [i] { live::select(int(i)); }, live::follow == int(i));
                    }
                });
            const auto destinations=entriesByWorld();
            const int active=int(v.c.planet);
            auto worldSites = [&](int body) {
                group(worldGroup+body, string(bodyNames[body])+" / Entries", [&](auto add) {
                    for(int i:destinations[body]){
                        const auto &p=places[i];
                        add(entryLabel(i),[i]{run(100+i);},i==v.c.homeIndex,
                            string(p.id)+" "+bodyNames[body]+" "+p.name);
                    }
                    for(auto &p:geography::landmarks())if(int(p.body)==body){
                        add("Landmark / "+p.name,[p]{
                            live::follow=-1;
                            if(v.c.planet!=p.body)switchWorld(int(p.body));
                            v.focus.reset();v.zoom=0;v.fly=false;v.map=true;
                            v.c.lon=p.lon;v.c.lat=p.lat;v.c.pitch=-90*rad;v.c.yaw=0;
                            v.span=max(12000.,p.impact.radius*1.6);
                        });
                    }
                });
            };
            // Put the selected world's destinations above the long world list.
            static int lastWorld=-1;
            if(active!=lastWorld){
                if(lastWorld!=-1)expanded[worldGroup+lastWorld]=false;
                expanded[worldGroup+active]=lastWorld!=-1 || v.c.planet!=Body::Earth;
                lastWorld=active;
                scroll[0]=0;
            }
            worldSites(active);
            group(0, "WORLDS", [&](auto add) {
                for (int i = 0; i < worldCount; i++)
                    add(
                        bodyNames[i],
                        [i] {
                            live::follow = -1;
                            live::clockSync = false;
                            rate = 0;
                            switchWorld(i);
                            expanded[worldGroup+i]=true;
                            scroll[0]=0;
                        },
                        int(v.c.planet) == i);
            });
            for(int body=0;body<worldCount;++body)
                if(body!=active)worldSites(body);
            group(1, "Earth / Airports", [&](auto add) {
                auto &sites = airfield::catalog().sites;
                for (auto &site : sites)
                {
                    auto b = site.bounds;
                    add(site.id + "   /   " + to_string(site.strips.size()) + " runways", [b] {
                        live::follow = -1;
                        if (v.c.planet != Body::Earth)
                            go(placeIndex("slc"));
                        v.focus.reset();
                        v.zoom = 0;
                        v.c.lon = (b.x + b.z) * .5;
                        v.c.lat = (b.y + b.w) * .5;
                        v.c.pitch = -90 * rad;
                        v.c.yaw = 0;
                        v.fly = false;
                        v.map = true;
                        v.span = max(1300., max(b.z - b.x, b.w - b.y) * 65000.);
                    });
                }
            });
            group(2, "SCENARIOS", [&](auto add) {
                for (auto file : files)
                    add(file, [file] {
                        if (scenario::discard(frame)){
                            cancelPlacement();
                            scenario::open(pilot::Element::read(filesystem::path("scenarios") / file));
                            revealSelection();
                        }
                    });
            });
            const char *regions[] = {"Earth / Salt Lake", "Earth / Utah Valley", "Earth / Hawaii",
                                     "Earth / NW Hawaii", "Earth / Europe", "Earth / Japan", "Earth / Other",
                                     "Moon / Copernicus", "Moon / Tranquility", "Moon / Other",
                                     "Mars / Jezero", "Mars / Other"};
            static_assert(9+size(regions)==worldGroup);
            auto region = [](const Destination &p) {
                if(outerWorld(p.body))return -1;
                if (p.body == Body::Moon)
                    return abs(p.lon+20)<3 && abs(p.lat-10)<3 ? 7 : abs(p.lon-23)<3 && abs(p.lat)<3 ? 8 : 9;
                if (p.body == Body::Mars)
                    return abs(p.lon-78)<4 && abs(p.lat-19)<4 ? 10 : 11;
                if (p.lon>-115 && p.lon<-109 && p.lat>37 && p.lat<42) return p.lat<40.45 ? 1 : 0;
                if ((p.lon<-154 || p.lon>175) && p.lat>18 && p.lat<31) return p.lon<-161 || p.lon>0 ? 3 : 2;
                if (p.lon>-11 && p.lon<35 && p.lat>35 && p.lat<70) return 4;
                if (p.lon>129 && p.lon<146 && p.lat>30 && p.lat<46) return 5;
                return 6;
            };
            for (int k=0; q.empty() && k<int(size(regions)); ++k)
                group(9+k, regions[k], [&](auto add) {
                    for (int i=0; i<int(places.size()); ++i)
                    {
                        auto &p = places[i];
                        if (region(p)!=k) continue;
                        string prefix = i>=int(size(defaultPlaces)) ? "My / " : "";
                        add(prefix+p.name, [i] { run(100+i); }, i==v.c.homeIndex, string(p.id)+" "+regions[k]);
                    }
                });
        }
        else
        {
            group(6, "SCENERY", [&](auto add) {
                for (string s : {"Box", "Point light"})
                    add(s, [s] { chooseAsset(s); }, s == asset);
            });
            group(7, "VEHICLES", [&](auto add) {
                for (auto s : catalog)
                    add(s, [s] { chooseAsset(s); }, s == asset);
            });
        }
        int visibleRows = max(1, (bottom - y - 6) / 27);
        limit[t] = max(0, int(rows.size()) - visibleRows);
        scroll[t] = clamp(scroll[t], 0, limit[t]);
        if (rows.empty())
            label(x, y, w, 28, "No matches", muted);
        for (int n = scroll[t]; n < int(rows.size()) && y + 26 < bottom; n++, y += 27)
        {
            auto &a = rows[n];
            bool hover = hit(x, y, w, 26, a.cb);
            if (a.on || hover || a.header)
                fill(x, y, w, 26, a.on ? blue : hover ? raised : bg);
            int inset = a.header ? 7 : 18;
            label(x + inset, y, w - inset - 3, 26, a.text,
                  a.on       ? teal
                  : a.header ? muted
                             : ink,
                  a.header ? captionFont : regular);
        }
        if (limit[t])
        {
            int track = bottom - 10 - (top + 90 + (t ? 235 : 0));
            int len = max(14, track * visibleRows / int(rows.size()));
            fill(x + w + 4, bottom - 10 - track + scroll[t] * (track - len) / limit[t], 3, len, muted);
        }
    }
    #include "world_panels.inl"
    void inspector(int x, int y, int w)
    {
        using namespace scenario;
        const char *pages[]={"Inspect","Weather","Scenario"};
        for(int i=0;i<3;i++)
            button(x+i*w/3,y,w/3-2,29,pages[i],[i]{showPage(i);},inspectorPage==i);
        y+=36;
        if(inspectorPage || vehicleSelected()){specialPanel(x,y,w);return;}
        bool selected = here() && doc.selected >= 0;
        auto &entry = places[v.c.homeIndex];
        label(x, y, w, 21, selected ? "SCENARIO OBJECT" : "VIEWPOINT", teal, captionFont);
        y += 24;
        auto prop = [&](string key, string value) {
            label(x, y, w * 42 / 100, 26, key, muted);
            label(x + w * 42 / 100, y, w * 58 / 100, 26, value, ink);
            y += 27;
        };
        auto row = [&](string key, string value, function<void(string)> fn) {
            field(x, y, w, key, value, fn);
            y += 35;
        };
        auto numeric = [&](string key, double value, double lo, double hi, function<void(double)> set) {
            row(key, number(value), [=](string s) {
                double val;
                string extra;
                istringstream in(s);
                if (!(in >> val) || in >> extra || !(val >= lo && val <= hi))
                    throw runtime_error("Expected " + number(lo) + " to " + number(hi));
                set(val);
            });
        };
        double length = displayUnits::length();
        auto measure = [&](string key, double value, double lo, double hi, function<void(double)> set) {
            bool speed = key == "Speed";
            double factor = speed ? displayUnits::speed() : length;
            key += string(" ") + (speed ? displayUnits::speedUnit() : displayUnits::unit());
            numeric(key, value * factor, lo * factor, hi * factor,
                    [=](double n) { set(clamp(n / factor, lo, hi)); });
        };
        if (selected)
        {
            int index = doc.selected;
            auto &e = doc.root.children[index];
            auto c = location(e);
            label(x, y, w, 27, e.attr("id"), ink, bold);
            y += 33;
            prop("Type", e.children[0].tag);
            if (!visible[kind(e)] || locked[kind(e)])
            {
                label(x, y, w, 28, "Layer hidden or locked", muted);
                return;
            }
            auto change = [index](string key, double n) {
                auto next = doc;
                auto &a = next.root.children.at(index);
                if (key == "lon" || key == "lat")
                {
                    auto c = location(a);
                    a.attrs.erase("east");
                    a.attrs.erase("north");
                    a.attrs["lat"] = number(c.lat);
                    a.attrs["lon"] = number(c.lon);
                }
                auto &target = key != "lon" && key != "lat" ? a.children[0] : a;
                target.attrs[key] = number(n);
                scenario::apply(move(next));
            };
            numeric("Latitude", c.lat, -90, 90, [=](double n) { change("lat", n); });
            numeric("Longitude", c.lon, -180, 180, [=](double n) { change("lon", n); });
            if (box(e))
                numeric("Heading", heading(e) / rad, -360, 360, [=](double n) { change("heading", n); });
            if (box(e))
            {
                row(string("Size ") + displayUnits::unit(), displayUnits::scaled(e.children[0].attr("size"), length), [=](string s) {
                    auto next = doc;
                    auto &part = next.root.children.at(index).children[0];
                    fleet::Attributes a{part.attrs};
                    double base = a.vec("offset", "0 0 0").z - a.vec("size").z / 2;
                    part.attrs["size"] = displayUnits::scaled(s, 1 / length);
                    double height = fleet::Attributes{part.attrs}.vec("size").z;
                    part.attrs["offset"] = "0 0 " + number(base + height / 2);
                    scenario::apply(move(next));
                });
            }
            else
                measure("Range", stod(e.children[0].attr("range", "100")), .01, 100000,
                        [=](double n) { change("range", n); });
            y += 10;
            button(x, y, w, 31, "All properties   Enter", [] { run(46); }, true);
            y += 37;
            button(x, y, w / 2 - 2, 30, "Frame   F", [] { run(49); });
            button(x + w / 2 + 2, y, w / 2 - 2, 30, "Remove", [] { run(48); });
            y += 38;
            button(x, y, w, 29, "Clear selection", [] {
                scenario::doc.selected = -1;
                scenario::toolMode = 0;
            });
        }
        else
        {
            label(x, y, w, 26, entry.name, ink, bold);
            y += 30;
            prop("World", bodyNames[int(v.c.planet)]);
            button(x, y, w, 30, v.fly ? "Flying   WASD / Q E    G to exit" : "Fly through terrain    G",
                   [] { run(70); }, v.fly);
            y += 35;
            numeric("Latitude", v.c.lat, -90, 90, [](double n) {
                live::follow = -1;
                v.c.lat = n;
            });
            numeric("Longitude", v.c.lon, -180, 180, [](double n) {
                live::follow = -1;
                v.c.lon = n;
            });
            measure(v.map ? "Span" : "Altitude", v.map ? v.span * 2 : v.c.alt, v.map ? .2 : -50000, 50000000,
                    [](double n) {
                        if (v.map)
                            v.span = n / 2;
                        else
                            v.c.alt = n;
                    });
            numeric("Heading", wrap(v.c.yaw / rad), -360, 360, [](double n) { v.c.yaw = n * rad; });
            if (!v.map)
                numeric("Pitch", v.c.pitch / rad, -90, 90, [](double n) { v.c.pitch = n * rad; });
            y += 9;
            button(x, y, w, 30, "Save view as entry", [] { run(20); }, true);
            y += 35;
            bool custom=v.c.homeIndex>=int(size(defaultPlaces));
            button(x,y,w/2-2,29,"Edit entry",[]{run(21);},false,custom);
            button(x+w/2,y,w/2,29,"Update from view",[]{run(24);},false,custom);
            y+=34;
            button(x,y,w,29,"New entry at selected point",[]{run(23);},false,v.focus.has_value());
            y+=36;
        }
        if (v.focus && y + 105 < bottom)
        {
            fill(x, y, w, 1, line);
            y += 12;
            label(x, y, w, 20, "SURFACE POINT", teal, captionFont);
            y += 23;
            prop("Latitude", shortNum(latitude(*v.focus), 7));
            prop("Longitude", shortNum(longitude(*v.focus), 7));
            prop("Height", shortNum((v.focus->length() - v.radius()) * length) + " " + displayUnits::unit());
        }
    }
    void layers(int x, int y, int w)
    {
        button(x, y, w, 31, v.c.planet==Body::Titan?"Entries + detail areas":"Entry locations + headings", [] { run(71); }, showEntries);
        y += 39;
        if(showEntries && v.c.planet==Body::Venus){
            int i=0;
            for(auto id:maxwellPeakEntries){
                int index=placeIndex(id);
                const char *names[]={"Summit","West","North"};
                button(x+w*i/3,y,w/3-2,26,names[i],[index]{run(100+index);},index==v.c.homeIndex);
                ++i;
            }
            y+=32;
        }
        label(x, y, w, 24, "SCENARIO LAYERS", teal, captionFont);
        y += 32;
        const char *names[] = {"Vehicles", "Boxes", "Lights"};
        for (int i = 0; i < 3; i++, y += 41)
        {
            label(x, y, w - 125, 30, names[i]);
            button(
                x + w - 125, y, 59, 29, scenario::visible[i] ? "Shown" : "Hidden",
                [i] { scenario::visible[i] = !scenario::visible[i]; }, scenario::visible[i]);
            button(
                x + w - 62, y, 62, 29, scenario::locked[i] ? "Locked" : "Free",
                [i] { scenario::locked[i] = !scenario::locked[i]; }, scenario::locked[i]);
        }
        fill(x, y, w, 1, line);
        y += 12;
        label(x, y, w, 23, "OVERLAYS", teal, captionFont);
        y += 31;
        button(x, y, w, 31, live::tape.active()?"Close recording":"Open recording...", [] { run(390); }, live::tape.active());
        y += 39;
        button(x, y, w, 31, "Live vehicle markers", [] { run(30); }, live::markers);
        y += 39;
        button(x, y, w, 31, "Draft labels", [] { live::labels = !live::labels; }, live::labels);
        y += 39;
        button(
            x, y, w, 31, "Use simulator UTC",
            [] {
                rate = 0;
                run(31);
            },
            live::clockSync);
    }
    void dockPanel(int s, int x, int w)
    {
        if (!w)
            return;
        fill(x, top, w, bottom - top, panel);
        int a = x + 10;
        const char *names[] = {"Explorer", "Library", "Inspector", "Layers"};
        int n = 0;
        for (int t : side)
            if (t == s)
                ++n;
        int stride = (w - 68) / n;
        for (int i = 0; i < 4; i++)
            if (side[i] == s)
            {
                bool on = tab[s] == i;
                bool highlight = hit(a, top, stride, 38, [i] { switchTo(i); });
                if (highlight)
                    fill(a, top, stride, 38, raised);
                label(a + 2, top, stride - 4, 38, names[i], on ? ink : muted, bold, true);
                if (on)
                    fill(a, top + 36, stride, 2, teal);
                a += stride;
            }
        button(x + w - 55, top + 7, 21, 24, s ? "<" : ">", [s] { dock(tab[s]); });
        button(x + w - 31, top + 7, 21, 24, "-", [s] {
            collapsed[s] = true;
            layout();
        });
        int state = SaveDC(dc);
        IntersectClipRect(dc, x, top + 40, x + w, bottom);
        int y = top + 50;
        if (tab[s] < 2)
            browse(tab[s], x + 13, y, w - 26);
        else if (tab[s] == 2)
            inspector(x + 13, y, w - 26);
        else
            layers(x + 13, y, w - 26);
        RestoreDC(dc, state);
        fill(s ? x : x + w - 4, top, 4, bottom - top, line);
    }
    void footer()
    {
        int y = height - 28;
        if (timeline)
        {
            fill(0, bottom, width, 60, panel);
            fill(0, bottom, width, 1, line);
            auto utc = Astronomy_UtcFromTime(
                Astronomy_AddDays(Astronomy_MakeTime(2026, 6, 21, 0, 0, 0), v.c.hour / 24 + 1e-9));
            bool local = localClock && v.c.planet == Body::Earth;
            auto zone = local ? viewZone() : nullptr;
            double offset = local ? round(v.c.lon*4)/60 : 0;
            if (zone)
            {
                SYSTEMTIME t{WORD(utc.year),WORD(utc.month),0,WORD(utc.day),WORD(utc.hour),WORD(utc.minute)}, wall{};
                if (SystemTimeToTzSpecificLocalTimeEx(&zone->info,&t,&wall))
                    offset = round((civilHour(wall)-civilHour(t))*60)/60;
                else zone = nullptr;
            }
            utc = Astronomy_UtcFromTime(Astronomy_AddDays(Astronomy_MakeTime(2026,6,21,0,0,0),
                                                          (v.c.hour+offset)/24+1e-9));
            char date[48];
            sprintf_s(date, "%04d-%02d-%02d %02d:%02d", utc.year, utc.month, utc.day, utc.hour, utc.minute);
            field(12, bottom + 15, 248, local ? (zone ? "Local" : "Solar") : "UTC", date, [zone,offset](string s) {
                int Y, M, D, h, m, n;
                if (sscanf_s(s.c_str(), "%d-%d-%d %d:%d%n", &Y, &M, &D, &h, &m, &n) != 5 || n != s.size() || Y < 1601 ||
                    Y > 9999 || M < 1 || M > 12 || D < 1 || D > 31 || h < 0 || h > 23 || m < 0 || m > 59)
                    throw runtime_error("Enter time as YYYY-MM-DD HH:MM.");
                auto time = Astronomy_MakeTime(Y, M, D, h, m, 0);
                auto result = Astronomy_UtcFromTime(time);
                if (result.day != D || result.month != M)
                    throw runtime_error("Check the calendar date.");
                live::clockSync = false;
                rate = 0;
                SYSTEMTIME wall{WORD(Y),WORD(M),0,WORD(D),WORD(h),WORD(m)}, t{}, back{};
                if (zone)
                {
                    if (!TzSpecificLocalTimeToSystemTimeEx(&zone->info,&wall,&t) ||
                        !SystemTimeToTzSpecificLocalTimeEx(&zone->info,&t,&back) || civilHour(back)!=civilHour(wall))
                        throw runtime_error("This time does not exist in the local time zone.");
                    v.c.hour = civilHour(t);
                }
                else v.c.hour = civilHour(wall)-offset;
            });
            button(270, bottom + 15, 40, 30, "-1d", [] { run(5); });
            button(
                314, bottom + 15, 54, 30, rate ? "Pause" : "Play",
                [] {
                    live::clockSync = false;
                    rate = rate ? 0 : 60;
                },
                rate != 0);
            button(372, bottom + 15, 40, 30, "+1d", [] { run(6); });
            button(416, bottom + 15, 61, 30, rate ? to_string(int(rate)) + "x" : "60x", [] {
                live::clockSync = false;
                rate = rate == 60 ? 600 : rate == 600 ? 3600 : rate == 3600 ? 1 : 60;
            });
            if (v.c.planet == Body::Earth)
                button(12, bottom+15, 96, 30, local ? (zone ? "Local" : "Solar") : "UTC", [] { run(72); }, local);
            rulerStart = 532;
            rulerEnd = width - 96;
            if (drag != 3)
                midnight = floor(v.c.hour / 24) * 24;
            double fraction = clamp((v.c.hour - midnight) / 24, 0., 1.);
            fill(rulerStart, bottom + 34, rulerEnd - rulerStart, 4, line);
            int cursor = rulerStart + int(fraction * (rulerEnd - rulerStart));
            fill(rulerStart, bottom + 34, cursor - rulerStart, 4, teal);
            for (int i = 0; i <= 24; i++)
            {
                int x = rulerStart + (rulerEnd - rulerStart) * i / 24;
                fill(x, bottom + 28, 1, i % 3 ? 5 : 12, muted);
                if (i % 3 == 0)
                    label(x - 20, bottom + 7, 40, 19, (i < 10 ? "0" : "") + to_string(i), muted, captionFont, true);
            }
            label(486, bottom+18, 34, 18, "UTC", muted, captionFont);
            fill(cursor - 3, bottom + 26, 7, 20, teal);
            button(width - 72, bottom + 15, 59, 30, "Now", [] {
                rate = 0;
                run(9);
            });
        }
        fill(0, y, width, 28, paper);
        double lon = hover ? longitude(*hover) : v.c.lon, lat = hover ? latitude(*hover) : v.c.lat;
        double ground = hover ? hover->length() - v.radius() : world->ground(lon, lat);
        double scale = v.map ? v.span * 2 / max(1, bottom - top)
                             : max(.0, v.c.alt - world->ground(v.c.lon, v.c.lat)) * 1.24 / max(1, bottom - top);
        string info = string(bodyNames[int(v.c.planet)]) + "    /    " + (hover ? "Cursor  " : "Camera  ") +
                      shortNum(lat, 6) + ",  " + shortNum(lon, 6) + "     Elev " + shortNum(ground * displayUnits::length(), 1) + " " + displayUnits::unit() + "     " +
                      (v.map ? "" : "~") + shortNum(scale * displayUnits::length(), scale < 1 ? 3 : 1) + " " + displayUnits::unit() + "/px";
        if (localClock && v.c.planet == Body::Earth)
        {
            auto zone = viewZone();
            info += "    /    " + (zone ? zone->name : string("Mean solar time"));
        }
        if(placing)
            info=string(copySource?"Place copy of "+copySource->attr("id"):"Place "+asset)+"   /   Click ground to position   /   Esc to cancel";
        label(13, y, width - 310, 28, info, placing?teal:muted);
        if (!placing && width > 1160 && scenario::active() && scenario::doc.selected >= 0)
        {
            const char *hint[] = {"Drag centre or ring", "Drag centre to move", "Drag ring to rotate",
                                  "Drag right to enlarge"};
            auto &item=scenario::doc.root.children[scenario::doc.selected];
            label(width-520,y,215,28,scenario::pinned(item)?"Edit station to reposition":hint[scenario::toolMode],teal,captionFont);
        }
        label(width - 290, y, 182, 28, live::status(), live::connected() ? teal : muted);
        button(width - 104, y + 3, 94, 22, timeline ? "Hide time" : "Timeline", [] {
            timeline = !timeline;
            layout();
        });
    }
    void paint()
    {
        hits.clear();
        fill(0, 0, width, height, bg);
        if (full || !world)
            return;
        toolbar();
        dockPanel(0, 0, left);
        dockPanel(1, width - right, right);
        footer();
    }
};
void scrub(int x)
{
    live::clockSync = false;
    rate = 0;
    v.c.hour = midnight + clamp((x - rulerStart) / double(max(1, rulerEnd - rulerStart)), 0., 1.) * (24. - 1. / 60);
}
void toggleFull()
{
    full = !full;
    layout();
}
int splitter(int x, int y)
{
    if (y < top || y >= bottom)
        return 0;
    if (left && x >= left - 5 && x < left)
        return 1;
    if (right && x >= width - right && x < width - right + 5)
        return 2;
    return 0;
}
LRESULT CALLBACK host(HWND h, UINT msg, WPARAM wp, LPARAM lp)
{
    int x = GET_X_LPARAM(lp), y = GET_Y_LPARAM(lp);
    try
    {
        switch (msg)
        {
        case WM_GETMINMAXINFO:
            reinterpret_cast<MINMAXINFO *>(lp)->ptMinTrackSize = {1000, 676};
            return 0;
        case WM_SIZE:
            if (wp != SIZE_MINIMIZED)
                layout();
            return 0;
        case WM_CLOSE:
            if (view)
                SendMessage(view, msg, wp, lp);
            return 0;
        case WM_INITMENUPOPUP:
            if (view)
                return SendMessage(view, msg, wp, lp);
            break;
        case WM_COMMAND:
            if (HWND(lp) == input && input)
            {
                if (HIWORD(wp) == EN_CHANGE && searching >= 0)
                {
                    query[searching] = scenario::field(h, 900);
                    scroll[searching] = 0;
                    refresh();
                }
                return 0;
            }
            if (view)
            {
                hideEdit();
                SetFocus(view);
                run(LOWORD(wp));
            }
            return 0;
        case WM_KEYDOWN:
            if (view)
                return SendMessage(view, msg, wp, lp);
            break;
        case WM_CTLCOLOREDIT:
            SetTextColor(HDC(wp), ink);
            SetBkColor(HDC(wp), raised);
            return LRESULT(editBrush);
        case WM_ERASEBKGND:
            return 1;
        case WM_PAINT: {
            PAINTSTRUCT ps;
            HDC dest = BeginPaint(h, &ps);
            if (width > 0 && height > 0 && !full)
            {
                auto dc = CreateCompatibleDC(dest);
                auto bitmap = CreateCompatibleBitmap(dest, width, height);
                auto old = SelectObject(dc, bitmap);
                SetBkMode(dc, TRANSPARENT);
                Painter{dc}.paint();
                BitBlt(dest, 0, 0, width, height, dc, 0, 0, SRCCOPY);
                SelectObject(dc, old);
                DeleteObject(bitmap);
                DeleteDC(dc);
            }
            EndPaint(h, &ps);
            return 0;
        }
        case WM_MOUSEWHEEL: {
            POINT p{x, y};
            ScreenToClient(h, &p);
            int s = p.x < left ? 0 : p.x >= width - right ? 1 : -1;
            if (s >= 0 && (tab[s] < 2 || (tab[s]==2 && (inspectorPage || vehicleSelected()))))
            {
                int t = tab[s];
                scroll[t] = clamp(scroll[t] - 3 * GET_WHEEL_DELTA_WPARAM(wp) / 120, 0, limit[t]);
                refresh();
                return 0;
            }
            if (view)
                return SendMessage(view, msg, wp, lp);
            break;
        }
        case WM_LBUTTONDOWN: {
            hideEdit();
            SetFocus(view);
            drag = splitter(x, y);
            if (timeline && y > bottom && y < height - 28 && x >= rulerStart - 5 && x <= rulerEnd + 5)
            {
                drag = 3;
                scrub(x);
            }
            if (drag)
            {
                SetCapture(h);
                refresh();
                return 0;
            }
            for (auto it = hits.rbegin(); it != hits.rend(); ++it)
                if (PtInRect(&it->r, {x, y}))
                {
                    auto fn = it->fn;
                    fn();
                    refresh();
                    break;
                }
            return 0;
        }
        case WM_MOUSEMOVE: {
            hotX = x;
            hotY = y;
            if (drag == 3)
                scrub(x);
            else if (drag)
            {
                extent[drag - 1] = clamp(drag == 1 ? x : width - x, 236, 560);
                layout();
            }
            if (splitter(x, y) || drag == 1 || drag == 2)
                SetCursor(LoadCursor(nullptr, IDC_SIZEWE));
            refresh();
            return 0;
        }
        case WM_LBUTTONUP:
            if (GetCapture() == h)
                ReleaseCapture();
            drag = 0;
            return 0;
        case WM_CAPTURECHANGED:
            drag = 0;
            return 0;
        }
    }
    catch (const exception &e)
    {
        warn(e);
        return 0;
    }
    return DefWindowProc(h, msg, wp, lp);
}
void init(HINSTANCE instance, HWND viewport)
{
    view = viewport;
    auto font = [](int size, int weight) {
        return CreateFontA(-size, 0, 0, 0, weight, FALSE, FALSE, FALSE, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0,
                           "Segoe UI");
    };
    BOOL dark = TRUE;
    DwmSetWindowAttribute(frame, 20, &dark, sizeof(dark));
    icons = CreateFontW(-15, 0, 0, 0, 400, FALSE, FALSE, FALSE, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0,
                        L"Segoe MDL2 Assets");
    regular = font(14, 400);
    bold = font(14, 600);
    captionFont = font(12, 600);
    editBrush = CreateSolidBrush(raised);
    input = CreateWindowA("EDIT", "", WS_CHILD | ES_AUTOHSCROLL, 0, 0, 1, 1, frame, HMENU(900), instance, nullptr);
    SendMessage(input, WM_SETFONT, WPARAM(regular), FALSE);
    editProc = WNDPROC(SetWindowLongPtr(input, GWLP_WNDPROC, LONG_PTR(editKeys)));
    catalog = fleet::catalog();
    files = pilot::scenarios();
    layout();
}
// Exercise the same paint and input paths used by the native frame even when hidden.
void checkUI()
{
    auto paint = [](const char *name) {
        BITMAPINFO bi{};
        auto &b = bi.bmiHeader;
        b.biSize = sizeof(b);
        b.biPlanes = 1;
        b.biBitCount = 32;
        b.biWidth = width;
        b.biHeight = -height;
        void *bits = nullptr;
        HDC dc = CreateCompatibleDC(nullptr);
        auto img = CreateDIBSection(dc, &bi, DIB_RGB_COLORS, &bits, nullptr, 0);
        if (!img)
            throw runtime_error("No UI test surface");
        auto old = SelectObject(dc, img);
        SetBkMode(dc, TRANSPARENT);
        Painter{dc}.paint();
        GdiFlush();
        char folder[MAX_PATH];
        auto length = GetEnvironmentVariableA("SIM2027_UI_CAPTURE", folder, MAX_PATH);
        if (name && length && length < MAX_PATH)
        {
            ofstream out(filesystem::path(folder) / name, ios::binary);
            BITMAPFILEHEADER f{};
            f.bfType = 0x4D42;
            f.bfOffBits = sizeof(f) + sizeof(b);
            f.bfSize = f.bfOffBits + width * height * 4;
            out.write((char *)&f, sizeof(f));
            out.write((char *)&b, sizeof(b));
            out.write((char *)bits, width * height * 4);
        }
        SelectObject(dc, old);
        DeleteObject(img);
        DeleteDC(dc);
    };
    auto camera = v.c;
    v.c.planet = Body::Earth;
    v.c.lat = 40.788;
    v.c.lon = -111.977;
    localClock = true;
    for (int month : {1, 7})
    {
        paint(nullptr);
        SendMessage(frame, WM_LBUTTONDOWN, 0, MAKELPARAM(150, bottom+25));
        if (!commit) throw runtime_error("Local time field unavailable");
        commit(month == 1 ? "2026-01-05 20:30" : "2026-07-05 20:30");
        hideEdit();
        auto utc = Astronomy_UtcFromTime(Astronomy_AddDays(Astronomy_MakeTime(2026,6,21,0,0,0),v.c.hour/24+1e-9));
        if (utc.day != 6 || utc.hour != (month == 1 ? 3 : 2) || utc.minute != 30)
            throw runtime_error("Mountain time conversion");
    }
    localClock = false;
    v.c = camera;
    paint("explorer.bmp");
    auto old = scenario::content(scenario::doc);
    showPage(1);
    int panelX=width-right+13;
    auto clickPanel=[&](int x,int row){
        paint(nullptr);
        SendMessage(frame,WM_LBUTTONDOWN,0,MAKELPARAM(x,top+50+36+35+35*row+10));
    };
    for(weatherPage=0;weatherPage<5;++weatherPage)paint(nullptr);
    weatherPage=1;
    for(int mode=0;mode<3;++mode){
        SendMessage(frame,WM_COMMAND,85+mode,0);
        if(previewOrbit!=mode)throw runtime_error("Orbital atmosphere menu");
        clickPanel(panelX+40,1);
        if(previewOrbit!=(mode+1)%3)throw runtime_error("Orbital atmosphere inspector");
    }
    run(86);
    for(int mode=0;mode<ToneCount;++mode){
        SendMessage(frame,WM_COMMAND,90+mode,0);
        SendMessage(frame,WM_INITMENUPOPUP,WPARAM(toneMenu),0);
        if(previewTone!=mode || !(GetMenuState(toneMenu,90+mode,MF_BYCOMMAND)&MF_CHECKED))
            throw runtime_error("Exposure menu");
        clickPanel(panelX+40,3);
        if(previewTone!=(mode+1)%ToneCount)throw runtime_error("Exposure inspector");
    }
    run(90+Manual);
    clickPanel(panelX+int((right-26)*.75),4);
    if(!commit)throw runtime_error("Manual exposure input");
    SetWindowText(input,"-1.25");
    SendMessage(input,WM_KEYDOWN,VK_RETURN,0);
    if(previewEV!=-1.25f)throw runtime_error("Manual exposure value");
    run(96);
    if(previewEV!=-.75f)throw runtime_error("Exposure increment");
    run(97);
    if(previewEV!=0)throw runtime_error("Exposure reset");
    run(90+Automatic);
    paint("earth-exposure.bmp");
    if(!previewOzone)throw runtime_error("Earth ozone default");
    clickPanel(panelX+40,6);
    if(previewOzone)throw runtime_error("Ozone inspector");
    SendMessage(frame,WM_COMMAND,88,0);
    SendMessage(frame,WM_INITMENUPOPUP,WPARAM(orbitMenu),0);
    if(!previewOzone || !(GetMenuState(orbitMenu,88,MF_BYCOMMAND)&MF_CHECKED))
        throw runtime_error("Ozone menu");
    run(87);
    SendMessage(frame,WM_INITMENUPOPUP,WPARAM(orbitMenu),0);
    if(!(GetMenuState(orbitMenu,88,MF_BYCOMMAND)&MF_GRAYED))
        throw runtime_error("GlobeDemo should keep legacy optics");
    run(86);
    weatherPage=2;
    int seaBefore=environment.seaState;
    clickPanel(panelX+40,1);
    if(environment.seaState!=(seaBefore+1)%5)throw runtime_error("Weather ocean control");
    weatherPage=0;
    clickPanel(panelX+int((right-26)*.75),6);
    if(!commit)throw runtime_error("Weather coverage input");
    SetWindowText(input,"0.73");
    SendMessage(input,WM_KEYDOWN,VK_RETURN,0);
    if(environment.cloudCover!=.73f)throw runtime_error("Weather coverage preview");
    scenario::storeCloudLayer();
    if(scenario::doc.root.children.back().tag!="cloudLayer")throw runtime_error("Store clouds");
    scenario::history(true);
    if(scenario::content(scenario::doc)!=old)throw runtime_error("Undo clouds");
    showPage(2);
    paint(nullptr);
    showPage(0);
    paint(nullptr);
    int split = width - right + 13 + (right - 26) * 42 / 100;
    SendMessage(frame, WM_LBUTTONDOWN, 0, MAKELPARAM(split + 4, top + 50 + 36 + 5*35 + 5));
    if (!commit)
        throw runtime_error("Inspector input missing");
    SetWindowText(input, "73");
    SendMessage(input, WM_KEYDOWN, VK_RETURN, 0);
    if (scenario::doc.root.children.at(scenario::doc.selected).attr("heading") != "73")
        throw runtime_error("Inspector change");
    scenario::history(true);
    if (scenario::content(scenario::doc) != old)
        throw runtime_error("Inspector undo");
    auto focusBefore=v.focus;
    auto countBefore=scenario::preview->units.size();
    duplicateVehicle();
    if(!placing || !copySource)throw runtime_error("Duplicate command failed");
    v.focus=Chart(v.c.lon+.00045,v.c.lat).up*v.radius();
    insert();
    if(scenario::preview->units.size()!=countBefore+1 || placing ||
       scenario::doc.pilotNode().attr("vehicle")!="Eagle")
        throw runtime_error("Duplicate placement or pilot changed");
    scenario::history(true);
    if(scenario::content(scenario::doc)!=old)throw runtime_error("Duplicate undo failed");
    v.focus=focusBefore;
    auto saved = v.c.hour;
    scrub((rulerStart + rulerEnd) / 2);
    if (abs(v.c.hour - midnight - 12) > .1)
        throw runtime_error("Timeline midpoint");
    v.c.hour = saved;
    RECT area{15, 104, 239, 135};
    edit(area, "", {}, 0);
    SetWindowText(input, "SaltLake.xml");
    paint(nullptr);
    if (query[0] != "SaltLake.xml" || limit[0])
        throw runtime_error("Explorer filter");
    hideEdit();
    query[0].clear();
    switchTo(1);
    loadThumb();
    paint("library.bmp");
    if (pixels.empty())
        throw runtime_error("Object preview: " + previewError);
    switchTo(3);
    dock(3);
    paint(nullptr);
    if (tab[0] != 3 || side[3] != 0)
        throw runtime_error("Layer docking");
    run(66);
    scenario::visible[0] = false;
    scenario::draw();
    if (!live::draft.empty())
        throw runtime_error("Hidden vehicle picks");
    scenario::visible[0] = true;
    scenario::locked[0] = true;
    scenario::draw();
    if (!live::draft.empty())
        throw runtime_error("Locked vehicle picks");
    scenario::locked[0] = false;
    scenario::draw();
    SetWindowPos(frame, nullptr, 0, 0, 1010, 700, SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE);
    switchTo(3);
    paint("compact.bmp");
    run(66);
}
} // namespace ui
