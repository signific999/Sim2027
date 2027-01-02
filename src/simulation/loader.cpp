#include "src/vehicles/pcfs.h"
#include "src/input/actor.h"
namespace fleet
{
namespace legacy
{
#include "src/vehicles/carrier/deck_mesh.inl"
Assets prepareVehicle(const fs::path &file, const E &root, Model &model, bool car, bool collectContacts, bool inspect,
                      const string &livery, bool physicsOnly)
{
    const auto &motors = root.child("Motors").child("Motors").children;
    const auto &wheels = root.child("Chassis").child("Wheels").children;
    const auto &meshes = root.child("MeshList").children;
    const auto &seats = root.child("Interior").child("OperatorPositions").children;
    if (meshes.empty())
        throw runtime_error("Empty MeshList");
    auto &r = *model.native;
    auto &s = model.spec;
    Assets assets;
    assets.inspect = inspect;
    if(!inspect)for(auto &part:root.child("Structure").children)if(part.tag=="Wing"){
        auto mesh=index(attr(part,"Mesh"));
        double y=attr(part,"CutM");
        auto id=part.attr("Id");
        if(mesh<0||mesh>=int(meshes.size())||abs(y)<.1||abs(y)>100||id.empty()||id.size()>64||
           any_of(assets.cuts.begin(),assets.cuts.end(),[&](auto &c){return c.id==id||c.y*y>0;}))
            throw runtime_error("Invalid outer wing cut");
        int detail=-1;
        if(part.attrs.count("DetailMesh")){
            detail=index(attr(part,"DetailMesh"));
            if(detail<0||detail>=int(meshes.size())||detail==mesh)throw runtime_error("Invalid outer wing detail mesh");
        }
        auto sectionNode=[&](string key)->string{
            if(!part.attrs.count(key))return {};
            for(auto &s:root.child("Controls").child("Sections").children)
                if(s.attr("Name")==part.attr(key)&&s.child("NodeNames").children.size()==1)
                    return s.child("NodeNames").children.front().attr("Name");
            throw runtime_error("Unknown outer wing "+key);
        };
        assets.cuts.push_back({id,mesh,y,detail,sectionNode("Section"),sectionNode("SlatSection")});
    }
    auto setting=[&](string key,float fallback,float high,bool strict=false){
        string value=root.attr(key);
        if(value.empty() && (!strict || !root.attrs.count(key)))return fallback;
        size_t used=0;
        float x;
        try { x=stof(value,&used); }
        catch(const logic_error &) { throw runtime_error("Invalid "+key); }
        if(used!=value.size() || !(x>=0 && x<=high))throw runtime_error("Invalid "+key);
        return x;
    };
    if(root.attrs.count("PaintReflection") || root.attrs.count("PaintGrazing") || root.attrs.count("PaintRoughness")){
        r.paintCoat={setting("PaintReflection",.05f,1,true),setting("PaintGrazing",.86f,1,true),
                     setting("PaintRoughness",.006f,1,true),8731.f};
        if(r.paintCoat.y<r.paintCoat.x)
            throw runtime_error("PaintGrazing must be at least PaintReflection");
    }
    assets.glassReflection=setting("GlassReflection",1,2);
    assets.companionORM=root.attr("CompanionORM")=="true";
    assets.glassRoughness=setting("GlassRoughness",1,4);
    assets.glassAbsorption=setting("GlassAbsorption",.009f,1);
    assets.gaugeReflection=setting("GaugeReflection",1,2);
    auto surfaces=[&](string key,int profile){
        istringstream list(root.attr(key));
        for(string node;getline(list,node,';');)
            if(!node.empty() && !assets.glazing.emplace(node,profile).second)
                throw runtime_error("Duplicate glass node "+node);
    };
    surfaces("OuterGlassNodes",2);
    surfaces("InnerGlassNodes",3);
    surfaces("GaugeGlassNodes",4);
    surfaces("LensGlassNodes",5);
    surfaces("CoatedLampNodes",6);
    surfaces("ShellGlassNodes",7);
    assets.normalFormat = root.attr("NormalMapFormat", "Auto");
    if (assets.normalFormat != "Auto" && assets.normalFormat != "DirectX" && assets.normalFormat != "OpenGL")
        throw runtime_error("Expected NormalMapFormat Auto, OpenGL or DirectX");
    // A selection may replace geometry while inheriting the family rig.
    // Keep the original S27RIG01 container and shared vehicle.s27 fallback.
    auto package = file;
    package += ".s27";
    if (!fs::is_regular_file(package))
    {
        package = file.parent_path() / "vehicle.s27";
        const auto carrier = root.child("CargoMount").attr("Carrier");
        if (!carrier.empty() && _wcsicmp(fs::u8path(carrier).c_str(), file.filename().c_str()) &&
            fs::is_regular_file(package))
            throw runtime_error("Missing cooked cargo selection " + file.filename().string() + ".s27");
    }
    const bool embedded = fs::is_regular_file(package);
    auto local = [&](string name) {
        auto p = fs::u8path(name);
        if (name.empty() || p.has_parent_path() || p.has_root_path() || name.find(':') != string::npos)
            throw runtime_error("Expected local mesh " + name);
        p.replace_extension(".fbx");
        p = file.parent_path() / p;
        if (!embedded && !fs::is_regular_file(p))
            throw runtime_error("Missing FBX " + p.string());
        return p;
    };
    // Older exports identify the exterior by its longer viewing range.
    assets.exterior = meshes.size() > 1 ? 1 : 0;
    double longest = 0;
    vector<double> minRanges(meshes.size(), -1);
    for (int i = 0; i < int(meshes.size()); i++)
    {
        double range = number(meshes[i].attr("ViewRange", "0"), "ViewRange");
        if (!meshes[i].attr("MinViewRange").empty())
        {
            double start = attr(meshes[i], "MinViewRange");
            if (!(start >= 0 && start < range && std::isfinite(range)))
                throw runtime_error("Expected 0 <= MinViewRange < ViewRange in feet");
            minRanges[i] = start * .3048;
        }
        if (range > longest)
        {
            assets.exterior = i;
            longest = range;
        }
    }
    for (auto &m : meshes)
    {
        if (m.attr("Role") == "Exterior" || m.attr("Role") == "Combined")
            assets.exterior = int(assets.files.size());
        auto &t = assets.transforms.emplace_back();
        auto mode = m.child("CoordinateSystem").attr("ScaleMode", "LegacyMeshScale");
        if (mode != "Meters" && mode != "Explicit" && mode != "LegacyMeshScale")
            throw runtime_error("Unknown mesh ScaleMode: " + mode);
        if (mode != "Meters" && !m.attr("MeshScale").empty())
            t.scale = attr(m, "MeshScale") * (mode == "Explicit" ? 1. : .3048);
        if (t.scale <= 0)
            throw runtime_error("Invalid MeshScale");
        if (!m.child("Offset").children.empty())
            t.offset = position(m.child("Offset"));
        auto &rot = m.child("Rotation");
        auto angle = [&](string axis) { return number(rot.attr(axis, "0"), axis) * rad; };
        t.rotation = Q::rotation(Z * angle("Z")) * Q::rotation(Y * angle("Y")) * Q::rotation(X * angle("X"));
        assets.files.push_back(local(m.attr("Filename")));
        auto &folder = assets.liveryFolders.emplace_back();
        auto &list = m.child("Liveries");
        auto &choices = list.child("Liveries").children;
        if (!choices.empty())
        {
            auto findName = [&](const string &name) {
                return find_if(choices.begin(), choices.end(),
                               [&](const E &choice) { return !_stricmp(choice.attr("Name").c_str(), name.c_str()); });
            };
            auto pick = livery.empty() ? choices.end() : findName(livery);
            if (pick == choices.end())
                pick = findName(list.attr("Default"));
            if (pick == choices.end())
                pick = choices.begin();
            auto rel = fs::u8path(pick->child("SourcePath").text);
            if (rel.empty() || rel.has_root_path() || find(rel.begin(), rel.end(), fs::path("..")) != rel.end())
                throw runtime_error("Invalid livery folder " + rel.string());
            auto path = file.parent_path() / rel;
            if (fs::is_directory(path))
            {
                folder = path;
                clog << "Livery " << pick->attr("Name") << " (" << pick->child("Description").text << ") " << path
                     << endl;
            }
            else
                cerr << "Missing livery folder " << path << ", using base textures" << endl;
        }
    }
    r.bodyCount = assets.bodyCount = int(meshes.size());
    r.parent.resize(wheels.size());
    r.width.resize(wheels.size());
    r.wheelMesh.clear();

    // Some legacy auxiliary exports retain +Y forward. Use the declared stations
    // to disambiguate the orientation of canopy and exhaust assemblies only.
    V nozzleCenter;
    int nozzleCount = 0;
    for (auto &m : motors)
        for (auto &n : m.child("Nozzles").children)
            if (!n.child("Position").tag.empty())
            {
                nozzleCenter = nozzleCenter + position(n.child("Position"));
                nozzleCount++;
            }
    for (int i = 2; i < assets.bodyCount; i++)
    {
        if (!meshes[i].child("Rotation").tag.empty())
            continue;
        auto name = assets.files[i].stem().wstring();
        transform(name.begin(), name.end(), name.begin(), [](wchar_t c) { return wchar_t(towlower(c)); });
        if (name.find(L"nozzle") != wstring::npos && nozzleCount)
            assets.anchors[i] = nozzleCenter * (1. / nozzleCount);
        if ((name.find(L"windscreen") != wstring::npos || name.find(L"windshield") != wstring::npos) && !seats.empty())
            assets.anchors[i] = position(seats.front().child("Location"));
    }
    int exterior = assets.exterior;
    for (auto &w : wheels)
    {
        auto tire = local(w.attr("MeshFile"));
        auto it = find(assets.files.begin() + assets.bodyCount, assets.files.end(), tire);
        r.wheelMesh.push_back(int(it - assets.files.begin()));
        if (it == assets.files.end())
            assets.files.push_back(tire);
        if (!w.attr("ParentObject").empty())
            assets.animated.emplace(exterior, w.attr("ParentObject"));
        if (!w.attr("SuspensionNode").empty())
            assets.animated.emplace(exterior, w.attr("SuspensionNode"));
    }
    for (auto &motor : motors)
    {
        auto &t = motor.child("Transmission");
        if (t.attr("Type") == "PropTransmission")
            for (auto &n : t.child("VisualNodes").children)
                assets.animated.emplace(index(num(t, "VisualMeshIndex")), n.text);
    }
    for (auto &e : root.child("Controls").child("Sections").children)
        for (auto &n : e.child("NodeNames").children)
            assets.animated.emplace(e.child("MeshIndex").text.empty() ? 0 : index(num(e, "MeshIndex")), n.attr("Name"));
    for (auto &e : root.child("MaterialsAlphaEmissive").children)
        assets.emissive.insert(e.text.substr(0, e.text.find('=')));
    if (collectContacts)
        for (auto &point : root.child("GroundPoints").child("Points").children)
            if (!point.attr("SubmeshName").empty())
                assets.contacts[{point.attr("SubmeshName"), vertexIndex(point)}] = {};
    r.wheelRimsOutward = assets.isCar = car;

    auto &av=root.child("Avionics");
#include "src/vehicles/loading/radar.inl"
    for(auto &action:av.child("Actions").children){
        if(action.child("Active").text!="true")continue;
        auto &name=action.child("Name").text;
        bool attitude=name=="F14VDI_ATTD" || name=="VDI";
        if(!attitude && name!="F14HSD" && name!="HSD")continue;
        auto &args=action.child("Arguments").children;
        if(!args.empty()){
            double ms=number(args[0].text,"screen period (ms)");
            if(ms<=0)throw runtime_error("Invalid screen period for "+name);
            (attitude?r.attitudePeriod:r.headingPeriod)=ms*.001;
        }
        if(!attitude && args.size()>2){
            r.headingAspect=number(args[2].text,"HSD aspect");
            if(r.headingAspect<=0 || r.headingAspect>2)throw runtime_error("Invalid HSD aspect");
        }
        auto &materials=action.child("Materials").children;
        if(materials.empty())throw runtime_error("Missing display material for "+name);
        for(auto &material:materials)
            if(material.text.empty() || !assets.cruiserPanels.emplace(material.text,attitude?4:5).second)
                throw runtime_error("Invalid display material for "+name);
        (attitude?r.attitudeScreen:r.headingScreen)=true;
    }
    for(auto [key,id]:{pair{"RotorFlightScreen",4},pair{"RotorPowerScreen",5}}){
        auto label=av.attr(key);
        if(!label.empty())assets.cruiserPanels.emplace(label,id);
    }
    if(r.flcs.installed){
        for(auto &action:av.child("Actions").children)
            if(action.child("Name").text=="MFD" && action.child("Active").text=="true"){
                int side=index(num(action,"ID"));
                if(side>1)throw runtime_error("Invalid MFD ID");
                for(auto &material:action.child("Materials").children)
                    assets.cruiserPanels.emplace(material.text,4+side);
            }
    }
    if(model.raceta || (inspect && root.attr("FlightSystem")=="Raceta")){
        for(auto name:{"AirlockDoorLeft","AirlockDoorRight","RearDoor","RearDoorRamp"})
            assets.animated.emplace(0,name);
        assets.cruiser=true;
        for(auto &action:root.child("Avionics").child("Actions").children){
            if(action.child("Active").text!="true")continue;
            auto &name=action.child("Name").text;
            int slot=name=="RacetaMFD"?0:name=="RacetaNavMFD"?1:name=="AirlockController"?2:-1;
            if(slot<0)continue;
            for(auto &material:action.child("Materials").children)
                if(!assets.cruiserPanels.emplace(material.text,slot).second)
                    throw runtime_error("Duplicate Raceta display material "+material.text);
        }
    }else readEquipment(root, r, assets);
    if (platformSurfaces(root))
    {
        for(auto &node:root.child("ShipDetail").child("Nodes").children)
            assets.animated.emplace(assets.exterior,node.attr("Name"));
        for(auto &entry:root.child("ShipDetail").child("Visibility").children)
            if(entry.tag=="Group")assets.animated.emplace(assets.exterior,entry.attr("Name"));
        auto &handler = root.child("SurfaceHandler");
        for (auto &f : handler.child("Surfaces").children)
            assets.animated.emplace(assets.exterior, f.attr("SubmeshNodeName"));
        for (auto &g : handler.child("Groups").children)
            assets.animated.emplace(assets.exterior, g.child("SubmeshNodeName").text);
    }
    auto &lift=root.child("RoverBay");
    auto &mount=root.child("CargoMount");
    if(!mount.tag.empty()){
        auto name=mount.attr("Node");
        r.mountPod.kg=attr(mount,"MassKg");
        r.mountPod.carrier=fs::weakly_canonical(file.parent_path()/mount.attr("Carrier"));
        if(!assets.cruiser || name.empty() || !(r.mountPod.kg>0 && r.mountPod.kg<attr(root.child("Properties"),"Mass_Empty")*.45359237*.5))
            throw runtime_error("Invalid CargoMount");
        if(lift.tag.empty())assets.animated.emplace(assets.exterior,name);
        else if(name!=lift.attr("Replace"))throw runtime_error("Missing cargo replacement at CargoMount");
    }
    static constexpr const char* roles[]={"Deck","PortRamp","StarboardRamp","ForwardDoor","AftDoor","ForwardLock","AftLock"};
    if(!lift.tag.empty()){
        auto &bay=r.bay;
        bay.mesh=index(attr(lift,"Mesh"));
        bay.payload=lift.attr("Payload");
        bay.netMass=attr(lift,"NetKg");
        assets.replacedCargo=lift.attr("Replace");
        if(!assets.cruiser || lift.attr("Mechanism")!="Transverse" || bay.mesh<0 ||
           bay.mesh>=assets.bodyCount || bay.mesh==assets.exterior || assets.replacedCargo.empty() ||
           bay.payload.empty() || (!storePath(bay.payload) && bay.payload.find_first_of("/\\:")!=string::npos) || bay.payload=="." || bay.payload==".." ||
           !(bay.netMass>=0 && bay.netMass<=3000))
            throw runtime_error("Invalid RoverBay definition");
        for(auto role:roles){
            auto name=lift.attr(role);
            if(name.empty() || !assets.animated.emplace(bay.mesh,name).second)
                throw runtime_error(string("Invalid RoverBay role ")+role);
        }
    }
#include "src/vehicles/loading/lens_bindings.inl"
#include "src/vehicles/loading/cruiser_emitters.inl"
    if (embedded)
    {
        r.folder = package;
        assets.inspect = false;
        readIndex(r, assets);
    }
    else if (physicsOnly)
    {
        Baker geometry{r, assets};
        for (int i = 0; i < assets.bodyCount; i++)
            geometry.mesh(i, assets.files[i], true);
    }
    else
        prepare(r, assets);
    if(auto &c=r.car.cluster;c.installed){
        for(size_t i=0;i<c.names.size();++i){
            auto node=assets.ids.find({0,c.names[i]});
            if(node==assets.ids.end())throw runtime_error("Unknown CarCluster node "+c.names[i]);
            c.ids[i]=node->second;
        }
    }
    if(r.mountPod.kg>0&&r.bay.mesh<0){
        auto it=assets.ids.find({assets.exterior,mount.attr("Node")});
        if(it==assets.ids.end())throw runtime_error("Unknown CargoMount node");
        r.mountPod.node=it->second;
    }
    if(r.bay.mesh>=0){
        for(int i=0;i<7;++i){
            auto it=assets.ids.find({r.bay.mesh,lift.attr(roles[i])});
            if(it==assets.ids.end())throw runtime_error(string("Missing RoverBay node ")+roles[i]);
            r.bay.nodes[i]=it->second;
        }
    }
    loadDeck(root, r, assets);
    for (auto &b : r.batches)
    {
        b.range =
            b.mesh >= r.bodyCount ? 200 : .3048 * number(meshes.at(b.mesh).attr("ViewRange", "10000"), "ViewRange");
        b.minRange = b.mesh >= r.bodyCount ? -1 : minRanges.at(b.mesh);
    }
    for (size_t i = 0; i < wheels.size(); i++)
    {
        auto &w = wheels[i];
        bool fixed = w.attr("ParentObject").empty();
        if (!fixed && !assets.ids.count({exterior, w.attr("ParentObject")}))
            throw runtime_error("Missing wheel parent " + w.attr("ParentObject"));
        r.parent[i] = fixed ? -1 : assets.ids.at({exterior, w.attr("ParentObject")});
        // Optional lower piston/fork, in the same bind space as the wheel.
        auto lower = w.attr("SuspensionNode");
        if (!lower.empty())
        {
            auto it = assets.ids.find({exterior, lower});
            if (it == assets.ids.end())
                throw runtime_error("Missing suspension node " + lower);
            auto &node = r.nodes.at(it->second);
            if (node.parent != r.parent[i] || node.suspensionWheel >= 0)
                throw runtime_error("Invalid suspension parent or duplicate binding for " + lower);
            node.suspensionWheel = int(i);
        }
        if (w.attr("CenterOnRetract") == "true" && w.attr("Steer") == "true")
            r.centerSteeringOnRetract = true;
        r.width[i] = attr(w, "Width") * .0254;
        auto &wheel = s.wheels.emplace_back();
        wheel.axleOffset = -number(w.attr("Offset", "0"), "Offset") * .3048;
        wheel.mount =
            (fixed ? V{} : r.nodes.at(r.parent[i]).pivot) + position(w.child("Position")) + Y * wheel.axleOffset;
        if (car)
        {
            wheel.maxBrake = num(w, "BrakeMainMax");
            wheel.rolling = num(w, "RollingResistance");
        }
        wheel.radius = attr(w, "Radius") * .0254;
        const auto &rotation = w.child("Alignment");
        auto degrees = [&](string axis) { return number(rotation.attr(axis, "0"), axis) * rad; };
        wheel.alignment = Q::rotation(Z * degrees("Z")) * Q::rotation(Y * degrees("Y")) * Q::rotation(X * degrees("X"));
        wheel.steers = w.attr("Steer") == "true";
        wheel.coordinated=!w.attr("SteerRatio").empty();
        if(wheel.coordinated){
            wheel.axleRatio=attr(w,"SteerRatio");
            if(abs(wheel.axleRatio)>1)throw runtime_error("Invalid wheel steering ratio");
        }
        wheel.driven = w.attr("Drive") == "true";
        wheel.corneringSlope=number(w.attr("CorneringSlope","7"),"CorneringSlope");
        wheel.taxiCornering=number(w.attr("TaxiCornering","1.35"),"TaxiCornering");
        if(wheel.taxiCornering<=0)throw runtime_error("Invalid taxi cornering coefficient");
        wheel.brakeGripLimit=number(w.attr("BrakeGripLimit","0"),"BrakeGripLimit");
        if(wheel.brakeGripLimit<0 || wheel.brakeGripLimit>1)throw runtime_error("Invalid brake grip limit");
        if (wheel.corneringSlope<=0) throw runtime_error("Invalid tire cornering slope");
        wheel.spring = num(w, "SuspensionStiffness");
        wheel.damper = num(w, "SuspensionDamping");
        if (min(wheel.radius, r.width[i]) <= 0)
            throw runtime_error("Invalid wheel dimensions");
    }
    s.bodyRadius = max(.1, assets.radius);
    return assets;
}
} // namespace legacy
} // namespace fleet
