#pragma once
#include "controls.h"
#include "src/core/xml_element.h"
#include <set>

namespace pilot
{
namespace fs = std::filesystem;
inline fs::path resolve(fs::path folder, fs::path file)
{
    return file.has_parent_path() ? file : folder / file;
}
inline vector<string> scenarios()
{
    vector<string> files;
    if (fs::is_directory("scenarios"))
        for (auto &e : fs::directory_iterator("scenarios"))
            if (e.is_regular_file() && !_wcsicmp(e.path().extension().c_str(), L".xml"))
                files.push_back(e.path().filename().string());
    sort(files.begin(), files.end());
    return files;
}
inline int keyCode(string name)
{
    if (name.size() == 1 && isalnum((unsigned char)name[0]))
        return toupper(name[0]);
    if (name.starts_with("F") && name.size() <= 3 && name.size() > 1 && isdigit(name[1]))
    {
        int n = atoi(name.c_str() + 1);
        if (n >= 1 && n <= 24)
            return VK_F1 + n - 1;
    }
    static const map<string, int> keys = {
        {"Left", VK_LEFT},       {"Right", VK_RIGHT},       {"Up", VK_UP},
        {"Down", VK_DOWN},       {"Home", VK_HOME},         {"End", VK_END},
        {"PageUp", VK_PRIOR},    {"PageDown", VK_NEXT},     {"Insert", VK_INSERT},
        {"Delete", VK_DELETE},   {"BackSpace", VK_BACK},    {"Return", VK_RETURN},
        {"Enter", VK_RETURN},    {"Tab", VK_TAB},           {"NumPadPlus", VK_ADD},
        {"Add", VK_ADD},         {"Subtract", VK_SUBTRACT}, {"NumPadMinus", VK_SUBTRACT},
        {"Slash", VK_OEM_2},     {"Space", VK_SPACE},       {"Equals", VK_OEM_PLUS},
        {"Minus", VK_OEM_MINUS}, {"PointOfView0", 256},     {"RecenterHMD", 257}};
    if (name.starts_with("NumPad") && name.size() == 7 && isdigit(name.back()))
        return VK_NUMPAD0 + name.back() - '0';
    auto k = keys.find(name);
    return k == keys.end() ? 0 : k->second;
}
struct Actions
{
    set<string> fired;
    array<bool, 256> consumed{};
    double hours = 0, hatX = 0, hatY = 0;
    dyn::V adjustment;
    double rotation = 0;
    bool fast = false;
    bool has(const string &name) const
    {
        return fired.contains(name);
    }
    int axis(string a, string b) const
    {
        return int(has(a)) - int(has(b));
    }
};
struct Actor
{
    struct Command
    {
        int key;
        string mode, mod, action;
        bool held;
        double data;
        string axis;
    };
    vector<Command> commands;
    array<bool, 258> previous{};
    double height = 1.625, sitting = .736;
    string boardingKey;
    bool recenterDefined = false;
    static double feet(string value, double fallback)
    {
        if (value.empty())
            return fallback;
        double meters = stod(value) * .3048;
        if (!(meters > .1 && meters < 5))
            throw runtime_error("Invalid actor eye height");
        return meters;
    }
    void load(const fs::path &path)
    {
        *this = Actor{};
        auto root = Element::read(path);
        if (root.attr("Type") != "Actor")
            throw runtime_error("Expected Actor XML");
        height = feet(root.child("StandingEyeHeightFt").text, height);
        sitting = feet(root.child("SittingEyeHeightFt").text, sitting);
        for (auto &e : root.child("Commands").child("Cmds").children)
        {
            auto id = keyCode(e.attr("Id"));
            auto action = e.attr("Onheld");
            bool held = !action.empty();
            if (!held)
                action = e.attr("Onpress");
            static const set<string> supported = {"ActorTurnLeft",
                                                  "ActorTurnRight",
                                                  "ActorWalkForward",
                                                  "ActorWalkBackward",
                                                  "ActorLookUp",
                                                  "ActorLookDown",
                                                  "ViewZoomIn",
                                                  "ViewZoomOut",
                                                  "ViewNormal",
                                                  "ViewFollow",
                                                  "ViewExternal",
                                                  "ViewFixed",
                                                  "CycleVisibleSource",
                                                  "RecenterVRHMD",
                                                  "EnterExitVehicle",
                                                  "ViewExternalCloser",
                                                  "ViewExternalFarther",
                                                  "ViewExternalAngleLeft",
                                                  "ViewExternalAngleRight",
                                                  "ViewExternalAngleUp",
                                                  "ViewExternalAngleDown",
                                                  "ViewLookPOV",
                                                  "ViewExternalPOV",
                                                  "OpenXRHMD_AddOffset",
                                                  "AdvanceTime",
                                                  "AdvanceDate"};
            if (action == "ArrowKeys" && (id == VK_PRIOR || id == VK_NEXT))
                action = id == VK_PRIOR ? "RaiseEye" : "LowerEye";
            if (!id || (!supported.contains(action) && action != "RaiseEye" && action != "LowerEye"))
                continue;
            if (action == "EnterExitVehicle" && boardingKey.empty())
            {
                auto mods = e.child("Modifiers").text;
                if (mods.find("Control") != string::npos)
                    boardingKey += "Ctrl+";
                if (mods.find("Shift") != string::npos)
                    boardingKey += "Shift+";
                boardingKey += e.attr("Id");
            }
            recenterDefined |= action == "RecenterVRHMD" && id < 256;
            auto &args = e.child("Arguments").children;
            double data = stod(e.attr("Data", "0"));
            string axis;
            if (action == "OpenXRHMD_AddOffset" && args.size() == 2)
            {
                axis = args[0].text;
                data = stod(args[1].text);
            }
            commands.push_back({id, e.attr("Option", "Any"), e.child("Modifiers").text, action, held, data, axis});
        }
        if (commands.empty())
            throw runtime_error("No supported Actor commands");
    }
    using Keys = array<bool, 258>;
    Actions evaluate(const Keys &keys, string mode, double dt, bool vr, double hatX = 0, double hatY = 0)
    {
        Actions out;
        out.fast = keys[VK_SHIFT];
        set<int> claimed;
        for (bool specific : {true, false})
            for (auto &c : commands)
            {
                if (specific ? (c.mode != mode) : (c.mode != "Any" || claimed.contains(c.key)))
                    continue;
                if (!keys[c.key] || (!vr && c.action == "OpenXRHMD_AddOffset"))
                    continue;
                if (keys[VK_CONTROL] != (c.mod.find("Control") != string::npos) ||
                    (keys[VK_SHIFT] != (c.mod.find("Shift") != string::npos) && !(c.action=="ViewNormal" && c.key==VK_F1 && keys[VK_SHIFT])))
                    continue;
                if (c.key < 256)
                    out.consumed[c.key] = true;
                if (specific)
                    claimed.insert(c.key);
                if (!c.held && previous[c.key])
                    continue;
                out.fired.insert(c.action);
                if (c.action == "AdvanceTime")
                    out.hours += dt * c.data / 60;
                if (c.action == "AdvanceDate")
                    out.hours += 24 * c.data;
                if (c.key == 256)
                {
                    out.hatX = hatX;
                    out.hatY = hatY;
                }
                if (c.action == "OpenXRHMD_AddOffset")
                {
                    double move = dt * c.data * .2;
                    if (c.axis == "X")
                        out.adjustment.x += move;
                    if (c.axis == "Y")
                        out.adjustment.y += move;
                    if (c.axis == "Z")
                        out.adjustment.z += move;
                    if (c.axis == "H")
                        out.rotation += move * 3;
                }
            }
        previous = keys;
        return out;
    }
    Actions poll(string mode, double dt, bool vr, bool foreground)
    {
        Keys keys{};
        double x = 0, y = 0;
        if (foreground)
        {
            for (auto &c : commands)
                if (c.key < 256)
                    keys[c.key] = GetAsyncKeyState(c.key) & 0x8000;
            for (int k : {VK_SHIFT, VK_CONTROL})
                keys[k] = GetAsyncKeyState(k) & 0x8000;
            for (auto &j : input::sticks)
                if (j.live && !j.hats.empty() && LOWORD(j.state.rgdwPOV[0]) != 0xffff)
                {
                    double angle = j.state.rgdwPOV[0] * .00017453292519943296;
                    keys[256] = true;
                    x = sin(angle);
                    y = cos(angle);
                    break;
                }
        }
        // XML owns keyboard view commands. Retain distinct mapped device buttons.
        bool device = false;
        for (auto &id : input::bindings[input::Recenter])
            if (!id.starts_with("k") || !recenterDefined)
                device |= input::read(id, foreground) > .5;
        keys[257] = device;
        auto a = evaluate(keys, mode, dt, vr, x, y);
        if (device)
            a.fired.insert("RecenterVRHMD");
        return a;
    }
};
} // namespace pilot
