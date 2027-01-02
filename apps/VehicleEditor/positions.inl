// Spatial bindings for the hierarchy. Keep this list scoped to known point
// fields. An XYZ triple can also be an angle, extent, inertia or direction.
int positionIndex(Node selected) const
{
    if (!selected) return -1;
    auto name = str(selected->nodeName);
    bool axis = name == L"X" || name == L"Y" || name == L"Z";
    if (axis) selected = selected->parentNode;
    // The first vertex of a light array is also the array's group handle.
    // An explicit vertex selection moves only that one vertex.
    for (int i = int(items.size()); i-- > 0;)
        if (items[i].coordinate == selected) return i;
    // The component's primary position wins when multiple fields share a
    // parent (e.g. operator Location and VRLocation, or both wire anchors).
    if (!axis)
        for (int i = 0; i < int(items.size()); ++i)
            if (items[i].node == selected) return i;
    return -1;
}

void appendPositions(vector<Item> &result, const fleet::Rig &rig, const fleet::legacy::E &weapons) const
{
    map<wstring,int> stations;
    auto &missiles = weapons.child("Missiles").children;
    for (size_t i = 0; i < rig.stores.size(); ++i)
        stations.emplace(wide(missiles.at(i).attr("MountName")), int(i));

    int points = 0, mounts = 0;
    auto bind = [&](const wchar_t *path, bool weapon = false) {
        auto list = root()->selectNodes(path);
        for (long i = 0; i < list->length; ++i)
        {
            Node field = list->item[i];
            Node owner = field->parentNode;
            if (!get(field,L"X") || !get(field,L"Y") || !get(field,L"Z")) continue;
            Item a{owner,weapon ? Mount : Spatial,weapon ? mounts++ : points++};
            a.coordinate = field;
            a.pos = body(xyz(field));
            auto name = text(owner,L"@Name");
            if (name.empty()) name = str(owner->nodeName);
            a.label = name + L" / " + str(field->nodeName);
            if (auto it = stations.find(name); weapon && it != stations.end())
            {
                a.storeIndex = it->second;
                if (auto o=get(owner,L"Orientation")){
                    auto v=xyz(o);
                    a.angles={v.z,-v.x,-v.y};
                }
                a.label += L" (" + wide(rig.stores[a.storeIndex].label) + L")";
            }
            result.push_back(move(a));
        }
    };
    bind(L"Weapons/MountPoints/XMLMountPoint/Location",true);
    for (auto path : {
        L"Stores/MountPoints/XMLMountPoint/Location",
        L"MeshList/XMLMeshLOD/Offset",
        L"Interior/OperatorPositions/XMLOperatorPosition/VRLocation",
        L"Interior/Panels/XMLInstrumentPanel/Location",
        L"Motors/Motors/XMLMotor/Position",
        L"Motors/Motors/XMLMotor/Nozzles/XMLJetNozzle/PlumePosition",
        L"Aerodynamics/Airfoils/XMLAirfoil/RotationPos",
        L"Aerodynamics/ParasiteBodies/XMLParasiteBody/Position",
        L"Aerodynamics/Rotors/XMLRotor/Position",
        L"Hydrodynamics/HullSections/XMLHullSection/Position",
        L"Controls/Sections/XMLAxisSection/CenterPoint",
        L"SurfaceHandler/WalkWallGroups/XMLWalkWallGroup/Points/XMLWalkWallPoint/Position",
        L"Colliders/Nodes/XMLColliderNode/Center",
        L"Extras/ArresterHook/Position",
        L"Extras/Transmitters/XMLTransmitter/RelativePosition",
        L"Extras/LaunchHook/Position",
        L"Extras/Catapults/XMLCatapult/LaunchPosition",
        L"Extras/ArresterWires/XMLArresterWire/Anchor1",
        L"Extras/ArresterWires/XMLArresterWire/Anchor2",
        L"Lights/LightArrays/XMLLightArray[not(@Node) or @Node='']/Vertices[Vector3[2]]/Vector3"
    }) bind(path);

    // These fixture attributes are in forward/left/up metres. Their parent
    // element must be retained because MSXML attributes have no parentNode.
    auto lights = root()->selectNodes(L"Lights/AircraftLight[@At]");
    for (long i = 0; i < lights->length; ++i)
    {
        Node n = lights->item[i];
        Item a{n,Spatial,points++};
        a.coordinate = get(n,L"@At");
        wistringstream fields(str(a.coordinate->text));
        wstring extra;
        if (!(fields >> a.pos.x >> a.pos.y >> a.pos.z) || fields >> extra || !isfinite(a.pos.dot(a.pos)))
            continue;
        a.label = text(n,L"@Role") + L" / At";
        result.push_back(move(a));
    }
}
