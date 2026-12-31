#pragma once
#include "loading/vehicle_definition.h"
namespace fleet
{
struct StartInfo
{
    bool ground = false;
    string category, displayName;
    vector<string> names, liveries;
    map<string,string> descriptions;
    map<string, string> environments;
    bool onGround(string profile) const
    {
        auto it = environments.find(profile);
        return it == environments.end() || it->second.empty() ? ground : it->second == "Ground";
    }
};
inline StartInfo startInfo(const pilot::Element &root,const string &id)
{
    StartInfo info;
    info.displayName = root.attr("Name", id);
    info.category = root.attr("Category", "Other");
    for (auto &mesh : root.child("MeshList").children)
        for (auto &item : mesh.child("Liveries").child("Liveries").children){
            auto name=item.attr("Name");
            if (!name.empty() && info.descriptions.emplace(name,item.child("Description").text).second)
                info.liveries.push_back(name);
        }
    auto &aero = root.child("Aerodynamics");
    info.ground = aero.child("Airfoils").children.empty() || !aero.child("Rotors").children.empty();
    for (auto &p : root.child("StartupProfiles").children)
    {
        string name = p.attr("Name"), env = p.attr("Environment");
        if (env.empty() && (name == "Ready for Takeoff" || name == "Parked" || name == "Cold and Dark"))
            env = "Ground";
        if (env.empty() && name == "Fast and Clean")
            env = "Airborne";
        if (p.attr("Default") == "true" && !env.empty())
            info.ground = env == "Ground";
        info.names.push_back(name);
        info.environments[name] = env;
    }
    return info;
}
inline StartInfo startInfo(const string &id)
{
    fs::path path = fs::path("vehicles") / id;
    if (!fs::is_regular_file(path))
    {
        auto files = definitions(path);
        if (files.empty())
            return {};
        path = files.front();
    }
    return startInfo(resolvedVehicle(path),id);
}
} // namespace fleet
