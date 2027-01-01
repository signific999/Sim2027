#pragma once
#include "src/rendering/d3d12/gpu.h"
#include "src/core/display_units.h"
#include "flight_lab.h"
#include "src/input/controls.h"
#include "src/world/session.h"
#include "src/rendering/vehicles/vehicle_viewport.h"
#include "launcher_map.h"
#include <iomanip>
#include <commctrl.h>
#pragma comment(                                                                                                       \
    linker,                                                                                                            \
    "/manifestdependency:\"type='win32' name='Microsoft.Windows.Common-Controls' version='6.0.0.0' processorArchitecture='*' publicKeyToken='6595b64144ccf1df' language='*'\"")

namespace launcher
{
inline int sel(HWND w, int id)
{
    return int(SendDlgItemMessage(w, id, CB_GETCURSEL, 0, 0));
}
inline void choose(HWND w, int id, int index)
{
    SendDlgItemMessage(w, id, CB_SETCURSEL, index, 0);
}
inline void clear(HWND w, int id)
{
    SendDlgItemMessage(w, id, CB_RESETCONTENT, 0, 0);
}
inline void append(HWND w, int id, const string &text)
{
    SendDlgItemMessageA(w, id, CB_ADDSTRING, 0, (LPARAM)text.c_str());
}
inline string sourceName(const string &key)
{
    if (key.empty())
        return "Unassigned";
    for (auto &g : input::groups)
        for (auto &item : g.controls)
            if (item.code == key)
                return item.label;
    return "Device disconnected";
}
struct Mapper
{
    input::Mapping draft = input::bindings;
    int ticks = 0;
    vector<pair<string, double>> baseline;
    string lastReading;
    vector<string> sourceCodes;
    void preview(HWND w)
    {
        bool active = GetForegroundWindow() == w;
        input::pollDevices(active);
        auto &id = slot(w);
        string text;
        if (!active)
            text = "Preview paused";
        else if (id.empty())
            text = "Select an input to preview its value.";
        else if (id.starts_with("xr"))
            text = "OpenXR input is available in VR.";
        else if (id.starts_with("joy") && none_of(input::sticks.begin(), input::sticks.end(),
                                                  [&](auto &j) { return j.live && id.starts_with(j.prefix); }))
            text = "Device unavailable";
        else
        {
            double raw = 2;
            double mapped = input::actionReading(action(w), id, true, &raw);
            auto &pair = draft.at(action(w));
            double output = 0;
            for (auto &binding : pair)
                output = input::combined(action(w), output, input::actionReading(action(w), binding, true));
            char line[120];
            if (raw <= 1)
                sprintf_s(line, "Axis %+.2f     Mapped %.2f     Action %.2f", raw, mapped, output);
            else
                sprintf_s(line, "Mapped %.2f     Action %.2f", mapped, output);
            text = line;
        }
        if (lastReading != text)
            SetDlgItemTextA(w, 1109, (lastReading = text).c_str());
        if (!ticks)
            input::wheel = 0;
    }
    void stop(HWND w)
    {

        KillTimer(w, 1);
        ticks = 0;
        baseline.clear();
        SetDlgItemTextA(w, 1108, "Detect input");
    }
    bool fullAxis(HWND w)
    {
        auto i = action(w);
        return input::centered(i) || (i>=input::PropLeftPower && i<=input::PropPanel) ||
               i == input::Clutch || i == input::Brake || i == input::WheelBrake ||
               i == input::Accelerator || i == input::CarBrake || i == input::Throttle || i == input::EngineLever ||
               i == input::Collective || i == input::LeftToe || i == input::RightToe;
    }
    void listen(HWND w)
    {
        if (ticks)
        {
            stop(w);
            update(w);
            return;
        }
        input::activate(w, true);
        input::wheel = 0;
        ticks = 1;
        SetDlgItemTextA(w, 1108, "Stop");
        auto axis = input::centered(action(w));
        string prompt = axis          ? string(axis->prompt) + " within 10 seconds."
                        : fullAxis(w) ? "Move the lever or pedal toward maximum within 10 seconds."
                                      : "Press a key or move a device control within 10 seconds.";
        SetDlgItemTextA(w, 1106, prompt.c_str());
        SetTimer(w, 1, 25, nullptr);
    }
    void tick(HWND w)
    {
        if (!ticks)
            return;
        if (++ticks > 400 || GetForegroundWindow() != w)
        {
            stop(w);
            update(w);
            return;
        }
        input::sampleActions(true);
        if (ticks == 6)
        {
            for (auto &g : input::groups)
                for (auto &control : g.controls)
                {
                    auto &id = control.code;
                    if (!id.starts_with("xr") && !id.ends_with("reverse") && !id.ends_with("full"))
                        baseline.emplace_back(id, input::read(id, true));
                }
        }
        for (auto &[id, start] : baseline)
        {
            // A click on Stop or another widget is a UI action. Left mouse can
            // still be selected explicitly from the keyboard/mouse list.
            if (id == "k1")
                continue;
            double now = input::read(id, true);
            double delta = now - start;
            bool axis = id.starts_with("joy") && (id.back() == '+' || id.back() == '-');
            if (delta > .32 || (axis && delta < -.32))
            {
                string binding = id;
                if (delta < 0)
                    binding.back() = id.back() == '+' ? '-' : '+';
                if (input::centered(action(w)) && !axis)
                    continue;
                if (axis && fullAxis(w))
                    binding = binding.substr(0, binding.size() - 1) + (binding.back() == '+' ? "full" : "reverse");
                slot(w) = binding;
                stop(w);
                update(w);
                return;
            }
        }
        input::wheel = 0;
    }
    int action(HWND w)
    {
        return int(SendDlgItemMessage(w, 1100, LB_GETCURSEL, 0, 0));
    }
    string &slot(HWND w)
    {
        return draft.at(action(w)).at(sel(w, 1101));
    }
    void sources(HWND w)
    {
        clear(w, 1103);
        sourceCodes.clear();
        for (auto &c : input::groups.at(sel(w, 1102)).controls)
        {
            if (input::centered(action(w)))
            {
                if (c.code.starts_with("joy") && !c.code.ends_with("full") && !c.code.ends_with("reverse"))
                    continue;
                if (!c.code.starts_with("joy") &&
                    !(c.code.starts_with("xr") && (c.code.ends_with("+") || c.code.ends_with("-"))))
                    continue;
            }
            sourceCodes.push_back(c.code);
            append(w, 1103, c.label);
        }
    }
    void update(HWND w)
    {
        auto &m = draft.at(action(w));
        int current = sel(w, 1101);
        clear(w, 1101);
        append(w, 1101, "Primary     /     " + sourceName(m[0]));
        append(w, 1101, "Alternate     /     " + sourceName(m[1]));
        if (!m[2].empty() || !m[3].empty())
        {
            append(w, 1101, "Extra 1     /     " + sourceName(m[2]));
            append(w, 1101, "Extra 2     /     " + sourceName(m[3]));
        }
        choose(w, 1101, clamp(current, 0, m[2].empty() && m[3].empty() ? 1 : 3));
        int device = input::centered(action(w)) ? (input::groups.size() > 2 ? 2 : 1) : 0;
        auto &code = slot(w);
        for (int i = 0; i < int(input::groups.size()); i++)
        {
            auto &g = input::groups[i];
            for (int j = 0; j < int(g.controls.size()); j++)
                if (g.controls[j].code == code)
                    device = i;
        }
        choose(w, 1102, device);
        sources(w);
        auto selected = find(sourceCodes.begin(), sourceCodes.end(), code);
        choose(w, 1103, selected == sourceCodes.end() ? -1 : int(selected - sourceCodes.begin()));
        string used;
        if (!code.empty())
            for (int i = 0; i < input::Count; i++)
                if (i != action(w) && find(draft[i].begin(), draft[i].end(), code) != draft[i].end())
                {
                    used = "Also assigned to " + string(input::actions[i].name);
                    break;
                }
        if (auto axis = input::centered(action(w)))
            used = string(axis->prompt) + " for +1. Use full or reverse. Use directional rows for keys. " + used;
        if (used.empty())
            used = to_string(input::sticks.size()) + " DirectInput devices found. OpenXR bindings are available in VR.";
        SetDlgItemTextA(w, 1106, used.c_str());
    }
    void devices(HWND w)
    {
        input::activate(w, true);
        clear(w, 1102);
        for (auto &g : input::groups)
            append(w, 1102, g.name);
        update(w);
    }
    static INT_PTR CALLBACK proc(HWND w, UINT msg, WPARAM wp, LPARAM lp)
    try
    {
        auto self = (Mapper *)GetWindowLongPtr(w, DWLP_USER);
        if (msg == WM_INITDIALOG)
        {
            self = (Mapper *)lp;
            SetWindowLongPtr(w, DWLP_USER, lp);
            for (int i = 0; i < input::Count; ++i)
            {
                string label = input::actions[i].name;
                if (input::centered(i) && i != input::Steering)
                    label += " (axis)";
                if (i == input::Brake)
                    label = "Vehicle / Shared brake";
                SendDlgItemMessageA(w, 1100, LB_ADDSTRING, 0, (LPARAM)label.c_str());
            }
            SendDlgItemMessage(w, 1100, LB_SETCURSEL, 0, 0);
            self->devices(w);
            SetTimer(w, 2, 50, nullptr);
            return TRUE;
        }
        if (!self)
            return FALSE;
        if (msg == WM_TIMER && wp == 1)
        {
            self->tick(w);
            return TRUE;
        }
        if (msg == WM_TIMER && wp == 2)
        {
            self->preview(w);
            return TRUE;
        }
        if (msg == WM_MOUSEWHEEL)
        {
            input::wheel += GET_WHEEL_DELTA_WPARAM(wp) / 120.;
            return TRUE;
        }
        if (msg == WM_DESTROY)
        {
            self->stop(w);
            KillTimer(w, 2);
            for (auto &j : input::sticks)
                if (j.device)
                    j.device->Unacquire();
            input::wheel = 0;
            return FALSE;
        }
        if (msg != WM_COMMAND)
            return FALSE;
        int id = LOWORD(wp), notify = HIWORD(wp);
        if (id == 1108)
        {
            self->listen(w);
            return TRUE;
        }
        if (self->ticks)
            self->stop(w);
        if (id == IDCANCEL)
        {
            EndDialog(w, 0);
            return TRUE;
        }
        if (id == IDOK)
        {
            input::save(self->draft);
            input::bindings = self->draft;
            EndDialog(w, 1);
            return TRUE;
        }
        if ((id == 1100 && notify == LBN_SELCHANGE) || (id == 1101 && notify == CBN_SELCHANGE))
            self->update(w);
        if (id == 1102 && notify == CBN_SELCHANGE)
            self->sources(w);
        if (id == 1103 && notify == CBN_SELCHANGE)
        {
            self->slot(w) = self->sourceCodes.at(sel(w, 1103));
            self->update(w);
        }
        if (id == 1104)
        {
            self->slot(w).clear();
            self->update(w);
        }
        if (id == 1105)
        {
            input::enumerate();
            self->devices(w);
        }
        if (id == 1107)
        {
            self->draft = input::defaults();
            self->update(w);
        }
        return TRUE;
    }
    catch (const exception &e)
    {
        MessageBoxA(w, e.what(), "Input mappings", MB_ICONERROR);
        return TRUE;
    }
};

inline HFONT font(int pixels, int weight)
{
    return CreateFontA(-pixels, 0, 0, 0, weight, FALSE, FALSE, FALSE, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0,
                       "Segoe UI");
}
inline void textAt(HDC dc, RECT area, string str, int height, int weight, COLORREF color, UINT format = DT_LEFT)
{
    auto face = font(height, weight);
    auto old = SelectObject(dc, face);
    SetTextColor(dc, color);
    SetBkMode(dc, TRANSPARENT);
    DrawTextA(dc, str.c_str(), -1, &area, format | DT_NOPREFIX | DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS);
    SelectObject(dc, old);
    DeleteObject(face);
}
struct Panel
{
    Launch &config;
    bool canResume=false;
    filesystem::path editorSelection=input::profile().parent_path() / "editor-vehicle.txt";
    bool explicitEntry = false;
    fleet::StartInfo info;
    void profiles(HWND w, string id)
    {
        clear(w, 1015);
        append(w, 1015, "Automatic");
        info = id.empty() ? fleet::StartInfo{} : fleet::startInfo(id);
        for (auto &name : info.names)
            append(w, 1015, name);
        choose(w, 1015, 0);
        EnableWindow(GetDlgItem(w, 1015), !info.names.empty());
    }
#include "weather_ui.inl"
    using Graphics = array<int, 19>;
    static constexpr int graphicsIds[] = {1200, 1201, 1202, 1203, 1205, 1207, 1209, 1210, 1211,
                                          1212, 1912, 1204, 1208, 1913, 1914, 1915, 1916, 1217, 1220};
    static constexpr const char *qualityNames[] = {"Low", "Balanced", "High", "Ultra", "Custom"};
    static Graphics graphicsValues(const Launch &c)
    {
        auto &a = c.weather;
        return {c.density[0],   c.density[1],    c.density[2],  c.ao,     c.normals,         c.waterDetail,
                c.runwayDetail, c.effectDetail,  c.roadDetail,  c.clouds, a.lightingQuality, c.directional,
                c.whitecaps,    a.terrainShafts, a.cloudShafts, a.beams,  a.cityGlow, c.imageryQuality, c.surfaceDetail};
    }
    static constexpr Graphics profilesGfx[] = {{1, 1, 1, 0, 1, 0, 0, 1, 0, 1, 0, 1, 0, 0, 0, 0, 0, 0, 1},
                                               {2, 2, 2, 1, 2, 1, 1, 2, 1, 2, 2, 1, 1, 1, 1, 1, 1, 1, 2},
                                               {2, 2, 2, 2, 2, 2, 2, 3, 2, 3, 3, 1, 1, 1, 1, 1, 1, 2, 3},
                                               {3, 3, 3, 2, 2, 2, 2, 3, 2, 3, 3, 1, 1, 1, 1, 1, 1, 3, 3}};
    static Graphics recommended(bool vr,const filesystem::path& seed="initial-graphics.txt"){
        ifstream file(seed);
        int tier,image,stereo;
        string tag;
        if(!(file>>tier)||tier<0||tier>3)return graphicsValues(Launch{});
        if(file>>tag>>image>>stereo && tag=="EARTH1" && image>=0 && image<=3 && stereo>=0 && stereo<=3){
            auto v=profilesGfx[vr?stereo:tier];
            v[17]=image;
            return v;
        }
        return profilesGfx[tier];
    }
    static int qualityIndex(const Graphics &v)
    {
        for (int i = 0; i < 4; ++i)
            if (v == profilesGfx[i])
                return i;
        return 4;
    }
    static void applyGraphics(Launch &c, const Graphics &v)
    {
        c.density = {v[0], v[1], v[2]};
        c.ao = v[3];
        c.normals = v[4];
        c.waterDetail = v[5];
        c.runwayDetail = v[6];
        c.effectDetail = v[7];
        c.roadDetail = v[8];
        c.clouds = v[9];
        auto &a = c.weather;
        a.lightingQuality = v[10];
        c.directional = v[11];
        c.whitecaps = v[12];
        a.terrainShafts = v[13];
        a.cloudShafts = v[14];
        a.beams = v[15];
        a.cityGlow = v[16];
        c.imageryQuality = v[17];
        c.surfaceDetail = v[18];
    }
    static void initialGraphics(Launch& c,bool headset,const filesystem::path& personal,
                                const filesystem::path& seed="initial-graphics.txt"){
        if(filesystem::exists(personal/"scenery.txt"))c.loadDensity(personal);
        else if(filesystem::exists(seed))applyGraphics(c,recommended(headset,seed));
    }
    static INT_PTR CALLBACK scenery(HWND w, UINT msg, WPARAM wp, LPARAM lp)
    {
        if (msg == WM_INITDIALOG)
            SetWindowLongPtr(w, DWLP_USER, lp);
        auto cfg = reinterpret_cast<Launch *>(GetWindowLongPtr(w, DWLP_USER));
        if (!cfg)
            return FALSE;
        auto showValues = [&](const Graphics &v) {
            for (int i = 0; i < size(graphicsIds); ++i)
            {
                if ((i < 11 || i >= 17))
                    choose(w, graphicsIds[i], v[i]);
                else
                    CheckDlgButton(w, graphicsIds[i], v[i]);
            }
            choose(w, 1214, qualityIndex(v));
        };
        static constexpr const char *help[] = {
            "Tree density affects forests and wooded areas. High GPU cost in dense forests.",
            "More buildings add geometry in cities. High cost in urban areas.",
            "Small rocks and vegetation add nearby detail. Moderate cost.",
            "Adds soft shadows where surfaces meet. Higher settings increase GPU work.",
            "100% is the original texture strength. Higher values exaggerate bumps.",
            "Adds fine wave detail. Sea conditions are set in Weather.",
            "Controls runway surface detail near airports.",
            "High adds heat shimmer. Cost increases around active effects.",
            "Increases road detail in populated areas.",
            "Cloud rendering can be GPU intensive. Off hides clouds without changing the weather.",
            "Light scattering through air and haze can be GPU intensive.",
            "Lights surfaces differently according to their orientation.",
            "Shows foam on wave crests without changing wave height.",
            "Allows terrain to cast shadows through haze.",
            "Shows sunlight streaming through gaps in clouds.",
            "Shows beams from nearby lights in the atmosphere.",
            "Adds diffuse light over populated areas at night.",
            "Regional satellite imagery resolution. Lower levels save graphics memory without changing terrain heights.",
            "Nearby trees, plants and geological detail on solid worlds. Off preserves classic scenery."};
        if (msg == WM_INITDIALOG)
        {
            auto tips = CreateWindowExA(WS_EX_TOPMOST, TOOLTIPS_CLASSA, nullptr,
                                        WS_POPUP | TTS_ALWAYSTIP | TTS_NOPREFIX, CW_USEDEFAULT, CW_USEDEFAULT,
                                        CW_USEDEFAULT, CW_USEDEFAULT, w, nullptr, GetModuleHandle(nullptr), nullptr);
            if (tips)
            {
                SendMessage(tips, TTM_SETMAXTIPWIDTH, 0, 300);
                for (int i = 0; i < size(graphicsIds); ++i)
                {
                    TOOLINFOA tool{sizeof(tool)};
                    tool.hwnd = w;
                    tool.uFlags = TTF_IDISHWND | TTF_SUBCLASS;
                    tool.uId = (UINT_PTR)GetDlgItem(w, graphicsIds[i]);
                    tool.lpszText = const_cast<char *>(help[i]);
                    SendMessageA(tips, TTM_ADDTOOLA, 0, (LPARAM)&tool);
                }
            }
            for (auto name : qualityNames)
                append(w, 1214, name);
            for (int id : {1200, 1201, 1202})
                for (auto n : {"Off", "Light", "Standard", "Dense"})
                    append(w, id, n);
            for (auto n : {"Off", "Balanced", "High"})
                append(w, 1203, n);
            for (auto n : {"Off", "50%", "100%", "150%", "200%"})
                append(w, 1205, n);
            for (int id : {1207, 1209, 1211})
                for (auto n : {"Low", "Balanced", "High"})
                    append(w, id, n);
            for (int id : {1212, 1912})
                for (auto n : {"Off", "Low", "Balanced", "High"})
                    append(w, id, n);
            for (auto n : {"Off", "Low", "Balanced", "High + heat shimmer"})
                append(w, 1210, n);
            for(auto n : {"1/8", "1/4", "1/2", "Full"})append(w,1217,n);
            for(auto n : {"Off", "Light", "Standard", "High"})append(w,1220,n);
            append(w,1218,"Classic");append(w,1218,"Shared (default)");
            choose(w,1218,planet::earth::shared?1:0);
            EnableWindow(GetDlgItem(w,1218),planet::earth::forced<0);
            showValues(graphicsValues(*cfg));
            return TRUE;
        }
        if (msg != WM_COMMAND)
            return FALSE;
        int id = LOWORD(wp);
        if (id == IDCANCEL)
        {
            EndDialog(w, 0);
            return TRUE;
        }
        if (id == 1219){showValues(recommended(cfg->vr));return TRUE;}
        if (id == 1216)
        {
            showValues(graphicsValues(Launch{}));
            return TRUE;
        }
        if (id == 1214 && HIWORD(wp) == CBN_SELCHANGE)
        {
            int i = sel(w, id);
            if (i >= 0 && i < 4)
                showValues(profilesGfx[i]);
            return TRUE;
        }
        Graphics v{};
        for (int i = 0; i < size(graphicsIds); ++i)
        {
            int k = graphicsIds[i];
            v[i] = (i < 11 || i >= 17) ? sel(w, k) : IsDlgButtonChecked(w, k) == BST_CHECKED;
        }
        for (int i = 0; i < size(graphicsIds); ++i)
        {
            if (graphicsIds[i] == id)
            {
                SetDlgItemTextA(w, 1215, help[i]);
                if (HIWORD(wp) == ((i < 11 || i >= 17) ? CBN_SELCHANGE : BN_CLICKED))
                    choose(w, 1214, qualityIndex(v));
                return TRUE;
            }
        }
        if (id != IDOK)
            return FALSE;
        auto &c = *cfg;
        applyGraphics(c, v);
        if(planet::earth::forced<0)planet::earth::shared=sel(w,1218)==1;
        EndDialog(w, 1);
        return TRUE;
    }
    bool scenarioCloud = false, scenarioAir = false, scenarioGround = false, scenarioWater = false;
    void settingsSummary(HWND w)
    {
        auto &a = config.weather;
        string line;
        if (scenarioCloud && !config.ignoreScenarioWeather)
            line = "Scenario clouds";
        else if (a.mode == 2)
            line = "Natural clouds";
        else
            line = string(a.mode ? "Local / " : "Global / ") +
                   (a.custom
                        ? (config.cloudCover == 0 ? "Clear" : to_string(int(config.cloudCover * 100 + .5f)) + "% cover")
                        : cloudNames[config.cloudPreset]);
        if (a.airPreset)
        {
            char vis[64];
            sprintf_s(vis, "%.2g %s", a.visibilityKm * displayUnits::distanceKm(),
                      displayUnits::imperial ? "mi" : "km");
            line += "  |  " + string(airNames[a.airPreset]) + " " + vis;
        }
        if (scenarioAir && !config.ignoreScenarioWeather)
            line += " + regions";
        if (scenarioGround && !config.ignoreScenarioWeather)
            line += "  |  Scenario ground";
        else if (a.ground.mode)
            line += a.ground.mode==1 ? "  |  Seasons" : "  |  Fixed snowline";
        if (a.windKts >= 0)
            line += "  |  " + to_string(int(a.windKts + .5f)) + " kt from " + to_string(int(a.windFrom + .5f)) + " deg";
        else if (scenarioWater)
            line += "  |  Scenario water";
        else
            line += "  |  Auto wind / " + string(seaNames[config.seaState]) + " seas";
        line += "  |  Graphics " + string(qualityNames[qualityIndex(graphicsValues(config))]);
        if (!config.clouds)
            line += " (clouds hidden)";
        SetDlgItemTextA(w, 1031, line.c_str());
    }
    vector<unsigned int> pixels;
    HFONT heading = nullptr;
    ~Panel()
    {
        if (bodyFont)
            DeleteObject(bodyFont);
        if (heading)
            DeleteObject(heading);
    }
    // Orthographic preview centered on the chosen destination, using the
    // simulator's own global imagery and calibrated PDS height samples.
    double lat = 0, lon = 0, zoom = 1;
    POINT last{};
    vector<char> mapData;
    unsigned mapWidth=0,mapHeight=0;
    int loaded = -1;

    Atlas atlas;
    unique_ptr<World> terrain;
    double ground = 0, modelZoom = 1, panX = 0, panY = 0;
    POINT down{};
    int side = 640;
    static constexpr double maxZoom = 50000;
    map<string, string> names;
    // Keep both IDs valid for saved scenarios but show one tile per definition.
    map<string, string> defaultAliases;
    struct Marker
    {
        POINT pos;
        vector<int> ids;
    };
    vector<Marker> markers;
    POINT hover{-100, -100};
    int hovered = -1;
    int hit(POINT point) const
    {
        double best = 18;
        int result = -1;
        for (int i = 0; i < int(markers.size()); i++)
        {
            auto &m = markers[i];
            double distance = hypot(double(m.pos.x - point.x), double(m.pos.y - point.y));
            if (distance < best)
            {
                best = distance;
                result = i;
            }
        }
        return result;
    }
    static bool surface(const Destination &p)
    {
        return (localWorld(p.body)&&!orbitEntry(p)) || p.clearance < 5 || string_view(p.id) == "saltwater" || string_view(p.id) == "utahlake" ||
               string_view(p.id) == "pacific";
    }
    void elevation()
    {
        auto &p = places[config.location];
        if (!terrain || terrain->body != p.body)
            terrain = make_unique<World>(p.body);
        if(outerWorld(p.body)){
            ground=0;
            if(!orbitEntry(p)){
                auto n=siteNumber(p.body,p.lat);
                auto spec=findSite(p.body,n);
                if(!spec)return;
                auto stem=string("data/orbit/")+spec->stem;
                {
                    roaming::Chart origin{spec->longitude,spec->latitude,bodyRadius(p.body)};
                    auto [e,north]=origin.xy(p.lon,p.lat);
                    if(spec->material==6||!filesystem::exists(stem+".height")||max(abs(e),abs(north))>1100){
                        roaming::Source src(p.body);
                        ground=src.height(p.lon,p.lat,true);
                        return;
                    }
                }
                auto path=stem+".height";
                ifstream heights(path,ios::binary);
                double m=bodyRadius(p.body)*rad;
                auto lat0=siteLatitude(p.body,n);
                int x=clamp(2048+int(round((p.lon-siteLongitude(p.body,n))*m*cos(lat0*rad))),0,4095);
                int z=clamp(2048+int(round((p.lat-lat0)*m)),0,4095);
                short value=0;heights.seekg((z*4096LL+x)*2);
                if(heights.read((char*)&value,2)){
                    double datum=0;
                    if(spec->hasDatum)ifstream(stem+".datum")>>datum;
                    ground=datum+value*(spec->heightScale/32767.);
                    if(spec->material==3)ground=max(0.,double(ground));
                }
            }
            return;
        }
        auto &patch = terrain->patch;
        int x = int((p.lon + 180) * 240), y = clamp(int((90 - p.lat) * 240), 1024, 42176);
        if (!terrain->local.empty() && (patch.pixels.empty() || abs(x - patch.x) > 800 || abs(y - patch.y) > 800))
            patch = Patch::load(x, y, p.body);
        ground = terrain->ground(p.lon, p.lat);
    }
    void drawMap(HDC dc, int left, int top, int width)
    {
        markers.clear();
        int saved = SaveDC(dc);
        IntersectClipRect(dc, left, top, left + width, top + width);
        double scale = width * .45 * zoom;
        auto project = [&](double x, double y, POINT &out) {
            double dl = x * rad - lon, b = y * rad;
            if (sin(b) * sin(lat) + cos(b) * cos(lat) * cos(dl) <= 0)
                return false;
            out = {left + width / 2 + LONG(round(scale * cos(b) * sin(dl))),
                   top + width / 2 - LONG(round(scale * (sin(b) * cos(lat) - cos(b) * sin(lat) * cos(dl))))};
            return true;
        };
        auto body = places[config.location].body;
        if (body == Body::Earth && zoom > 120)
        {
            auto pen = CreatePen(PS_SOLID, 2, RGB(246, 230, 158));
            auto old = SelectObject(dc, pen);
            for (auto &site : airfield::catalog().sites)
                for (auto &strip : site.strips)
                {
                    auto [x, y] = strip.point(0, 0);
                    auto [u, v] = strip.point(0, strip.length());
                    POINT a, b;
                    if (abs(x - lon / rad) > 3 || abs(y - lat / rad) > 3 || !project(x, y, a) || !project(u, v, b))
                        continue;
                    MoveToEx(dc, a.x, a.y, nullptr);
                    LineTo(dc, b.x, b.y);
                }
            SelectObject(dc, old);
            DeleteObject(pen);
        }
        int radius = clamp(width / 46, 10, 17);
        for (int i = 0; i < int(size(places)); i++)
        {
            auto &p = places[i];
            POINT point;
            if (p.body != body || !project(p.lon, p.lat, point))
                continue;
            auto it = find_if(markers.begin(), markers.end(), [&](const Marker &m) {
                auto &other = places[m.ids.front()];
                if (zoom < 3 && body == Body::Earth)
                    return region(p) == region(other);
                return hypot(double(point.x - m.pos.x), double(point.y - m.pos.y)) < 2 * radius + 5;
            });
            if (it == markers.end())
                markers.push_back({point, {i}});
            else
            {
                int n = int(it->ids.size());
                it->pos = {(it->pos.x * n + point.x) / (n + 1), (it->pos.y * n + point.y) / (n + 1)};
                it->ids.push_back(i);
            }
        }
        erase_if(markers, [&](const Marker &m) {
            return m.pos.x < left || m.pos.y < top || m.pos.x >= left + width || m.pos.y >= top + width;
        });
        SetBkMode(dc, TRANSPARENT);
        SelectObject(dc, GetStockObject(WHITE_PEN));
        SelectObject(dc, GetStockObject(DC_BRUSH));
        for (auto &m : markers)
        {
            auto [x, y] = m.pos;
            bool selected = find(m.ids.begin(), m.ids.end(), config.location) != m.ids.end();
            bool cluster = m.ids.size() > 1;
            int r = cluster ? radius : selected ? 8 : 6;
            auto &p = places[m.ids.front()];
            SetDCBrushColor(dc, selected     ? RGB(222, 75, 22)
                                : cluster    ? RGB(9, 77, 100)
                                : surface(p) ? RGB(0, 168, 148)
                                             : RGB(39, 126, 228));
            Ellipse(dc, x - r, y - r, x + r + 1, y + r + 1);
            if (cluster)
            {
                textAt(dc, {x - r, y - r, x + r + 1, y + r + 1}, to_string(m.ids.size()), radius + 2, 700,
                       RGB(255, 255, 255), DT_CENTER);
                if (zoom < 3)
                {
                    auto name = region(p);
                    if (any_of(m.ids.begin(), m.ids.end(), [&](int i) { return region(places[i]) != name; }))
                        name = "Regions";
                    RECT label{x - 75, y + r + 1, x + 75, y + r + 22};
                    textAt(dc, label, name, 15, 600, RGB(255, 255, 255), DT_CENTER);
                }
            }
        }
        hovered = hit(hover);
        if (hovered >= 0)
        {
            auto &m = markers[hovered];
            auto &p = places[m.ids.front()];
            string tip = m.ids.size() == 1 ? string(p.name) + (surface(p) ? "  /  Surface" : p.body==Body::Moon ? "  /  Above surface" : "  /  Airborne")
                                           : region(p) + "  /  " + to_string(m.ids.size()) + " entries";
            int x = clamp(int(m.pos.x), left + width / 3, left + width - width / 3);
            int y = m.pos.y < top + 45 ? m.pos.y + 20 : m.pos.y - 45;
            RECT box{x - width / 3, y, x + width / 3, y + 25};
            SetDCBrushColor(dc, RGB(12, 27, 45));
            FillRect(dc, &box, (HBRUSH)GetStockObject(DC_BRUSH));
            textAt(dc, box, tip, clamp(width / 35, 12, 17), 600, RGB(255, 255, 255), DT_CENTER);
        }
        RestoreDC(dc, saved);
    }
    struct MapLevel
    {
        string title;
        double lat, lon, zoom;
        vector<int> entries;
        RECT bounds{};
    };
    vector<MapLevel> trail;
    int crumbAt(POINT pt) const
    {
        for (int i = 0; i + 1 < int(trail.size()); ++i)
            if (PtInRect(&trail[i].bounds, pt))
                return i;
        return -1;
    }
    void breadcrumbs(HDC dc, int w, int h)
    {
        int x = w / 12, right = w - w / 14, y = h * 8 / 100;
        int size = clamp(min(w, h * 72 / 100) / 34, 13, 22);
        int available = right - x - (int(trail.size()) - 1) * size;
        for (int i = 0; i < int(trail.size()); ++i)
        {
            auto &level = trail[i];
            bool current = i + 1 == int(trail.size());
            auto face = font(size, 600);
            auto old = SelectObject(dc, face);
            SIZE extent{};
            GetTextExtentPoint32A(dc, level.title.c_str(), int(level.title.size()), &extent);
            SelectObject(dc, old);
            DeleteObject(face);
            int width = min(int(extent.cx) + size, available / (int(trail.size()) - i));
            level.bounds = {x, y, x + width, h * 12 / 100};
            if (!current)
            {
                auto bg = CreateSolidBrush(PtInRect(&level.bounds, hover) ? RGB(0, 101, 126) : RGB(23, 58, 79));
                FillRect(dc, &level.bounds, bg);
                DeleteObject(bg);
            }
            textAt(dc, level.bounds, level.title, size, 600,
                   current ? RGB(246, 250, 252) : RGB(106, 219, 212), DT_CENTER);
            available -= width;
            x += width;
            if (!current)
                textAt(dc, {x, y, x + size, level.bounds.bottom}, ">", size, 600, RGB(165, 190, 209), DT_CENTER);
            x += size;
        }
    }
    void resetTrail()
    {
        trail = {{bodyNames[int(places[config.location].body)], lat, lon, zoom, {}}};
    }
    void descend(string title, const vector<int> &ids)
    {
        auto &parent = trail.back();
        parent.lat = lat;
        parent.lon = lon;
        parent.zoom = zoom;
        trail.push_back({title, lat, lon, zoom, ids});
    }
    void pick(HWND w, POINT pt)
    {
        int ancestor = crumbAt(pt);
        if (ancestor >= 0)
        {
            trail.resize(ancestor + 1);
            auto &target = trail.back();
            lat = target.lat;
            lon = target.lon;
            zoom = target.zoom;
            dirty = true;
            return;
        }
        if (!config.scenario.empty())
            return;
        int index = hit(pt);
        if (index >= 0)
        {
            auto &ids = markers[index].ids;
            if (ids.size() == 1)
            {
                explicitEntry = true;
                if (trail.size() > 1 && trail.back().entries.size() != 1)
                    descend(places[ids.front()].name, ids);
                sites(w, ids.front());
                frameRunways();
                refreshPreview(w);
                return;
            }
            auto &first = places[ids.front()];
            string title = region(first);
            if (trail.size() > 1 || title == trail.front().title)
            {
                title = to_string(ids.size()) + " sites";
                for (int i : ids)
                {
                    string name = places[i].name;
                    if (name.size() > 7 && name.substr(4, 3) == " - ")
                    {
                        title = name.substr(0, 4);
                        break;
                    }
                }
                if (title == trail.back().title)
                    title = to_string(ids.size()) + " sites";
            }
            if (zoom >= maxZoom)
                return;
            descend(title, ids);
            double west = 180, east = -180, north = -90, south = 90;
            for (int i : ids)
            {
                auto &p = places[i];
                west = min(west, p.lon);
                east = max(east, p.lon);
                south = min(south, p.lat);
                north = max(north, p.lat);
            }
            lat = (north + south) * rad / 2;
            lon = (east + west) * rad / 2;
            double span = max(north - south, (east - west) * cos(lat)) * rad;
            zoom = min(maxZoom, max(zoom * 1.6, 1.65 / max(span, .00001)));
            dirty = true;
            return;
        }
    }

    void globe(const planet::earth::TileCatalog *catalog = nullptr)
    {

        pixels.resize(side * side);
        auto &place = places[config.location];
        auto &map = mapData;
        int body = int(place.body);
        auto t = config.utc();
        solar::System system(Astronomy_MakeTime(t.wYear, t.wMonth, t.wDay, t.wHour, t.wMinute, 0));
        auto sun = outerWorld(place.body)?dyn::V{-.42,.82,.38}:system.axes[body].horizon(lon / rad, lat / rad).local(system.center[body].unit() * -1);
        if (loaded != body)
        {
            if (place.body == Body::Earth)
            {
                ifstream f("data/earth.rgba", ios::binary);
                f.seekg(4LL * (10800 * 5400 + 5400 * 2700));
                map.resize(2700 * 1350 * 4);
                if (!f.read(map.data(), map.size()))
                    throw runtime_error("Cannot read global preview");
            }
            else
            {
                if(outerWorld(place.body)){
                    ifstream f(string("data/orbit/")+bodyNames[body]+".orb",ios::binary);
                    unsigned h[3]{};
                    if(!f.read((char*)h,12)||!h[0]||h[0]>8192||!h[1]||h[1]>4096)
                        throw runtime_error("Invalid orbital preview");
                    mapWidth=h[0];mapHeight=h[1];
                    while(mapWidth>2048){
                        f.seekg(4LL*mapWidth*mapHeight,ios::cur);
                        mapWidth/=2;mapHeight/=2;
                    }
                    map.resize(mapWidth*mapHeight*4);
                    if(!f.read(map.data(),map.size()))throw runtime_error("Incomplete orbital preview");
                }else{
                map = readFile(place.body == Body::Moon ? "data/moon.img" : "data/mars.img");
                if (map.size() != 33177600)
                    throw runtime_error("Invalid planetary map");
                }
            }
            loaded = body;
        }
        if(place.body==Body::Earth && zoom>2)
            atlas.regional.prepare(catalog ? *catalog : planet::earth::tiles(),lon/rad,lat/rad,.45*side*zoom,side);
        for (int j = 0; j < side; j++)
            for (int i = 0; i < side; i++)
            {
                double x = (i + .5 - side * .5) / (.45 * side * zoom), y = (side * .5 - j - .5) / (.45 * side * zoom),
                       r = x * x + y * y;
                double R = 12, G = 27, B = 45;
                if (r <= 1)
                {
                    double z = sqrt(1 - r);
                    double u = (lon + atan2(x, z * cos(lat) - y * sin(lat))) / 6.28318530718;
                    double v = .5 - asin(clamp(y * cos(lat) + z * sin(lat), -1., 1.)) / 3.14159265359;
                    double light = .28 + .9 * max(0., sun.y * z + sun.x * x + sun.z * y);
                    if(outerWorld(place.body)){
                        u+=.5;u-=floor(u);
                        const BYTE *px=(const BYTE*)map.data()+4*(min(mapHeight-1,unsigned(v*mapHeight))*mapWidth+unsigned(u*mapWidth));
                        R=px[0];G=px[1];B=px[2];
                    }else if (place.body == Body::Earth)
                    {
                        u += .5;
                        u -= floor(u);
                        const BYTE *px =
                            (const BYTE *)map.data() + 4 * (min(1349, int(v * 1350)) * 2700 + int(u * 2700));
                        BYTE rgb[3];
                        if (zoom > 2)
                            if (auto detailed = atlas.sample(u, v, zoom, rgb))
                                px = detailed;
                        R = px[0];
                        G = px[1];
                        B = px[2];
                        if (zoom <= 2 && B > R * 1.2)
                        {
                            G += 28;
                            B += 55;
                        }
                    }
                    else
                    {
                        u -= floor(u);
                        int k = min(2879, int(v * 2880)) * 5760 + int(u * 5760);
                        auto height = [&](int n) {
                            short value;
                            memcpy(&value, &map[2 * n], 2);
                            return place.body == Body::Moon ? value * .5 : double(short(_byteswap_ushort(value)));
                        };
                        double h = height(k);
                        light *= clamp(1 + (height(min(k + 3, 5760 * 2880 - 1)) - h) * .00016, .45, 1.6);
                        if (place.body == Body::Moon)
                        {
                            R = 148 + h * .008;
                            G = R;
                            B = R + 6;
                        }
                        else
                        {
                            R = 200 + h * .004;
                            G = 105 + h * .004;
                            B = 66 + h * .003;
                        }
                    }
                    R *= light;
                    G *= light;
                    B *= light;
                    double rim = pow(1 - z, 3);
                    R += rim * 70;
                    G += rim * 116;
                    B += rim * 155;
                }
                auto channel = [](double val) { return unsigned(clamp(val, 0., 255.)); };
                pixels[j * side + i] = (channel(R) << 16) | (channel(G) << 8) | channel(B);
            }
    }
    void paint(const DRAWITEMSTRUCT &d)
    {
        auto dc = d.hDC;
        auto r = d.rcItem;
        int w = r.right - r.left, h = r.bottom - r.top;
        auto fill = [&](COLORREF color) {
            auto brush = CreateSolidBrush(color);
            FillRect(dc, &r, brush);
            DeleteObject(brush);
        };
        if (d.CtlID == 1022)
        {
            if (view && preview && !view->pixels.empty())
            {
                BITMAPINFO bi{};
                auto &b = bi.bmiHeader;
                b.biSize = sizeof(b);
                b.biWidth = view->width;
                b.biHeight = -view->height;
                b.biPlanes = 1;
                b.biBitCount = 32;
                StretchDIBits(dc, 0, 0, w, h, 0, 0, view->width, view->height, view->pixels.data(), &bi, DIB_RGB_COLORS,
                              SRCCOPY);
            }
            else
            {
                fill(RGB(18, 40, 62));
                textAt(dc, r, status, h / 12, 500, RGB(170, 220, 230), DT_CENTER);
            }
            return;
        }
        if (d.CtlID >= 1300 && d.CtlID < 1315)
        {
            int n = page * 15 + d.CtlID - 1300;
            if (n >= int(filtered.size()))
                return;
            auto &id = filtered[n];
            bool active = config.scenario.empty() && id == config.vehicle;
            fill(active ? RGB(0, 101, 126) : RGB(230, 239, 244));
            auto title = id.empty() ? string("Free camera") : names[id];
            textAt(dc, r, title, min(h * 37 / 100, int((w - 6) * 1.78 / title.size())), 600,
                   active ? RGB(255, 255, 255) : RGB(21, 55, 77), DT_CENTER);
            if (d.itemState & ODS_FOCUS)
                DrawFocusRect(dc, &r);
            return;
        }
        if (d.CtlID != 1000)
        {
            bool primary = d.CtlID == IDOK;
            fill(d.itemState & ODS_SELECTED ? RGB(21, 78, 104) : primary ? RGB(0, 101, 126) : RGB(20, 43, 68));
            textAt(dc, r, primary ? "Desktop   Ctrl+R" : "VR   Ctrl+V", max(12, h * 29 / 100), 600, RGB(255, 255, 255),
                   DT_CENTER);
            if (d.itemState & ODS_FOCUS)
            {
                InflateRect(&r, -4, -4);
                DrawFocusRect(dc, &r);
            }
            return;
        }
        fill(RGB(12, 27, 45));
        auto &dest = places[config.location];
        auto label = [&](string label, int y, int size, int weight, COLORREF color) {
            RECT rect{w / 12, h * y / 100, w - w / 14, h * y / 100 + size * 3 / 2};
            textAt(dc, rect, label, size, weight, color);
        };
        COLORREF white = RGB(246, 250, 252), accent = RGB(106, 219, 212), muted = RGB(165, 190, 209);
        label("SIM2027", 3, min(w, h * 72 / 100) / 16, 700, white);
        breadcrumbs(dc, w, h);
        int width = min(w, h * 64 / 100), top = h * 13 / 100, left = (w - width) / 2;
        if (!pixels.empty())
        {
            BITMAPINFO bi{};
            auto &b = bi.bmiHeader;
            b.biSize = sizeof(b);
            b.biWidth = side;
            b.biHeight = -side;
            b.biPlanes = 1;
            b.biBitCount = 32;
            b.biCompression = BI_RGB;
            SetStretchBltMode(dc, HALFTONE);
            SetBrushOrgEx(dc, 0, 0, nullptr);
            StretchDIBits(dc, left, top, width, width, 0, 0, side, side, pixels.data(), &bi, DIB_RGB_COLORS, SRCCOPY);
            drawMap(dc, left, top, width);
        }
        w = min(w, h * 72 / 100);
        label(outerWorld(dest.body)?string(bodyNames[int(dest.body)]):string(bodyNames[int(dest.body)]) + "    /    " + region(dest), 78, w / 29, 600, accent);
        label(dest.name, 82, w / 23, 600, white);
        char coord[100];
        sprintf_s(coord, "%.4f %s     %.4f %s", abs(dest.lat), dest.lat < 0 ? "S" : "N", abs(dest.lon),
                  dest.lon < 0 ? "W" : "E");
        char heights[160];
        double scale = displayUnits::length();
        auto unit = displayUnits::unit();
        sprintf_s(heights, "Ground %.0f %s   /   Entry %.1f %s   /   %.1f %s AGL", ground * scale, unit,
                  (ground + dest.clearance) * scale, unit, dest.clearance * scale, unit);
        label(orbitEntry(dest)?"Orbital view  /  Free camera only":heights, 91, w / 33, 600, white);
        label("Click pins to explore   /   Drag to pan   /   Wheel to zoom", 95, w / 39, 400, accent);
        label(coord, 87, w / 30, 400, muted);
    }

    unique_ptr<fleet::VehicleViewport> view;
    unique_ptr<fleet::Session> preview;
    vector<string> categories{"All vehicles"}, filtered, regions;
    map<string, string> groups;
    string status = "Free camera";
    int page = 0, offset = 0;
    bool ready = false, dirty = false;
    SYSTEMTIME today{};
    static int day(SYSTEMTIME t)
    {
        t.wHour = t.wMinute = t.wSecond = t.wMilliseconds = 0;
        FILETIME f{};
        if (!SystemTimeToFileTime(&t, &f))
            throw runtime_error("Invalid calendar date");
        return int(((uint64_t(f.dwHighDateTime) << 32) | f.dwLowDateTime) / 864000000000ULL);
    }
    void setDay(HWND w, int n)
    {
        uint64_t ticks = uint64_t(max(0, day(today) + n)) * 864000000000ULL;
        FILETIME f{DWORD(ticks), DWORD(ticks >> 32)};
        SYSTEMTIME t{};
        if (FileTimeToSystemTime(&f, &t) && t.wYear <= 9999)
            DateTime_SetSystemtime(GetDlgItem(w, 1004), GDT_VALID, &t);
    }
    void clockFields(HWND w)
    {
        SYSTEMTIME t{};
        DateTime_GetSystemtime(GetDlgItem(w, 1004), &config.start);
        DateTime_GetSystemtime(GetDlgItem(w, 1005), &t);
        config.start.wHour = t.wHour;
        config.start.wMinute = t.wMinute;
        config.start.wSecond = config.editor.active ? t.wSecond : 0;
        config.start.wMilliseconds = 0;
        offset = day(config.start) - day(today);
        SendDlgItemMessage(w, 1017, TBM_SETPOS, TRUE, offset);
        SendDlgItemMessage(w, 1018, TBM_SETPOS, TRUE, t.wHour * 60 + t.wMinute);
        string label = offset == 0 ? "Today"
                                   : to_string(abs(offset)) + (abs(offset) == 1 ? " day" : " days") +
                                         (offset < 0 ? " before today" : " after today");
        SetDlgItemTextA(w, 1024, label.c_str());
        dirty = true;
    }
    void center()
    {
        auto &p = places[config.location];
        lat = p.lat * rad;
        lon = p.lon * rad;
        dirty = true;
    }
    // A pin can separate from its neighbours at regional scale. On an
    // explicit runway selection, fit the airport unless already closer.
    void frameRunways()
    {
        auto &p=places[config.location];
        if(p.body!=Body::Earth || !surface(p))return;
        for(auto &airport:airfield::definitions()){
            bool onStrip=false;
            double west=0,east=0,south=0,north=0;
            for(auto &strip:airport.strips){
                auto [x,s]=strip.local(p.lon,p.lat);
                if(strip.edge(x,s)<=.001)onStrip=true;
                for(double end:{0.,strip.length()}){
                    auto [u,v]=strip.point(0,end);
                    double dx=remainder(u-p.lon,360.);
                    west=min(west,dx); east=max(east,dx);
                    south=min(south,v-p.lat); north=max(north,v-p.lat);
                }
            }
            if(!onStrip)continue;
            double span=max(north-south,(east-west)*cos(p.lat*rad))*rad;
            double fit=min(maxZoom,1.65/max(span,.00001));
            if(zoom<fit){
                zoom=fit;
                lon=wrap(p.lon+.5*(west+east))*rad;
                lat=(p.lat+.5*(south+north))*rad;
                dirty=true;
            }
            return;
        }
    }
    string region(const Destination &p)
    {
        if (isMaxwellPeak(p)) return "Maxwell peaks";
        if (p.body != Body::Earth)
            return bodyNames[int(p.body)];
        if (p.lon < -150)
            return p.lon < -160.4 ? "Northwest Hawaii" : "Hawaiian Islands";
        if (p.lon < -115)
            return "Pacific Ocean";
        if (p.lon < 0)
            return "Utah";
        return p.lon < 90 ? "Switzerland" : "Japan";
    }
    void sites(HWND w, int dest = -1, int group = -1, int kind = -1)
    {
        bool wasReady = ready;
        ready = false;
        int body = dest >= 0 ? int(places[dest].body) : sel(w, 1002);
        choose(w, 1002, body);
        clear(w, 1016);
        clear(w, 1003);
        regions.clear();
        for (auto &p : places)
            if (int(p.body) == body)
            {
                string name = region(p);
                if (find(regions.begin(), regions.end(), name) == regions.end())
                {
                    append(w, 1016, name);
                    regions.push_back(name);
                }
            }
        if (dest >= 0)
            group = int(find(regions.begin(), regions.end(), region(places[dest])) - regions.begin());
        group = max(0, group);
        choose(w, 1016, group);
        clear(w, 1027);
        bool has[2]{};
        for (auto &p : places)
            if (int(p.body) == body && region(p) == regions.at(group))
                has[int(surface(p))] = true;
        if (dest >= 0)
            kind = int(surface(places[dest]));
        if (kind < 0 || !has[kind])
            kind = body>=3&&has[1]?1:has[0]?0:1;
        for (int j : {0, 1})
            if (has[j])
            {
                int k = int(SendDlgItemMessageA(w, 1027, CB_ADDSTRING, 0, (LPARAM)(j ? "Surface" : body>=3?"Orbital view":body==int(Body::Moon) ? "Above surface" : "Airborne")));
                SendDlgItemMessage(w, 1027, CB_SETITEMDATA, k, j);
                if (j == kind)
                    choose(w, 1027, k);
            }
        int selected = 0;
        for (int i = 0; i < int(size(places)); i++)
        {
            auto &p = places[i];
            if (int(p.body) != body || region(p) != regions.at(group) || int(surface(p)) != kind)
                continue;
            int k = int(SendDlgItemMessageA(w, 1003, CB_ADDSTRING, 0, (LPARAM)p.name));
            SendDlgItemMessage(w, 1003, CB_SETITEMDATA, k, i);
            if (i == dest)
                selected = k;
        }
        choose(w, 1003, selected);
        config.selectLocation(int(SendDlgItemMessage(w, 1003, CB_GETITEMDATA, selected, 0)));
        elevation();
        today = config.start;
        choose(w, 1006, config.zone);
        setDay(w, offset);
        center();
        while (trail.size() > 1)
        {
            auto &ids = trail.back().entries;
            if (find(ids.begin(), ids.end(), config.location) != ids.end())
                break;
            trail.pop_back();
        }
        if (trail.size() <= 1)
            resetTrail();
        clockFields(w);
        ready = wasReady;
    }
    void tiles(HWND w)
    {
        filtered.clear();
        int category = sel(w, 1021);
        if (!category)
            filtered.push_back("");
        for (auto &id : config.vehicles)
            if (!defaultAliases.contains(id) && (!category || groups[id] == categories.at(category)))
                filtered.push_back(id);
        for (int i = 0; i < 15; i++)
        {
            HWND item = GetDlgItem(w, 1300 + i);
            int n = page * 15 + i;
            bool visible = n < int(filtered.size());
            ShowWindow(item, visible ? SW_SHOWNA : SW_HIDE);
            if (visible)
            {
                SetWindowTextA(item, filtered[n].empty() ? "Free camera" : names[filtered[n]].c_str());
                EnableWindow(item, config.scenario.empty());
                InvalidateRect(item, nullptr, FALSE);
            }
        }
        EnableWindow(GetDlgItem(w, 1025), page > 0 && config.scenario.empty());
        EnableWindow(GetDlgItem(w, 1026), (page + 1) * 15 < int(filtered.size()) && config.scenario.empty());
    }
    void refreshPreview(HWND w)
    {
        KillTimer(w,3);
        preview.reset();
        status = config.scenario.empty() ? "Free camera" : "Scenario controls vehicles";
        if (config.scenario.empty() && !config.vehicle.empty())
        {
            status = "Loading " + config.vehicle + "...";
            SetTimer(w, 3, 100, nullptr);
        }
        InvalidateRect(GetDlgItem(w, 1022), nullptr, FALSE);
    }
    void frame(HWND w)
    {
        if (!IsWindowEnabled(w) || IsIconic(w))
            return;
        try
        {
            if (!preview)
                return;
            if (!view)
                view = make_unique<fleet::VehicleViewport>();
            auto &v = *view;
            v.yaw += .014;
            RECT area;
            GetClientRect(GetDlgItem(w, 1022), &area);
            if (area.bottom <= 0 || area.right <= 0)
                return;
            v.distance = preview->model.spec.bodyRadius * 2.25;
            v.basis();
            v.center = (v.up * panY - v.right * panX) * (v.distance / (1.17 * modelZoom));
            v.lens = modelZoom;
            v.radius = preview->model.spec.bodyRadius;
            v.renderFrame([&] { preview->append(v.gpu, v.eye, false, 1e8); }, area.right, area.bottom);
        }
        catch (const exception &e)
        {
            OutputDebugStringA(e.what());
            preview.reset();
            status = "Preview unavailable";
        }
        InvalidateRect(GetDlgItem(w, 1022), nullptr, FALSE);
    }
    void vehicle(HWND w, string id, string profile = "", string paint = "")
    {
        if (config.vehicle != id)
        {
            modelZoom = 1;
            panX = panY = 0;
        }
        config.vehicle = id;
        profiles(w, id);
        clear(w, 1023);
        append(w, 1023, "Default");
        for(auto &name:info.liveries){
            auto &desc=info.descriptions.at(name);
            append(w,1023,desc.empty() || desc==name ? name : name+" - "+desc);
        }
        int selected=indexOf(info.liveries,paint);
        config.livery=selected<0 ? "" : paint;
        choose(w,1023,selected+1);
        EnableWindow(GetDlgItem(w,1023),config.scenario.empty() && !info.liveries.empty());
        auto it = find(info.names.begin(), info.names.end(), profile);
        if (it != info.names.end())
            choose(w, 1015, int(it - info.names.begin()) + 1);
        applyProfile(w);
        tiles(w);
    }
    void applyProfile(HWND w)
    {
        int i = sel(w, 1015);
        config.startupProfile = i > 0 ? info.names.at(i - 1) : "";
        if (!explicitEntry && !config.vehicle.empty() && places[config.location].body == Body::Earth)
            sites(w, placeIndex(info.onGround(config.startupProfile) ? "runway" : "slc"));
        refreshPreview(w);
    }
    int freeSite = -1;
    void scenario(HWND w)
    {
        scenarioCloud=scenarioAir=scenarioGround=scenarioWater=false;
        int i = sel(w, 1019);
        if (i > 0)
        {
            if (config.scenario.empty())
                freeSite = config.location;
            auto name = config.scenarios.at(i - 1);
            auto root = pilot::Element::read(pilot::resolve("scenarios", name));
            sites(w, placeIndex(root.attr("entry")));
            config.scenario = name;
            for(auto &e:root.children){
                scenarioCloud|=e.tag=="cloudLayer";
                scenarioAir|=e.tag=="airRegion";
                scenarioGround|=e.tag=="surfaceWeather";
                scenarioWater|=e.tag=="Water";
            }
            SetDlgItemTextA(w, 1020, root.attr("description", "Scenario defines the entry and vehicles.").c_str());
        }
        else
        {
            config.scenario.clear();
            if (freeSite >= 0)
                sites(w, freeSite);
            SetDlgItemTextA(w, 1020, "Choose a vehicle or explore with the free camera.");
        }
        for (int id : {1002, 1016, 1027, 1003, 1021})
            EnableWindow(GetDlgItem(w, id), !i);
        EnableWindow(GetDlgItem(w, 1015), !i && !info.names.empty());
        EnableWindow(GetDlgItem(w, 1023), !i && !info.liveries.empty());
        tiles(w);
        refreshPreview(w);
        settingsSummary(w);
    }
    void display(HWND w)
    {
        for (int id : {1010, 1011})
            EnableWindow(GetDlgItem(w, id), !sel(w, 1009));
    }
    template <class T> static int indexOf(const T &v, const string &s)
    {
        auto i = find(v.begin(), v.end(), s);
        return i == v.end() ? -1 : int(i - v.begin());
    }

    vector<pair<HWND, RECT>> layout;
    RECT original{};
    POINT minimum{};
    HFONT bodyFont = nullptr;
    void resize(HWND w)
    {
        RECT box;
        GetClientRect(w, &box);
        if (layout.empty() || box.bottom < 1 || box.right < 1)
            return;
        double sx = double(box.right) / original.right, sy = double(box.bottom) / original.bottom;
        auto next = font(clamp(int(14 * min(sx, sy)), 11, 23), 400);
        auto title = font(min(box.bottom / 23, box.right / 36), 600);
        auto batch = BeginDeferWindowPos(int(layout.size()));
        for (auto &[child, r] : layout)
        {
            SendMessage(child, WM_SETFONT, (WPARAM)(GetDlgCtrlID(child) == 1001 ? title : next), FALSE);
            batch = DeferWindowPos(batch, child, nullptr, int(r.left * sx), int(r.top * sy),
                                   int(r.right * sx) - int(r.left * sx), int(r.bottom * sy) - int(r.top * sy),
                                   SWP_NOZORDER | SWP_NOACTIVATE);
        }
        EndDeferWindowPos(batch);
        if (bodyFont)
            DeleteObject(bodyFont);
        if (heading)
            DeleteObject(heading);
        bodyFont = next;
        heading = title;
        RECT map;
        GetClientRect(GetDlgItem(w, 1000), &map);
        int resolution = clamp(int(min(map.right, map.bottom * 64 / 100)), 512, 1152);
        if (side != resolution)
        {
            side = resolution;
            pixels.clear();
            dirty = true;
        }
        RedrawWindow(w, nullptr, nullptr, RDW_INVALIDATE | RDW_ALLCHILDREN | RDW_ERASE);
    }
    void init(HWND w)
    {
        append(w, 1029, "Metric");
        append(w, 1029, "Imperial");
        choose(w, 1029, displayUnits::imperial);
        GetClientRect(w, &original);
        for (HWND child = GetWindow(w, GW_CHILD); child; child = GetWindow(child, GW_HWNDNEXT))
        {
            RECT r;
            GetWindowRect(child, &r);
            MapWindowPoints(nullptr, w, (POINT *)&r, 2);
            wchar_t cls[64];
            GetClassNameW(child, cls, 64);
            if (!_wcsicmp(cls, L"ComboBox"))
            {
                RECT drop{};
                if (SendMessage(child, CB_GETDROPPEDCONTROLRECT, 0, (LPARAM)&drop) && drop.bottom > drop.top)
                    r.bottom = r.top + drop.bottom - drop.top;
            }
            layout.emplace_back(child, r);
        }
        MONITORINFO monitor{sizeof(monitor)};
        GetMonitorInfo(MonitorFromWindow(w, MONITOR_DEFAULTTONEAREST), &monitor);
        auto area = monitor.rcWork;
        int aw = area.right - area.left, ah = area.bottom - area.top;
        minimum = {min(1120, aw), min(690, ah)};
        {
            int width = min(int(original.right * 1.37), int(aw * .96)),
                height = min(int(original.bottom * 1.37) + 40, int(ah * .94));
            SetWindowPos(w, nullptr, (area.left + area.right - width) / 2, (area.top + area.bottom - height) / 2, width,
                         height, SWP_NOZORDER);
        }
        resize(w);
        SetWindowTextA(w, ("Sim2027  |  " + config.actor).c_str());
        for (auto body : bodyNames)
            append(w, 1002, body);
        for (auto &z : config.zones)
            append(w, 1006, z.name);
        DateTime_SetFormat(GetDlgItem(w, 1004), "ddd, MMM d, yyyy");
        DateTime_SetFormat(GetDlgItem(w, 1005), config.editor.active ? "HH':'mm':'ss" : "HH':'mm");
        SendDlgItemMessage(w, 1017, TBM_SETRANGE, TRUE, MAKELONG(-365, 365));
        SendDlgItemMessage(w, 1018, TBM_SETRANGE, TRUE, MAKELONG(0, 1439));
        append(w, 1019, "Free exploration");
        for (auto &name : config.scenarios)
            append(w, 1019, filesystem::path(name).stem().string());
        for (auto &id : config.vehicles)
        {
            auto path = filesystem::path(id);
            if (path.has_parent_path())
            {
                auto folder = path.parent_path();
                auto variants = fleet::definitions(filesystem::path("vehicles") / folder);
                if (!variants.empty() && variants.front().filename() == path.filename() &&
                    indexOf(config.vehicles, folder.generic_string()) >= 0)
                    defaultAliases[id] = folder.generic_string();
            }
            auto metadata = fleet::startInfo(id);
            names[id] = metadata.displayName.empty() ? id : metadata.displayName;
            string cat = metadata.category;
            if (cat.empty())
            {
                auto kind = pilot::Element::read(filesystem::path("vehicles") / id / "vehicle.xml").attr("kind");
                cat = kind == "wing"    ? "Modern Aircraft"
                      : kind == "car"   ? "Cars and Trucks"
                      : kind == "space" ? "Spacecraft"
                      : kind == "rotor" ? "Helicopters"
                                        : "Other";
            }
            if (id == "Trainer" || id == "Explorer" || id == "Fanjet" || id == "Helicopter" ||
                id == "Jet" || id == "Pontoon" || id == "Roadster")
                cat = "Demo Vehicles";
            groups[id] = cat;
            if (indexOf(categories, cat) < 0)
                categories.push_back(cat);
        }
        for (auto &cat : categories)
            append(w, 1021, cat);

        append(w, 1009, "Windowed");
        append(w, 1009, "Fullscreen");
        string entry, id, profile, scene, cat, livery, zone;
        int minutes = 720, width = 1440, height = 900, days = 0, site = 0;
        bool full = false, pinned = false;
        ifstream in(input::profile().parent_path() / "launcher.txt");
        if (in >> quoted(entry) >> days >> minutes >> full >> width >> height >> quoted(id) >> quoted(profile) >>
                quoted(scene) >> quoted(cat) >> quoted(livery) >> pinned >> quoted(zone) &&
            abs(double(days)) < 3100000 && minutes >= 0 && minutes < 1440)
        {
            for (int i = 0; i < int(size(places)); i++)
                if (entry == places[i].id)
                    site = i;
            offset = days;
            explicitEntry = pinned;
            if (width >= 640 && width <= 8192)
                config.width = width;
            if (height >= 360 && height <= 8192)
                config.height = height;
        }
        else
        {
            minutes = 720;
            full = false;
            id = scene = cat = zone = "";
        }
        if(config.editor.active){
            // sites() normally resets the date and the saved vehicle can
            // choose a different entry. Pin the editor selection first.
            site=config.location;
            explicitEntry=true;
            scene.clear();
            ifstream saved(editorSelection);
            if(orbitEntry(places[site]) ||
               !(saved>>quoted(id)>>quoted(cat)>>quoted(profile)>>quoted(livery)) ||
               (!id.empty() && indexOf(config.vehicles,id)<0)){
                id.clear();profile.clear();cat.clear();livery.clear();
            }else if(!id.empty() && cat!=categories.front() && groups.at(id)!=cat){
                cat=groups.at(id);
            }
            zone=config.zones.at(config.zone).name;
            SYSTEMTIME date=config.start;
            config.today();
            offset=day(date)-day(config.start);
            config.start=date;
            minutes=date.wHour*60+date.wMinute;
            SetWindowTextA(w,"Sim2027 - World Editor start");
        }
        choose(w, 1009, full);
        display(w);
        SetDlgItemInt(w, 1010, config.width, FALSE);
        SetDlgItemInt(w, 1011, config.height, FALSE);
        for (int field : {1010, 1011})
            SendDlgItemMessage(w, field, EM_LIMITTEXT, 4, 0);
        SYSTEMTIME t = config.start;
        t.wHour = minutes / 60;
        t.wMinute = minutes % 60;
        DateTime_SetSystemtime(GetDlgItem(w, 1005), GDT_VALID, &t);
        sites(w, site);
        choose(w, 1021, max(0, indexOf(categories, cat)));
        vehicle(w, indexOf(config.vehicles, id) < 0 ? "" : defaultAliases.contains(id) ? defaultAliases.at(id) : id, profile, livery);
        page = max(0, indexOf(filtered, config.vehicle)) / 15;
        choose(w, 1019, indexOf(config.scenarios, scene) + 1);
        scenario(w);
        for (int i = 0; i < int(config.zones.size()); i++)
            if (config.zones[i].name == zone)
            {
                config.zone = i;
                choose(w, 1006, i);
            }
        SetWindowSubclass(GetDlgItem(w, 1022), pan, 2, (DWORD_PTR)this);
        SetWindowSubclass(GetDlgItem(w, 1000), pan, 1, (DWORD_PTR)this);
        ready = true;
        SetTimer(w, 1, 32, nullptr);
        SetTimer(w, 2, 50, nullptr);
    }
    void launch(HWND w, bool vr)
    {
        clockFields(w);
        if(orbitEntry(places[config.location])&&!config.vehicle.empty())
            throw runtime_error("Choose free camera for an orbital view, or select a surface entry for the vehicle.");
        config.fullscreen = sel(w, 1009) == 1;
        config.vr = vr;
        // The interactive launcher learns the display mode only at launch.
        if(vr && !config.editor.active && !filesystem::exists(input::profile().parent_path()/"scenery.txt") &&
           filesystem::exists("initial-graphics.txt"))applyGraphics(config,recommended(true));
        config.width = GetDlgItemInt(w, 1010, nullptr, FALSE);
        config.height = GetDlgItemInt(w, 1011, nullptr, FALSE);
        config.validate();
        // An editor launch should leave the normal startup selection intact.
        if(config.editor.active){
            if(!config.scenario.empty()){
                config.vehicle.clear();config.livery.clear();config.startupProfile.clear();
                config.editor={};
            }else if(!orbitEntry(places[config.location])){
                // Keep editor launches independent of the normal launcher's
                // entry, clock, scenario and vehicle. Cancel never gets here.
                filesystem::create_directories(editorSelection.parent_path());
                ofstream saved(editorSelection);
                saved<<quoted(config.vehicle)<<' '<<quoted(categories.at(sel(w,1021)))<<' '
                     <<quoted(config.startupProfile)<<' '<<quoted(config.livery);
                saved.close();
                if(!saved)throw runtime_error("Cannot save World Editor vehicle selection");
            }
            EndDialog(w,1);
            return;
        }
        auto dir = input::profile().parent_path();
        filesystem::create_directories(dir);
        ofstream out(dir / "launcher.txt");
        out << quoted(places[config.scenario.empty() ? config.location : freeSite].id) << ' ' << offset << ' '
            << config.start.wHour * 60 + config.start.wMinute << ' ' << config.fullscreen << ' ' << config.width << ' '
            << config.height << ' ' << quoted(config.vehicle) << ' ' << quoted(config.startupProfile) << ' '
            << quoted(config.scenario) << ' ' << quoted(categories.at(sel(w, 1021))) << ' ' << quoted(config.livery) << ' ' << explicitEntry
            << ' ' << quoted(config.zones.at(config.zone).name);
        out.close();
        if (!out)
            throw runtime_error("Cannot save launcher preferences");
        if (!config.scenario.empty())
        {
            config.vehicle.clear();
            config.livery.clear();
            config.startupProfile.clear();
        }
        EndDialog(w, 1);
    }
    static LRESULT CALLBACK pan(HWND h, UINT m, WPARAM wp, LPARAM lp, UINT_PTR, DWORD_PTR data)
    {
        auto &p = *(Panel *)data;
        POINT pt{short(LOWORD(lp)), short(HIWORD(lp))};
        bool model = GetDlgCtrlID(h) == 1022;
        if (!model && (m == WM_MOUSEMOVE || m == WM_MOUSELEAVE) && GetCapture() != h)
        {
            int before = p.crumbAt(p.hover);
            p.hover = m == WM_MOUSELEAVE ? POINT{-100, -100} : pt;
            int i = p.hit(p.hover);
            int crumb = p.crumbAt(p.hover);
            if (i != p.hovered || crumb != before)
                InvalidateRect(h, nullptr, FALSE);
            if (i >= 0 || crumb >= 0)
            {
                TRACKMOUSEEVENT track{sizeof(track), TME_LEAVE, h, 0};
                TrackMouseEvent(&track);
                if (crumb >= 0 || p.config.scenario.empty())
                    SetCursor(LoadCursor(nullptr, IDC_HAND));
            }
        }
        if (m == WM_LBUTTONDOWN)
        {
            SetCapture(h);
            p.down = p.last = pt;
            return 0;
        }
        if (m == WM_LBUTTONUP && GetCapture() == h)
        {
            ReleaseCapture();
            if (!model && abs(pt.x - p.down.x) < 4 && abs(pt.y - p.down.y) < 4)
                PostMessage(GetParent(h), WM_APP + 45, 0, lp);
            return 0;
        }
        if (m == WM_LBUTTONDBLCLK)
        {
            if (model)
            {
                p.modelZoom = 1;
                p.panX = p.panY = 0;
            }
            else
            {
                if (p.crumbAt(pt) >= 0) return 0;
                p.zoom = 1;
                p.center();
                p.resetTrail();
            }
            return 0;
        }
        if (m == WM_MOUSEMOVE && GetCapture() == h)
        {
            RECT r;
            GetClientRect(h, &r);
            if (model)
            {
                p.panX += (pt.x - p.last.x) / double(max(1L, r.bottom));
                p.panY += (pt.y - p.last.y) / double(max(1L, r.bottom));
                p.last = pt;
                return 0;
            }
            if (abs(pt.x - p.down.x) < 4 && abs(pt.y - p.down.y) < 4 && p.last.x == p.down.x && p.last.y == p.down.y)
                return 0;
            double scale = .45 * min(r.right, r.bottom * 64 / 100) * p.zoom;
            p.lon = wrap((p.lon - (pt.x - p.last.x) / (scale * max(.1, cos(p.lat)))) / rad) * rad;
            p.lat = clamp(p.lat + (pt.y - p.last.y) / scale, -90 * rad, 90 * rad);
            p.last = pt;
            p.dirty = true;
            return 0;
        }
        if (m == WM_MOUSEWHEEL)
        {
            double steps = GET_WHEEL_DELTA_WPARAM(wp) / 120.;
            if (model)
            {
                p.modelZoom = clamp(p.modelZoom * pow(1.18, steps), .35, 8.);
                return 0;
            }
            p.zoom = clamp(p.zoom * pow(1.5, steps), .75, maxZoom);
            p.dirty = true;
            return 0;
        }
        return DefSubclassProc(h, m, wp, lp);
    }
    static INT_PTR CALLBACK proc(HWND w, UINT message, WPARAM wp, LPARAM lp)
    try
    {
        auto self = (Panel *)GetWindowLongPtr(w, DWLP_USER);
        if (message == WM_INITDIALOG)
        {
            self = (Panel *)lp;
            SetWindowLongPtr(w, DWLP_USER, lp);
            self->init(w);
            for(int id:{1032,1033})ShowWindow(GetDlgItem(w,id),self->canResume?SW_SHOW:SW_HIDE);
            return TRUE;
        }
        if (!self)
            return FALSE;

        if (message == WM_GETMINMAXINFO && self->minimum.x)
        {
            ((MINMAXINFO *)lp)->ptMinTrackSize = self->minimum;
            return TRUE;
        }
        if (message == WM_SIZE && wp != SIZE_MINIMIZED && self->ready)
        {
            self->resize(w);
            return TRUE;
        }
        if (message == WM_APP + 45)
        {
            self->pick(w, {short(LOWORD(lp)), short(HIWORD(lp))});
            return TRUE;
        }
        if (message == WM_TIMER)
        {
            if (wp == 1 && self->dirty)
            {
                self->dirty = false;
                try
                {
                    self->globe();
                }
                catch (const exception &e)
                {
                    self->pixels.clear();
                    SetDlgItemTextA(w, 1024, e.what());
                }
                InvalidateRect(GetDlgItem(w, 1000), nullptr, FALSE);
            }
            if (wp == 3)
            {
                KillTimer(w, 3);
                auto &c = self->config;
                if (c.scenario.empty() && !c.vehicle.empty())
                {
                    try
                    {
                        self->preview = make_unique<fleet::Session>(
                            fleet::load(filesystem::path("vehicles") / c.vehicle,c.livery),
                            places[c.location].clearance < 5 || places[c.location].body != Body::Earth ||
                                self->groups[c.vehicle] == "Cars and Trucks" || c.vehicle == "Roadster",
                            c.startupProfile);
                        self->frame(w);
                    }
                    catch (const exception &e)
                    {
                        OutputDebugStringA(e.what());
                        self->status = "Preview unavailable";
                        InvalidateRect(GetDlgItem(w, 1022), nullptr, FALSE);
                    }
                }
            }
            if (wp == 2)
                self->frame(w);
            return TRUE;
        }
        if (message == WM_NOTIFY && self->ready)
        {
            auto &n = *(NMHDR *)lp;
            if ((n.idFrom == 1004 || n.idFrom == 1005) && n.code == DTN_DATETIMECHANGE)
                self->clockFields(w);
        }
        if (message == WM_HSCROLL && lp)
        {
            int value = int(SendMessage((HWND)lp, TBM_GETPOS, 0, 0));
            if (GetDlgCtrlID((HWND)lp) == 1017)
                self->setDay(w, value);
            else
            {
                auto t = self->config.start;
                t.wHour = value / 60;
                t.wMinute = value % 60;
                DateTime_SetSystemtime(GetDlgItem(w, 1005), GDT_VALID, &t);
            }
            self->clockFields(w);
            return TRUE;
        }
        if (message == WM_MOUSEWHEEL)
        {
            POINT pt{short(LOWORD(lp)), short(HIWORD(lp))};
            HWND h = WindowFromPoint(pt);
            if (h == GetDlgItem(w, 1000) || h == GetDlgItem(w, 1022))
            {
                SendMessage(h, message, wp, lp);
                return TRUE;
            }
        }
        if (message == WM_DRAWITEM)
        {
            self->paint(*(DRAWITEMSTRUCT *)lp);
            return TRUE;
        }
        if (message == WM_CTLCOLORDLG || message == WM_CTLCOLORSTATIC)
        {
            SetBkColor((HDC)wp, RGB(255, 255, 255));
            SetTextColor((HDC)wp, RGB(25, 49, 69));
            return (INT_PTR)GetStockObject(WHITE_BRUSH);
        }
        if (message != WM_COMMAND)
            return FALSE;
        int id = LOWORD(wp);
        if (id == IDCANCEL)
        {
            EndDialog(w, 0);
            return TRUE;
        }
        if(id==1030){
            openFlightLab(w,self->config.vehicle);
            return TRUE;
        }
        if ((id==1032 || id==1033) && self->canResume)
        {
            auto &c=self->config;
            c.vr=id==1033;
            c.fullscreen=sel(w,1009)==1;
            c.width=GetDlgItemInt(w,1010,nullptr,FALSE);
            c.height=GetDlgItemInt(w,1011,nullptr,FALSE);
            EndDialog(w,2);
            return TRUE;
        }
        if (id == IDOK || id == 1013)
        {
            self->launch(w, id == 1013);
            return TRUE;
        }
        if (id == 1029 && HIWORD(wp) == CBN_SELCHANGE)
        {
            displayUnits::select(w, sel(w, id) == 1);
            self->settingsSummary(w);
            InvalidateRect(GetDlgItem(w, 1000), nullptr, FALSE);
            return TRUE;
        }
        if(id==1028){
            WeatherDraft draft{self->config,self->ground};
            auto status=DialogBoxParamA(GetModuleHandle(nullptr),MAKEINTRESOURCEA(104),w,weatherDialog,(LPARAM)&draft);
            if(status==1){self->config=move(draft.config);self->settingsSummary(w);}
            if(status==-1)
                throw runtime_error("Cannot open weather settings");
            return TRUE;
        }
        if (id == 1014)
        {
            auto result =
                DialogBoxParamA(GetModuleHandle(nullptr), MAKEINTRESOURCEA(103), w, scenery, (LPARAM)&self->config);
            if (result == -1)
                throw runtime_error("Cannot open scenery settings");
            if (result == 1 && !self->config.editor.active)
                self->config.saveDensity();
            self->settingsSummary(w);
            return TRUE;
        }
        if (id == 1008)
        {
            Mapper mapper;
            if (DialogBoxParamA(GetModuleHandle(nullptr), MAKEINTRESOURCEA(102), w, Mapper::proc, (LPARAM)&mapper) ==
                -1)
                throw runtime_error("Unable to open input mappings.");
            return TRUE;
        }

        if (id >= 1300 && id < 1315 && HIWORD(wp) == BN_CLICKED)
        {
            self->vehicle(w, self->filtered.at(self->page * 15 + id - 1300));
            return TRUE;
        }
        if (id == 1025 || id == 1026)
        {
            self->page += id == 1025 ? -1 : 1;
            self->tiles(w);
            return TRUE;
        }
        if (HIWORD(wp) == CBN_SELCHANGE)
        {
            if (id == 1002 || id == 1016 || id == 1027 || id == 1003)
            {
                self->explicitEntry = true;
                int dest = id == 1003 ? int(SendDlgItemMessage(w, 1003, CB_GETITEMDATA, sel(w, 1003), 0)) : -1;
                self->sites(w, dest, id == 1016 || id == 1027 ? sel(w, 1016) : -1,
                            id == 1027 ? int(SendDlgItemMessage(w, 1027, CB_GETITEMDATA, sel(w, 1027), 0)) : -1);
                if(id==1003)self->frameRunways();
                self->refreshPreview(w);
            }
            if (id == 1006)
            {
                self->config.zone = sel(w, id);
                self->dirty = true;
            }
            if (id == 1019)
                self->scenario(w);
            if (id == 1023){
                int i=sel(w,1023);
                self->config.livery=i>0 ? self->info.liveries.at(i-1) : "";
                self->refreshPreview(w);
            }
            if (id == 1015)
                self->applyProfile(w);
            if (id == 1021)
            {
                self->page = 0;
                self->tiles(w);
                // Changing a filter must never request a new model preview.
                if (!self->config.vehicle.empty() && indexOf(self->filtered, self->config.vehicle) < 0)
                    self->vehicle(w, "");
            }
            if (id == 1009)
                self->display(w);
            return TRUE;
        }
        return FALSE;
    }
    catch (const exception &e)
    {
        MessageBoxA(w, e.what(), "Sim2027", MB_ICONERROR);
        if (message == WM_INITDIALOG)
            EndDialog(w, 0);
        return TRUE;
    }
};

inline LRESULT CALLBACK shortcuts(int code, WPARAM wp, LPARAM lp)
{
    if (code == MSGF_DIALOGBOX)
    {
        auto &m = *(MSG *)lp;
        HWND w = GetAncestor(m.hwnd, GA_ROOT);
        if (m.message == WM_MOUSEWHEEL && GetDlgItem(w, 1013) &&
            (WindowFromPoint(m.pt) == GetDlgItem(w, 1000) || WindowFromPoint(m.pt) == GetDlgItem(w, 1022)))
        {
            SendMessage(WindowFromPoint(m.pt), WM_MOUSEWHEEL, m.wParam, m.lParam);
            return 1;
        }
        if (m.message == WM_KEYDOWN && GetDlgItem(w, 1013) && (GetKeyState(VK_CONTROL) & 0x8000) &&
            (m.wParam == 'R' || m.wParam == 'V'))
        {
            if (!(m.lParam & (1LL << 30)))
                PostMessage(w, WM_COMMAND, m.wParam == 'R' ? IDOK : 1013, 0);
            return 1;
        }
    }
    return CallNextHookEx(nullptr, code, wp, lp);
}
inline bool show(Launch &c,bool canResume,bool &resuming)
{
    INITCOMMONCONTROLSEX common{sizeof(common), ICC_TAB_CLASSES | ICC_DATE_CLASSES | ICC_STANDARD_CLASSES | ICC_BAR_CLASSES};
    InitCommonControlsEx(&common);
    Panel panel{c};
    panel.canResume=canResume;
    auto hook = SetWindowsHookEx(WH_MSGFILTER, shortcuts, nullptr, GetCurrentThreadId());
    auto result =
        DialogBoxParamA(GetModuleHandle(nullptr), MAKEINTRESOURCEA(101), nullptr, Panel::proc, (LPARAM)&panel);
    if (hook)
        UnhookWindowsHookEx(hook);
    if (result < 0)
        throw runtime_error("Cannot create launcher. Error " + to_string(GetLastError()));
    resuming=result==2;
    return result == 1 || resuming;
}
} // namespace launcher
