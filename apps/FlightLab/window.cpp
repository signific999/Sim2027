#include "lab.h"
#include <windows.h>
#include <commdlg.h>
#include <windowsx.h>
#include <algorithm>
#include <future>
#include <fstream>
#include <sstream>
#include <iomanip>
#include <cmath>
#include <chrono>
#include <set>
namespace lab
{
namespace
{
constexpr COLORREF navy = RGB(14, 32, 52), ink = RGB(23, 45, 65), mute = RGB(79, 104, 127), teal = RGB(0, 116, 110),
                   mist = RGB(235, 241, 246), ice = RGB(245, 249, 252), white = RGB(255, 255, 255),
                   cyan = RGB(90, 226, 203), gold = RGB(255, 189, 92);
enum
{
    Plane = 101,
    Test,
    Run,
    Reload,
    Unit,
    Sweep,
    Range,
    Trace,
    Untrimmed,
    Metric,
    Pin,
    Reference,
    Export,
    Param,
    Value,
    Apply,
    Reset,
    Save,
    Fit,
    Clear, TerrainChoice, WorldChoice,
    Inputs
};
HWND root;
HFONT regular, bold, large, mono;
HBRUSH panel;
struct Field
{
    string key, title;
    int x, y;
};
vector<Field> fields;
map<int, HWND> items;
Result data, base;
Request last, active;
map<string, string> edits;
Row inputs = {{"roll", 0}, {"pitch", 0}, {"yaw", 0}, {"p", 0}, {"q", 0}, {"r", 0}, {"settle", 10}};
future<Result> pending;
atomic_bool stop;
string status = "Starting", pinned, initialVehicle;
set<string> piston,autos,helicopters;
int selected = 0;
RECT plot;
double zoom = 1, focus = .5, xMin = 0, xMax = 1;
bool busy = false;
string fmt(double x, int digits = 5)
{
    ostringstream s;
    s << setprecision(digits) << x;
    return s.str();
}
void fill(HDC dc, int x, int y, int w, int h, COLORREF color)
{
    RECT r{x, y, x + w, y + h};
    SetDCBrushColor(dc, color);
    FillRect(dc, &r, (HBRUSH)GetStockObject(DC_BRUSH));
}
void label(HDC dc, int x, int y, int width, string text, COLORREF color, HFONT font = nullptr, int align = DT_LEFT,
           int height = 22)
{
    SetTextColor(dc, color);
    SetBkMode(dc, TRANSPARENT);
    SelectObject(dc, font ? font : regular);
    RECT r{x, y, x + width, y + height};
    DrawTextA(dc, text.c_str(), -1, &r, align | DT_SINGLELINE | DT_VCENTER | DT_NOPREFIX | DT_END_ELLIPSIS);
}
void line(HDC dc, int x, int y, int xx, int yy, COLORREF color, int thickness = 1)
{
    HPEN p = CreatePen(PS_SOLID, thickness, color);
    auto old = SelectObject(dc, p);
    MoveToEx(dc, x, y, nullptr);
    LineTo(dc, xx, yy);
    SelectObject(dc, old);
    DeleteObject(p);
}
string get(int id)
{
    char buf[1024]{};
    GetWindowTextA(items.at(id), buf, 1024);
    return buf;
}
void setText(int id, string s)
{
    SetWindowTextA(items.at(id), s.c_str());
}
void select(int id, string s)
{
    auto i = SendMessageA(items.at(id), CB_FINDSTRINGEXACT, -1, (LPARAM)s.c_str());
    if (i != CB_ERR)
        SendMessage(items.at(id), CB_SETCURSEL, i, 0);
}
bool checked(int id)
{
    return SendMessage(items.at(id), BM_GETCHECK, 0, 0) == BST_CHECKED;
}
void tick(int id, bool value)
{
    SendMessage(items.at(id), BM_SETCHECK, value ? BST_CHECKED : BST_UNCHECKED, 0);
}
void choices(int id, const vector<string> &list, string pick = "")
{
    auto h = items.at(id);
    SendMessage(h, CB_RESETCONTENT, 0, 0);
    for (auto &s : list)
        SendMessageA(h, CB_ADDSTRING, 0, (LPARAM)s.c_str());
    SendMessage(h, CB_SETCURSEL, 0, 0);
    if (!pick.empty())
        select(id, pick);
}
void add(int id, string type, string text, int x, int y, int w, int h = 26)
{
    DWORD style = WS_CHILD | WS_VISIBLE | WS_TABSTOP;
    LPCSTR cls = "BUTTON";
    DWORD ex = 0;
    if (type == "combo")
    {
        cls = "COMBOBOX";
        style |= CBS_DROPDOWNLIST | WS_VSCROLL;
        h = 350;
    }
    if (type == "edit")
    {
        cls = "EDIT";
        style |= ES_AUTOHSCROLL;
        ex = WS_EX_CLIENTEDGE;
    }
    if (type == "check")
        style |= BS_AUTOCHECKBOX;
    if (type == "button")
        style |= BS_OWNERDRAW;
    auto item = CreateWindowExA(ex, cls, text.c_str(), style, x, y, w, h, root, (HMENU)(INT_PTR)id,
                                GetModuleHandle(nullptr), nullptr);
    items[id] = item;
    SendMessage(item, WM_SETFONT, (WPARAM)regular, TRUE);
}
int field(string key)
{
    for (int i = 0; i < int(fields.size()); i++)
        if (fields[i].key == key)
            return 200 + i;
    throw runtime_error(key);
}
void refresh()
{
    InvalidateRect(root, nullptr, FALSE);
}
void parameters()
{
    auto p = get(Param);
    if (edits.count(p))
        setText(Value, edits.at(p));
    else if (data.parameters.count(p))
        setText(Value, fmt(data.parameters.at(p), 10));
}
void selectMode(){
    bool car=autos.count(get(Plane));
    bool heli=helicopters.count(get(Plane));
    if(heli)choices(Test,heliTests,"hover");
    else choices(Test,car?roadTests:tests,car?"skidpad":"roll-rate");
    if(heli)choices(Unit,{"kt","mph","mps"});
    else if(car)choices(Unit,{"mph","mps"});
    else choices(Unit,{"mph","kt","mps","mach","keas","kias"});
    if(heli)choices(Sweep,{"altitude","alpha","fuel","input","speed","prop","isa","p","q","r"});
    else if(car)choices(Sweep,{"speed","input","gear","throttle","duration","hold","fuel","altitude"});
    else choices(Sweep,{"speed","altitude","alpha","beta","isa","throttle","prop","fuel","flaps","gear","input","roll","pitch","yaw","p","q","r"});
    ShowWindow(items.at(WorldChoice),car?SW_SHOW:SW_HIDE);
    ShowWindow(items.at(TerrainChoice),car?SW_SHOW:SW_HIDE);
    ShowWindow(items.at(Inputs),car?SW_HIDE:SW_SHOW);
    ShowWindow(items.at(Untrimmed),car?SW_HIDE:SW_SHOW);
}
bool roadField(string t,string k){
    if(k=="speed"||k=="gear")return true;
    if(t=="tire")return k=="prop"||k=="flaps"||k=="input";
    if(k=="input")return t=="braking"||t=="step-steer"||t=="bump";
    if(k=="alpha")return t=="skidpad";
    if(k=="beta")return t=="lane-change"||t=="slalom"||t=="bump";
    if(k=="hold")return t=="step-steer";
    if(k=="throttle")return t=="acceleration"||t=="coast";
    return k=="duration"||k=="altitude"||k=="isa"||k=="fuel";
}
void roadFields(string t){
    for(auto &f:fields)
        ShowWindow(items.at(field(f.key)),!roadTest(t)||roadField(t,f.key)?SW_SHOW:SW_HIDE);
    ShowWindow(items.at(Trace),t=="tire"?SW_HIDE:SW_SHOW);
}
void preset()
{
    string t = get(Test);
    roadFields(t);
    static bool specialDefaults=false;
    if(specialDefaults&&!roadTest(t)&&!heliTest(t)){
        for(auto &f:fields)setText(field(f.key),fmt(Request{}.values.at(f.key)));
        setText(field("speed"),piston.count(get(Plane))?"250":"440");
    }
    specialDefaults=roadTest(t)||heliTest(t);
    static bool onRunway=false;
    if (onRunway && !runwayTest(t))
        for (auto &[key,value]:runwayDefaults("taxi"))
            setText(field(key),fmt(Request{}.values.at(key)));
    onRunway=runwayTest(t);
    setText(Untrimmed,onRunway?"Fixed controls":"Skip trim");
    if (t == "map")
        setText(field("altitude"), "0:35000:2500");
    else if (get(field("altitude")).find(':') != string::npos)
        setText(field("altitude"), "10000");
    tick(Trace, false);
    tick(Untrimmed, false);
    select(Sweep, "speed");
    setText(Range, "");
    if(roadTest(t)){
        vector<string> axes;
        for(auto &f:fields)if(roadField(t,f.key))axes.push_back(f.key);
        choices(Sweep,axes,"speed");
        for(auto &[key,value]:roadDefaults(t,get(Plane),get(WorldChoice)))
            setText(field(key),fmt(key=="speed"&&get(Unit)=="mps"?value*.44704:value));
        tick(Trace,t!="tire");
        return;
    }
    bool jet = !piston.count(get(Plane));
    if(heliTest(t)){
        for(auto &[key,value]:heliDefaults(t)){
            if(inputs.count(key))inputs[key]=value;
            else setText(field(key),fmt(value));
        }
        if(pilotTest(t)){
            vector<string> options={"speed","delay","gain","authority","slew","threshold","direction","hold","altitude","alpha","fuel","isa","p","q","r"};
            for(auto &[key,x]:Request{}.hoverRig)options.push_back(key);
            choices(Sweep,options,"speed");
            setText(Untrimmed,"Disable SAS");tick(Trace,true);setText(Range,"");
            return;
        }
        choices(Sweep,{"altitude","alpha","fuel","input","speed","prop","isa","p","q","r"});
        for(string key:{"gear","flaps","throttle","beta"})ShowWindow(items.at(field(key)),SW_HIDE);
        setText(Untrimmed,"Disable SAS");
        tick(Trace,!heliStatic(t));
        if(t=="transition-trim"||t=="lift-ramp"||t.starts_with("forward-")){
            select(Sweep,"speed");
            setText(Range,t=="transition-trim"?"0:130:10":"");
            return;
        }
        select(Sweep,t=="level-power"?"speed":t.ends_with("-stand")?"input":"altitude");
        setText(Range,t=="level-power"?"0:140:10":t=="hover"?"0:12000:1000":t=="rotor-stand"?"0:1:0.05":t=="tail-stand"?"-1:1:0.1":"");
        return;
    }
    string speeds = jet ? "300:650:25" : "150:350:10";
    if (get(Unit) == "mach")
        speeds = jet ? "0.4:1.1:0.05" : "0.2:0.48:0.02";
    if (get(Unit) == "mps")
        speeds = jet ? "140:320:10" : "65:155:5";
    if (get(Unit).starts_with("k"))
        speeds = jet ? "250:550:20" : "120:290:10";
    if (t == "polar")
    {
        select(Sweep, "alpha");
        setText(Range, "-6:24:1");
    }
    if (t == "max-speed" || t == "stall")
    {
        select(Sweep, "altitude");
        setText(Range, "0:35000:2500");
    }
    if (t == "map")
    {
        setText(Range, get(Unit) == "mph" ? (jet ? "200:850:25" : "100:450:10") : speeds);
        select(Sweep, "speed");
    }
    if (t == "propeller")
    {
        setText(Range, get(Unit) == "mph" ? "0:400:20" : speeds);
    }
    if (t == "sensitivity")
    {
        setText(Range, "-10:10:2");
        parameters();
    }
    if (t == "climb" || t == "envelope" || t.ends_with("-rate"))
        setText(Range, speeds);
    if (runwayTest(t))
    {
        for(auto &[key,value]:runwayDefaults(t)) setText(field(key),fmt(value));
        select(Sweep,"throttle");
        tick(Trace,true);
    }
    if(t=="throttle-step"){
        setText(field("input"),"0.05");
        setText(field("hold"),"15");
        setText(field("duration"),"90");
    }
    if (t == "doublet" || t=="throttle-step")
        tick(Trace, true);
    if (t == "tunnel")
        select(Sweep, "alpha");
}
void launch(bool reload = false)
{
    if (busy)
    {
        stop = true;
        status = "Stopping...";
        refresh();
        return;
    }
    Request r;
    r.vehicle = get(Plane);
    r.test = get(Test);
    r.unit = get(Unit);
    if(roadTest(r.test)){r.surface=get(TerrainChoice);r.planet=get(WorldChoice);}
    r.sweep = get(Sweep);
    r.range = get(Range);
    r.parameter = get(Param);
    r.overrides = edits;
    r.trace = checked(Trace);
    r.untrimmed = checked(Untrimmed);
    r.reload = reload;
    if (r.trace)
        r.range.clear();
    if (r.test == "map")
    {
        r.sweep = "speed";
        r.altitudes = get(field("altitude"));
        if (r.altitudes.find(':') == string::npos)
            r.altitudes = "0:35000:2500";
    }
    for (auto &f : fields)
        if (r.test != "map" || f.key != "altitude")
            r.values[f.key] = numeric(get(field(f.key)));
    for (auto &[k, v] : inputs)
        r.values[k] = v;
    active = r;
    busy = true;
    stop = false;
    status = "Calculating " + r.vehicle + " / " + r.test;
    setText(Run, "Cancel");
    for (auto &[id, h] : items)
        if (id != Run)
            EnableWindow(h, FALSE);
    pending = async(std::launch::async, [r] { return run(r, &stop); });
    SetTimer(root, 1, 25, nullptr);
    refresh();
}
void finish()
{
    if (!busy || pending.wait_for(chrono::milliseconds(0)) != future_status::ready)
        return;
    busy = false;
    KillTimer(root, 1);
    setText(Run, "Run   F5");
    for (auto &[id, h] : items)
        EnableWindow(h, TRUE);
    try
    {
        auto result = pending.get();
        auto old = get(Metric);
        bool stay = last.test == active.test && last.trace == active.trace;
        last = active;
        data = move(result);
        int n = 0;
        set<string> keys;
        keys.insert(data.y);
        for (auto &row : data.rows)
        {
            if (row.at("Valid"))
                n++;
            for (auto &[k, v] : row)
                if (k != data.x && k != "Valid")
                    keys.insert(k);
        }
        choices(Metric, vector<string>(keys.begin(), keys.end()), stay && keys.count(old) ? old : data.y);
        vector<string> params;
        for (auto &[k, v] : data.parameters)
            params.push_back(k);
        choices(Param, params, active.parameter.empty() ? (roadTest(last.test)?"FrontGrip":heliTest(last.test)?"RollGain":"RollAuthority") : active.parameter);
        parameters();
        selected = int(data.rows.size() / 2);
        zoom = 1;
        focus = .5;
        status = to_string(n) + " / " + to_string(data.rows.size()) + " valid     " + fmt(data.ms, 4) + " ms";
        if(pilotTest(last.test)&&last.trace&&!data.rows.empty()){
            selected=int(data.rows.size()-1);
            auto &end=data.rows.back();
            status="In bounds "+fmt(end.at("InBox_pct"),4)+"%   /   Cyclic RMS "+fmt(end.at("CyclicRMS_pct"),3)+"%   /   Pedals "+fmt(end.at("PedalRMS_pct"),3)+"%";
        }
        if(heliTest(last.test)&&!data.rows.empty()&&last.trace&&data.rows.back().count("StopCode")&&data.rows.back().at("StopCode"))
            status="Stopped at "+fmt(data.rows.back().at("Time_s"))+" s  /  check StopCode and rotor rejects";
        if(roadTest(last.test)&&last.test!="tire"&&!data.rows.empty()&&(last.trace||data.rows.size()==1)){
            auto &end=data.rows.back();
            if(last.test=="braking")status=end.at("Stop_ft")<0?"Stop incomplete":"Stop  "+fmt(end.at("Stop_ft"),5)+" ft";
            if(last.test=="skidpad")status="Sustained  "+fmt(end.at("Sustained_g"),4)+" g";
            if(last.test=="lane-change"||last.test=="slalom")status="Peak path error  "+fmt(end.at("PeakError_m"),4)+" m";
            if(last.test=="acceleration"&&end.count("Charge_pct")&&end.at("T10_s")>0)
                status="To 10 mph  "+fmt(end.at("T10_s"),4)+" s     Charge "+fmt(end.at("Charge_pct"),5)+"%";
            if(last.test=="acceleration"&&end.at("T60_s")>0)status="To 60 mph  "+fmt(end.at("T60_s"),4)+" s";
        }
        if (runwayTest(last.test) && !data.rows.empty())
        {
            auto &end=data.rows.back();
            if (last.trace || data.rows.size()==1)
            {
                selected=int(data.rows.size()-1);
                status=end.at("Strike") ? "Airframe strike" : end.at("Success") ? "Completed" : "Incomplete";
                if (last.test=="takeoff")
                    status+=(end.count("NoseUp_KIAS") ? "   Nose up "+fmt(end.at("NoseUp_KIAS"),4)
                                                     : "   Tail up "+fmt(end.at("TailUp_KIAS"),4))+" kt   Liftoff "+
                            fmt(end.at("Liftoff_KIAS"),4)+" kt   Run "+fmt(end.at("Run_m"),4)+" m";
                status+="   Peak bank "+fmt(end.at("PeakBank_deg"),3)+" deg";
            }
            else
                status=to_string(count_if(data.rows.begin(),data.rows.end(),
                       [](auto &row){return row.at("Success")>0;}))+" / "+to_string(data.rows.size())+" completed";
        }
        if (n < int(data.rows.size()))
            status += "     Gaps indicate failed trim";
    }
    catch (const exception &e)
    {
        status = string("Run failed   ") + e.what();
    }
    refresh();
}
fs::path fileDialog(bool save, bool veh = false)
{
    wchar_t file[32768]{};
    OPENFILENAMEW of{};
    of.lStructSize = sizeof(of);
    of.hwndOwner = root;
    of.lpstrFile = file;
    of.nMaxFile = 32768;
    of.lpstrFilter = veh ? L"Vehicle definition\0*.veh\0" : L"Numeric CSV\0*.csv\0";
    of.lpstrDefExt = veh ? L"veh" : L"csv";
    of.Flags = OFN_NOCHANGEDIR | OFN_PATHMUSTEXIST | (save ? OFN_OVERWRITEPROMPT : OFN_FILEMUSTEXIST);
    wstring folder = veh ? fs::path(data.source).parent_path().wstring() : fs::absolute("build").wstring();
    of.lpstrInitialDir = folder.c_str();
    if (save ? GetSaveFileNameW(&of) : GetOpenFileNameW(&of))
        return file;
    return {};
}
void setup()
{
    auto font = [](int size, int weight, LPCSTR family = "Segoe UI") {
        return CreateFontA(-size, 0, 0, 0, weight, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, family);
    };
    regular = font(15, 400);
    bold = font(15, 600);
    large = font(24, 600);
    mono = font(16, 500, "Consolas");
    panel = CreateSolidBrush(white);
    add(Plane, "combo", "", 177, 18, 155);
    add(Test, "combo", "", 353, 18, 177);
    add(Run, "button", "Run   F5", 547, 13, 112, 34);
    add(Reload, "button", "Reload .veh", 668, 13, 111, 34);
    add(Pin, "button", "Pin baseline", 799, 13, 112, 34);
    add(Reference, "button", "Load CSV", 920, 13, 102, 34);
    add(Export, "button", "Export CSV", 1031, 13, 108, 34);
    vector<string> ids;
    for (auto &d : fs::directory_iterator("vehicles"))
        if (d.is_directory())
            for (auto &file : fs::directory_iterator(d))
            {
                if (_wcsicmp(file.path().extension().c_str(), L".veh"))
                    continue;
                ifstream in(file.path());
                string s((istreambuf_iterator<char>(in)), {});
                if (s.find("<XMLRotor ")!=string::npos || (s.find("XMLWheel ")!=string::npos && s.find("Drive=\"true\"")!=string::npos && (s.find("PistonEngine\"")!=string::npos||s.find("ElectricMotor")!=string::npos) && s.find("TurboPistonEngine")==string::npos) || (s.find("XMLAirfoil ") != string::npos &&
                    (s.find("TurboPistonEngine") != string::npos || s.find("TurbofanEngine") != string::npos)))
                {
                    auto id = file.path().lexically_relative("vehicles").generic_string();
                    ids.push_back(id);
                    if(s.find("<XMLRotor ")!=string::npos)helicopters.insert(id); else if(s.find("XMLAirfoil ")==string::npos)autos.insert(id);
                    if (s.find("TurboPistonEngine") != string::npos)
                        piston.insert(id);
                }
            }
    sort(ids.begin(), ids.end());
    string selectedID;
    if (initialVehicle.empty())
        initialVehicle = Request{}.vehicle;
    try
    {
        auto picked = definition(initialVehicle);
        for (auto &id : ids)
            if (fs::equivalent(picked, fs::path("vehicles") / id))
                selectedID = id;
        if (selectedID.empty() && fs::is_regular_file(picked) && picked.extension() == ".veh")
        {
            ifstream in(picked);
            string s((istreambuf_iterator<char>(in)), {});
            if (s.find("<XMLRotor ")!=string::npos || (s.find("XMLWheel ")!=string::npos && s.find("Drive=\"true\"")!=string::npos && (s.find("PistonEngine\"")!=string::npos||s.find("ElectricMotor")!=string::npos) && s.find("TurboPistonEngine")==string::npos) || (s.find("XMLAirfoil ") != string::npos &&
                (s.find("TurboPistonEngine") != string::npos || s.find("TurbofanEngine") != string::npos)))
            {
                selectedID = picked.string();
                ids.push_back(selectedID);
                    if(s.find("<XMLRotor ")!=string::npos)helicopters.insert(selectedID); else if(s.find("XMLAirfoil ")==string::npos)autos.insert(selectedID);
                if (s.find("TurboPistonEngine") != string::npos)
                    piston.insert(selectedID);
            }
        }
    }
    catch (const exception &)
    {
    }
    choices(Plane, ids, selectedID);
    SendMessage(items.at(Plane), CB_SETDROPPEDWIDTH, 350, 0);
    choices(Test, tests, "roll-rate");
    add(Unit, "combo", "", 181, 98, 134);
    choices(Unit, {"mph", "kt", "mps", "mach", "keas", "kias"});
    Request defaults;
    auto input = [&](string k, string name, int side, int y) {
        int x = side ? 181 : 19;
        add(200 + int(fields.size()), "edit", fmt(defaults.values.at(k)), x, y + 20, 134, 24);
        fields.push_back({k, name, x, y});
    };
    input("speed", "Speed", 0, 78);
    input("altitude", "Altitude / ft", 0, 126);
    input("isa", "ISA offset / C", 1, 126);
    input("fuel", "Fuel fraction", 0, 174);
    input("prop", "Prop lever", 1, 174);
    input("gear", "Gear down / 0-1", 0, 222);
    input("flaps", "Flaps / 0-1", 1, 222);
    input("throttle", "Throttle", 0, 287);
    input("alpha", "Alpha / deg", 1, 287);
    input("beta", "Beta / deg", 0, 335);
    input("input", "Maneuver input", 1, 335);
    input("hold", "Hold / s", 0, 383);
    input("duration", "Duration / s", 1, 383);
    add(Trace, "check", "Time history", 19, 433, 140);
    add(Untrimmed, "check", "Skip trim", 181, 433, 130);
    add(Sweep, "combo", "", 19, 490, 134);
    choices(Sweep, {"speed", "altitude", "alpha", "beta", "isa", "throttle", "prop", "fuel", "flaps", "gear", "input",
                    "roll", "pitch", "yaw", "p", "q", "r"});
    add(Range, "edit", "", 165, 490, 150);
    add(Param, "combo", "", 19, 573, 165);
    add(Value, "edit", "", 193, 573, 122);
    add(Apply, "button", "Apply + run", 19, 610, 141, 31);
    add(Reset, "button", "Reset tuning", 172, 610, 143, 31);
    add(Save, "button", "Save new .veh variant", 19, 651, 296, 31);
    add(WorldChoice,"combo","",181,432,134);
    choices(WorldChoice,{"earth","moon","mars"},"earth");
    add(TerrainChoice,"combo","",837,87,110);
    choices(TerrainChoice,roadSurfaces,"pavement");
    add(Inputs, "button", "Controls...", 837, 86, 106);
    add(Metric, "combo", "", 360, 89, 224);
    add(Fit, "button", "Fit plot", 594, 86, 85);
    add(Clear, "button", "Clear baseline", 688, 86, 135);
    selectMode();
    if (!piston.count(get(Plane)))
        setText(field("speed"), "440");
    preset();
    launch();
}
INT_PTR CALLBACK controlDialog(HWND h, UINT msg, WPARAM wp, LPARAM)
{
    const char *keys[] = {"roll", "pitch", "yaw", "p", "q", "r", "settle"};
    if (msg == WM_INITDIALOG || (msg == WM_COMMAND && LOWORD(wp) == 308))
    {
        for (int i = 0; i < 7; i++)
            SetDlgItemTextA(h, 301 + i, fmt(msg == WM_INITDIALOG ? inputs.at(keys[i]) : i == 6 ? 10 : 0, 10).c_str());
        return TRUE;
    }
    if (msg != WM_COMMAND)
        return FALSE;
    if (LOWORD(wp) == IDCANCEL)
    {
        EndDialog(h, 0);
        return TRUE;
    }
    if (LOWORD(wp) == IDOK)
    {
        try
        {
            auto copy = inputs;
            for (int i = 0; i < 7; i++)
            {
                char text[100];
                GetDlgItemTextA(h, 301 + i, text, 100);
                double x = numeric(text);
                if ((i < 3 && abs(x) > 1) || (i >= 3 && i < 6 && abs(x) > 1200) || (i == 6 && (x < 0 || x > 60)))
                    throw runtime_error(
                        "Inputs must be within +/-1, rates within +/-1200 and time within 0 to 60 seconds.");
                copy[keys[i]] = x;
            }
            inputs = copy;
            EndDialog(h, 1);
        }
        catch (const exception &e)
        {
            MessageBoxA(h, e.what(), "FlightLab", MB_ICONWARNING);
        }
        return TRUE;
    }
    return FALSE;
}
void command(int id, int code)
{
    if (id == Run || id == Reload)
    {
        launch(id == Reload);
        return;
    }
    if (busy)
        return;
    if (code == CBN_SELCHANGE)
    {
        if(id==WorldChoice){
            select(TerrainChoice,get(WorldChoice)=="earth"?"pavement":"regolith");
            preset();launch();return;
        }
        if(id==TerrainChoice){launch();return;}
        if (id == Plane)
        {
            edits.clear();
            for(auto &[key,value]:inputs)value=Request{}.values.at(key);
            selectMode();
            setText(field("speed"), piston.count(get(Plane)) ? "250" : "440");
            select(Unit, "mph");
            preset();
            launch();
        }
        if (id == Test)
        {
            preset();
            launch();
        }
        if(id==Unit&&roadTest(get(Test))){
            double scale=get(Unit)=="mph"?1/.44704:.44704;
            setText(field("speed"),fmt(numeric(get(field("speed")))*scale));
            setText(Range,"");
            return;
        }
        if (id == Unit && get(Sweep) == "speed" && !get(Range).empty())
            preset();
        if (id == Param)
            parameters();
        if (id == Metric)
            refresh();
        return;
    }
    if (code != BN_CLICKED)
        return;
    if (id == Trace && checked(Trace))
        setText(Range, "");
    if (id == Inputs)
    {
        if (DialogBoxA(GetModuleHandle(nullptr), MAKEINTRESOURCEA(201), root, controlDialog) == 1)
            launch();
        return;
    }
    if (id == Fit)
    {
        zoom = 1;
        focus = .5;
    }
    if (id == Clear)
    {
        base = {};
        pinned = "";
    }
    if (id == Reset)
    {
        edits.clear();
        launch();
    }
    if (data.rows.empty())
        return;
    if (id == Apply)
    {
        auto k = get(Param);
        numeric(get(Value));
        edits[k] = get(Value);
        launch();
    }
    if (id == Pin)
    {
        base = data;
        pinned = last.vehicle + " / " + last.test+(roadTest(last.test)?" / "+last.planet+" / "+last.surface:"");
    }
    if (id == Export || id == Save || id == Reference)
    {
        bool variant = id == Save;
        auto path = fileDialog(id != Reference, variant);
        if (path.empty())
            return;
        if (id == Export)
        {
            if (_wcsicmp(path.extension().c_str(), L".csv"))
                throw runtime_error("Expected a CSV file");
            ofstream f(path);
            csv(data, f);
            f.close();
            if (!f)
                throw runtime_error("CSV write failed");
        }
        else if (id == Save)
        {
            if (fs::equivalent(path.parent_path(), fs::path(data.source).parent_path()) == false)
                throw runtime_error("Save next to the source .veh to retain relative mesh paths");
            saveVariant(data, path);
        }
        else
        {
            base = readCSV(path, data.x, get(Metric));
            pinned = path.filename().string();
        }
        status = (id == Reference ? "Opened " : "Saved ") + path.filename().string();
    }
    refresh();
}

void draw(HDC dc, int w, int h)
{
    fill(dc, 0, 0, w, h, mist);
    fill(dc, 0, 0, w, 61, navy);
    fill(dc, 0, 61, 334, h - 61, white);
    label(dc, 19, 12, 148, "Vehicle Lab", white, large, DT_LEFT, 34);
    label(dc, 181, 78, 134, "Speed unit", mute);
    for (auto &f : fields)
    {
        if(roadTest(get(Test))&&!roadField(get(Test),f.key))continue;
        string name=f.title;
        if(pilotTest(get(Test))){
            if(f.key=="speed")name="Peak wind";
            if(f.key=="input")name="Pilot limit / 0-1";
            if(f.key=="prop")name="Delay / s";
            if(f.key=="throttle")name="Pilot gain";
            if(f.key=="gear")name="Threshold / 0-0.2";
            if(f.key=="beta")name="Slew / s";
            if(f.key=="flaps")name="Wind angle / deg";
            if(f.key=="hold")name=get(Test)=="pilot-steady"?"Ramp / s":"Half period / s";
            if(f.key=="alpha")name="Height AGL / ft";
        }else if(heliTest(get(Test))){
            if(f.key=="gear"||f.key=="flaps"||f.key=="throttle"||f.key=="beta")continue;
            if(f.key=="input"&&get(Test).starts_with("head-"))name="Cyclic pulse / +/-1";
            if(f.key=="input"&&(get(Test)=="bank-release"||get(Test)=="pitch-release"))name="Angle / 10 deg";
            if(f.key=="alpha")name="Height AGL / ft";
            if(f.key=="prop")name="Stand RPM / rated";
            if(f.key=="speed")name=get(Test)=="lift-ramp"?"Final speed":get(Test)=="transition-trim"||get(Test).starts_with("forward-")?"Trim speed":"Stand / gust speed";
            if(f.key=="hold"&&get(Test)=="lift-ramp")name="Ramp / s";
        }
        if(roadTest(get(Test))){
            auto t=get(Test);
            if(f.key=="fuel"&&get(Plane).find("ArmoredCarEV")!=string::npos)name="Charge / 0-1";
            if(f.key=="gear")name=t=="tire"?"0 rear / 1 front":t=="acceleration"?"Gear / 0 auto":"Gear / 0 neutral";
            if(f.key=="alpha")name="Pad radius / m";
            if(f.key=="beta")name=t=="bump"?"Bump length / m":"Spacing / m";
            if(f.key=="input")name=t=="tire"?"Sweep angle / 18":t=="bump"?"Bump height / m":t=="braking"?"Brake / 0-1":"Steer / +/-1";
            if(f.key=="prop")name="Tire load / x";
            if(f.key=="flaps")name="Tire slip ratio";
        }
        if (runwayTest(get(Test)))
        {
            if (f.key=="hold") name=get(Test)=="gear-roll"?"Pulse start / s":"Throttle ramp / s";
            if (f.key=="input") name=get(Test)=="gear-roll"?"Pedal pulse":get(Test)=="taxi"?"Brake input":"Roll lead / +/-";
            if (f.key=="speed") name="Starts at rest";
        }
        label(dc, f.x, f.y, 155, name, mute);
    }
    label(dc, 19, 266, 290, "TEST CONDITIONS", teal, bold);
    label(dc, 19, 464, 300, "SWEEP     /     start : end : step", teal, bold);
    label(dc, 19, 537, 300,
          string(roadTest(get(Test))?"CHASSIS     /     ":heliTest(get(Test))?"ROTORCRAFT   /   ":"AIRFRAME     /     ") + to_string(edits.size()) + (edits.size() == 1 ? " change" : " changes"), teal, bold);
    label(dc, 19, 690, 294, "Apply runs in memory. Originals stay intact.", mute);
    int l = 351, r = w - 19, t = 130, b = h - 195;
    fill(dc, l, t, r - l, b - t, navy);
    label(dc, 953, 87, w - 973,
          busy ? "Calculating..." : to_string(data.rows.size()) + " samples    /    " + fmt(data.ms, 4) + " ms", ink,
          bold, DT_RIGHT, 26);
    label(dc, l, h - 33, w - l - 12, status, status.starts_with("Run failed") ? RGB(170, 42, 30) : mute, bold);
    if (data.rows.empty())
    {
        label(dc, l + 28, t + 28, r - l - 56, status, white);
        return;
    }
    string key = get(Metric);
    bool overlay = !data.columns && !base.columns && base.x == data.x &&
                   any_of(base.rows.begin(), base.rows.end(), [&](auto &s) { return s.count(key); });
    label(dc, l + 20, t + 12, 350, last.vehicle + "   /   " + last.test+(roadTest(last.test)?" / "+last.planet+" / "+last.surface:""), cyan, bold);
    label(dc, l + 375, t + 12, r - l - 395,
          last.test=="rotor-disc" ? "Radius / R    |    blue low    green high"
          : data.columns      ? "Altitude / ft     |     blue low     green high     grey invalid"
          : overlay         ? "Baseline    " + pinned
          : !pinned.empty() ? "Baseline uses other axes"
                            : "Hover for values    /    Wheel to zoom",
          overlay ? gold : RGB(162, 184, 208), regular, DT_RIGHT);
    double xmin = 1e100, xmax = -xmin, ymin = xmin, ymax = -xmin;
    for (auto &row : data.rows)
    {
        double x = row.at(data.x);
        xmin = min(xmin, x);
        xmax = max(xmax, x);
    }
    if (xmin == xmax)
    {
        xmin -= 1;
        xmax += 1;
    }
    double width = xmax - xmin;
    xMin = xmin + width * clamp(focus - .5 / zoom, 0., 1. - 1. / zoom);
    xMax = xMin + width / zoom;
    auto valid = [&](const Row &row) { return row.at("Valid") && row.count(key) && isfinite(row.at(key)); };
    auto bounds = [&](const Result &result) {
        for (auto &row : result.rows)
            if (valid(row) && row.at(data.x) >= xMin && row.at(data.x) <= xMax)
            {
                ymin = min(ymin, row.at(key));
                ymax = max(ymax, row.at(key));
            }
    };
    bounds(data);
    if (overlay)
        bounds(base);
    if (ymin > ymax)
    {
        ymin = 0;
        ymax = 1;
        label(dc, l + 90, t + 65, r - l - 120, "No valid samples in this range", gold);
    }
    double pad = (ymax - ymin) * .1;
    if (pad < 1e-10)
        pad = max(.01, abs(ymax) * .1);
    ymin -= pad;
    ymax += pad;
    plot = {l + 91, t + 58, r - 32, b - 61};
    int pw = plot.right - plot.left, ph = plot.bottom - plot.top;
    auto sx = [&](double x) { return int(plot.left + pw * clamp((x - xMin) / (xMax - xMin), -10., 11.)); };
    auto sy = [&](double y) { return int(plot.bottom - ph * clamp((y - ymin) / (ymax - ymin), -10., 11.)); };
    if (data.columns)
    {
        auto cols = data.columns, rows = data.rows.size() / cols;
        for (size_t i = 0; i < data.rows.size(); i++)
        {
            auto &sample = data.rows[i];
            auto col = i % cols, row = i / cols;
            int x0 = plot.left + int(col * pw / cols), x1 = plot.left + int((col + 1) * pw / cols);
            int y0 = plot.bottom - int((row + 1) * ph / rows), y1 = plot.bottom - int(row * ph / rows);
            double v = valid(sample) ? clamp((sample.at(key) - ymin) / (ymax - ymin), 0., 1.) : 0;
            auto shade = valid(sample) ? RGB(int(39 + 44 * v), int(76 + 162 * v), int(146 + 38 * v)) : RGB(56, 65, 77);
            fill(dc, x0, y0, max(1, x1 - x0 - 1), max(1, y1 - y0 - 1), shade);
            if (i == selected)
            {
                RECT rect{x0, y0, x1, y1};
                FrameRect(dc, &rect, (HBRUSH)GetStockObject(WHITE_BRUSH));
            }
            if (col == 0 && row % max(1, int(rows * 22 / ph)) == 0)
                label(dc, l + 2, (y0 + y1) / 2 - 11, 81, fmt(sample.at(last.test=="rotor-disc"?"Radius_R":"Altitude_ft")), white, regular, DT_RIGHT);
            if (row == 0 && col % max(1, int(cols * 64 / pw)) == 0)
                label(dc, (x0 + x1) / 2 - 35, plot.bottom + 4, 70, fmt(sample.at(data.x)), white, regular, DT_CENTER);
        }
        label(dc, plot.left, b - 28, pw, data.x, white, bold, DT_CENTER);
    }
    else
    {
        for (int i = 0; i <= 5; i++)
        {
            double f = i / 5., y = ymin + f * (ymax - ymin), x = xMin + f * (xMax - xMin);
            line(dc, plot.left, sy(y), plot.right, sy(y), RGB(40, 65, 88));
            label(dc, l + 4, sy(y) - 11, 78, fmt(y, 4), RGB(181, 202, 223), regular, DT_RIGHT);
            label(dc, sx(x) - 36, plot.bottom + 5, 72, fmt(x, 5), RGB(181, 202, 223), regular, DT_CENTER);
        }
        label(dc, plot.left, b - 28, pw, data.x, white, bold, DT_CENTER);
        auto series = [&](const Result &result, COLORREF color) {
            int px = 0, py = 0;
            bool join = false;
            for (auto &row : result.rows)
            {
                int x = sx(row.at(data.x));
                if (!valid(row))
                {
                    join = false;
                    if (x >= plot.left && x <= plot.right)
                        fill(dc, x - 2, plot.bottom, 4, 5, RGB(240, 125, 105));
                    continue;
                }
                int y = sy(row.at(key));
                if (join)
                    line(dc, px, py, x, y, color, 2);
                if (result.rows.size() < 100)
                    fill(dc, x - 3, y - 3, 6, 6, color);
                px = x;
                py = y;
                join = true;
            }
        };
        SaveDC(dc);
        IntersectClipRect(dc, plot.left - 4, plot.top - 5, plot.right + 5, plot.bottom + 6);
        if (overlay)
            series(base, gold);
        series(data, cyan);
        auto &row = data.rows.at(selected);
        int x = sx(row.at(data.x));
        line(dc, x, plot.top, x, plot.bottom, RGB(114, 142, 169));
        if (valid(row))
            fill(dc, x - 4, sy(row.at(key)) - 4, 9, 9, white);
        RestoreDC(dc, -1);
    }
    auto &row = data.rows.at(selected);
    fill(dc, l, b + 11, r - l, 136, white);
    string title = data.x + "   " + fmt(row.at(data.x)) + "      /      " + key + "   " +
                   (valid(row) ? fmt(row.at(key), 7) : "untrimmed");
    if(last.test=="hover-derivatives"){
        const char *axes[]={"Forward m/s","Left m/s","Up m/s","Roll rad/s","Pitch rad/s","Yaw rad/s","Roll cyclic","Pitch cyclic","Pedal","Collective"};
        title+="    /    "+string(axes[int(row.at("AxisID"))]);
    }
    if(last.test=="rotor-disc")
        title+="   /   r/R "+fmt(row.at("Radius_R"))+"   /   solver "+fmt(row.at("MainSolver"));
    else if (data.columns)
        title += "      /      " + fmt(row.at("Altitude_ft")) + " ft";
    if (overlay && valid(row))
    {
        auto it = min_element(base.rows.begin(), base.rows.end(), [&](auto &u, auto &v) {
            return abs(u.at(data.x) - row.at(data.x)) < abs(v.at(data.x) - row.at(data.x));
        });
        if (valid(*it) && abs(it->at(data.x) - row.at(data.x)) < 1e-7)
            title += "      /      delta   " + fmt(row.at(key) - it->at(key));
    }
    label(dc, l + 18, b + 19, r - l - 36, title, teal, bold);
    int cell = (r - l - 24) / 4;
    vector<string> metrics = {"Alpha_deg", "TAS_mps", "RPM", "Throttle", "Lift_N", "Drag_N", "G", "Residual"};
    if(heliTest(last.test))metrics={"MainRPM","TailRPM","Power_kW","Margin_kW","Collective","Roll_dps","Pitch_dps","Yaw_dps"};
    if(last.test=="transition-trim"||last.test.starts_with("forward-"))metrics={"TAS_kt","Collective","PitchInput","RollInput","Bank_deg","Roll_dps","PeakBankChange_deg","Induced_mps"};
    if(last.test=="forward-yaw-pulse")metrics={"TAS_kt","YawInput","TailPitch_deg","Yaw_dps","PeakYaw_dps","PeakBankChange_deg","TailInduced_mps","Stab_deg"};
    if(last.test=="lift-ramp")metrics={"TAS_kt","LiftGain_pct","MainThrust_N","Collective","Induced_mps","MainRPM","Power_kW","Margin_kW"};
    if(pilotTest(last.test))metrics={"RollRMS_pct","PitchRMS_pct","PedalRMS_pct","CollectiveRMS_pct",
        "MaxPosition_m","MaxHeight_m","MaxHeading_deg","InBox_pct"};
    if(last.test=="hover-derivatives")metrics={"RollAccel","PitchAccel","YawAccel","UpAccel",
        "MainYaw","TailYaw","AirframeYaw","Perturbation"};
    if(last.test.starts_with("head-"))metrics={"HeadResponse_Nm","HeadCross_Nm","FlapSin_deg","FlapCos_deg",
        "ArmRoll_Nm","SpringRoll_Nm","ArmPitch_Nm","SpringPitch_Nm"};
    if(last.test.starts_with("head-")&&!last.trace)metrics={"HeldMoment_Nm","PeakHead_Nm","PeakCross_Nm","HeadT90_s",
        "FlapFrequency_Hz","HubSpring_NmRad","FlapInertia_kgm2","HingeOffset_m"};
    if(last.test=="rotor-disc")metrics={"Alpha_deg","CL","CD","Section_mps","dCT","dCQ","Reverse","PolarClipped"};
    if (row.count("Peak_dps"))
        metrics = {"Peak_dps",  "LateRate_dps", "Time90_s",     "PeakYaw_dps",
                   "Alpha_deg", "Throttle",     "HeightLoss_m", "Residual"};
    if (last.test == "stall")
        metrics = {"StallSpeed", "KIAS", "TAS_mps", "CL", "Alpha_deg", "Altitude_ft", "Density_kgm3", "Valid"};
    if (last.test == "map" || last.test == "envelope")
        metrics = {"Altitude_ft",       "TAS_mps",   "SpecificExcessPower_mps",
                   "ClimbEstimate_fpm", "Alpha_deg", "AvailableThrust_N",
                   "Throttle",          "Residual"};
    if (last.test == "propeller")
        metrics = {"RPM",      "PropRPM",       "Blade_deg", "PropulsionX_N",
                   "Shaft_kW", "PropTorque_Nm", "TipMach",   "PropEfficiency"};
    if (last.trace&&!heliTest(last.test))
        metrics = {"Roll_dps", "Pitch_dps", "Yaw_dps", "Bank_deg", "Alpha_deg", "Altitude_ft", "G", "RPM"};
    if (runwayTest(last.test))
        metrics={"Ground_kt","Pitch_deg","Bank_deg",!data.rows.empty() && data.rows.back().count("Nose_N")?"Nose_N":"Tail_N","Left_N","Right_N","Offset_m","PropRoll_Nm"};
    if(last.test=="gear-roll")
        metrics={"Ground_kt","Steer_deg","Yaw_dps","Heading_deg","Nose_N","NoseSlip_deg","LeftSlip_deg","Offset_m"};
    if(roadTest(last.test)){
        metrics={"Speed_mph","RPM","Lateral_g","Yaw_dps","PeakRoll_deg","Peak_g","Sustained_g","PeakError_m"};
        if(last.test=="acceleration")metrics={"Speed_mph","RPM","Gear","Distance_ft","T30_s","T60_s","Quarter_s","Trap_mph"};
        if(last.test=="braking"||last.test=="coast")metrics={"Speed_mph","RPM","Longitudinal_g","Distance_ft","Gear","Torque_Nm","Lock","Stop_ft"};
        if(row.count("Charge_pct")&&last.test=="acceleration")
            metrics={"Speed_mph","RPM","T10_s","T15_s","Battery_kW","Charge_pct","Torque_Nm","LocalLongitudinal_g"};
        if(row.count("Charge_pct")&&last.test=="coast")
            metrics={"Speed_mph","RPM","Battery_kW","Charge_pct","Torque_Nm","Distance_ft","Longitudinal_g","Gravity_mps2"};
        if(last.test=="bump")metrics={"Speed_mph","Ride_mm","Vertical_g","PeakVertical_g","W1_Load_N","W2_Load_N","W3_Load_N","W4_Load_N"};
        if(last.test=="tire")metrics={"Angle_deg","SlipRatio","Load_N","Grip","Fx_N","Fy_N","Speed_mph","Utilization"};
    }
    for (int i = 0; i < 8; i++)
    {
        int xx = l + 18 + cell * (i % 4), yy = b + 47 + 45 * (i / 4);
        auto &k = metrics[i];
        label(dc, xx, yy, cell, k, mute);
        label(dc, xx, yy + 19, cell, row.count(k) ? fmt(row.at(k), 6) : "-", ink, mono);
    }
}
LRESULT CALLBACK proc(HWND h, UINT msg, WPARAM w, LPARAM l)
try
{
    switch (msg)
    {
    case WM_CREATE:
        root = h;
        setup();
        return 0;
    case WM_GETMINMAXINFO:
        ((MINMAXINFO *)l)->ptMinTrackSize = {1170, 790};
        return 0;
    case WM_COMMAND:
        command(LOWORD(w), HIWORD(w));
        return 0;
    case WM_TIMER:
        finish();
        return 0;
    case WM_ERASEBKGND:
        return 1;
    case WM_SIZE:
        refresh();
        return 0;
    case WM_CTLCOLORSTATIC:
        SetBkColor((HDC)w, white);
        SetTextColor((HDC)w, ink);
        return (LRESULT)panel;
    case WM_DRAWITEM: {
        auto &d = *(DRAWITEMSTRUCT *)l;
        int width = d.rcItem.right, height = d.rcItem.bottom;
        bool primary = d.CtlID == Run || d.CtlID == Apply;
        COLORREF bg = d.itemState & ODS_SELECTED ? mute
                      : primary                  ? teal
                      : d.CtlID == Reload || d.CtlID == Pin || d.CtlID == Reference || d.CtlID == Export
                          ? RGB(46, 71, 97)
                          : RGB(213, 227, 237);
        fill(d.hDC, 0, 0, width, height, bg);
        if (items.count(d.CtlID))
            label(d.hDC, 0, 0, width, get(d.CtlID), bg == RGB(213, 227, 237) ? ink : white, bold, DT_CENTER, height);
        if (d.itemState & ODS_FOCUS)
            DrawFocusRect(d.hDC, &d.rcItem);
        return TRUE;
    }
    case WM_MOUSEMOVE:
    case WM_MOUSEWHEEL: {
        POINT point{GET_X_LPARAM(l), GET_Y_LPARAM(l)};
        if (msg == WM_MOUSEWHEEL)
            ScreenToClient(h, &point);
        if (data.rows.empty() || !PtInRect(&plot, point))
            break;
        if (data.columns)
        {
            int nx = int(data.columns), ny = int(data.rows.size()) / nx;
            int pick = (ny - 1 - (point.y - plot.top) * ny / (plot.bottom - plot.top)) * nx +
                       (point.x - plot.left) * nx / (plot.right - plot.left);
            if (pick != selected)
            {
                selected = pick;
                refresh();
            }
            return 0;
        }
        double f = double(point.x - plot.left) / (plot.right - plot.left);
        double target = xMin + f * (xMax - xMin), dist = 1e100;
        int old = selected;
        for (int i = 0; i < int(data.rows.size()); i++)
        {
            double d = abs(data.rows[i].at(data.x) - target);
            if (d < dist)
            {
                selected = i;
                dist = d;
            }
        }
        if (msg == WM_MOUSEWHEEL)
        {
            focus = clamp(focus - .5 / zoom, 0., 1. - 1 / zoom) + f / zoom;
            zoom = clamp(zoom * (GET_WHEEL_DELTA_WPARAM(w) > 0 ? 1.35 : 1 / 1.35), 1., max(1., data.rows.size() / 3.));
            refresh();
        }
        else if (selected != old)
            refresh();
        return 0;
    }
    case WM_PAINT: {
        PAINTSTRUCT ps;
        auto dc = BeginPaint(h, &ps);
        RECT rect;
        GetClientRect(h, &rect);
        auto mem = CreateCompatibleDC(dc);
        auto bitmap = CreateCompatibleBitmap(dc, rect.right, rect.bottom);
        auto old = SelectObject(mem, bitmap);
        draw(mem, rect.right, rect.bottom);
        BitBlt(dc, 0, 0, rect.right, rect.bottom, mem, 0, 0, SRCCOPY);
        select(Test,"takeoff");
        edits.clear();
        preset();
        launch();
        pending.wait();
        finish();
        if (data.rows.empty() || !data.rows.back().at("Success"))
            throw runtime_error("Runway history failed "+status);
        draw(mem,1240,810);
        SelectObject(mem, old);
        DeleteObject(bitmap);
        DeleteDC(mem);
        EndPaint(h, &ps);
        return 0;
    }
    case WM_DESTROY:
        stop = true;
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcA(h, msg, w, l);
}
catch (const exception &e)
{
    status = string("Run failed   ") + e.what();
    refresh();
    return 0;
}
} // namespace
int window(bool verify, string initial)
{
    initialVehicle = move(initial);
    WNDCLASSA wc{};
    wc.lpfnWndProc = proc;
    wc.hInstance = GetModuleHandle(nullptr);
    wc.lpszClassName = "SimFlightLab";
    wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
    RegisterClassA(&wc);
    HWND main = CreateWindowExA(WS_EX_CONTROLPARENT, wc.lpszClassName, "Sim2027 Vehicle Lab",
                                WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN, CW_USEDEFAULT, CW_USEDEFAULT, 1260, 850, nullptr,
                                nullptr, wc.hInstance, nullptr);
    if (!main)
        throw runtime_error("Cannot open FlightLab");
    if (verify)
    {
        pending.wait();
        finish();
        if (data.rows.empty())
            throw runtime_error(status);
        auto dc = GetDC(main);
        auto mem = CreateCompatibleDC(dc);
        auto image = CreateCompatibleBitmap(dc, 1240, 810);
        auto old = SelectObject(mem, image);
        draw(mem, 1240, 810);
        command(Pin, BN_CLICKED);
        bool heliCheck=heliTest(last.test);
        if(heliCheck){
            if(!data.rows.front().at("Feasible"))throw runtime_error("Hover equilibrium failed");
            select(Test,"roll-pulse");preset();launch();pending.wait();finish();
            command(Pin,BN_CLICKED);
            select(Param,"RollGain");
        }
        bool roadCheck=roadTest(last.test);
        setText(Value,roadCheck?"0.98":"0.08");
        command(Apply, BN_CLICKED);
        pending.wait();
        finish();
        if (base.rows.empty() || base.rows == data.rows)
            throw runtime_error("Baseline comparison failed: " + status);
        draw(mem, 1240, 810);
        if(heliCheck){
            if(data.rows.size()!=2400||data.rows.back().at("PeakRoll_dps")>=base.rows.back().at("PeakRoll_dps"))
                throw runtime_error("Helicopter pulse comparison failed");
            select(Test,"rotor-disc");preset();
            edits["MainSolver"]="2";setText(field("speed"),"60");
            launch();pending.wait();finish();
            if(data.columns!=36||data.rows.size()!=576||data.rows.front().at("MainSolver")!=2)throw runtime_error("Disc map failed "+status);
            draw(mem,1240,810);
            select(Test,"head-roll-pulse");preset();edits["MainFlapDynamics"]="1";
            launch();pending.wait();finish();
            if(data.rows.size()!=480||data.y!="HeadResponse_Nm"||data.rows.back().at("MainFlapDynamics")!=1)
                throw runtime_error("Rotor-head pulse failed "+status);
            draw(mem,1240,810);
            edits.clear();
            select(Test,"pilot-hover");preset();setText(field("speed"),"5");setText(field("duration"),"10");
            launch();pending.wait();finish();
            if(data.rows.size()!=2400||!data.rows.back().at("Completed")||data.rows.back().at("PedalRMS_pct")<1)
                throw runtime_error("Pilot hover UI failed "+status);
            draw(mem,1240,810);
            select(Test,"hover-derivatives");preset();launch();pending.wait();finish();
            if(data.rows.size()!=10||data.x!="AxisID")throw runtime_error("Hover derivative UI failed "+status);
            for(string test:{"transition-trim","lift-ramp","forward-roll-pulse","forward-pitch-pulse","forward-yaw-pulse"}){
                select(Test,test);preset();select(Unit,"kt");launch();pending.wait();finish();
                if(data.rows.empty()||!data.rows.front().at("Valid")||!data.rows.front().count("Induced_mps"))
                    throw runtime_error(test+" UI failed "+status);
                draw(mem,1240,810);
            }
        }else if(roadCheck){
            select(TerrainChoice,"dirt");command(TerrainChoice,CBN_SELCHANGE);pending.wait();finish();
            if(data.rows.back().at("SurfaceID")!=1)throw runtime_error("Surface selection failed");
            select(Test,"tire");preset();launch();pending.wait();finish();
            if(data.rows.size()!=145)throw runtime_error("Tire rig failed "+status);
            draw(mem,1240,810);
            select(Plane,"ArmoredCar/ArmoredCarEV.veh");command(Plane,CBN_SELCHANGE);pending.wait();finish();
            select(WorldChoice,"moon");command(WorldChoice,CBN_SELCHANGE);pending.wait();finish();
            if(data.rows.empty()||data.rows.back().at("PlanetID")!=1||data.rows.back().at("SurfaceID")!=5||
                !data.rows.back().count("Charge_pct"))throw runtime_error("EV moon UI failed "+status);
            draw(mem,1240,810);
        }else{
        select(Test, "map");
        preset();
        launch();
        pending.wait();
        finish();
        if (!data.columns || data.rows.empty())
            throw runtime_error("Map failed " + status);
        draw(mem, 1240, 810);
        select(Test, "pitch-rate");
        preset();
        tick(Trace, true);
        launch();
        pending.wait();
        finish();
        if (data.rows.size() != 1441)
            throw runtime_error("Time series failed " + status);
        }
        draw(mem, 1240, 810);
        SelectObject(mem, old);
        DeleteObject(image);
        DeleteDC(mem);
        ReleaseDC(main, dc);
        DestroyWindow(main);
    }
    else
        ShowWindow(main, SW_SHOW);
    MSG msg;
    while (GetMessage(&msg, nullptr, 0, 0) > 0)
    {
        if (msg.message == WM_KEYDOWN && msg.wParam == VK_F5)
        {
            SendMessage(main, WM_COMMAND, Run, 0);
            continue;
        }
        if (!IsDialogMessage(main, &msg))
        {
            TranslateMessage(&msg);
            DispatchMessage(&msg);
        }
    }
    if (pending.valid())
        pending.wait();
    for (auto font : {regular, bold, large, mono})
        DeleteObject(font);
    DeleteObject(panel);
    return 0;
}
} // namespace lab
