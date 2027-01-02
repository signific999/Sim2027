#pragma once
#include <windows.h>
#include <wrl/client.h>
#include <algorithm>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>
#define DIRECTINPUT_VERSION 0x0800
#include <array>
#include <cmath>
#include <dinput.h>
#include <iomanip>
#include <map>
#include <shlobj.h>
#include <sstream>
#include "controller_calibration.h"

// Bind devices to actions. Consumers only see the resulting normalized values.
namespace input
{
using namespace std;
using Microsoft::WRL::ComPtr;
enum Action
{
    Travel,
    Forward,
    Backward,
    Strafe,
    Left,
    Right,
    VerticalMove,
    Rise,
    Fall,
    LookHorizontal,
    YawLeft,
    YawRight,
    LookVertical,
    PitchUp,
    PitchDown,
    Boost,
    Look,
    Faster,
    Slower,
    HourUp,
    HourDown,
    DayUp,
    DayDown,
    Reset,
    Low,
    Hills,
    Orbit,
    Airport,
    Region,
    Roll,
    RollLeft,
    RollRight,
    Pitch,
    NoseUp,
    NoseDown,
    Rudder,
    RudderLeft,
    RudderRight,
    Throttle,
    Brake,
    Clutch,
    Steering,
    SteerLeft,
    SteerRight,
    Gear,
    Canopy,
    Airbrake,
    FlapStep,
    Cockpit,
    WheelBrake,
    LeftToe,
    RightToe,
    Recenter,
    EnterExit,
    ParkingBrake,
    EngineLever,
    Collective,
    ShiftUp,
    ShiftDown,
    Accelerator,
    CarBrake,
    ShipUp, ShipDown, ShipLeft, ShipRight, ShipLevel, ShipStop, ShipFree, ShipDock, ShipCruise, ShipOrbit, ShipLand, ShipAtm, ShipAscent, ShipReverse, ShipSas, ShipVertical, ShipNeg, ShipPos, ShipTerrain,
    FalconLeft, FalconSwap, FalconRight, FalconLeftDim, FalconRange, FalconRightDim,
    FalconLeftBright, FalconMark, FalconRightBright, FalconNext, FalconClear, ShipLights, ShipPreset,
    PropLeftPower, PropRightPower, PropLeftRPM, PropRightRPM, PropLeftMix, PropRightMix, PropPanel,
    AircraftMaster, AircraftBeam, AircraftPosition, AircraftAntiCollision, AircraftFormation, AircraftFlood, AircraftRefuel,
    ShipExterior, ShipScene, ShipSearch, ShipAim, ShipSystem, ShipTarget, ShipExecute, ShipSite, ShipLocal, ShipEntry,
    CarSignalLeft, CarSignalRight, CarHazards, GunSafety, GunTrigger, CannonTrigger, AllGunsTrigger,
    StoreSelect, StoreRelease,
    PrimaryTrigger, SecondaryTrigger, SelectGuns, SelectInfrared, SelectRadar, ArmSwitch,
    PrimaryX, PrimaryY, PowerLever, ModeCycle, IncreaseSetting, DecreaseSetting, Auxiliary1, Auxiliary2,
#define RADAR_ACTION(id, label, code) id,
#include "radar_actions.inl"
#undef RADAR_ACTION
    SeatNext, SeatPrevious, RecordToggle, AddWorldEntry,
    ActorWalkForward, ActorWalkBackward, ActorTurnLeft, ActorTurnRight,
    ActorLookUp, ActorLookDown, RaiseEye, LowerEye,
    ViewExternalAngleLeft, ViewExternalAngleRight, ViewExternalAngleUp, ViewExternalAngleDown,
    ViewExternalCloser, ViewExternalFarther, ViewZoomIn, ViewZoomOut,
    ViewNormal, ViewFollow, ViewExternal, ViewFixed,
    CycleVisibleSource, NormalHatUp, NormalHatRight, NormalHatDown,
    NormalHatLeft, OrbitHatUp, OrbitHatRight, OrbitHatDown,
    OrbitHatLeft,
    Count
};
struct Definition
{
    const char *name;
    int key;
};
constexpr Definition actions[] = {
    {"Move forward / back", 0},
    {"Move forward", 'W'},
    {"Move backward", 'S'},
    {"Strafe", 0},
    {"Strafe left", 'A'},
    {"Strafe right", 'D'},
    {"Ascend / descend", 0},
    {"Ascend", 'E'},
    {"Descend", 'Q'},
    {"Look horizontal", 0},
    {"Look left", 0},
    {"Look right", 0},
    {"Look vertical", 0},
    {"Look up", 0},
    {"Look down", 0},
    {"Boost", VK_SHIFT},
    {"Mouse look", VK_RBUTTON},
    {"Increase speed", 0},
    {"Decrease speed", 0},
    {"Time forward", 'T'},
    {"Time backward", 'G'},
    {"Next day", 'Y'},
    {"Previous day", 'H'},
    {"Reset to entry", VK_BACK},
    {"Airport low pass", '1'},
    {"Mountain view", '2'},
    {"Orbit", '3'},
    {"Airport detail", '4'},
    {"Region overview", '5'},
    {"Vehicle / Roll", 0},
    {"Vehicle / Roll left", 0},
    {"Vehicle / Roll right", 0},
    {"Vehicle / Pitch", 0},
    {"Vehicle / Pitch up", 0},
    {"Vehicle / Pitch down", 0},
    {"Vehicle / Rudder", 0},
    {"Vehicle / Rudder left", 'Z'},
    {"Vehicle / Rudder right", 'X'},
    {"Vehicle / Throttle", 0},
    {"Vehicle / Brake", 0},
    {"Vehicle / Clutch", 0},
    {"Vehicle / Steering", 0},
    {"Vehicle / Steer left", 0},
    {"Vehicle / Steer right", 0},
    {"Aircraft / Gear", 'G'},
    {"Aircraft / Canopy", 'C'},
    {"Aircraft / Airbrake", 'B'},
    {"Aircraft / Step flaps", 'F'},
    {"Aircraft / Cockpit view", 0},
    {"Aircraft / Wheel brakes", VK_SPACE},
    {"Aircraft / Left toe brake", 0},
    {"Aircraft / Right toe brake", 0},
    {"VR / Recenter view", VK_F12},
    {"Pilot / Enter or exit", 0},
    {"Aircraft / Parking brake", 'P'},
    {"Aircraft / Prop RPM or helicopter throttle", 0},
    {"Helicopter / Collective", 0},
    {"Vehicle / Shift up", 0},
    {"Vehicle / Shift down", 0},
    {"Car / Accelerator", 0},
    {"Car / Brake", 0},
    {"Raceta / Lift up", 0},
    {"Raceta / Lift down", 0},
    {"Raceta / Translate left", 0},
    {"Raceta / Translate right", 0},
    {"Raceta / Level and stabilize", 0},
    {"Raceta / Stop and hover", 0},
    {"Raceta / Toggle inertial", 0},
    {"Raceta / Precision docking", 0},
    {"Raceta / Velocity hold", 0},
    {"Raceta / Circularize", 0},
    {"Raceta / Approach and land", 0},
    {"Raceta / Atmospheric assist", 0},
    {"Raceta / Ascent to 150 km", 0},
    {"Raceta / Reverse thrust", 0},
    {"Raceta / Rate damping", 0},
    {"Raceta / Lift axis", 0},
    {"Raceta / Lift axis down", 0},
    {"Raceta / Lift axis up", 0},
    {"Raceta / Toggle synthetic terrain", 0},
    {"F16 / Left page", VK_NUMPAD1},
    {"F16 / Swap displays", VK_NUMPAD2},
    {"F16 / Right page", VK_NUMPAD3},
    {"F16 / Left dim", VK_NUMPAD4},
    {"F16 / HSD range", VK_NUMPAD5},
    {"F16 / Right dim", VK_NUMPAD6},
    {"F16 / Left brighten", VK_NUMPAD7},
    {"F16 / Mark position", VK_NUMPAD8},
    {"F16 / Right brighten", VK_NUMPAD9},
    {"F16 / Next steerpoint", VK_NUMPAD0},
    {"F16 / Clear marks", VK_DECIMAL},
    {"Raceta / Cabin lights", 0},
    {"Raceta / Lighting preset", 0},
    {"Twin piston / Left throttle", 0},
    {"Twin piston / Right throttle", 0},
    {"Twin piston / Left governor", 0},
    {"Twin piston / Right governor", 0},
    {"Twin piston / Left mixture", 0},
    {"Twin piston / Right mixture", 0},
    {"Piston / Instrument light rheostat", 0},
    {"Aircraft / Exterior lights master", 'L'},
    {"Aircraft / Cycle landing and taxi lights", 'K'},
    {"Aircraft / Position lights", 0},
    {"Aircraft / Anti-collision lights", 0},
    {"Aircraft / Formation lights", 0},
    {"Aircraft / Exterior floodlights", 0},
    {"Aircraft / Refueling lights and probe", 'R'},
    {"Raceta / Exterior master",0},{"Raceta / Exterior preset",0},
    {"Raceta / Searchlight",0},{"Raceta / Search aim",0},
    {"Raceta / Next planetary system",0},{"Raceta / Next destination",0},
    {"Raceta / Arm or confirm transfer",0},
    {"Raceta / Destination site",0},{"Raceta / Local site",0},{"Raceta / Entry mode",0},
    {"Car / Left turn signal", VK_OEM_1},
    {"Car / Right turn signal", VK_OEM_7},
    {"Car / Hazard lights", VK_OEM_5},
    {"Aircraft / Toggle gun safety", VK_INSERT},
    {"Aircraft / Fire guns", VK_DELETE},
    {"Aircraft / Fire cannon", VK_OEM_PERIOD},
    {"Aircraft / Fire all guns", VK_OEM_COMMA},
    {"Aircraft / Cycle gun and missile sight", VK_OEM_3},
    {"Aircraft / Release selected missile", VK_OEM_2},
    {"Operator / Primary trigger", 0},
    {"Operator / Secondary trigger", 0},
    {"Aircraft / Select guns", 0},
    {"Aircraft / Select infrared missile", 0},
    {"Aircraft / Select radar missile", 0},
    {"Aircraft / Maintained master arm switch", 0},
    {"Operator / Primary X", 0},
    {"Operator / Primary Y", 0},
    {"Operator / Power lever", 0},
    {"Operator / Cycle mode", 0},
    {"Operator / Increase setting", 0},
    {"Operator / Decrease setting", 0},
    {"Operator / Auxiliary 1", 0},
    {"Operator / Auxiliary 2", 0},
#define RADAR_ACTION(id, label, code) {"Radar / " label, 0},
#include "radar_actions.inl"
#undef RADAR_ACTION
    {"Actor / Next operator position",0},
    {"Actor / Previous operator position",0},
    {"Actor / Toggle recording",0},
    {"Actor / Add entry from current location",0},
    {"Actor / Normal - Walk forward",0},
    {"Actor / Normal - Walk backward",0},
    {"Actor / Normal - Turn left",0},
    {"Actor / Normal - Turn right",0},
    {"Actor / Normal - Look up",0},
    {"Actor / Normal - Look down",0},
    {"Actor / Normal - Raise eye",0},
    {"Actor / Normal - Lower eye",0},
    {"Actor / External and follow - Orbit left",0},
    {"Actor / External and follow - Orbit right",0},
    {"Actor / External and follow - Orbit up",0},
    {"Actor / External and follow - Orbit down",0},
    {"Actor / External and follow - Move closer",0},
    {"Actor / External and follow - Move farther",0},
    {"Actor / Zoom in",0},
    {"Actor / Zoom out",0},
    {"Actor / Normal view",0},
    {"Actor / Follow view",0},
    {"Actor / External view",0},
    {"Actor / Fixed view",0},
    {"Actor / Cycle visible source",0},
    {"Actor / Normal POV up",0},
    {"Actor / Normal POV right",0},
    {"Actor / Normal POV down",0},
    {"Actor / Normal POV left",0},
    {"Actor / Orbit POV up",0},
    {"Actor / Orbit POV right",0},
    {"Actor / Orbit POV down",0},
    {"Actor / Orbit POV left",0},
};
static_assert(size(actions) == Count);
struct AxisPair
{
    Action axis, negative, positive;
    const char *prompt;
};
constexpr AxisPair axes[] = {
    {ShipVertical, ShipNeg, ShipPos, "Move lift up"},
    {Travel, Backward, Forward, "Move forward"},
    {Strafe, Left, Right, "Move right"},
    {VerticalMove, Fall, Rise, "Move up"},
    {LookHorizontal, YawLeft, YawRight, "Look right"},
    {LookVertical, PitchDown, PitchUp, "Look up"},
    {Roll, RollLeft, RollRight, "Move the stick right"},
    {Pitch, NoseDown, NoseUp, "Pull the stick back"},
    {Rudder, RudderLeft, RudderRight, "Press the right rudder pedal"},
    {Steering, SteerLeft, SteerRight, "Turn the wheel right"},
};
inline const AxisPair *centered(int action)
{
    static constexpr AxisPair primary[]={{PrimaryX,Left,Right,"Move right"},{PrimaryY,Backward,Forward,"Pull back"}};
    if(action==PrimaryX || action==PrimaryY)return &primary[action-PrimaryX];
    for (auto &pair : axes)
        if (pair.axis == action)
            return &pair;
    return nullptr;
}
// The two old rudder rows could each have two bindings per direction.
using Slots = array<string, 4>;
using Mapping = array<Slots, Count>;
inline void mergeAxes(Mapping &m)
{
    for (auto &pair : axes)
    {
        auto &whole = m[pair.axis];
        for (auto &neg : m[pair.negative])
        {
            if (!neg.starts_with("joy") || (!neg.ends_with("-") && !neg.ends_with("+")))
                continue;
            const string prefix = neg.substr(0, neg.size()-1);
            auto &positive = m[pair.positive];
            auto pos = find(positive.begin(), positive.end(), prefix + (neg.back() == '-' ? "+" : "-"));
            if (pos == positive.end()) continue;
            const string code = prefix + (neg.back() == '-' ? "full" : "reverse");
            if (find(whole.begin(), whole.end(), code) == whole.end())
            {
                auto free = find(whole.begin(), whole.begin()+2, "");
                if (free == whole.begin()+2) continue;
                *free = code;
            }
            neg.clear();
            pos->clear();
        }
    }
}
using ActorBindings = array<Slots,Count-SeatNext>;
inline ActorBindings actorDefaults{};
inline Mapping defaults()
{
    Mapping m{};
    for (int a = 0; a < Count; a++)
        if (actions[a].key)
            m[a][0] = "k" + to_string(actions[a].key);
    copy(actorDefaults.begin(),actorDefaults.end(),m.begin()+SeatNext);
    m[Faster][0] = "wheel+";
    m[Slower][0] = "wheel-";
    m[Forward][1] = "xr1+";
    m[Backward][1] = "xr1-";
    m[Left][1] = "xr0-";
    m[Right][1] = "xr0+";
    m[Rise][1] = "xr3+";
    m[Fall][1] = "xr3-";
    m[Recenter][1] = "xr13";
    m[EnterExit][1] = "xr12";
    return m;
}
inline Mapping bindings = defaults();
inline bool assigned(int action){
    for(const auto &id:bindings.at(action))if(!id.empty())return true;
    return false;
}
inline string baseBinding(const string &id){
    return id.size()>5 && id.starts_with("mod") && id[4]==':' ? id.substr(5):id;
}
inline string profileFile = "controls.txt";
inline void selectActor(const filesystem::path &actor)
{
    string name = actor.stem().string();
    actorDefaults={};
    profileFile = _stricmp(name.c_str(), "Actor1") == 0 ? "controls.txt" : "controls-" + name + ".txt";
    bindings = defaults();
}
inline filesystem::path profile()
{
    wchar_t dir[MAX_PATH]{};
    if (FAILED(SHGetFolderPathW(nullptr, CSIDL_LOCAL_APPDATA, nullptr, SHGFP_TYPE_CURRENT, dir)))
        throw runtime_error("Cannot open user settings folder");
    return filesystem::path(dir) / L"Sim2027" / profileFile;
}
using Overrides=map<string,map<int,Slots>>;
inline void save(const Mapping &m, filesystem::path file = profile(),const Overrides &layers={},const string &deviceData={})
{
    filesystem::create_directories(file.parent_path());
    auto staging = file;
    staging += L".tmp";
    ofstream f(staging);
    f << "Sim2027-v1\n";
    for (int i = 0; i < Count; i++)
        f << quoted(actions[i].name) << " " << quoted(m[i][0]) << " " << quoted(m[i][1]) << "\n";
    for (auto i : {RudderLeft, RudderRight})
        if (!m[i][2].empty() || !m[i][3].empty())
            f << quoted(string(actions[i].name)+" extra") << " " << quoted(m[i][2]) << " " << quoted(m[i][3]) << "\n";
    for(auto &[scope,rows]:layers)for(auto &[i,row]:rows){
        f<<"@scope "<<quoted(scope)<<' '<<quoted(actions[i].name);
        for(auto &slot:row)f<<' '<<quoted(slot);
        f<<'\n';
    }
    if(!deviceData.empty())f<<"@controllers-v1\n"<<deviceData;
    f.close();
    if (!f)
        throw runtime_error("Cannot save control settings");
    filesystem::rename(staging, file);
}
inline void load(filesystem::path file = profile(),Overrides *layers=nullptr)
{
    ifstream f(file);
    string name, k, s;
    if (!(f >> name) || name != "Sim2027-v1")
        return;
    bool legacy = true, oldLook = true;
    Slots oldLeft{}, oldRight{};
    while (f >> quoted(name) && name!="@controllers-v1" && f >> quoted(k) >> quoted(s))
    {
        if(name==actions[ActorWalkForward].name)oldLook=false;
        if(name=="@scope"){
            Slots row;
            for(auto &id:row)if(!(f>>quoted(id)))throw runtime_error("Incomplete control override");
            if(layers)for(int i=0;i<Count;++i)if(s==actions[i].name)(*layers)[k][i]=row;
            continue;
        }
        if(name=="Helicopter / Engine throttle")name=actions[EngineLever].name;
        if (name == actions[Rudder].name) legacy = false;
        if (name == "Aircraft / Rudder left") oldLeft = {k,s};
        if (name == "Aircraft / Rudder right") oldRight = {k,s};
        for (auto i : {RudderLeft, RudderRight})
            if (name == string(actions[i].name)+" extra")
            {
                bindings[i][2] = k;
                bindings[i][3] = s;
            }
        for (int i = 0; i < Count; i++)
            if (name == actions[i].name)
                bindings[i] = {k, s};
    }
    // Older profiles saved these four inert XML-shadowed defaults.
    if(oldLook){
        for(auto [a,k]:{pair{YawLeft,VK_LEFT},pair{YawRight,VK_RIGHT},pair{PitchUp,VK_UP},pair{PitchDown,VK_DOWN}})
            if(bindings[a][0]=="k"+to_string(k))bindings[a][0].clear();
    }
    if (legacy)
    {
        mergeAxes(bindings);
        auto restore = [](Slots &dest, const Slots &old) {
            for (auto &id : old)
                if (!id.empty() && find(dest.begin(),dest.end(),id)==dest.end())
                    if (auto it=find(dest.begin(),dest.end(),""); it!=dest.end()) *it=id;
        };
        restore(bindings[RudderLeft], oldLeft);
        restore(bindings[RudderRight], oldRight);
        mergeAxes(bindings);
    }
    // Migrate former defaults in memory. Home is ActorLookUp.
    if (bindings[Reset][0] == "k36")
        bindings[Reset][0] = "k8";
    if (bindings[Cockpit][0] == "k86")
        bindings[Cockpit][0].clear();
}
struct Source
{
    string code, label;
};
struct Group
{
    string name;
    vector<Source> controls;
};
struct Joystick
{
    ComPtr<IDirectInputDevice8A> device;
    string prefix;
    DIJOYSTATE2 state{};
    vector<DWORD> axes, buttons, hats;
    bool live = false, assigned = false;
    string name, productName, product;
    DWORD type = 0;
    map<DWORD,string> axisNames;
    map<DWORD,pair<WORD,WORD>> axisUsage;
};
inline vector<Group> groups;
inline vector<Joystick> sticks;
inline ComPtr<IDirectInput8A> direct;
inline BOOL CALLBACK object(const DIDEVICEOBJECTINSTANCEA *o, void *ref)
{
    auto &joy = *static_cast<Joystick *>(ref);
    auto &sources = groups.back().controls;
    string label = o->tszName;
    DWORD offset = o->dwOfs;
    if (o->dwType & DIDFT_AXIS)
    {
        DIPROPRANGE range = {{sizeof(DIPROPRANGE), sizeof(DIPROPHEADER), o->dwType, DIPH_BYID}, -10000, 10000};
        if (FAILED(joy.device->SetProperty(DIPROP_RANGE, &range.diph)))
            return DIENUM_CONTINUE;
        if (offset > DIJOFS_SLIDER(1))
            return DIENUM_CONTINUE;
        joy.axes.push_back(offset);
        joy.axisNames[offset]=label;
        joy.axisUsage[offset]={o->wUsagePage,o->wUsage};
        for (auto sign : {"+", "-", "full", "reverse"})
            sources.push_back({joy.prefix + to_string(offset) + sign, label + " " + sign});
    }
    else if (o->dwType & DIDFT_BUTTON)
    {
        joy.buttons.push_back(offset);
        sources.push_back({joy.prefix + to_string(offset), label});
    }
    else if (o->dwType & DIDFT_POV)
    {
        joy.hats.push_back(offset);
        int j = 0;
        for (auto direction : {"Up", "Right", "Down", "Left"})
            sources.push_back({joy.prefix + to_string(offset) + "p" + to_string(j++), label + " " + direction});
    }
    return DIENUM_CONTINUE;
}
inline BOOL CALLBACK device(const DIDEVICEINSTANCEA *info, void *)
{
    Joystick joy;
    if (FAILED(direct->CreateDevice(info->guidInstance, &joy.device, nullptr)) ||
        FAILED(joy.device->SetDataFormat(&c_dfDIJoystick2)))
        return DIENUM_CONTINUE;
    wchar_t guid[50]{};
    StringFromGUID2(info->guidInstance, guid, 50);
    char ascii[64]{};
    WideCharToMultiByte(CP_ACP, 0, guid, -1, ascii, sizeof(ascii), nullptr, nullptr);
    joy.prefix = "joy" + string(ascii) + "/";
    joy.name=info->tszInstanceName;
    joy.productName=info->tszProductName;
    joy.type=info->dwDevType;
    DIPROPDWORD vidpid{};
    vidpid.diph={sizeof(vidpid),sizeof(vidpid.diph),0,DIPH_DEVICE};
    if(FAILED(joy.device->GetProperty(DIPROP_VIDPID,&vidpid.diph)) &&
       (info->dwDevType&DIDEVTYPE_HID))
        vidpid.dwData=info->guidProduct.Data1;
    if(LOWORD(vidpid.dwData) && HIWORD(vidpid.dwData)){
        char product[10]{};
        sprintf_s(product,"%04X:%04X",unsigned(LOWORD(vidpid.dwData)),unsigned(HIWORD(vidpid.dwData)));
        joy.product=product;
    }
    groups.push_back({string(info->tszInstanceName) + " #" + to_string(sticks.size() + 1), {}});
    // Query by the application's data-format offsets. Some devices enumerate
    // different native offsets from the ones returned in DIJOYSTATE2.
    auto addObject = [&](DWORD offset) {
        DIDEVICEOBJECTINSTANCEA o{};
        o.dwSize = sizeof(o);
        if (SUCCEEDED(joy.device->GetObjectInfo(&o, offset, DIPH_BYOFFSET)))
        {
            o.dwOfs = offset;
            object(&o, &joy);
        }
    };
    for (DWORD n = 0; n < 8; ++n)
        addObject(n * sizeof(LONG));
    for (int n = 0; n < 4; ++n)
        addObject(DIJOFS_POV(n));
    for (int n = 0; n < 128; ++n)
        addObject(DIJOFS_BUTTON(n));
    sticks.push_back(move(joy));
    return DIENUM_CONTINUE;
}
inline constexpr const char *xrNames[] = {"Left stick X",     "Left stick Y",     "Right stick X", "Right stick Y",
                                          "Left trigger",     "Right trigger",    "Left grip",     "Right grip",
                                          "Left X",           "Left Y",           "Right A",       "Right B",
                                          "Left stick click", "Right stick click"};
inline array<float, size(xrNames)> xrValues{};
inline void enumerate()
{
    groups.clear();
    sticks.clear();
    Group keys{"Keyboard and mouse", {{"wheel+", "Wheel up"}, {"wheel-", "Wheel down"}}};
    map<int, string> named = {
        {VK_LBUTTON, "Left mouse"}, {VK_RBUTTON, "Right mouse"}, {VK_MBUTTON, "Middle mouse"}, {VK_XBUTTON1, "Mouse 4"},
        {VK_XBUTTON2, "Mouse 5"},   {VK_SHIFT, "Shift"},         {VK_CONTROL, "Ctrl"},         {VK_MENU, "Alt"}};
    for (int k = 1; k < 255; k++)
    {
        if (k == VK_ESCAPE || k == VK_LWIN || k == VK_RWIN || (k >= VK_LSHIFT && k <= VK_RMENU))
            continue;
        char text[80] = {};
        UINT scan = MapVirtualKeyA(k, MAPVK_VK_TO_VSC_EX);
        if (scan)
            GetKeyNameTextA(((scan & 255) << 16) | ((scan & 0xff00) ? 1 << 24 : 0), text, sizeof(text));
        string label = named.count(k) ? named[k] : text;
        if (!label.empty())
            keys.controls.push_back({"k" + to_string(k), label});
    }
    int direction=0;
    for(auto label:{"Up","Right","Down","Left"})
        keys.controls.push_back({"anyhatp"+to_string(direction++),string("Any primary POV ")+label});
    groups.push_back(move(keys));
    Group headset{"OpenXR controllers", {}};
    for (int i = 0; i < int(size(xrNames)); i++)
    {
        string id = "xr" + to_string(i);
        if (i < 4)
        {
            for (auto sign : {"+", "-"})
                headset.controls.push_back({id + sign, string(xrNames[i]) + " " + sign});
        }
        else
            headset.controls.push_back({id, xrNames[i]});
    }
    groups.push_back(move(headset));
    direct.Reset();
    if (SUCCEEDED(DirectInput8Create(GetModuleHandle(nullptr), DIRECTINPUT_VERSION, IID_IDirectInput8A,
                                     (void **)direct.GetAddressOf(), nullptr)))
        direct->EnumDevices(DI8DEVCLASS_GAMECTRL, device, nullptr, DIEDFL_ATTACHEDONLY);
}
inline void activate(HWND window, bool detecting = false)
{
    for (auto &j : sticks)
    {
        j.assigned = detecting || !j.hats.empty() || !j.buttons.empty();
        for (auto &pair : bindings)
            for (auto &id : pair)
                if (id.starts_with(j.prefix))
                    j.assigned = true;
        j.device->Unacquire();
        if (!j.assigned)
            continue;
        if (SUCCEEDED(j.device->SetCooperativeLevel(window, DISCL_FOREGROUND | DISCL_NONEXCLUSIVE)))
            j.device->Acquire();
    }
}
inline double wheel = 0;
inline array<double, Count> value{};
inline double axis(double x)
{
    return clamp((x - .12) / .88, 0., 1.);
}
inline double read(const string &id, bool foreground, double *signedAxis = nullptr,
                   const Calibrations &ranges=calibrations)
{
    if (id.empty())
        return 0;
    if (id.starts_with("xr"))
    {
        int i = atoi(id.c_str() + 2);
        if (i < 0 || i >= int(xrValues.size()))
            return 0;
        if (i < 4 && signedAxis) *signedAxis = clamp(double(xrValues[i]), -1., 1.);
        return i < 4 ? axis(xrValues[i] * (id.back() == '-' ? -1 : 1)) : clamp(double(xrValues[i]), 0., 1.);
    }
    if (!foreground)
        return 0;
    if (id.front() == 'k')
    {
        int vk = atoi(id.c_str() + 1);
        return vk > 0 && vk < 256 && bool(GetAsyncKeyState(vk) & 0x8000);
    }
    if (id == "wheel+")
        return max(0., wheel);
    if (id == "wheel-")
        return max(0., -wheel);
    for (auto &j : sticks)
        if (j.live && id.starts_with(j.prefix))
        {
            const char *s = id.c_str() + j.prefix.size();
            char *end = nullptr;
            unsigned long off = strtoul(s, &end, 10);
            if (off >= sizeof(j.state))
                return 0;
            auto data = reinterpret_cast<const unsigned char *>(&j.state) + off;
            if (!*end)
                return (*data & 128) != 0;
            if (off > sizeof(j.state) - 4)
                return 0;
            LONG raw;
            memcpy(&raw, data, 4);
            if (*end == 'p')
                return LOWORD(raw) != 0xffff && ((raw + 4500) / 9000) % 4 == atoi(end + 1);
            double x=calibratedAxis(ranges,string_view(id.data(),end-id.c_str()),raw);
            if (signedAxis)
                *signedAxis = x;
            if (*end == 'f' || *end == 'r')
                return .5 + .5 * (*end == 'f' ? x : -x);
            double half=*end=='-' ? -x:x;
            return calibratedCenter(ranges,id)?max(0.,half):axis(half);
        }
    return 0;
}
// A car pedal can double as an aircraft toe brake. Do not also apply
// that physical axis to both wheels when the aircraft owns its full range.
inline bool toeAxis(const string &id)
{
    if (!id.starts_with("joy"))
        return false;
    size_t slash = id.find('/');
    if (slash == string::npos)
        return false;
    size_t end = id.find_first_not_of("0123456789", slash + 1);
    if (end == string::npos || end == slash + 1)
        return false;
    for (auto action : {LeftToe, RightToe})
        for (auto &toe : bindings[action])
            if (toe.size() > end && id.compare(0, end, toe, 0, end) == 0 &&
                (toe.compare(end, string::npos, "full") == 0 || toe.compare(end, string::npos, "reverse") == 0 ||
                 toe == id))
                return true;
    return false;
}
inline double aircraftBrake = 0;
inline bool focused = false;
inline void pollDevices(bool foreground)
{
    focused = foreground;
    for (auto &j : sticks)
    {
        j.live = false;
        if (!foreground || !j.assigned)
            continue;
        if (FAILED(j.device->Poll()))
        {
            j.device->Acquire();
            j.device->Poll();
        }
        j.live = SUCCEEDED(j.device->GetDeviceState(sizeof(j.state), &j.state));
    }
}
inline double actionReading(int action, const string &id, bool foreground, double *raw = nullptr,
                            const Calibrations &ranges=calibrations)
{
    if(id.size()>5 && id.starts_with("mod") && id[4]==':'){
        int mask=(GetAsyncKeyState(VK_SHIFT)<0)+2*(GetAsyncKeyState(VK_CONTROL)<0)+4*(GetAsyncKeyState(VK_MENU)<0);
        if(!foreground || mask!=id[3]-'0')return 0;
        return actionReading(action,id.substr(5),foreground,raw,ranges);
    }
    // A POV diagonal contributes to both components, even on a remapped hat.
    if((action>=NormalHatUp || id.starts_with("anyhat")) && foreground && id.size()>2 &&
       id[id.size()-2]=='p' && id.back()>='0' && id.back()<='3'){
        for(auto &j:sticks)if(j.live)for(auto offset:j.hats){
            if(id.starts_with("anyhat") ? offset!=DIJOFS_POV(0) :
               string_view(id).substr(0,id.size()-2)!=j.prefix+to_string(offset))continue;
            if(offset>sizeof(j.state)-sizeof(DWORD))continue;
            DWORD angle;
            memcpy(&angle,reinterpret_cast<const unsigned char*>(&j.state)+offset,4);
            if(LOWORD(angle)!=0xffff)
                return max(0.,cos((double(angle)-9000*(id.back()-'0'))*.00017453292519943296));
        }
        return 0;
    }
    double axisValue = 2;
    double x = read(id, foreground, &axisValue,ranges);
    if (raw)
        *raw = axisValue;
    // A spring-centered throttle mini-stick can drift outside the usual 12% dead zone.
    if (axisValue <= 1 && action >= ShipUp && action <= ShipRight &&
        id.starts_with("joy") && (id.ends_with("-") || id.ends_with("+")))
    {
        double deflection = id.ends_with("-") ? -axisValue : axisValue;
        return clamp((deflection - .20) / .80, 0., 1.);
    }
    if (axisValue <= 1 && centered(action))
    {
        double v = id.ends_with("reverse") || id.ends_with("-") ? -axisValue : axisValue;
        if(calibratedCenter(ranges,id))return v;
        return action == Steering ? v : axis(v) - axis(-v);
    }
    return x;
}
inline double combined(int action, double first, double second)
{
    return centered(action) ? clamp(first + second, -1., 1.) : max(first, second);
}
// Resolve keyboard conflicts at the binding level so an alternate device remains available.
inline void mapActions(bool foreground, const array<bool, 256> *consumed = nullptr,string_view mode="Normal")
{
    int mods=foreground?(GetAsyncKeyState(VK_SHIFT)<0)+2*(GetAsyncKeyState(VK_CONTROL)<0)+4*(GetAsyncKeyState(VK_MENU)<0):0;
    bool orbit=mode=="Follow" || mode=="External";
    auto enabled=[&](int a){
        if((a>=ActorWalkForward && a<=LowerEye)||(a>=NormalHatUp && a<=NormalHatLeft))return mode=="Normal";
        if((a>=ViewExternalAngleLeft && a<=ViewExternalAngleDown)||a>=OrbitHatUp)return orbit;
        if(a==ViewExternalCloser || a==ViewExternalFarther)return orbit || mode=="Sun";
        return true;
    };
    array<string_view,Count*4> chords;
    size_t chordCount=0;
    if(mods)for(int a=0;a<Count;++a)if(enabled(a))for(const auto &id:bindings[a])
        if(id.size()>5 && id.starts_with("mod") && id[3]=='0'+mods && id[4]==':')
            chords[chordCount++]=string_view(id).substr(5);
    auto mapped = [&](int action, const string &id) {
        if(!enabled(action))return 0.;
        if(action>=ActorWalkForward && id.starts_with("k") && mods &&
           !(mods==1 && (action<=ActorLookDown || action==ViewNormal)))return 0.;
        if((orbit || mode=="Sun") && (action==ViewZoomIn || action==ViewZoomOut))
            for(int other:{ViewExternalCloser,ViewExternalFarther})
                for(auto &source:bindings[other])if(source==id)return 0.;
        if(chordCount && find(chords.begin(),chords.begin()+chordCount,string_view(id))!=chords.begin()+chordCount)
            return 0.;
        if (consumed && id.starts_with("k"))
        {
            int key = atoi(id.c_str() + 1);
            if ((key > 0 && key < 256 && (*consumed)[key]) || action == EnterExit || action == Cockpit)
                return 0.;
        }
        return actionReading(action, id, foreground);
    };
    for (int i = 0; i < Count; i++)
    {
        value[i] = 0;
        for (auto &id : bindings[i])
            if (!id.empty()) value[i] = combined(i, value[i], mapped(i, id));
    }
    // Directional consumers share the same normalized halves. Never sum two copies of an axis.
    for (auto &pair : axes)
    {
        value[pair.negative] = max(value[pair.negative], -value[pair.axis]);
        value[pair.positive] = max(value[pair.positive], value[pair.axis]);
    }
    aircraftBrake = value[WheelBrake];
    for (auto &id : bindings[Brake])
        if (!toeAxis(id))
            aircraftBrake = max(aircraftBrake, mapped(Brake, id));
}
inline void sampleActions(bool foreground)
{
    pollDevices(foreground);
    mapActions(foreground);
}
} // namespace input
