#pragma once
#include "third_party/ufbx/ufbx.h"
#include <set>
#include <wincodec.h>
namespace fleet::legacy
{
using Binding = pair<int, string>;
struct Assets
{
    bool cruiser=false;
    string replacedCargo;
    bool cargoMatched=false;
    bool companionORM=false;
    map<string,int> cruiserPanels;
    struct EmitterRegion {
        int slot;
        V low, high, tint, shift, pivot;
        Q turn;
        bool found=false;
    };
    map<pair<int,string>,vector<EmitterRegion>> emitters;
    map<Binding, Binding> mounts;
    vector<string> emitterKeys;
    string normalFormat = "Auto";
    // Baked into transparent vertex color. RGB = reflection scale, roughness scale, absorption.
    map<string,int> glazing;
    float glassReflection=1, glassRoughness=1, glassAbsorption=.009f, gaugeReflection=1;
    int bodyCount = 0, exterior=0;
    struct Transform { double scale=1; V offset; Q rotation;
        V point(V v)const{return rotation.rotate(v*scale)+offset;}
    };
    vector<Transform> transforms;
    double radius=0;
    map<int, V> anchors;
    vector<fs::path> files, liveryFolders;
    set<Binding> animated;
    set<string> emissive;
    map<string, int> displays;
    set<string> dimmers;
    map<string,int> lenses;
    struct LensBinding {
        int slot;
        V tint, at;
        string object, owner, duplicate;
        vector<pair<unsigned,unsigned>> faces;
        double radius=0;
        bool found=false;
    };
    vector<LensBinding> covers;
    map<string,vector<size_t>> lensObjects;
    map<string,string> duplicates;
    vector<int> lightSlots;
    struct Cut {string id;int mesh;double y;int detail;string sweep,slat;};
    vector<Cut> cuts;
    bool isCar = false, inspect = false;
    map<Binding, int> ids;
    map<pair<string,int>,V> contacts;
    double span = 0;
};
struct Vertex
{
    float x, y, z, nx, ny, nz, u, v;
    array<float, 4> color;
};
static_assert(sizeof(Vertex) == 48);
inline V vec(ufbx_vec3 p)
{
    return {p.x, p.y, p.z};
}
inline ofstream output(fs::path path)
{
    ofstream out;
    out.exceptions(ios::failbit | ios::badbit);
    out.open(path, ios::binary);
    return out;
}
#include "lens_patch.inl"
struct Baker
{
    Rig &r;
    Assets &assets;
    map<fs::path, int> colorsByPath, normalsByPath;
#include "normal_maps.inl"
    map<tuple<bool, int, int, bool>, vector<Vertex>> batches;
    ComPtr<IWICImagingFactory> factory;
    int texture(fs::path path, bool normal=false,bool orm=false)
    {
        auto &slots = normal ? normalsByPath : colorsByPath;
        path = fs::canonical(path);
        if (auto it = slots.find(path); it != slots.end())
            return it->second;
        int id = int(slots.size());
        if (id >= (normal ? 32 : 96))
            throw runtime_error("Vehicle texture limit exceeded");

        ComPtr<IWICBitmapDecoder> decoder;
        if (FAILED(factory->CreateDecoderFromFilename(path.c_str(), nullptr, GENERIC_READ, WICDecodeMetadataCacheOnLoad,
                                                      &decoder)))
            throw runtime_error("Cannot decode " + path.string());
        ComPtr<IWICBitmapFrameDecode> frame;
        DX(decoder->GetFrame(0, &frame));
        ComPtr<IWICFormatConverter> rgba;
        DX(factory->CreateFormatConverter(&rgba));
        DX(rgba->Initialize(frame.Get(), GUID_WICPixelFormat32bppRGBA, WICBitmapDitherTypeNone, nullptr, 0,
                            WICBitmapPaletteTypeCustom));
        UINT w, h;
        DX(rgba->GetSize(&w, &h));
        if (!w || !h || uint64_t(w) * h > 16384ull * 16384)
            throw runtime_error("Invalid texture dimensions " + path.string());
        auto out = output(r.folder / (normal ? "normal"+to_string(id)+".rg" : "paint"+to_string(id)+".rgba"));
        auto stem=lowerStem(path);
        // Stored texture V runs downward. Blender normals are +Y up.
        bool directX=assets.normalFormat=="DirectX" || (assets.normalFormat=="Auto" &&
                      (stem.ends_with(L"_dx") || stem.ends_with(L"_normaldx")));
        // Alpha stores emissive intensity. WIC scaling would premultiply and discard unlit RGB.
        vector<BYTE> pixels(size_t(w) * h * 4);
        DX(rgba->CopyPixels(nullptr, w * 4, UINT(pixels.size()), pixels.data()));
        // The color array is sRGB. Encode linear occlusion, roughness and
        // metalness so the hardware sampling step returns linear channels.
        if(orm){
            BYTE transfer[256];
            for(int j=0;j<256;j++){
                double x=j/255.;
                transfer[j]=BYTE(round(255*(x<=.0031308?12.92*x:1.055*pow(x,1./2.4)-.055)));
            }
            for(size_t j=0;j<pixels.size();j+=4)
                for(int k=0;k<3;k++)pixels[j+k]=transfer[pixels[j+k]];
        }
        Rig::Image info{};
        for (;;)
        {
            if (max(w, h) <= 4096)
            {
                if (!info.levels)
                    info = {int(w), int(h), 0};
                if (normal)
                    writeNormals(out,pixels,w,h,!(info.width%4 || info.height%4),!directX);
                else
                    out.write((char *)pixels.data(), w * h * 4);
                if (++info.levels == 10 || max(w, h) == 1)
                    break;
            }
            UINT dw = max(1u, w / 2), dh = max(1u, h / 2);
            for (UINT y = 0; y < dh; y++)
                for (UINT x = 0; x < dw; x++)
                    for (UINT c = 0; c < 4; c++)
                    {
                        auto p = pixels.data() + 4 * (2 * y * w + 2 * x) + c;
                        UINT a = w > 1 ? 4 : 0, b = h > 1 ? 4 * w : 0;
                        pixels[4 * (y * dw + x) + c] = BYTE((p[0] + p[a] + p[b] + p[a + b] + 2) / 4);
                    }
            w = dw;
            h = dh;
        }
        out.close();
        (normal ? r.normalImages : r.images).push_back(info);
        slots[path]=id;
        return id;
    }
    array<float, 4> material(ufbx_material *m, fs::path file,int meshIndex)
    {
        if(assets.companionORM && string_view(m->name.data)=="ShipTrafficPlot")return {0,0,0,-46};
        if(assets.companionORM && string_view(m->name.data)=="FlagPlot")return {0,0,0,-51};
        if(assets.companionORM && string_view(m->name.data)=="IslandOps")return {0,0,0,-48};
        if(assets.companionORM && string_view(m->name.data)=="DeckBoard")return {0,0,0,-49};
        if(assets.companionORM && string_view(m->name.data)=="HangarBoard")return {0,0,0,-50};
        if(assets.companionORM && string_view(m->name.data)=="ShipNavDisplay")return {0,0,0,-47};
        if(auto it=assets.cruiserPanels.find(m->name.data);it!=assets.cruiserPanels.end())
            return {0,0,0,float(-40-it->second)};
        if (assets.displays.count(m->name.data))
            return {0, 0, 0, float(64 + assets.displays.at(m->name.data))};
        auto c = m->fbx.diffuse_color.value_vec3;
        auto normal = m->fbx.normal_map.texture;
        if (!normal) normal = m->pbr.normal_map.texture;
        auto t = m->fbx.diffuse_color.texture;
        if (!t) t = m->pbr.base_color.texture;
        if (!t && !normal && m->textures.count)
            t = m->textures.data[0].texture;
        auto color = localTexture(t,file);
        auto detail = normal ? localTexture(normal,file) : color.empty() ? fs::path{} : companion(color);
        // Lift materials retain different preview atlases in Blender. Use the same
        // eight-metre deck maps for all of them at runtime, including the paint.
        string_view deckLabel(m->name.data);
        bool liftTop=assets.companionORM && deckLabel.starts_with("LiftNonSkid");
        bool liftEdge=assets.companionORM && deckLabel=="LiftHazard";
        if(liftTop || liftEdge){
            detail=color.parent_path()/"RecoveryDeck_normal.png";
            color=color.parent_path()/"RecoveryDeck.png";
        }
        // Resolve companion maps on the base asset before independent per-file overrides.
        if (size_t(meshIndex)<assets.liveryFolders.size()){
            auto &dir=assets.liveryFolders[meshIndex];
            if (!dir.empty()) for(auto path:{&color,&detail}){
                if (path->empty()) continue;
                auto overridePath=dir/path->filename();
                if (fs::is_regular_file(overridePath)) *path=overridePath;
            }
        }
        // Keep the original low seven bits (paint, emission or camera).
        // Bits 7..12 are one-based normal slots. Bit 13 marks a constant base color.
        int code = 0;
        if (!detail.empty())
        {
            try { code = 128*(1+texture(detail,true)); }
            catch (const exception &e) { cerr << "Skipping normal map " << detail << ": " << e.what() << endl; }
        }
        // Only declared solid lenses receive per-instance emission slots.
        if (auto it = assets.lenses.find(m->name.data); it != assets.lenses.end())
            return {float(c.x), float(c.y), float(c.z), float(-3 - it->second)};
        // Untextured clear coat uses a reserved negative code, leaving texture slots untouched.
        if (color.empty() && !code && std::string_view(m->name.data, m->name.length).starts_with("Clearcoat_"))
            return {float(c.x), float(c.y), float(c.z), -2.f};
        if (color.empty())
            return {float(c.x),float(c.y),float(c.z),code ? float(code+8192) : -1.f};
        // Preserve emission/camera flags, extending the paint index above bit 14.
        int paint=texture(color);
        code += (paint&31) | ((paint>>5)<<15);
        // Bit 14 is independent of the normal slot and the color texture index.
        if (string_view(m->name.data,m->name.length).starts_with("Clearcoat_")) code |= 16384;
        if(assets.cruiser){
            string_view name(m->name.data);
            if(name.starts_with("mainout") || name.starts_with("noseout") || name.starts_with("rearout")
               || name.starts_with("engines") || name.starts_with("seathard") || name.starts_with("nosepanel"))
                code |= 16384;
        }
        if (assets.emissive.count(m->name.data))
            code += !assets.dimmers.empty() && !assets.dimmers.count(m->name.data) ? 96 : 32;
        // Alpha-emissive paint still uses ordinary UVs and the same ORM response.
        // The low seven bits retain the dimmer selector. Camera surfaces returned above.
        if(assets.companionORM && ((code&127)<32 || assets.emissive.count(m->name.data))){
            auto orm=color.parent_path()/(color.stem().wstring()+L"_orm.png");
            if(fs::is_regular_file(orm)){
                // Moving lift tops share the deck normal and ORM, but carry no runway paint.
                float tag=liftTop?-128.f:liftEdge?-192.f:1.f;
                // Blue is unused on ordinary ORM surfaces. Keep the outside of
                // the bridge under exterior lighting even within the cabin grid.
                return {-1.f-texture(orm,false,true),tag,deckLabel=="IslandShell"?-2.f:1.f,float(code)};
            }
        }
        return {1,1,1,float(code)};
    }
    void mesh(int i, fs::path path,bool geometryOnly=false)
    {
        unique_ptr<FILE, decltype(&fclose)> f(_wfopen(path.c_str(), L"rb"), fclose);
        if (!f)
            throw runtime_error("Missing FBX " + path.string());
        ufbx_load_opts opts{};
        opts.target_axes = ufbx_axes_right_handed_z_up;
        opts.generate_missing_normals = true;
        opts.ignore_animation = true;
        opts.ignore_embedded = true;
        ufbx_error err{};
        unique_ptr<ufbx_scene, decltype(&ufbx_free_scene)> scene(ufbx_load_stdio(f.get(), &opts, &err),
                                                                 ufbx_free_scene);
        if (!scene)
            throw runtime_error(path.string() + ": " + err.description.data);
        map<ufbx_node *, int> owners;
        map<ufbx_material *, array<float, 4>> colors;
        V lo{1e30, 1e30, 1e30}, hi = lo * (-1);
        auto transform=i<assets.bodyCount?assets.transforms.at(i):Assets::Transform{};
        for (auto n : scene->nodes)
        {
            string name = n->name.data;
            int owner = n->parent ? owners.at(n->parent) : -1;
            Binding key{i, name};
            if (assets.inspect || assets.animated.count(key))
            {
                auto &m = n->node_to_world;
                int id = int(r.nodes.size());
                if (!assets.ids.emplace(key, id).second && !assets.inspect)
                    throw runtime_error("Ambiguous FBX node " + name);
                auto &node = r.nodes.emplace_back();
                node.name = name;
                node.mesh = i;
                if(n->mesh){
                    node.faces = n->mesh->num_faces;
                    node.vertices = n->mesh->vertices.count;
                }
                node.parent = owner;
                node.pivot = transform.point(vec(m.cols[3]));
                for (int j = 0; j < 3; j++)
                    node.axis[j] = transform.rotation.rotate(vec(m.cols[j]).unit());
                owner = id;
            }
            if(auto link=assets.mounts.find(key);link!=assets.mounts.end() && !assets.inspect){
                mounted.insert(key);
                auto parent=assets.ids.find(link->second);
                if(parent==assets.ids.end())throw runtime_error("Missing fixture parent "+link->second.second);
                owner=parent->second;
            }
            owners[n] = owner;
            auto m = n->mesh;
            const ufbx_vertex_vec2 *recovery=nullptr,*liftTile=nullptr,*occlusion=nullptr;
            if(m && assets.companionORM)
                for(auto& set:m->uv_sets){
                    if(string_view(set.name.data)=="RecoveryTile")recovery=&set.vertex_uv;
                    if(string_view(set.name.data)=="LiftTile")liftTile=&set.vertex_uv;
                    if(string_view(set.name.data)=="ShipAO")occlusion=&set.vertex_uv;
                }
            if (!m || !m->num_triangles)
                continue;
            auto cover = i==assets.exterior ? assets.lensObjects.find(name) : assets.lensObjects.end();
            if (i==assets.exterior && assets.duplicates.count(name)) continue;
            if(i==assets.exterior && !assets.replacedCargo.empty() && name==assets.replacedCargo){
                if(assets.cargoMatched)throw runtime_error("Ambiguous cargo replacement "+name);
                assets.cargoMatched=true;
                continue;
            }
            vector<size_t> patches;
            if (cover!=assets.lensObjects.end() && !geometryOnly) {
                for (auto id:cover->second) {
                    auto &lens=assets.covers[id];
                    if (!assets.inspect && (owner<0 ? string{} : r.nodes.at(owner).name)!=lens.owner)
                        throw runtime_error("AircraftLight LensObject owner mismatch "+name);
                    if (!lens.faces.empty() && lens.faces.back().second>=m->num_faces)
                        throw runtime_error("AircraftLight LensFaces out of range "+name);
                    if (lens.radius) patches.push_back(id);
                    if (!lens.duplicate.empty()) validateDuplicate(*scene,*n,lens.duplicate,transform.scale);
                }
            }
            if((i==0 || i==assets.exterior)&&!assets.contacts.empty()){
                vector<V*> points;
                // Some car exporters number polygon corners. If an index exceeds
                // the control-point count, resolve the entire submesh in that space.
                bool corners=assets.isCar && any_of(assets.contacts.begin(),assets.contacts.end(),
                    [&](const auto &entry){return entry.first.first==name &&
                        unsigned(entry.first.second)>=m->vertices.count;});
                bool remap=false;
                for(auto &[key,point]:assets.contacts)if(key.first==name){
                    points.push_back(&point);
                    if(corners){
                        if(unsigned(key.second)>=m->vertex_indices.count)
                            throw runtime_error("Invalid polygon corner on "+name);
                        auto id=m->vertex_indices.data[key.second];
                        point=transform.point(vec(ufbx_transform_position(&n->geometry_to_world,m->vertices.data[id])));
                    }
                    else if(unsigned(key.second)<m->vertices.count)
                        point=transform.point(vec(ufbx_transform_position(&n->geometry_to_world,m->vertices.data[key.second])));
                    else remap=true;
                }
                // Legacy rendering indices may refer to split vertices absent from the FBX.
                // Recover a pair of skid rails from their lowest fore and aft contact patches.
                if(remap&&points.size()==4){
                    double floor=1e9;
                    for(auto v:m->vertices)floor=min(floor,ufbx_transform_position(&n->geometry_to_world,v).z);
                    for(int j=0;j<4;j++){
                        V best{};
                        for(auto v:m->vertices){
                            auto p=vec(ufbx_transform_position(&n->geometry_to_world,v));
                            if(p.z<floor+.025&&(p.y>0)==bool(j&1)&&((j&2)?p.x>best.x:p.x<best.x))best=p;
                        }
                        *points[j]=transform.point(best);
                    }
                }
            }
            bool glass = name == "WindscreenGlass" || name == "CanopyGlass" || name == "CanopyGlassInside";
            auto normals = ufbx_matrix_for_normals(&n->geometry_to_world);
            vector<uint32_t> indices(m->max_face_triangles * 3);
            for (size_t fi = 0; fi < m->num_faces; fi++)
            {
                unsigned count = ufbx_triangulate_face(indices.data(), indices.size(), m, m->faces.data[fi]) * 3;
                if(geometryOnly){
                    for(unsigned k=0;k<count;k++){
                        auto vertex=ufbx_get_vertex_vec3(&m->vertex_position,indices[k]);
                        V p=transform.point(vec(ufbx_transform_position(&n->geometry_to_world,vertex)));
                        assets.radius=max(assets.radius,p.length());
                        lo.y=min(lo.y,p.y);
                        hi.y=max(hi.y,p.y);
                    }
                    continue;
                }
                unsigned slot = m->face_material.count ? m->face_material.data[fi] : 0;
                array<float, 4> color{.4f, .4f, .4f, -1};
                vector<Assets::EmitterRegion>* regions=nullptr;
                bool transparent = glass;
                int profile=assets.glazing.count(name)?assets.glazing.at(name):0;
                bool combiner=r.optic.style && !r.optic.material && name==r.optic.surface;
                if (slot < n->materials.count)
                    if (auto mat = n->materials.data[slot])
                    {
                        combiner |= r.optic.material && r.optic.surface==mat->name.data;
                        transparent |= mat->fbx.transparency_factor.value_real > .01;
                        if (!colors.count(mat))
                            colors[mat] = material(mat, path,i);
                        color = colors.at(mat);
                        string_view label(mat->name.data);
                        if(!assets.emitters.empty()){
                            auto match=assets.emitters.find({i,mat->name.data});
                            if(match!=assets.emitters.end())regions=&match->second;
                        }
                        if(!profile){
                            if(label=="Glass_Bridge")profile=8;
                            else if(label=="InstrumentClearFace" || label.starts_with("Glass_Gauge_"))profile=4;
                            else if(label.starts_with("Glass_Lens_"))profile=5;
                            else if(label.starts_with("Glass_Outer_"))profile=2;
                            else if(label.starts_with("Glass_Inner_"))profile=3;
                        }
                        if (label.starts_with("Glass_"))
                            transparent = true;
                        if (color[3] >= 0 && (int(color[3]) & 127) >= 32)
                            transparent = false;
                    }
                if((color[3]<=-40 && color[3]>=-45) || color[3]==-52 || color[3]==-53)transparent=false;
                // Never replace camera, emitter, HUD or switched lamp metadata.
                if(!combiner && color[3]>-3 && (color[3]<0 || (int(color[3])&127)<32)){
                    if(profile==6){
                        transparent=false;
                        color[3]=color[3]<0 ? -2.f : float(int(color[3])|16384);
                    }else if(transparent || profile){
                        transparent=true;
                        color={profile==4?assets.gaugeReflection:assets.glassReflection,
                               assets.glassRoughness,assets.glassAbsorption,float(-20-max(profile,1))};
                    }
                }
                if (cover!=assets.lensObjects.end()) {
                    for (auto id:cover->second) {
                        auto &lens=assets.covers[id];
                        if (lens.radius || (!lens.faces.empty() && none_of(lens.faces.begin(),lens.faces.end(),
                            [&](auto range){return fi>=range.first && fi<=range.second;}))) continue;
                        color=coverColor(lens);
                        transparent=false;
                        lens.found=true;
                    }
                }
                // A caliper follows the carrier without inheriting tire spin.
                bool carrier = i >= assets.bodyCount && name.starts_with("Caliper_");
                auto &vertices = batches[{transparent || combiner, i, carrier ? -2 : owner, combiner}];
                auto faceBegin=vertices.size();
                for (unsigned k = 0; k < count; k++)
                {
                    auto j = indices[k];
                    auto p = vec(
                        ufbx_transform_position(&n->geometry_to_world, ufbx_get_vertex_vec3(&m->vertex_position, j)));
                    auto normal =
                        vec(ufbx_transform_direction(&normals, ufbx_get_vertex_vec3(&m->vertex_normal, j))).unit();
                    p=transform.point(p);
                    normal=transform.rotation.rotate(normal);
                    if(i<assets.bodyCount)assets.radius=max(assets.radius,p.length());
                    auto uv = m->vertex_uv.exists ? ufbx_get_vertex_vec2(&m->vertex_uv, j) : ufbx_vec2{};
                    // Decode the authored atlas islands into local screen coordinates.
                    // Use V to distinguish the two halves even at the shared center seam.
                    bool rightDisplay=color[3]==-40 && uv.y<=.686;
                    if(color[3]==-40){
                        bool left=uv.y>.686;
                        uv.x=(uv.x-(left?-.001:.004))/(left?1.0004:.9955);
                        uv.y=(uv.y-(left?.6976:.3749))/(left?.3018:.3003);
                    }else if(color[3]==-41){
                        uv.x=(uv.x-.022)/.961;
                        uv.y=(uv.y-(p.y>0?.499:-.0017))/.499;
                    }else if(color[3]==-42){
                        uv.x=(uv.x-.0034)/.6116;
                        uv.y=(uv.y-.0038)/.9923;
                    }
                    lo = {min(lo.x, p.x), min(lo.y, p.y), min(lo.z, p.z)};
                    hi = {max(hi.x, p.x), max(hi.y, p.y), max(hi.z, p.z)};
                    vertices.push_back({float(p.x), float(p.y), float(p.z), float(normal.x), float(normal.y),
                                        float(normal.z), float(uv.x), float(1 - uv.y), color});
                    // ORM uses red only. Carry the named detail UV in spare channels.
                    bool lift=liftTile && color[1]<-100;
                    if((recovery || lift) && color[0]<=-1 && color[3]>=0){
                        auto tile=ufbx_get_vertex_vec2(lift?liftTile:recovery,j);
                        vertices.back().color[1]=float(tile.x+(lift?color[1]:-64.f));
                        vertices.back().color[2]=float(-tile.y);
                    }
                    if(rightDisplay)vertices.back().color[3]=-43;
                    if(occlusion && !transparent && (color[3]==-1 || (color[3]>=0 && (int(color[3])&127)<32))){
                        float ao=clamp(float(ufbx_get_vertex_vec2(occlusion,j).x),.32f,1.f);
                        auto &rgb=vertices.back().color;
                        if(color[0]<=-1)rgb[1]=ao;
                        else for(int k=0;k<3;k++)rgb[k]*=ao;
                    }
                    // Square rotor displays use the first 340 units of each 1200-wide vector canvas.
                    if(color[3]==-44 || color[3]==-45 || color[3]==-52 || color[3]==-53){
                        if(color[3]<=-52 && r.radar){
                            auto &screen=color[3]==-52?r.radar->ddd:r.radar->tid;
                            double angle=-(90*screen.turns+screen.trim)*rad;
                            double u=vertices.back().u-.5,v=vertices.back().v-.5;
                            vertices.back().u=float(.5+u*cos(angle)-v*sin(angle));
                            vertices.back().v=float(.5+u*sin(angle)+v*cos(angle));
                        }
                        // The second pair occupies a disjoint square in the same two tile grids.
                        vertices.back().u=(vertices.back().u*340.f+(color[3]<=-52?480.f:0.f))/1200;
                        vertices.back().color[3]=(color[3]==-44 || color[3]==-52)?-40.f:-43.f;
                    }
                }
                if(regions){
                    for(size_t j=faceBegin;j+2<vertices.size();j+=3){
                        V c{};
                        for(size_t k=j;k<j+3;k++)c=c+V{vertices[k].x,vertices[k].y,vertices[k].z};
                        c=c*(1./3);
                        bool bound=false;
                        for(auto &region:*regions){
                            V a=c-region.low,b=region.high-c;
                            if(min({a.x,a.y,a.z,b.x,b.y,b.z})<0)continue;
                            if(bound || transparent || combiner)throw runtime_error("Ambiguous or transparent cruiser emitter on "+name);
                            bound=region.found=true;
                            auto t=region.tint;
                            for(size_t k=j;k<j+3;k++){
                                auto &v=vertices[k];
                                V position=region.pivot+region.shift+region.turn.rotate(V{v.x,v.y,v.z}-region.pivot);
                                V normal=region.turn.rotate({v.nx,v.ny,v.nz});
                                v.x=float(position.x);v.y=float(position.y);v.z=float(position.z);
                                v.nx=float(normal.x);v.ny=float(normal.y);v.nz=float(normal.z);
                                v.color={float(t.x),float(t.y),float(t.z),float(-100-region.slot)};
                            }
                        }
                    }
                }
                if (!patches.empty())
                    for (auto id:patches) cutLens(vertices,faceBegin,assets.covers[id]);
            }
        }
        if (!assets.displays.empty() && i == 0)
            for (int slot = 0; slot < 6; slot++)
            {
                V low{1e6, 1e6, 1e6}, high = low * -1;
                for (auto &[key, vs] : batches)
                    for (auto &v : vs)
                        if (v.color[3] == 64 + slot)
                        {
                            low = {min(low.x, double(v.x)), min(low.y, double(v.y)), min(low.z, double(v.z))};
                            high = {max(high.x, double(v.x)), max(high.y, double(v.y)), max(high.z, double(v.z))};
                        }
                if (high.y <= low.y || high.z <= low.z)
                    continue;
                if (!r.car.cameras.count(slot))
                    r.car.mirrorCenter[slot] = (low + high) * .5;
                // Project the display onto its local width and height, reversing the rear-facing view.
                for (auto &[key, vs] : batches)
                    for (auto &v : vs)
                        if (v.color[3] == 64 + slot)
                        {
                            v.u = float((v.y - low.y) / (high.y - low.y));
                            v.v = float((high.z - v.z) / (high.z - low.z));
                        }
            }
        V extent = hi - lo, center = (hi + lo) * .5;
        if (extent.y < 0)
            throw runtime_error("Empty FBX " + path.string());
        if (i == assets.exterior)
            assets.span = extent.y;
        if (auto it = assets.anchors.find(i); it != assets.anchors.end())
        {
            auto rotate = [](V v) { return V{v.y, -v.x, v.z}; };
            if ((rotate(center) - it->second).length() < .25 * (center - it->second).length())
            {
                for (auto &[key, vertices] : batches)
                    if (get<1>(key) == i)
                        for (auto &v : vertices)
                        {
                            swap(v.x, v.y);
                            v.y = -v.y;
                            swap(v.nx, v.ny);
                            v.ny = -v.ny;
                        }
                for (auto &[key, id] : assets.ids)
                    if (key.first == i)
                    {
                        auto &node = r.nodes.at(id);
                        node.pivot = rotate(node.pivot);
                        for (auto &axis : node.axis)
                            axis = rotate(axis);
                    }
            }
        }
        if (i >= assets.bodyCount)
        {
            if (min({extent.x, extent.y, extent.z}) <= 0)
                throw runtime_error("Degenerate wheel mesh");
            for (auto &[key, vertices] : batches)
                if (get<1>(key) == i)
                    for (auto &v : vertices)
                    {
                        if (assets.isCar && extent.y < extent.x)
                        {
                            v.x = float(2 * (v.x - center.x) / extent.x);
                            v.y = float((v.y - center.y) / extent.y);
                            v.z = float(2 * (v.z - center.z) / extent.z);
                            continue;
                        }
                        float x = v.x;
                        v.x = float(2 * (v.y - center.y) / extent.y);
                        v.y = float((center.x - x) / extent.x);
                        v.z = float(2 * (v.z - center.z) / extent.z);
                        swap(v.nx, v.ny);
                        v.ny = -v.ny;
                    }
        }
    }
    set<Binding> mounted;
    #include "wing_partition.inl"
    void bake()
    {
        DX(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&factory)));
        for (int i = 0; i < int(assets.files.size()); i++)
            mesh(i, assets.files[i]);
        for (auto &lens:assets.covers)
            if (!lens.found) throw runtime_error("Unknown AircraftLight LensObject or missed patch "+lens.object);
        if(!assets.replacedCargo.empty() && !assets.cargoMatched)
            throw runtime_error("Missing cargo replacement "+assets.replacedCargo);
        if(!assets.inspect && mounted.size()!=assets.mounts.size())throw runtime_error("Unknown cruiser fixture mount");
        for(auto &[key,regions]:assets.emitters)
            for(auto &region:regions)if(!region.found)
                throw runtime_error("Unbound cruiser emitter "+key.second+" for lamp "+to_string(region.slot));
        for(auto &cut:assets.cuts)partitionWing(cut);
        // Append strips after all legacy wing and rib IDs for existing saves.
        for(auto &cut:assets.cuts)splitFolds(cut);
        auto out = output(r.folder / "geometry.bin");
        UINT first = 0;
        for (auto &[key, vertices] : batches)
        {
            auto [glass, i, owner, combiner] = key;
            if (vertices.size() + first > UINT_MAX / 48)
                throw runtime_error("Vehicle mesh too large");
            r.batches.push_back({i, owner, glass, first, UINT(vertices.size()), 0, combiner});
            out.write((char *)vertices.data(), vertices.size() * 48);
            first += UINT(vertices.size());
        }
        out.close();
    }
};
} // namespace fleet::legacy
