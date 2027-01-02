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
struct RangeDrag {
    int start=0,span=0,y=0;
    double low=0,high=0;
    bool live=false;
    function<void(string)> commit;
    double value(int x)const {
        double f=clamp((x-start)/double(span),0.,1.);
        if(f==0 || f==1)return f==0?low:high;
        double step=high-low<=5?.01:high-low<=20?.1:high-low<=100?.5:1.;
        return clamp(round((low+f*(high-low))/step)*step,low,high);
    }
    void apply(int x)const {
        ostringstream s;
        s<<setprecision(15)<<value(x);
        commit(s.str());
    }
} rangeDrag;
int inspectorPage=0,weatherPage=0,regionSlot=0,weatherKey=0;
int width, height, top, bottom, left, right, drag, hotX = -1, hotY = -1;
int extent[2] = {266, 276}, tab[2] = {0, 2}, side[4] = {0, 0, 1, 1}, scroll[4] = {}, limit[4] = {};
void weatherTab(int page){
    weatherBrush={};
    weatherPage=page;
    scroll[2]=0;
}
enum BrowserGroup { Worlds, Airports, ScenarioFiles, Scene, LiveVehicles, Scenery, Vehicles,
                    Regions, WorldNodes=Regions+12, WorldEntriesGroup=WorldNodes+worldCount,
                    Landmarks=WorldEntriesGroup+worldCount, GroupCount=Landmarks+worldCount };
bool collapsed[2] = {}, full = false;
bool expanded[GroupCount] = {true, false, false, true, true, true, true};
bool timeline = true;
int rulerStart, rulerEnd;
double midnight = 0, rate = 0;
double rulerOffset=0;
void previewWeatherHour(double hour){
    if(live::tape.active())throw runtime_error("Exit playback to preview a weather key.");
    live::clockSync=false;
    rate=0;
    v.c.hour=v.c.startHour+hour;
}
const Zone *rulerZone=nullptr;
// Prefer the nearest catalogued civil zone within 150 km. Else use mean solar time.
const Zone *pointZone(double lon,double lat)
{
    static auto zones = timeZones();
    double best = 150000;
    const char *id = nullptr;
    V here = Chart(lon,lat).up;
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
const Zone *viewZone(){return pointZone(v.c.lon,v.c.lat);}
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
    weatherBrush={};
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
    weatherBrush={};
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
void clearSelection(){
    scenario::doc.selected=-1;
    scenario::toolMode=0;
    scroll[2]=0;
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
    pickingStart=false;startPreview={};
    placing=true;
    refresh();
}
bool revealScenarios=false;
void browseScenarios(){
    hideEdit();
    full=false;
    query[0].clear();
    files=pilot::scenarios();
    if(files.empty())throw runtime_error("No scenario files found.");
    expanded[ScenarioFiles]=true;
    revealScenarios=true;
    switchTo(0);
}
void browseRecording(){
    hideEdit();
    cancelPlacement();
    full=false;
    query[0].clear();
    scroll[0]=0;
    expanded[LiveVehicles]=true;
    revealScenarios=false;
    switchTo(0);
}
void inspectRecorded(int index,bool navigate){
    if(!live::tape.active() || unsigned(index)>=live::frame.count)return;
    cancelPlacement();
    if(navigate)live::select(index);
    else live::inspectRecording(index);
    showPage(0);
    if(!full)switchTo(2);
    refresh();
}
void run(int id)
{
    if (!world)
        return;
    if(id!=1)weatherBrush={};
    if(id==13){browseScenarios();return;}
    if(id==14){SendMessage(frame,WM_CLOSE,0,0);return;}
    if(id==84){
        full=false;
        showPage(1);
        switchTo(2);
        return;
    }
    if (id == 67 || id == 68)
    {
        displayUnits::select(frame, id == 68);
        CheckMenuRadioItem(unitsMenu, 67, 68, id, MF_BYCOMMAND);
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
    if(id==26 || id==40 || id==44 || id==50 || id==51 || id>=100)cancelPlacement();
    if(id!=26 && id!=1 && id!=71){pickingStart=false;startPreview={};}
    action(frame, id);
    if(id==390 && live::tape.active())browseRecording();
    if(id>=40000 && live::inspecting())inspectRecorded(live::inspected,false);
    if(id==40 && scenario::active() && !scenario::preview){
        showPage(2);
        switchTo(2);
        switchTo(1);
    }
    if((id==45 || id==46) && scenario::doc.selected>=0)revealSelection();
    if(id==48 || id==50 || id==51){
        scroll[2]=0;
        scenario::pathInScene.clear();
    }
    if (id == 41 || id == 42 || id == 43)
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
    pickingStart=false;startPreview={};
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
        bool launch = enabled && (s == "Run scenario  F5" || s=="Start at entry  F5" || s=="Open simulator");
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
    // Preserve exact keyboard entry above the track. Scenario edits commit
    // once on release so one gesture creates one undo record.
    void rangeField(int x,int y,int w,string name,double n,double lo,double hi,
                    function<void(string)> fn,bool livePreview)
    {
        int split=w*42/100;
        if(rangeDrag.commit && rangeDrag.y==y)n=rangeDrag.value(hotX);
        ostringstream value;
        value<<setprecision(livePreview?6:12)<<n;
        label(x,y,split,20,name,muted);
        RECT r{x+split,y,x+w,y+20};
        ostringstream exact;
        exact<<setprecision(15)<<n;
        bool over=hit(r.left,y,w-split,20,[=,text=exact.str()]{edit(r,text,fn);});
        fill(r.left,y,w-split,20,over?line:bg);
        label(r.left+6,y,w-split-10,20,value.str());
        int start=x+4,span=w-8;
        bool hover=hi>lo && hit(x,y+20,w,14,[=]{
            rangeDrag={start,span,y,lo,hi,livePreview,fn};
            SetCapture(frame);
            if(livePreview)rangeDrag.apply(hotX);
        });
        int at=hi>lo?int(round(span*clamp((n-lo)/(hi-lo),0.,1.))):0;
        fill(start,y+26,span,3,line);
        fill(start,y+26,at,3,teal);
        fill(start+at-3,y+22,7,11,hover?ink:teal);
    }
    void toolbar()
    {
        fill(0, 0, width, 49, panel);
        fill(0, 49, width, 1, line);
        int x = 10;
        if(pickingStart){
            auto &s=startPreview;
            label(14,9,94,31,"SET START",teal,bold);
            button(width-94,9,84,31,"Cancel",[]{run(26);});
            button(width-242,9,142,31,"Open simulator",[]{launchPreview(view);},true,s.selected()&&!s.dragging);
            if(s.point){
                auto &p=*s.point;
                label(110,9,width-690,31,shortNum(p.lat,5)+"   "+shortNum(p.lon,5)+
                    "     HDG "+to_string((int(lround(p.heading))+360)%360)+" deg",ink,bold);
                int pos=width-574;
                label(pos,9,145,31,"Height "+shortNum(p.clearance*displayUnits::length(),1)+" "+displayUnits::unit(),ink,bold);
                for(int sign:{-1,1})button(pos+(sign<0?146:183),9,33,31,sign<0?"-":"+",[sign]{
                    if(!startPreview.point)return;
                    auto &n=startPreview.point->clearance;
                    double step=(GetKeyState(VK_SHIFT)&0x8000)?100.:1.;
                    n=clamp(n+sign*step/displayUnits::length(),0.,50000000.);
                });
                button(width-349,9,97,31,"Details...",[]{startDetails(view);});
            }else{
                string text=s.entry>=0?string("Entry   /   ")+places.at(s.entry).name:
                    "Click an entry marker or drag on terrain to aim your start.";
                label(110,9,width-472,31,text,ink,bold);
                if(s.entry>=0)button(width-349,9,97,31,"Pick again",[]{startPreview={};});
            }
            return;
        }
        bool draft=scenario::active();
        int end=width-246;
        button(end+6,9,86,31,"Set start",[]{run(26);});
        button(end+98,9,138,31,draft?"Run scenario  F5":"Start at entry  F5",
               [draft]{run(draft?43:25);});
        auto b = [&](string text, int w, Fn cb, bool active = false, bool enabled = true) {
            static const map<string, wchar_t> glyphs = {
                {"New", 0xe710},    {"Save", 0xe74e},     {"Move", 0xe7c2},     {"Rotate", 0xe7ad},
                {"Scale", 0xe740},  {"Select", 0xe8b0},   {"Undo", 0xe7a7},     {"Redo", 0xe7a6},
                {"Layers", 0xe81e}, {"Explorer", 0xe774}, {"Timeline", 0xe823}, {"Inspector", 0xe90f}};
            if (width >= 1570 && glyphs.contains(text))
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
        if(live::tape.active())b("Vehicles",72,[]{browseRecording();});
        else b(draft?"New":"New scenario",draft?48:106, [] { run(40); });
        if(draft && !live::tape.active())b("Save", 48, [] { run(41); });
        x+=8;
        b(previewFog?"Atmosphere on":"Atmosphere off",125,[]{run(81);},previewFog);
        b(cloudsEnabled()?"Clouds on":"Clouds off",90,[]{run(82);},cloudsEnabled());
        if(!draft || width>=1120)b("Weather",74,[]{run(84);},inspectorPage==1 && !collapsed[side[2]] && tab[side[2]]==2);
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
        if(live::inspecting()){
            if(end-x>=180)b(live::follow==live::inspected?"Stop follow":"Follow",84,live::toggleTracking,live::follow==live::inspected);
        }else if(!live::tape.active() && scenario::here()){
            b("+ Add", 62, [] { cancelPlacement();switchTo(1); }, !collapsed[side[1]] && tab[side[1]] == 1);
            if(e){
                b("Select",55,[]{tool(0);},scenario::toolMode==0);
                b("Move",52,[]{tool(1);},scenario::toolMode==1);
                if(e->tag=="vehicle" || scenario::box(*e))
                    b("Rotate",60,[]{tool(2);},scenario::toolMode==2);
                if(scenario::box(*e))b("Scale",52,[]{tool(3);},scenario::toolMode==3);
            }
            if(end-x>=160 && (!scenario::undo.empty() || !scenario::redo.empty())){
                b("Undo",50,[]{run(50);},false,!scenario::undo.empty());
                b("Redo",50,[]{run(51);},false,!scenario::redo.empty());
            }
        }
        x += 8;
        if(end-x>=102)b(v.map ? "Satellite" : "Perspective", 94, [] { run(1); }, v.map);
        if(end-x>=85)b("Layers", 57, [] { switchTo(3); }, !collapsed[side[3]] && tab[side[3]] == 3);
        if(end-x>=106)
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
            int depth = 0;
            Fn disclose = {};
        };
        vector<Row> rows;
        string q = lower(query[t]);
        // Search opens matching branches independently of the browsing state.
        static string previousQuery[2];
        static array<bool,GroupCount> searchOpen[2];
        if(previousQuery[t]!=q){
            previousQuery[t]=q;
            searchOpen[t].fill(true);
        }
        bool *open=q.empty()?expanded:searchOpen[t].data();
        auto toggle=[open](int index){
            // Keep the header under the pointer. Clamp only if the list shrinks.
            return [open,index]{ open[index]=!open[index]; };
        };
        auto prefix=[open](int index){return string(open[index]?"-   ":"+   ");};
        auto group = [&](int index, string title, auto generate, int depth=0, string context="") {
            vector<Row> list;
            auto add = [&](string s, Fn fn, bool on = false, string more = "") {
                if (q.empty() || lower(s + " " + more + " " + context + " " + title).find(q) != string::npos)
                    list.push_back({s, fn, false, on, depth+1});
            };
            generate(add);
            if (list.empty())
                return;
            rows.push_back({prefix(index) + title + "   " + to_string(list.size()),
                            toggle(index), true, false, depth});
            if (open[index])
                rows.insert(rows.end(), list.begin(), list.end());
        };
        if (!t)
        {
            if(live::tape.active())
                group(LiveVehicles,"RECORDED VEHICLES",[&](auto add){
                    for(int i=0;i<int(live::tape.frame.units.size());++i){
                        auto &u=live::tape.frame.units[i];
                        string prefix=i==live::follow?">  ":"";
                        add(prefix+u.id+"   /   "+u.type,[i]{inspectRecorded(i,true);},i==live::inspected);
                    }
                });
            if (scenario::active() && !live::tape.active())
                group(Scene, "SCENE", [&](auto add) {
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
            if (live::connected() && !live::tape.active())
                group(LiveVehicles, "LIVE VEHICLES", [&](auto add) {
                    for (unsigned i = 0; i < live::frame.count; i++)
                    {
                        auto &u = live::frame.vehicles[i];
                        add(string(u.id) + "   /   " + u.type, [i] { live::select(int(i)); }, live::follow == int(i));
                    }
                });
            if(revealScenarios){
                scroll[0]=int(rows.size());
                revealScenarios=false;
            }
            group(ScenarioFiles, "SCENARIOS", [&](auto add) {
                for (auto file : files)
                    add(file, [file] {
                        if (scenario::discard(frame)){
                            cancelPlacement();
                            scenario::open(filesystem::path("scenarios") / file);
                            expanded[Scene]=true;
                            scroll[0]=0;
                            revealSelection();
                        }
                    });
            });
            const char *regions[] = {"Salt Lake", "Utah Valley", "Hawaii",
                                     "NW Hawaii", "Europe", "Japan", "Other",
                                     "Copernicus", "Tranquility", "Other",
                                     "Jezero", "Other"};
            static_assert(Regions+size(regions)==WorldNodes);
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
            const auto destinations=entriesByWorld();
            const int active=int(v.c.planet);
            static bool initialWorld=true;
            if(initialWorld){
                expanded[WorldNodes+active]=true;
                initialWorld=false;
            }
            const size_t root=rows.size();
            rows.push_back({prefix(Worlds)+"WORLDS",toggle(Worlds),true,false});
            if(open[Worlds] || !q.empty()){
                for(int body=0;body<worldCount;++body){
                    const int node=WorldNodes+body;
                    const string name=bodyNames[body];
                    const size_t parent=rows.size();
                    rows.push_back({prefix(node)+name,[body,node,open]{
                        live::follow=-1;
                        live::clockSync=false;
                        rate=0;
                        switchWorld(body);
                        open[node]=true;
                    },false,body==active,1,toggle(node)});
                    if(!open[node] && q.empty())continue;
                    // Each destination occurs once, either in its region or in Entries.
                    auto entriesIn=[&](int key,string title,int area){
                        group(key,title,[&](auto add){
                            for(int i:destinations[body]){
                                const auto &p=places[i];
                                if(region(p)!=area)continue;
                                add(entryLabel(i),[i]{run(100+i);},body==active && i==v.c.homeIndex,
                                    string(p.id)+" "+p.name);
                            }
                        },2,name);
                    };
                    if(outerWorld(Body(body)))
                        entriesIn(WorldEntriesGroup+body,"Entries",-1);
                    else
                        for(int k=0;k<int(size(regions));++k)
                            entriesIn(Regions+k,regions[k],k);
                    if(body==int(Body::Earth))group(Airports, "Airports", [&](auto add) {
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
                    },2,name);
                    group(Landmarks+body,"Landmarks",[&](auto add){
                        for(auto &p:geography::landmarks())if(int(p.body)==body){
                            add(p.name,[p]{
                                live::follow=-1;
                                if(v.c.planet!=p.body)switchWorld(int(p.body));
                                v.focus.reset();v.zoom=0;v.fly=false;v.map=true;
                                v.c.lon=p.lon;v.c.lat=p.lat;v.c.pitch=-90*rad;v.c.yaw=0;
                                v.span=max(12000.,p.impact.radius*1.6);
                            });
                        }
                    },2,name);
                    if(!q.empty() && rows.size()==parent+1 && lower(name).find(q)==string::npos)
                        rows.resize(parent);
                    else if(!open[node])
                        rows.resize(parent+1);
                }
                if(rows.size()==root+1)rows.resize(root);
                else if(!open[Worlds])rows.resize(root+1);
            }
        }
        else
        {
            group(Scenery, "SCENERY", [&](auto add) {
                for (string s : {"Box", "Point light"})
                    add(s, [s] { chooseAsset(s); }, s == asset);
            });
            group(Vehicles, "VEHICLES", [&](auto add) {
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
            int inset = 7 + 13*a.depth;
            if(a.disclose){
                // A separate disclosure target lets users browse without travelling.
                hit(x,y,inset+18,26,a.disclose);
            }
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
        if(inspectorPage || live::inspecting() || vehicleSelected()){specialPanel(x,y,w);return;}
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
            auto applyValue=[=](string s) {
                double val;
                string extra;
                istringstream in(s);
                if (!(in >> val) || in >> extra || !(val >= lo && val <= hi))
                    throw runtime_error("Expected " + number(lo) + " to " + number(hi));
                set(val);
            };
            if(hi-lo<=720){
                rangeField(x,y,w,key,value,lo,hi,applyValue,!selected);
                y+=35;
            }else row(key,number(value),applyValue);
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
            button(x, y, w, 29, "Clear selection", clearSelection);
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
            bool custom=entries::isUserEntry(v.c.homeIndex);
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
            if (drag != 3){
                midnight = floor((v.c.hour+offset+1e-8) / 24) * 24;
                rulerZone=zone;
                rulerOffset=offset;
            }
            double fraction = clamp((v.c.hour + offset - midnight) / 24, 0., 1.);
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
            label(482, bottom+18, 42, 18, local ? (zone ? "Local" : "Solar") : "UTC", muted, captionFont);
            auto &d=environment.weather.dynamic;
            if(d.enabled && v.c.planet==Body::Earth){
                for(int i=0;i<d.count;++i){
                    double hour=v.c.startHour+d.keys[i].hour;
                    double keyOffset=offset;
                    if(zone){
                        auto t=Astronomy_UtcFromTime(Astronomy_AddDays(Astronomy_MakeTime(2026,6,21,0,0,0),hour/24+1e-9));
                        SYSTEMTIME src{WORD(t.year),WORD(t.month),0,WORD(t.day),WORD(t.hour),WORD(t.minute)},dst{};
                        if(SystemTimeToTzSpecificLocalTimeEx(&zone->info,&src,&dst))
                            keyOffset=round((civilHour(dst)-civilHour(src))*60)/60;
                    }
                    double u=(hour+keyOffset-midnight)/24;
                    if(u<0 || u>=1)continue;
                    int keyX=rulerStart+int(u*(rulerEnd-rulerStart));
                    fill(keyX-2,bottom+40,5,6,RGB(255,197,87));
                }
            }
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
        bool showHint=!placing && width > 1280 && scenario::active() && scenario::doc.selected >= 0;
        label(13, y, width - (showHint ? 670 : 445), 28, info, placing?teal:muted);
        if (showHint)
        {
            const char *hint[] = {"Drag centre or ring", "Drag centre to move", "Drag ring to rotate",
                                  "Drag right to enlarge"};
            auto &item=scenario::doc.root.children[scenario::doc.selected];
            label(width-650,y,215,28,scenario::pinned(item)?"Edit station to reposition":hint[scenario::toolMode],teal,captionFont);
        }
        button(width-426,y+3,126,22,displayUnits::imperial?"Units: Imperial":"Units: Metric",
               []{run(displayUnits::imperial?67:68);});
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
    int minute=min(1439,int(round(clamp((x-rulerStart)/double(max(1,rulerEnd-rulerStart)),0.,1.)*1440)));
    double wallHour=midnight+minute/60.;
    v.c.hour=wallHour-rulerOffset;
    if(rulerZone){
        // The UTC offset can change within the chosen civil day.
        auto day=Astronomy_UtcFromTime(Astronomy_AddDays(Astronomy_MakeTime(2026,6,21,0,0,0),midnight/24+1e-9));
        SYSTEMTIME wall{WORD(day.year),WORD(day.month),0,WORD(day.day),WORD(minute/60),WORD(minute%60)},utc{};
        if(TzSpecificLocalTimeToSystemTimeEx(&rulerZone->info,&wall,&utc))v.c.hour=civilHour(utc);
    }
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
            if (s >= 0 && (tab[s] < 2 || (tab[s]==2 && (inspectorPage || live::inspecting() || vehicleSelected()))))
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
            hotX=x; hotY=y;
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
            if(rangeDrag.commit){
                if(rangeDrag.live)rangeDrag.apply(x);
            }
            else if (drag == 3)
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
        case WM_LBUTTONUP: {
            auto slider=move(rangeDrag);
            rangeDrag={};
            if (GetCapture() == h)
                ReleaseCapture();
            drag = 0;
            if(slider.commit){
                slider.apply(x);
                refresh();
            }
            return 0;
        }
        case WM_CAPTURECHANGED:
            rangeDrag={};
            drag = 0;
            return 0;
        }
    }
    catch (const exception &e)
    {
        if(rangeDrag.commit && GetCapture()==h)ReleaseCapture();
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
        paint(nullptr);
        scrub((rulerStart+rulerEnd)/2);
        if(abs(v.c.hour-midnight-(month==1?19:18))>.1)
            throw runtime_error("Mountain time slider");
    }
    localClock = false;
    v.c = camera;
    paint("explorer.bmp");
    SendMessage(frame,WM_COMMAND,13,0);
    paint(nullptr);
    if(!expanded[ScenarioFiles] || revealScenarios)
        throw runtime_error("Scenario browser did not open");
    if(limit[0]>0){
        scroll[0]=limit[0];
        paint(nullptr);
        const int before=scroll[0], node=WorldNodes+worldCount-1;
        const bool wasOpen=expanded[node];
        auto last=find_if(hits.rbegin(),hits.rend(),[](const Hit &h){
            return h.r.left==13 && h.r.right-h.r.left==38 && h.r.bottom-h.r.top==26;
        });
        if(last==hits.rend())throw runtime_error("Missing world disclosure");
        SendMessage(frame,WM_LBUTTONDOWN,0,MAKELPARAM(last->r.left+10,last->r.top+12));
        paint(nullptr);
        if(expanded[node]==wasOpen || scroll[0]!=min(before,limit[0]))
            throw runtime_error("World disclosure lost Explorer scroll position");
        expanded[node]=wasOpen;
    }
    expanded[ScenarioFiles]=false;
    scroll[0]=0;
    paint(nullptr);
    auto old = scenario::content(scenario::doc);
    showPage(1);
    int panelX=width-right+13;
    auto clickPanel=[&](int x,int row){
        paint(nullptr);
        SendMessage(frame,WM_LBUTTONDOWN,0,MAKELPARAM(x,top+50+36+102+35*row+10));
    };
    for(weatherPage=0;weatherPage<6;++weatherPage)paint(nullptr);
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
    clickPanel(panelX+40,5);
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
    const auto oldWeather=environment;
    const bool oldUnits=displayUnits::imperial;
    displayUnits::imperial=true;
    environment.preset(0);
    clickPanel(panelX+int((right-26)*.75),4);
    if(!commit)throw runtime_error("Cloud base input");
    SetWindowText(input,"1000");
    SendMessage(input,WM_KEYDOWN,VK_RETURN,0);
    if(abs(environment.cloudBase-304.8f)>.001f)throw runtime_error("Cloud base feet conversion");
    displayUnits::imperial=oldUnits;
    updateEnvironment(oldWeather,true);
    paint(nullptr);
    int sliderY=top+50+36+102+35*6+27;
    SendMessage(frame,WM_LBUTTONDOWN,0,MAKELPARAM(panelX+8,sliderY));
    SendMessage(frame,WM_MOUSEMOVE,MK_LBUTTON,MAKELPARAM(panelX+(right-26)/2,sliderY));
    if(abs(environment.cloudCover-.5f)>.02f)throw runtime_error("Cloud coverage slider");
    SendMessage(frame,WM_LBUTTONUP,0,MAKELPARAM(panelX+right-28,sliderY));
    if(environment.cloudCover!=1)throw runtime_error("Cloud coverage endpoint");
    clickPanel(panelX+int((right-26)*.75),6);
    if(!commit)throw runtime_error("Weather coverage input");
    SetWindowText(input,"0.73");
    SendMessage(input,WM_KEYDOWN,VK_RETURN,0);
    if(environment.cloudCover!=.73f)throw runtime_error("Weather coverage preview");
    scenario::storeCloudLayer();
    if(scenario::doc.root.children.back().tag!="cloudLayer")throw runtime_error("Store clouds");
    scenario::history(true);
    if(scenario::content(scenario::doc)!=old)throw runtime_error("Undo clouds");
    {
        auto previous=environment;
        double time=v.c.hour,clockRate=rate,start=v.c.startHour;
        bool sync=live::clockSync;
        environment.weather.dynamic={};
        weatherTab(7);
        clickPanel(panelX+40,2);
        if(!environment.weather.dynamic.enabled)throw runtime_error("Enable dynamic weather");
        clickPanel(panelX+40,1);
        if(weatherPage!=10)throw runtime_error("Weather preset page");
        clickPanel(panelX+40,4);
        if(weatherPage!=7 || environment.weather.windKts!=0 || environment.cloudCover!=0)
            throw runtime_error("Clear training preset");
        weatherTab(8);
        clickPanel(panelX+40,2);
        if(v.c.startHour!=v.c.hour)throw runtime_error("Rebase weather keys");
        clickPanel(panelX+40,3);
        clickPanel(panelX+40,4);
        if(environment.weather.dynamic.count!=2 || weatherKey!=1)throw runtime_error("Add weather key");
        clickPanel(panelX+40,6);
        if(abs(v.c.hour-v.c.startHour-1)>1e-6)throw runtime_error("Preview weather key");
        paint("weather-keys.bmp");
        environment.weather.thermal={};
        weatherTab(11);
        clickPanel(panelX+40,4);
        clickPanel(panelX+40,2);
        if(environment.weather.thermal.mode!=2 || temperatureMap!=1)throw runtime_error("Natural temperature map");
        paint("weather-temperature.bmp");
        clickPanel(panelX+int((right-26)*.75),3);
        if(weatherPage!=12)throw runtime_error("Moving temperature area");
        paint("weather-area.bmp");
        temperatureMap=0;
        weatherTab(9);
        paint("weather-local.bmp");
        auto preset=environment;
        applyWeatherPreset(preset,4);
        preset.weather.thermal.mode=2;
        preset.weather.thermal.anomaly=-9;
        preset.weather.thermal.duration=12;
        preset.weather.windProfile.gustKts=22;
        preset.weather.humidity=.92f;
        updateEnvironment(preset,true);
        weatherTab(7);
        paint("weather-dynamic.bmp");
        ostringstream data;
        saveWeather(data);
        updateEnvironment(previous,true);
        istringstream input(data.str());
        string tag;
        if(!(input>>tag) || tag!="Weather1" || !loadWeather(input) || environment.weather.dynamic.count!=4 ||
           environment.weather.windProfile.gustKts!=22 || abs(environment.weather.humidity-.92f)>.0001f ||
           environment.weather.thermal.mode!=2 || environment.weather.thermal.anomaly!=-9 ||
           environment.weather.thermal.duration!=12)
            throw runtime_error("Weather preset round trip");
        updateEnvironment(previous,true);
        v.c.hour=time;v.c.startHour=start;rate=clockRate;live::clockSync=sync;
        weatherTab(5);
    }
    environment.weather.ground={};
    clickPanel(panelX+40,1);
    if(environment.weather.ground.mode!=1)throw runtime_error("Ground weather preview");
    if(scenario::doc.root.children.back().tag!="surfaceWeather" || environment.weather.ground.mode!=1)
        throw runtime_error("Store ground weather");
    scenario::history(true);
    if(scenario::content(scenario::doc)!=old)throw runtime_error("Undo ground weather");
    clickPanel(panelX+40,2);
    if(weatherPage!=6)throw runtime_error("Airport surface inspector");
    clickPanel(panelX+40,2);
    if(!environment.weather.ground.airport.enabled)throw runtime_error("Airport surface toggle");
    if(airfield::catalog().sites.size()>=2){
        clickPanel(panelX+40,3);
        auto &rules=environment.weather.ground.airport;
        if(rules.count!=2 || rules.id!="*" || rules.rule(1).site<=0)
            throw runtime_error("Add local airport surface rule");
        clickPanel(panelX+40,5);
        if(rules.count!=1 || rules.id!="*")throw runtime_error("Remove local airport surface rule");
        scenario::history(true);
        scenario::history(true);
    }
    paint(nullptr);
    scenario::history(true);
    weatherPage=0;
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
