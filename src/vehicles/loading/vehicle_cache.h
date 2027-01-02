#pragma once
#include "src/rendering/vehicles/native_mesh.h"
#include "cache_retention.h"
namespace fleet::legacy
{
// Include the bind list but exclude physics and controls that do not change mesh ownership.
inline fs::path cachePath(const Assets &a, const Rig &rig)
{
    uint64_t hash = 14695981039346656037ull;
    auto add = [&](string s) {
        for (unsigned char c : s)
            hash = (hash ^ c) * 1099511628211ull;
        hash *= 1099511628211ull;
    };
    add(rig.flcs.installed?"f16-displays-2":"glazing-2");
    for(auto &[name,slot]:a.cruiserPanels)add("raceta-panel-v2:"+to_string(slot)+":"+name);
    if(rig.radar)for(auto &screen:{rig.radar->ddd,rig.radar->tid})
        if(screen.period)add("scope-uv-1:"+to_string(screen.turns)+":"+to_string(screen.trim));
    for(auto &[name,profile]:a.glazing)add(to_string(profile)+":"+name);
    ostringstream glassKey;
    glassKey<<setprecision(9)<<a.glassReflection<<" "<<a.glassRoughness<<" "<<a.glassAbsorption<<" "<<a.gaugeReflection;
    add(glassKey.str());
    for(auto &key:a.emitterKeys)add("cruiser-diffuser-1:"+key);
    if(!a.replacedCargo.empty())add("replace-cargo-1:"+a.replacedCargo);
    for(auto &cut:a.cuts){
        ostringstream key;key<<"wing-cut-v3 "<<quoted(cut.id)<<" "<<cut.mesh<<" "<<setprecision(17)<<cut.y<<" "<<cut.detail;
        if(!cut.sweep.empty()||!cut.slat.empty())key<<" moving-v1 "<<quoted(cut.sweep)<<" "<<quoted(cut.slat);
        add(key.str());
    }
    add("combiner-1");
    add(rig.optic.surface);
    add(to_string(rig.optic.material));
    add(a.normalFormat);
    if(a.companionORM)add("companion-orm-8");
    if(a.companionORM && !a.emissive.empty())add("emissive-orm-1");
    add(a.inspect ? "hierarchy-1" : "native-7");
    add(to_string(a.exterior));
    for(auto &t:a.transforms){
        ostringstream key;
        key<<setprecision(17)<<t.scale;
        for(V v:{t.offset,t.rotation.rotate(X),t.rotation.rotate(Y)})
            key<<" "<<v.x<<" "<<v.y<<" "<<v.z;
        add(key.str());
    }
    if(!a.contacts.empty())add(a.isCar?"car-contact-4":"contact-3");
    for(auto &[key,v]:a.contacts){add(key.first);add(to_string(key.second));}
    for (auto &[id, v] : a.anchors)
    {
        add(to_string(id));
        add(to_string(v.x));
        add(to_string(v.y));
        add(to_string(v.z));
    }
    add(to_string(a.bodyCount));
    for (auto &file : a.files)
        add(fs::canonical(file).generic_string());
    if(!a.inspect) for (auto &[i, name] : a.animated)
    {
        add(to_string(i));
        add(name);
    }
    for (auto &[material, slot] : a.lenses)
        add("lens:" + to_string(slot) + ":" + material);
    for (const auto &l:a.covers) {
        ostringstream key;
        key<<setprecision(17)<<"cover-4 "<<a.exterior<<" "<<l.slot<<" "<<quoted(l.object)<<" "
           <<quoted(l.owner)<<" "<<quoted(l.duplicate)<<" "<<l.tint.x<<" "<<l.tint.y<<" "<<l.tint.z<<" "<<l.radius;
        if (l.radius) key<<" "<<l.at.x<<" "<<l.at.y<<" "<<l.at.z;
        for (auto [lo,hi]:l.faces) key<<" "<<lo<<"-"<<hi;
        add(key.str());
    }
    for (auto &name : a.emissive)
        add(name);
    set<fs::path> inputs;
    auto scan = [&](fs::path dir) {
        if (fs::is_directory(dir))
            for (auto &e : fs::directory_iterator(dir))
                if (e.is_regular_file())
                {
                    auto ext = e.path().extension().wstring();
                    for (auto suffix :
                         {L".jpg", L".jpeg", L"._jpg", L".png", L".bmp", L".tif", L".tiff", L".dds", L".gif"})
                        if (!_wcsicmp(ext.c_str(), suffix))
                            inputs.insert(e.path());
                }
    };
    if (a.isCar)
    {
        add("car-1");
        for(auto &m:a.dimmers)add(m);
    }
    for (auto &[name, slot] : a.displays)
    {
        add("display-4");
        add(name);
        add(to_string(slot));
    }
    for (auto &folder:a.liveryFolders){
        add("livery:" + folder.generic_string());
        if (!folder.empty()) scan(folder);
    }
    scan(a.files.front().parent_path());
    scan(a.files.front().parent_path() / "textures");
    scan(a.files.front().parent_path() / "textures" / "Interior");
    for (auto file : a.files)
    {
        inputs.insert(file);
        scan(file.replace_extension(".fbm"));
    }
    for (auto &p : inputs)
    {
        add(p.generic_string());
        add(to_string(fs::file_size(p)));
        add(to_string(fs::last_write_time(p).time_since_epoch().count()));
    }
    return fs::path("build/vehicle-cache") / to_string(hash);
}
inline void saveIndex(Rig &r, Assets &a)
{
    auto out = output(r.folder / "index.txt");
    out << setprecision(17) << a.span << " " << a.radius << " " << r.images.size() << "\n";
    for (auto &i : r.images)
        out << i.width << " " << i.height << " " << i.levels << "\n";
    out << r.normalImages.size() << "\n";
    for (auto &i : r.normalImages)
        out << i.width << " " << i.height << " " << i.levels << "\n";
    out << r.nodes.size() << "\n";
    for (size_t id=0; id<r.nodes.size(); ++id)
    {
        auto &n = r.nodes.at(id);
        if(a.inspect) out<<n.faces<<" "<<n.vertices<<" ";
        out << id << " " << n.mesh << " " << quoted(n.name) << " " << n.parent;
        auto write = [&](V v) { out << " " << v.x << " " << v.y << " " << v.z; };
        write(n.pivot);
        for (auto v : n.axis)
            write(v);
        out << "\n";
    }
    out << r.batches.size() << "\n";
    for (auto &b : r.batches)
        out << b.mesh << " " << b.node << " " << b.glass << " " << b.first << " " << b.count << " " << b.combiner << "\n";
    for(auto &[key,v]:a.contacts)out<<v.x<<" "<<v.y<<" "<<v.z<<"\n";
    if (!a.displays.empty())
        for (auto v : r.car.mirrorCenter)
            out << v.x << " " << v.y << " " << v.z << "\n";
    out.close();
}
inline void readIndex(Rig &r, Assets &a)
{
    auto in = resource::stream(r.folder / "index.txt");
    in.exceptions(ios::failbit | ios::badbit);
    auto check = [](bool ok) {
        if (!ok)
            throw runtime_error("Invalid vehicle cache");
    };
    auto count = [&](unsigned limit) {
        unsigned n;
        in >> n;
        check(n <= limit);
        return n;
    };
    in >> a.span >> a.radius;
    r.images.resize(count(96));
    int slot = 0;
    for (auto &i : r.images)
    {
        in >> i.width >> i.height >> i.levels;
        check(i.width > 0 && i.height > 0 && i.width <= 4096 && i.height <= 4096 && i.levels >= 1 && i.levels <= 10);
        size_t size = 0;
        for (int j = 0; j < i.levels; j++)
            size += 4 * max(1, i.width >> j) * max(1, i.height >> j);
        check(resource::size(r.folder / ("paint" + to_string(slot++) + ".rgba")) == size);
    }
    r.normalImages.resize(count(32));
    slot = 0;
    for (auto &i : r.normalImages)
    {
        in >> i.width >> i.height >> i.levels;
        check(i.width > 0 && i.height > 0 && i.width <= 4096 && i.height <= 4096 && i.levels >= 1 && i.levels <= 10);
        bool bc5 = !(i.width % 4 || i.height % 4);
        size_t size = 0;
        for (int j = 0; j < i.levels; ++j)
        {
            int w = max(1, i.width >> j), h = max(1, i.height >> j);
            size += bc5 ? 16 * ((w+3)/4) * ((h+3)/4) : 2*w*h;
        }
        check(resource::size(r.folder / ("normal" + to_string(slot++) + ".rg")) == size);
    }
    r.nodes.resize(count(10000));
    for (size_t k = 0; k < r.nodes.size(); k++)
    {
        int id, i;
        size_t faces=0,vertices=0;
        if(a.inspect) in>>faces>>vertices;
        in >> id >> i;
        auto &n = r.nodes.at(id);
        n.mesh=i; n.faces=faces; n.vertices=vertices;
        in >> quoted(n.name) >> n.parent;
        check(n.parent >= -1 && n.parent < id);
        a.ids.emplace(Binding{i,n.name},id);
        auto read = [&](V &v) { in >> v.x >> v.y >> v.z; };
        read(n.pivot);
        for (auto &v : n.axis)
            read(v);
    }
    r.batches.resize(count(100000));
    uint64_t vertices = 0;
    for (auto &b : r.batches)
    {
        in >> b.mesh >> b.node >> b.glass >> b.first >> b.count >> b.combiner;
        check(b.first == vertices && b.count % 3 == 0 && (b.node >= -1 || (b.node == -2 && b.mesh >= r.bodyCount)) && b.node < int(r.nodes.size()));
        vertices += b.count;
    }
    check(vertices * 48 == resource::size(r.folder / "geometry.bin"));
    for(auto &[key,v]:a.contacts)in>>v.x>>v.y>>v.z;
    if (!a.displays.empty())
        for (auto &v : r.car.mirrorCenter)
            in >> v.x >> v.y >> v.z;
}
inline void prepare(Rig &r, Assets &a)
{
    auto dest = cachePath(a,r);
    bool loaded = false;
    r.cachePin = cache::pin(dest);
    if (r.cachePin || fs::exists(dest))
    {
        r.folder = dest;
        try
        {
            readIndex(r, a);
            loaded = true;
        }
        catch (const exception &e)
        {
            cerr << "Rebuilding " << dest << " after cache read failure: " << e.what() << endl;
            r.cachePin.reset();
            fs::rename(dest, dest.string() + ".invalid-" + to_string(GetTickCount64()));
            r.nodes.clear();r.batches.clear();r.images.clear();r.normalImages.clear();a.radius=0;
            a.ids.clear();
        }
    }
    if (!loaded)
    {
        r.folder = dest.string() + "-" + to_string(GetCurrentProcessId()) + "-" + to_string(GetTickCount64());
        if (!fs::create_directories(r.folder))
            throw runtime_error("Cannot create private mesh staging folder");
        try
        {
            struct ComScope
            {
                HRESULT hr = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
                ~ComScope()
                {
                    if (SUCCEEDED(hr))
                        CoUninitialize();
                }
            } scope;
            Baker{r, a}.bake();
            saveIndex(r, a);
            error_code ec;
            fs::rename(r.folder, dest, ec);
            if (ec)
            {
                if (!fs::exists(dest))
                    throw runtime_error("Cannot publish vehicle cache: " + ec.message());
                fs::remove_all(r.folder);
            }
        }
        catch (...)
        {
            error_code ec;
            fs::remove_all(r.folder, ec);
            throw;
        }
        r.folder = dest;
        r.cachePin = cache::pin(dest);
    }
    // Touch the directory only, leaving the index and all cooked files immutable.
    std::error_code ignored;
    fs::last_write_time(dest, fs::file_time_type::clock::now(), ignored);
    cache::maintain(dest, !loaded);
}
} // namespace fleet::legacy
