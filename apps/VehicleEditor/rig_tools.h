#pragma once
#include "operations.h"
namespace studio
{

constexpr const wchar_t *pageNames[] = {L"Parts", L"Nodes", L"Sections", L"Groups", L"Actuators"};
constexpr const wchar_t *rigPaths[] = {L"", L"", L"Controls/Sections", L"Controls/Groups", L"Avionics/Actuators"};
wstring nameKey(int page)
{
    return page == Actuators ? L"Name" : L"@Name";
}
wstring controlName(Node n, int page)
{
    return text(n, nameKey(page));
}
vector<Node> entries(Document &d, int page)
{
    vector<Node> result;
    if (d.doc && page >= Sections)
    {
        auto list = d.root()->selectNodes((wstring(rigPaths[page]) + L"/*").c_str());
        for (long i = 0; i < list->length; i++)
            result.push_back(list->item[i]);
    }
    return result;
}
void references(Document &d, int page, const wstring &name, const wstring &replacement)
{
    if (name.empty() || name == replacement)
        return;
    const wchar_t *query =
        page == Sections ? L"Controls/Groups/*/Sections/*/@SectionName"
        : page == Groups
            ? L"Avionics/Actuators/*/Groups/string | Avionics/Inputs/*/Groups/string | "
              L"StartupProfiles/*/Groups/*/@Name | Avionics/Actions/*/Data/string"
            : L"Avionics/Actuators/*/*[starts-with(Name,'Actuator')]/Arguments/string | "
              L"Commands/Cmds//*[contains(@Onpress,'Actuator') or contains(@Onheld,'Actuator')]/Arguments/string | "
              L"Commands/Cmds/*[contains(@Onpress,'Actuator') or contains(@Onheld,'Actuator')]/Arguments/string | "
              L"Commands//Arguments[../@Function='ToggleActuator']/string | "
              L"InputActions/Action[@Function='ToggleActuator']/@Target";
    auto refs = d.root()->selectNodes(query);
    for (long j = 0; j < refs->length; j++)
    {
        Node ref = refs->item[j];
        if (str(ref->text) != name)
            continue;
        if (replacement.empty())
            throw runtime_error("Referenced control. Unlink it before deleting or clearing its name.");
        ref->text = replacement.c_str();
    }
}
Node createControl(Document &d, int page, int node, Node copy = {})
{
    auto &rig = *d.model.native;
    wstring name, xml;
    if (copy)
        name = controlName(copy, page) + L" copy";
    else if (page == Sections)
    {
        if (node < 0)
            throw runtime_error("Select an FBX node on the Nodes tab first.");
        auto &n = rig.nodes.at(node);
        if (n.mesh >= rig.bodyCount || n.name.empty())
            throw runtime_error("Select a named body node. Wheel assets are shared instances.");
        if (count_if(rig.nodes.begin(), rig.nodes.end(),
                     [&](auto &other) { return other.mesh == n.mesh && other.name == n.name; }) != 1)
            throw runtime_error("This node name is ambiguous in its FBX.");
        name = wide(n.name);
        xml =
            LR"(<XMLAxisSection Name=""><InputRangeFilter>false</InputRangeFilter><InputRangeLow>-1</InputRangeLow><InputRangeHigh>1</InputRangeHigh><Gain>30</Gain><Exponent>1</Exponent><PreOffset>0</PreOffset><Scale>1</Scale><Offset>0</Offset><Max>180</Max><Min>-180</Min><SpeedScale>1</SpeedScale><Squared>false</Squared><Affects><Target>None</Target><Item>NA</Item><Axis>NA</Axis><MotorIndex>-1</MotorIndex><Index>0</Index><SubIndex>0</SubIndex><Scaler>1</Scaler><Offset>0</Offset><TargetName/><Disabled>true</Disabled></Affects><Inertia>0</Inertia><Damping>0</Damping><NodeNames><XMLSectionNodeName Name=""/></NodeNames><Behavior>Rotate</Behavior><Scaler>1</Scaler><RotationType>XAxis</RotationType><MeshIndex>0</MeshIndex><Stairstep><Active>false</Active><Percent>0.9</Percent><Steps>10</Steps></Stairstep><Floor>0</Floor></XMLAxisSection>)";
    }
    else if (page == Groups)
    {
        name = L"New group";
        xml =
            LR"(<XMLAxisGroup Name="" Source="None" SourceIndex="0" ControllerID="-1" Exponent="1"><Sections/><OperatorPosition/></XMLAxisGroup>)";
    }
    else
    {
        name = L"New actuator";
        xml =
            LR"(<XMLActuator Closevalue="0" Openvalue="1" Value="0" Rate="1"><Steps/><Groups/><OnOpened><Name/><Arguments/></OnOpened><OnClosed><Name/><Arguments/></OnClosed><OnStepped><Name/><Arguments/></OnStepped><Name/></XMLActuator>)";
    }
    set<wstring> used;
    for (auto n : entries(d, page))
        used.insert(controlName(n, page));
    auto base = name;
    for (int i = 2; used.count(name); i++)
        name = base + L" " + to_wstring(i);
    Node item;
    if (copy)
        item = copy->cloneNode(VARIANT_TRUE);
    else
        item = parse(xml)->documentElement;
    setText(item, nameKey(page), name);
    if (page == Sections && !copy)
    {
        auto &n = rig.nodes.at(node);
        setText(item, L"NodeNames/XMLSectionNodeName/@Name", wide(n.name));
        setText(item, L"MeshIndex", to_wstring(n.mesh));
    }
    auto parent = ensure(d.root(), rigPaths[page]);
    parent->appendChild(d.doc->createTextNode(L"\r\n      "));
    return parent->appendChild(item);
}
void membership(Node parent, int page, const wstring &name, bool add)
{
    auto container = ensure(parent, page == Groups ? L"Sections" : L"Groups");
    auto list = container->selectNodes(L"*");
    for (long j = 0; j < list->length; j++)
    {
        Node child = list->item[j];
        if ((page == Groups ? text(child, L"@SectionName") : str(child->text)) != name)
            continue;
        if (!add)
            container->removeChild(child);
        return;
    }
    if (!add)
        throw runtime_error("The selected member is not linked.");
    Node child = parent->ownerDocument->createElement(page == Groups ? L"XMLAxisGroupSections" : L"string");
    if (page == Groups)
    {
        setText(child, L"@SectionName", name);
        setText(child, L"@Scaler", L"1");
        setText(child, L"@Relative", L"false");
    }
    else
        child->text = name.c_str();
    container->appendChild(child);
}
struct Bounds
{
    V lo{1e20, 1e20, 1e20}, hi{-1e20, -1e20, -1e20};
    void include(V v)
    {
        lo = {min(lo.x, v.x), min(lo.y, v.y), min(lo.z, v.z)};
        hi = {max(hi.x, v.x), max(hi.y, v.y), max(hi.z, v.z)};
    }
    bool valid() const
    {
        return lo.x <= hi.x;
    }
};
Bounds nodeBounds(Document &d, int id)
{
    Bounds bounds;
    auto &rig = *d.model.native;
    for (auto &batch : rig.batches)
    {
        int i = batch.node;
        while (i >= 0 && i != id)
            i = rig.nodes.at(i).parent;
        if (i < 0)
            continue;
        for (UINT j = batch.first; j < batch.first + batch.count; j++)
        {
            auto &v = d.triangles.at(j);
            bounds.include({v.x, v.y, v.z});
        }
    }
    return bounds;
}
} // namespace studio
