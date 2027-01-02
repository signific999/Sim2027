#pragma once
#include "src/simulation/dynamics/dynamics.h"
#include "src/rendering/d3d12/gpu.h"
#include <map>
#include <shlwapi.h>
#include <sstream>
#include <xmllite.h>
#pragma comment(lib, "xmllite.lib")
#pragma comment(lib, "shlwapi.lib")
namespace fleet
{
using namespace dyn;
namespace fs = std::filesystem;
inline bool defaultVariant(const fs::path &path);
inline vector<fs::path> definitions(const fs::path &dir)
{
    vector<fs::path> files;
    if (fs::is_directory(dir))
        for (auto &e : fs::directory_iterator(dir))
            if (e.is_regular_file() && !_wcsicmp(e.path().extension().c_str(), L".veh"))
                files.push_back(e.path());
    sort(files.begin(), files.end());
    if(files.size()>1)for(auto &file:files)
        if(defaultVariant(file)){swap(files.front(),file);break;}
    return files;
}
inline vector<string> catalog()
{
    vector<string> ids;
    if (fs::is_directory("vehicles"))
        for (auto &e : fs::directory_iterator("vehicles"))
            if (e.is_directory())
            {
                auto id = e.path().filename().string();
                auto files = definitions(e.path());
                // Keep the original scenario ID for the first definition.
                if (!files.empty() || fs::is_regular_file(e.path() / "vehicle.xml"))
                    ids.push_back(id);
                if (files.size() > 1)
                    for (auto &p : files)
                        ids.push_back(id + "/" + p.filename().string());

            }
    sort(ids.begin(), ids.end());
    return ids;
}
struct Rig;
struct Part
{
    string name, channel;
    V center, size, pivot, axis, color;
    double gain;
    int parent;
};
struct VehicleOptions
{
    map<string,pair<string,string>> inputActions;
    string sound="Standard";
    bool mast=false, legacySound=false, legacyRover=false;
    // Original expedition geometry remains the default for definitions without a mount.
    V mastForward{-1.28,0,2.92}, mastAft{-2.12,0,2.92};
    V surveyCenter{2.251,0,1.315}, surveyUp{sin(.23),0,cos(.23)};
    double surveyWidth=.568;
    bool dynamicAir=false, twinShaft=false;
    int mainSoundBlades=0;
    double referenceGravity=0, suspensionScale=1, titanPower=1, titanSlip=-1;
};
struct Model
{
    VehicleOptions options;
    shared_ptr<Rig> native;
    Spec spec;
    bool pcfs = false, raceta = false;
    fs::path mesh;
    vector<Part> parts;
};
inline string utf8(const wchar_t *text)
{
    int n = WideCharToMultiByte(CP_UTF8, 0, text, -1, nullptr, 0, nullptr, nullptr);
    if (!n)
        throw runtime_error("Invalid XML text");
    string r(n, 0);
    WideCharToMultiByte(CP_UTF8, 0, text, -1, r.data(), n, nullptr, nullptr);
    r.pop_back();
    return r;
}
struct Attributes
{
    map<string, string> fields;
    string get(string key, string fallback = "")
    {
        auto i = fields.find(key);
        if (i == fields.end())
        {
            if (fallback.empty())
                throw runtime_error("Missing vehicle attribute " + key);
            return fallback;
        }
        auto s = i->second;
        fields.erase(i);
        return s;
    }
    double num(string key, string fallback = "")
    {
        string s = get(key, fallback);
        size_t n;
        double x = stod(s, &n);
        if (n != s.size() || !isfinite(x))
            throw runtime_error("Invalid " + key);
        return x;
    }
    V vec(string key, string fallback = "")
    {
        istringstream in(get(key, fallback));
        V a;
        string tail;
        if (!(in >> a.x >> a.y >> a.z) || in >> tail || !isfinite(a.length()))
            throw runtime_error("Invalid " + key);
        return a;
    }
};
inline Spec::Hull readHull(Attributes &a)
{
    Spec::Hull h{a.num("LengthM"),a.num("BeamM"),a.num("HeightM"),a.num("BottomM"),
                 a.num("VolumeM3"),a.num("FloodSeconds","0")};
    h.axialDrag=a.num("AxialDrag","0.52");
    if(a.fields.count("RollGM")){
        h.gm=a.num("RollGM");
        h.rollRadius=a.num("RollRadiusBeam");
        h.rollAdded=a.num("AddedRollFraction");
        h.rollDamping=a.num("RollDampingRatio");
        if(!(h.gm>0 && h.gm<h.beam && h.rollRadius>.1 && h.rollRadius<1 &&
             h.rollAdded>=0 && h.rollAdded<=2 && h.rollDamping>0 && h.rollDamping<1))
            throw runtime_error("Invalid hull roll properties");
    }
    if (h.axialDrag<=0 || min({h.length,h.beam,h.height,h.volume})<=0 || h.volume>h.length*h.beam*h.height ||
        h.floodSeconds<0 || h.bottom>0 || !a.fields.empty())
        throw runtime_error("Invalid Buoyancy envelope or displacement");
    return h;
}
inline Model loadNative(const fs::path &file,const string &livery = {});
inline Model load(fs::path folder,const string &livery = {})
{
    if (fs::is_regular_file(folder) && !_wcsicmp(folder.extension().c_str(), L".veh"))
        return loadNative(folder,livery);
    auto files = definitions(folder);
    if (!files.empty())
        return loadNative(files.front(),livery);
    Model model;
    auto &s = model.spec;
    ComPtr<IStream> stream;
    DX(SHCreateStreamOnFileEx((folder / "vehicle.xml").c_str(), STGM_READ | STGM_SHARE_DENY_WRITE, 0, FALSE, nullptr,
                              &stream));
    ComPtr<IXmlReader> reader;
    DX(CreateXmlReader(__uuidof(IXmlReader), reinterpret_cast<void **>(reader.GetAddressOf()), nullptr));
    DX(reader->SetProperty(XmlReaderProperty_DtdProcessing, DtdProcessing_Prohibit));
    DX(reader->SetInput(stream.Get()));
    XmlNodeType type;
    HRESULT result;
    bool root = false, hasAero = false, passive = false;
    map<string, int> nodes;
    while ((result = reader->Read(&type)) == S_OK)
    {
        if (type != XmlNodeType_Element)
            continue;
        UINT depth;
        DX(reader->GetDepth(&depth));
        const wchar_t *text;
        DX(reader->GetLocalName(&text, nullptr));
        string tag = utf8(text);
        Attributes a;
        while (reader->MoveToNextAttribute() == S_OK)
        {
            DX(reader->GetLocalName(&text, nullptr));
            string name = utf8(text);
            DX(reader->GetValue(&text, nullptr));
            a.fields[name] = utf8(text);
        }
        reader->MoveToElement();
        if (!root && depth == 0 && tag == "vehicle")
        {
            root = true;
            if (a.get("version") != "1")
                throw runtime_error("Unsupported vehicle schema");
            model.pcfs = a.get("rig", "none") == "PCFS1";
            passive = a.fields.contains("kind") && a.fields.at("kind")=="passive";
            if (passive)
            {
                a.get("kind");
                s.nativeComponents=true;
                s.dry=a.num("mass");
                s.inertia=a.vec("inertia");
                s.bodyRadius=a.num("radius");
                s.fuel=s.rating=s.area=0;
                if (min({s.dry,s.inertia.x,s.inertia.y,s.inertia.z,s.bodyRadius})<=0 || !a.fields.empty())
                    throw runtime_error("Invalid passive body");
                continue;
            }
            s.kind =
                map<string, Kind>{
                    {"car", Kind::Car}, {"wing", Kind::Wing}, {"rotor", Kind::Rotor}, {"space", Kind::Space}}
                    .at(a.get("kind"));
            s.engine = map<string, Engine>{{"piston", Engine::Piston},
                                           {"turbojet", Engine::Turbojet},
                                           {"turbofan", Engine::Turbofan},
                                           {"turbine", Engine::Turbine},
                                           {"rocket", Engine::Rocket}}
                           .at(a.get("engine"));
            s.dry = a.num("mass");
            s.fuel = a.num("fuel");
            s.inertia = a.vec("inertia");
            s.area = a.num("area");
            s.span = a.num("span");
            s.rating = a.num("rating");
            s.consumption = a.num("consumption");
            s.gear = a.num("ratio");
            s.bodyRadius = a.num("radius");
            if (min({s.dry, s.inertia.x, s.inertia.y, s.inertia.z, s.area, s.span, s.rating, s.consumption, s.gear,
                     s.bodyRadius}) <= 0 ||
                s.fuel < 0)
                throw runtime_error("Invalid vehicle properties");
            if ((s.kind == Kind::Space) != (s.engine == Engine::Rocket) ||
                (s.kind == Kind::Car || s.kind == Kind::Rotor) &&
                    (s.engine != Engine::Turbine && s.engine != Engine::Piston))
                throw runtime_error("Incompatible powerplant");
            if (a.fields.count("fbx"))
            {
                auto name = fs::u8path(a.get("fbx"));
                if (name.has_parent_path() || name.has_root_path() || _wcsicmp(name.extension().c_str(), L".fbx") ||
                    !fs::is_regular_file(folder / name))
                    throw runtime_error("Expected a folder-local FBX file");
                model.mesh = folder / name;
            }
        }
        else if (depth == 1 && tag == "aero" && !hasAero)
        {
            hasAero = true;
            auto &aero = s.aero;
            aero.drag = a.num("drag");
            if (s.kind == Kind::Wing)
            {
                aero.zeroLift = a.num("zeroLift");
                aero.liftSlope = a.num("slope");
                aero.maxLift = a.num("maxLift");
                aero.induced = a.num("induced");
                aero.authority = a.vec("authority");
            }
            if (s.kind == Kind::Rotor)
                aero.rotorEfficiency = a.num("efficiency");
            if (aero.drag < 0 || aero.zeroLift <= 0 || aero.liftSlope <= 0 || aero.maxLift < aero.zeroLift ||
                aero.induced < 0 || aero.rotorEfficiency <= 0 || aero.rotorEfficiency > 1)
                throw runtime_error("Invalid aerodynamic properties");
        }
        else if (depth==1 && tag=="Buoyancy" && !s.hull.volume)
            s.hull=readHull(a);
        else if (depth == 1 && tag == "wheel")
        {
            Wheel wheel;
            wheel.mount = a.vec("mount");
            wheel.radius = a.num("radius");
            wheel.driven = a.num("drive", "0") != 0;
            wheel.spring = a.num("stiffness", "0");
            wheel.damper = a.num("damping", "0");
            wheel.steers = a.num("steer", "0") != 0;
            if (wheel.radius <= 0)
                throw runtime_error("Invalid tire");
            s.wheels.push_back(wheel);
        }
        else if (depth == 1 && tag == "part")
        {
            Part p;
            p.name = a.get("node");
            p.center = a.vec("center");
            p.size = a.vec("size");
            p.color = a.vec("color", ".65 .73 .82");
            p.channel = a.get("channel", "fixed");
            p.pivot = a.vec("pivot", "0 0 0");
            p.axis = a.vec("axis", "0 1 0").unit();
            p.gain = a.num("gain", "1");
            p.parent = a.fields.count("parent") ? nodes.at(a.get("parent")) : -1;
            if (!nodes.emplace(p.name, int(nodes.size())).second ||
                min({p.size.x, p.size.y, p.size.z, p.axis.length()}) <= 0)
                throw runtime_error("Invalid model part");
            if (p.channel != "fixed" && p.channel != "pitch" && p.channel != "roll" && p.channel != "yaw" &&
                p.channel != "shaft" && p.channel != "steer" && p.channel != "throttle")
                throw runtime_error("Unknown animation channel");
            model.parts.push_back(p);
        }
        else
            throw runtime_error("Unexpected vehicle element " + tag);
        if (!a.fields.empty())
            throw runtime_error("Unexpected attribute " + a.fields.begin()->first);
    }
    DX(result);
    if (!root || (!passive && !hasAero) || (passive && !s.hull.volume) || (model.parts.empty() && !model.pcfs) || (s.wheels.empty() && !s.hull.volume))
        throw runtime_error("Expected vehicle, aero, wheels or buoyancy, and proxy parts");
    return model;
}
} // namespace fleet
