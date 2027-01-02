#pragma once
#include "src/vehicles/pcfs.h"
#include "src/input/action_schema.h"
#include <comdef.h>
#import "msxml6.dll" rename_namespace("dom") named_guids
namespace studio
{
using namespace dyn;
namespace fs = std::filesystem;
using Node = dom::IXMLDOMNodePtr;
using Doc = dom::IXMLDOMDocument2Ptr;
constexpr double ft = .3048, degree = pi / 180;
wstring wide(string s)
{
    int n = MultiByteToWideChar(CP_UTF8, 0, s.c_str(), -1, nullptr, 0);
    wstring result(n, 0);
    MultiByteToWideChar(CP_UTF8, 0, s.c_str(), -1, result.data(), n);
    result.resize(max(0, n - 1));
    return result;
}
wstring str(_bstr_t s)
{
    return s.length() ? wstring((const wchar_t *)s, s.length()) : L"";
}
wstring fmt(double x)
{
    wostringstream s;
    s << setprecision(10) << x;
    return s.str();
}
Doc createDoc()
{
    Doc d;
    DX(d.CreateInstance(__uuidof(dom::DOMDocument60)));
    d->async = VARIANT_FALSE;
    d->validateOnParse = VARIANT_FALSE;
    d->resolveExternals = VARIANT_FALSE;
    d->preserveWhiteSpace = VARIANT_TRUE;
    d->setProperty(L"ProhibitDTD", true);
    return d;
}
Doc parse(const wstring &xml)
{
    Doc d = createDoc();
    if (!d->loadXML(xml.c_str()))
        throw runtime_error(fleet::utf8(d->parseError->reason));
    return d;
}
Node get(Node n, const wstring &path)
{
    return n ? n->selectSingleNode(path.c_str()) : Node{};
}
wstring text(Node n, const wstring &path)
{
    auto v = get(n, path);
    return v ? str(v->text) : L"";
}
double number(Node n, const wstring &path, double fallback = 0)
{
    auto s = text(n, path);
    if (s.empty())
        return fallback;
    wchar_t *end = nullptr;
    double v = wcstod(s.c_str(), &end);
    while (iswspace(*end))
        ++end;
    if (*end || !isfinite(v))
        throw runtime_error("Invalid number for " + fleet::utf8(path.c_str()));
    return v;
}
Node ensure(Node n, wstring path)
{
    if (!n)
        throw runtime_error("Missing parent");
    while (!path.empty())
    {
        auto i = path.find('/');
        wstring name = path.substr(0, i);
        auto c = get(n, name);
        if (!c)
        {
            if (name.front() == '@')
            {
                c = n->ownerDocument->createAttribute(name.substr(1).c_str());
                n->attributes->setNamedItem(c);
            }
            else
                c = n->appendChild(n->ownerDocument->createElement(name.c_str()));
        }
        n = c;
        if (i == wstring::npos)
            break;
        path.erase(0, i + 1);
    }
    return n;
}
void setText(Node n, const wstring &path, wstring value)
{
    ensure(n, path)->text = value.c_str();
}
V xyz(Node n)
{
    return {number(n, L"X"), number(n, L"Y"), number(n, L"Z")};
}
void writeXYZ(Node n, V v)
{
    setText(n, L"X", fmt(v.x));
    setText(n, L"Y", fmt(v.y));
    setText(n, L"Z", fmt(v.z));
}
V body(V v)
{
    return V{v.z, -v.x, v.y} * ft;
}
V legacy(V v)
{
    return V{-v.y, v.z, v.x} * (1 / ft);
}
enum Kind
{
    Wheel,
    Seat,
    Foil,
    Jet,
    Light,
    Camera,
    Contact,
    Types,
    // Hierarchy-only points are outside the component creation and layer lists.
    Mount = Types,
    Spatial,
    AllKinds
};
const wchar_t *labels[] = {L"Wheels", L"Operators", L"Airfoils", L"Nozzles", L"Lights", L"Cameras", L"Contacts"};
const wchar_t *paths[] = {L"Chassis/Wheels",          L"Interior/OperatorPositions", L"Aerodynamics/Airfoils",
                          L"Motors/Motors/*/Nozzles", L"Lights/LightArrays",         L"Avionics/Cameras",
                          L"GroundPoints/Points"};
const wchar_t *tags[] = {L"XMLWheel",  L"XMLOperatorPosition",        L"XMLAirfoil", L"XMLJetNozzle", L"XMLLightArray",
                         L"XMLCamera", L"XMLGroundContactPointVertex"};
const wchar_t *locations[] = {L"Position",         L"Location", L"Position", L"Position",
                              L"Vertices/Vector3", L"Location", L"Point"};
struct Item
{
    Node node;
    int type, index;
    V base{}, pos{}, angles{};
    wstring label;
    bool unresolved = false;
    int storeIndex = -1;
    Node coordinate;
    Node positionNode() const { return coordinate; }
    Q rotation() const
    {
        // Incidence turns around the local span. Sweep stays in the foil plane,
        // then dihedral tilts the complete surface into the body frame.
        if (type == Foil)
            return Q::rotation(X * (angles.x * degree)) * Q::rotation(Z * (angles.z * degree)) *
                   Q::rotation(Y * (angles.y * degree));
        return Q::rotation(Z * (angles.z * degree)) * Q::rotation(Y * (angles.y * degree)) *
               Q::rotation(X * (angles.x * degree));
    }
    void read(fleet::Model &model, const fleet::legacy::Assets &assets)
    {
        coordinate = get(node, locations[type]);
        pos = body(xyz(coordinate));
        wstring name = text(node, L"@Name");
        if (type == Foil && (number(node, L"@Width", 1) <= 0 || number(node, L"@Chord", 1) <= 0))
            throw runtime_error("Width and chord must be positive.");
        if (type == Jet)
            number(node, L"@Diameter", 1);
        if (type == Camera)
        {
            number(node, L"Zoom", 1);
            number(node, L"AspectRatio", 1);
        }
        if (type == Light)
            number(node, L"Illumination/@OuterConeDeg", 25);
        if (type == Wheel)
        {
            const auto &wheel = model.spec.wheels.at(index);
            base = wheel.mount - pos;
            pos = wheel.mount;
            name = text(node, L"@ParentObject");
            if (name.empty())
                name = text(node, L"@MeshFile");
        }
        if (type == Contact && !text(node, L"@SubmeshName").empty())
        {
            name = text(node, L"@SubmeshName");
            auto it = assets.contacts.find({fleet::utf8(name.c_str()), int(number(node, L"@Index"))});
            if (it != assets.contacts.end() && it->second.length() > 0)
                pos = it->second;
            else
                unresolved = true;
        }
        if (type == Seat || type == Camera)
        {
            auto v = xyz(get(node, L"Orientation"));
            angles = {v.z, -(type == Seat ? v.x : v.y), -(type == Seat ? v.y : v.x)};
        }
        else if (type == Foil)
            angles = {number(node, L"@Dihedral"), -number(node, L"@AOI"), number(node, L"@Sweep")};
        else if (type == Jet)
            angles = {number(node, L"@Roll"), -number(node, L"@Pitch"), -number(node, L"@Yaw")};
        else if (type == Light)
        {
            auto d = body(xyz(get(node, L"Illumination/Direction"))).unit();
            angles = {number(node, L"@Roll"), -asin(clamp(d.z, -1., 1.)) / degree, atan2(d.y, d.x) / degree};
            unresolved = !get(node, L"Vertices/Vector3") || !text(node, L"@Node").empty();
        }
        else
        {
            auto a = get(node, L"Alignment");
            angles = {number(a, L"@X"), number(a, L"@Y"), number(a, L"@Z")};
        }
        label = to_wstring(index + 1) + L"    " + (name.empty() ? labels[type] : name);
        if (type == Jet)
        {
            auto motors = get(node, L"../..")->selectNodes(L"preceding-sibling::*");
            label += L"  /  Motor " + to_wstring(motors->length + 1);
        }
        if (unresolved)
            label += L"  [unresolved]";
    }
    void write(bool moving = true, bool rotating = true)
    {
        if (type >= Types)
        {
            if (rotating && storeIndex >= 0){
                if (!(abs(angles.x)<=360 && abs(angles.y)<=360 && abs(angles.z)<=360))
                    throw runtime_error("Mount angles must be within +/-360 degrees.");
                writeXYZ(ensure(node,L"Orientation"),{-angles.y,-angles.z,angles.x});
            }
            if (!moving) return;
            if (storeIndex >= 0 && pos.length() > 100)
                throw runtime_error("Missile mount must be within 100 metres of the vehicle origin.");
            if (coordinate->nodeType == dom::NODE_ATTRIBUTE)
            {
                if (max({abs(pos.x),abs(pos.y),abs(pos.z)}) > 200)
                    throw runtime_error("Light position exceeds the 200 metre coordinate limit.");
                coordinate->text = (fmt(pos.x) + L" " + fmt(pos.y) + L" " + fmt(pos.z)).c_str();
            }
            else writeXYZ(coordinate, legacy(pos));
            return;
        }
        if (moving)
        {
            if (type == Contact)
            {
                setText(node, L"@SubmeshName", L"");
                setText(node, L"@Index", L"-1");
                unresolved = false;
                label = to_wstring(index + 1) + L"    Fixed contact";
            }
            auto location = ensure(node, locations[type]);
            coordinate = location;
            V shift = legacy(pos - base) - xyz(location);
            if (type == Seat)
            {
                auto vr = get(node, L"VRLocation");
                if (vr && xyz(vr).length() > 0)
                    writeXYZ(vr, xyz(vr) + shift);
            }
            if (type == Light)
            {
                auto list = node->selectNodes(L"Vertices/Vector3");
                for (long j = 1; j < list->length; j++)
                    writeXYZ(list->item[j], xyz(list->item[j]) + shift);
            }
            writeXYZ(location, legacy(pos - base));
        }
        if (!rotating)
            return;
        auto a = angles;
        if (type == Seat || type == Camera)
            writeXYZ(ensure(node, L"Orientation"), type == Seat ? V{-a.y, -a.z, a.x} : V{-a.z, -a.y, a.x});
        else if (type == Foil)
        {
            setText(node, L"@Dihedral", fmt(a.x));
            setText(node, L"@AOI", fmt(-a.y));
            setText(node, L"@Sweep", fmt(a.z));
        }
        else if (type == Jet)
        {
            setText(node, L"@Roll", fmt(a.x));
            setText(node, L"@Pitch", fmt(-a.y));
            setText(node, L"@Yaw", fmt(-a.z));
        }
        else if (type == Light)
        {
            writeXYZ(ensure(node, L"Illumination/Direction"), legacy(rotation().rotate(X)).unit());
            setText(node, L"@Roll", fmt(a.x));
        }
        else
        {
            auto n = ensure(node, L"Alignment");
            setText(n, L"@X", fmt(a.x));
            setText(n, L"@Y", fmt(a.y));
            setText(n, L"@Z", fmt(a.z));
        }
    }
};
enum Page
{
    Components,
    Hierarchy,
    Sections,
    Groups,
    Actuators,
    Commands,
    Definition,
    Placement
};
struct Document
{
    string livery; // Preview only. Empty follows the per-mesh defaults.
    vector<pair<string,wstring>> liveries;
    Doc doc;
    fs::path file;
    vector<Item> items;
    fleet::Model model;
    unique_ptr<Vehicle> vehicle;
    vector<fs::path> meshes;
    vector<fleet::Rig::Actuator> initialActuators;
    wstring controlError, storeError;
    #include "positions.inl"
    vector<fleet::legacy::Vertex> triangles;
    void resetPose()
    {
        auto &r = *model.native;
        r.clearPose();
        r.actuators = initialActuators;
        r.steering = 0;
        for (auto &s : r.sections)
            s.current = s.velocity = s.value = 0;
    }
    void previewRig(int layer, int index, double input, double dt = 0)
    {
        auto &r = *model.native;
        r.clearPose();
        if (index < 0 || !controlError.empty())
            return;
        vector<bool> driven(r.sections.size());
        auto group = [&](const fleet::Rig::Group &g, double v) {
            r.applyGroup(g, v);
            for (auto &link : g.links)
                driven.at(link.section) = true;
        };
        if (layer == Sections)
        {
            driven.at(index) = true;
            r.sections.at(index).input = input;
        }
        if (layer == Groups)
            group(r.groups.at(index), input);
        if (layer == Actuators)
        {
            r.animate(dt);
            for (auto &g : r.groups)
                if (g.source == "Actuator")
                    group(g, r.actuators.at(g.index).value);
        }
        r.steering = 0;
        for (size_t i = 0; i < driven.size(); i++)
            if (driven[i])
            {
                auto &s = r.sections[i];
                double out;
                if (r.applySection(s, 0, dt, out) && s.target == "Steering")
                    r.steering = out * degree;
            }
    }
    Node root() const
    {
        return doc->documentElement;
    }
    wstring xml() const
    {
        return str(doc->xml);
    }
    void rebuild()
    {
        // Use the simulator XML reader. The temporary snapshot never replaces the source.
        fs::path snapshot = fs::absolute(fs::path("build") / ("editor-" + to_string(GetCurrentProcessId()) + ".xml"));
        struct Clean
        {
            fs::path path;
            ~Clean()
            {
                error_code ec;
                fs::remove(path, ec);
            }
        } clean{snapshot};
        doc->save(_variant_t(snapshot.c_str()));
        auto e = fleet::legacy::cargoDefinition(file,pilot::Element::read(snapshot));
        if (e.tag != "XMLObject")
            throw runtime_error("Expected an XMLObject vehicle");
        input::validateActions(e);
        bool car = false;
        for (auto &motor : e.child("Motors").child("Motors").children)
        {
            // Rotor transmissions can also carry a gear ratio, without driving the wheels.
            const auto &transmission = motor.child("Transmission");
            car |= transmission.child("RotorLinks").children.empty() &&
                   !transmission.child("GearRatios").children.empty();
        }
        fleet::Model next;
        next.native = make_shared<fleet::Rig>();
        vector<pair<string,wstring>> choices;
        for(auto &m:e.child("MeshList").children){
            auto &list=m.child("Liveries");
            for(auto &entry:list.child("Liveries").children){
                auto id=entry.attr("Name");
                if(id.empty() || any_of(choices.begin(),choices.end(),[&](auto &c){return !_stricmp(c.first.c_str(),id.c_str());}))continue;
                auto desc=entry.child("Description").text;
                choices.emplace_back(id,wide(desc.empty()?id:desc+"  ("+id+")"));
            }
        }
        string selected=any_of(choices.begin(),choices.end(),[&](auto &c){return c.first==livery;})?livery:"";
        auto assets = fleet::legacy::prepareVehicle(file, e, next, car, true, true,selected);
        auto &rig = *next.native;
        rig.engines.resize(e.child("Motors").child("Motors").children.size());
        for (auto &f : e.child("Aerodynamics").child("Airfoils").children)
            rig.foilNames.push_back(f.attr("Name"));
        wstring diagnostic;
        try
        {
            fleet::legacy::controls(e, rig, assets);
        }
        catch (const exception &ex)
        {
            diagnostic = wide(ex.what());
        }
        vector<Item> result;
        for (int t = 0; t < Types; t++)
        {
            auto list = root()->selectNodes((wstring(paths[t]) + L"/" + tags[t]).c_str());
            for (long i = 0; i < list->length; i++)
            {
                Item item{list->item[i], t, int(i)};
                item.read(next, assets);
                result.push_back(item);
            }
        }
        wstring storesWarning;
        auto &weapons=e.child("Weapons");
        try
        {
            fleet::legacy::loadMunitionStores(file,weapons,rig,false);
            if (weapons.child("Missiles").attr("Enabled")=="true" && rig.stores.empty())
                storesWarning=L"Missing missile family. Store preview unavailable.";
        }
        catch (const exception &ex)
        {
            // An unresolved station must still be selectable for repair.
            rig.stores.clear();
            storesWarning=wide(ex.what());
        }
        appendPositions(result,rig,weapons);
        if (!model.native || model.native->folder != rig.folder)
        {
            auto file = rig.folder / "geometry.bin";
            auto stream = fleet::resource::stream(file);
            triangles.resize(fleet::resource::size(file) / sizeof(triangles[0]));
            if (!stream.read((char *)triangles.data(), triangles.size() * sizeof(triangles[0])))
                throw runtime_error("Cannot load picking geometry");
        }
        initialActuators = rig.actuators;
        meshes = move(assets.files);
        controlError = diagnostic;
        storeError = move(storesWarning);
        vehicle = make_unique<Vehicle>(next.spec);
        model = move(next);
        liveries=move(choices);
        livery=move(selected);
        items = move(result);
    }
    void open(fs::path path)
    {
        doc = createDoc();
        file = fs::absolute(path);
        if (!doc->load(_variant_t(file.c_str())))
            throw runtime_error(fleet::utf8(doc->parseError->reason));
        rebuild();
    }
    void save(fs::path dest)
    {
        auto tmp = dest;
        tmp += L".writing-" + to_wstring(GetCurrentProcessId());
        try
        {
            doc->save(_variant_t(tmp.c_str()));
            auto check = createDoc();
            if (!check->load(_variant_t(tmp.c_str())))
                throw runtime_error("Saved XML verification failed");
            if (!MoveFileExW(tmp.c_str(), dest.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH))
                throw runtime_error("Cannot replace destination");
            file = dest;
        }
        catch (...)
        {
            error_code ec;
            fs::remove(tmp, ec);
            throw;
        }
    }
};
} // namespace studio
