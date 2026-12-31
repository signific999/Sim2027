// Read original polygon numbers before triangulation, independently of the render cache.
// Some legacy interiors also list standing and sitting faces. Only explicit
// platforms and vessels with launch/recovery equipment supply world ground.
inline bool platformSurfaces(const E &root){
    auto &extra=root.child("Extras");
    bool carrier=!extra.child("Catapults").children.empty()||!extra.child("ArresterWires").children.empty();
    return root.child("SurfaceHandler").attr("Platform",carrier?"true":"false")=="true";
}
inline void loadVisibility(const E &graph,Rig &r,Assets &assets){
    if(graph.children.empty())return;
    using Mask=ShipVisibility::Mask;
    auto &v=r.shipDetail.visibility;
    map<string,Mask> cells{{"Outside",ShipVisibility::outside}};
    auto box=[](const E &e){
        V size{attr(e,"Length"),attr(e,"Width"),attr(e,"Height")};
        if(min({size.x,size.y,size.z})<=0)throw runtime_error("Invalid visibility volume");
        return ShipVisibility::Box{{attr(e,"Forward"),attr(e,"Port"),attr(e,"Up")},size*.5};
    };
    for(auto &e:graph.children)if(e.tag=="Box"){
        auto id=e.attr("Name");
        if(!cells.count(id)){
            if(cells.size()>=64 || id.empty())throw runtime_error("Invalid ship compartment");
            cells.emplace(id,Mask{1}<<cells.size());
            v.names.push_back(id);
        }
        v.volumes.push_back({box(e),cells.at(id)});
    }
    auto cell=[&](string name){
        if(!cells.count(name))throw runtime_error("Unknown ship compartment "+name);
        return cells.at(name);
    };
    if(cells.count("Hangar"))v.hangar=cell("Hangar");
    if(cells.count("Stairs"))v.stairs=cell("Stairs");
    if(cells.count("Lower"))v.lower=cell("Lower");
    v.groups.emplace_back(); // untagged hull, structural decks and animated equipment
    map<int,unsigned> owners;
    for(auto &e:graph.children){
        if(e.tag=="Portal"){
            auto a=cell(e.attr("A")),b=cell(e.attr("B"));
            if(a==b)throw runtime_error("Self-linked ship portal");
            v.portals.push_back({box(e),a|b,number(e.attr("Near","0"),"Near")});
        }else if(e.tag=="Group"){
            auto name=e.attr("Name");
            auto id=assets.ids.find({assets.exterior,name});
            if(id==assets.ids.end() || !owners.emplace(id->second,unsigned(v.groups.size())).second)
                throw runtime_error("Missing or duplicate visibility group "+name);
            istringstream list(e.attr("Cells"));
            Mask bits=0;
            for(string token;list>>token;)bits|=cell(token);
            double range=attr(e,"Metres");
            if(!bits || range<0)throw runtime_error("Invalid ship group "+name);
            v.groups.push_back({bits,range,e.attr("Shadow","true")=="true"});
        }else if(e.tag!="Box")throw runtime_error("Unknown visibility entry "+e.tag);
    }
    for(auto &batch:r.batches){
        unsigned group=0;
        for(int node=batch.node;node>=0;node=r.nodes.at(node).parent)
            if(auto it=owners.find(node);it!=owners.end()){group=it->second;break;}
        v.batchGroups.push_back(group);
    }
}
inline void loadDeck(const E &root,Rig &r,Assets &assets)
{
    auto &extra=root.child("Extras");
    for(auto &c:extra.child("Catapults").children){
        double length=num(c,"Length")*.3048;
        if(length<=0)throw runtime_error("Invalid catapult stroke");
        r.rails.push_back({c.child("Name").text,position(c.child("LaunchPosition")),
            -num(c,"Orientation")*rad,length,c.child("OnEngaged").child("Arguments").child("string").text});
    }
    for(auto &c:extra.child("ArresterWires").children)
        r.cables.emplace_back(position(c.child("Anchor1")),position(c.child("Anchor2")));
    auto &bar=extra.child("LaunchHook");
    if(bar.child("Enabled").text=="true"){
        r.launchBar=position(bar.child("Position"));
        r.launchSpeed=num(bar,"TargetCatapultLaunchSpeed")*.51444444;
    }
    auto &hook=extra.child("ArresterHook");
    if(hook.child("Enabled").text=="true")r.tailHook=position(hook.child("Position"));
    if(auto &a=hook.child("Articulation");!a.tag.empty()){
        auto &h=r.hookHinge;
        auto it=assets.ids.find({assets.exterior,a.attr("Node")});
        if(it==assets.ids.end() || !r.tailHook.length())
            throw runtime_error("ArresterHook needs an enabled tip and exterior pivot node: "+a.attr("Node"));
        h.node=it->second;
        auto &node=r.nodes.at(h.node);
        h.pivot=node.pivot;
        h.travel=attr(a,"TravelDeg")*rad;
        h.hold=attr(a,"HoldNm");
        h.damping=attr(a,"DampingNmsPerRad");
        V link=r.tailHook-h.pivot;
        // Editor inspection retains static FBX ancestors, including the scene root.
        // Apply the same top-level animated pivot rule as the runtime hierarchy.
        int parent=node.parent;
        while(assets.inspect && parent>=0){
            const auto &ancestor=r.nodes.at(parent);
            if(assets.animated.count({ancestor.mesh,ancestor.name}))break;
            parent=ancestor.parent;
        }
        if(parent>=0 || link.x>=0 || link.z>=0 || abs(link.y)>.1 ||
           !(h.travel>0 && h.travel<=pi/2 && h.hold>0 && h.damping>0))
            throw runtime_error("Invalid ArresterHook articulation geometry, travel or resistance");
    }
    for(auto &cmd:root.child("Commands").child("Cmds").children)
        if(cmd.attr("Onpress")=="LaunchCatapult"&&cmd.attr("Id")=="BackSlash")r.launchCommand=true;
    if(!platformSurfaces(root)){
        if(!root.child("Placement").tag.empty())throw runtime_error("Placement requires SurfaceHandler Platform=true");
        return;
    }
    auto &handler=root.child("SurfaceHandler");
    auto &lens=root.child("Lights").child("FLOLS");
    if(!lens.tag.empty()){
        auto &a=r.landingLights;
        a.center={attr(lens,"Forward"),attr(lens,"Port"),attr(lens,"Up")};
        a.target={attr(lens,"AimForward"),attr(lens,"AimPort"),attr(lens,"DeckHeight")};
        double angle=attr(lens,"AngleDeg")*rad;
        a.forward={cos(angle),sin(angle),0};
        a.slope=attr(lens,"SlopeDeg")*rad;
        a.cell=attr(lens,"CellDeg")*rad;
        a.sector=attr(lens,"HalfSectorDeg")*rad;
        a.eyeHeight=attr(lens,"EyeHeight");
        a.stabilized=lens.attr("Stabilized","true")=="true";
        a.range=attr(lens,"Range");
        if(!(a.cell>0 && a.slope>0 && a.sector>0 && a.sector<pi/2 && a.range>0))
            throw runtime_error("Invalid landing lens profile");
        a.installed=true;
    }
    auto &detail=root.child("ShipDetail");
    if(!detail.tag.empty()){
        auto &lod=r.shipDetail;
        loadVisibility(detail.child("Visibility"),r,assets);
        for(auto &t:detail.child("Transitions").children){
            double d=attr(t,"Metres");
            if(d<1 || (!lod.thresholds.empty() && d<=lod.thresholds.back()) || lod.thresholds.size()>=30)
                throw runtime_error("Invalid ship LOD range");
            lod.thresholds.push_back(d);
        }
        map<int,unsigned> overrides;
        for(auto &n:detail.child("Nodes").children){
            auto it=assets.ids.find({assets.exterior,n.attr("Name")});
            if(it==assets.ids.end())throw runtime_error("Missing ship detail node "+n.attr("Name"));
            overrides[it->second]=index(attr(n,"Mask"));
        }
        for(auto &b:r.batches){
            unsigned mask=index(attr(root.child("MeshList").children.at(b.mesh),"DetailMask"));
            for(int node=b.node;node>=0;node=r.nodes.at(node).parent)
                if(overrides.count(node)){mask=overrides.at(node);break;}
            lod.masks.push_back(mask);
            unsigned char zone=0;
            for(int n=b.node;n>=0;n=r.nodes.at(n).parent){
                auto &name=r.nodes.at(n).name;
                if(name=="HangarHidden" || name=="LowerCompanion")zone=1;
                if(name.starts_with("DeckToken"))zone=12;
                if(name.starts_with("IslandRoom") && name.size()==11)zone=10+name.back()-'0';
                if(name=="BridgeHidden" || name.starts_with("BridgeDigit") || name.starts_with("Wiper") ||
                    name=="HelmWheel" || name=="OrderLever" || name=="CompassCard" || name=="ShaftNeedle" ||
                    name=="HelmIndex" || name=="OrderIndex" || name=="TurnIndex" || name=="RudderRepeater")zone=2;
            }
            lod.zones.push_back(zone);
        }
    }
    for(auto &e:root.child("Lights").child("ShipLamps").children){
        Rig::ShipLamp lamp{{attr(e,"Forward"),attr(e,"Port"),attr(e,"Up")},
            {attr(e,"R"),attr(e,"G"),attr(e,"B")},attr(e,"Size"),
            attr(e,"Bearing")*rad,attr(e,"Sector")*.5*rad};
        if(lamp.size<=0 || lamp.size>1 || lamp.halfSector<=0 || lamp.halfSector>pi)
            throw runtime_error("Invalid ship lamp");
        auto circuit=e.attr("Circuit");
        lamp.flight=circuit=="LandingEdges" || circuit=="LandingCenter" || circuit=="Perimeter" || circuit=="Ramp" || circuit=="Bow";
        r.shipLamps.push_back(lamp);
    }
    // Static ship-local boxes in metres, independent of aircraft ground contacts.
    for(auto &b:handler.child("WalkBarriers").children){
        V size{attr(b,"Length"),attr(b,"Width"),attr(b,"Height")};
        if(min({size.x,size.y,size.z})<=0)throw runtime_error("Invalid walk barrier size");
        double yaw=number(b.attr("Yaw","0"),"Yaw")*rad;
        r.walkBarriers.push_back({{attr(b,"Forward"),attr(b,"Port"),attr(b,"Up")},size*.5,
                                  {cos(yaw),sin(yaw),0},{-sin(yaw),cos(yaw),0}});
    }
    struct Selection { set<size_t> faces; bool all=false,top=false; };
    map<string,Selection> surfaces;
    for(auto &f:handler.child("Surfaces").children){
        double face=attr(f,"Index");
        if(face<0||face>4294967295.||trunc(face)!=face)throw runtime_error("Invalid surface polygon");
        surfaces[f.attr("SubmeshNodeName")].faces.insert(size_t(face));
    }
    for(auto &g:handler.child("Groups").children){
        auto &s=surfaces[g.child("SubmeshNodeName").text];
        s.all=true;s.top=g.attr("TopOnly")=="true";
    }
    if(surfaces.empty()){
        if(!root.child("Placement").tag.empty())throw runtime_error("Placement requires support geometry");
        return;
    }
    int i=assets.exterior;
    auto &path=assets.files.at(i);
    unique_ptr<FILE,decltype(&fclose)> f(_wfopen(path.c_str(),L"rb"),fclose);
    if(!f)throw runtime_error("Missing surface mesh");
    ufbx_load_opts opts{};
    opts.target_axes=ufbx_axes_right_handed_z_up;
    opts.ignore_animation=opts.ignore_embedded=true;
    unique_ptr<ufbx_scene,decltype(&ufbx_free_scene)> scene(ufbx_load_stdio(f.get(),&opts,nullptr),ufbx_free_scene);
    if(!scene)throw runtime_error("Invalid surface mesh");
    for(auto n:scene->nodes){
        auto m=n->mesh;
        auto it=surfaces.find(n->name.data);
        if(!m||it==surfaces.end())continue;
        auto &s=it->second;
        int owner=assets.ids.at({i,it->first});
        auto point=[&](ufbx_vec3 v){return assets.transforms[i].point(vec(ufbx_transform_position(&n->geometry_to_world,v)));};
        double top=-1e20;
        if(s.top)for(auto v:m->vertices)top=max(top,point(v).z);
        vector<uint32_t> ids(m->max_face_triangles*3);
        for(size_t j=0;j<m->num_faces;j++){
            if(!s.all&&!s.faces.count(j))continue;
            auto count=ufbx_triangulate_face(ids.data(),ids.size(),m,m->faces.data[j])*3;
            auto vertex=[&](int k){return point(ufbx_get_vertex_vec3(&m->vertex_position,ids[k]));};
            for(unsigned k=0;k<count;k+=3){
                V a=vertex(k),b=vertex(k+1),c=vertex(k+2);
                if(min({a.z,b.z,c.z})<top-.12||abs((b-a).cross(c-a).z)<1e-7)continue;
                r.deckFaces.push_back({owner,a,b,c});
            }
        }
    }
    auto &placement=root.child("Placement");
    if(placement.tag.empty())return;
    if(placement.attr("Version")!="1" || placement.attr("Units")!="Meters")
        throw runtime_error("Expected Placement Version=1 Units=Meters");
    auto idOf=[](const E &e){
        auto id=e.attr("Id");
        if(id.empty() || id.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_-")!=string::npos)
            throw runtime_error("Invalid placement ID: "+id);
        return id;
    };
    set<int> assigned;
    set<string> actuators,rails;
    for(auto &e:placement.children){
        if(e.tag!="Level")throw runtime_error("Expected a placement Level");
        Rig::Level l;
        l.id=idOf(e);
        l.name=e.attr("Name",l.id);
        l.actuator=e.attr("Actuator");
        if(l.name.empty() || r.level(l.id))throw runtime_error("Invalid or duplicate placement level "+l.id);
        if(!l.actuator.empty()){
            auto &items=root.child("Avionics").child("Actuators").children;
            if(!actuators.insert(l.actuator).second || none_of(items.begin(),items.end(),[&](auto &item){
                return item.child("Name").text==l.actuator;
            }))throw runtime_error("Missing or reused platform actuator "+l.actuator);
        }
        for(auto &item:e.children){
            if(item.tag=="SurfaceRef"){
                string name=item.attr("Node");
                auto node=assets.ids.find({assets.exterior,name});
                if(node==assets.ids.end() || !assigned.insert(node->second).second)
                    throw runtime_error("Missing or reused placement surface "+name);
                bool found=false;
                for(auto &face:r.deckFaces)if(face.node==node->second){
                    found=true;
                    for(auto point:{face.a,face.b,face.c}){
                        l.low={min(l.low.x,point.x),min(l.low.y,point.y),min(l.low.z,point.z)};
                        l.high={max(l.high.x,point.x),max(l.high.y,point.y),max(l.high.z,point.z)};
                    }
                }
                if(!found)throw runtime_error("No support triangles for "+name);
                l.surfaces.push_back(node->second);
            }else if(item.tag=="Station"){
                Rig::Station s;
                s.id=idOf(item);
                s.name=item.attr("Name",s.id);
                if(s.name.empty() || l.station(s.id))throw runtime_error("Invalid or duplicate station "+s.id);
                s.catapult=item.attr("Catapult");
                if(!s.catapult.empty()){
                    auto rail=find_if(r.rails.begin(),r.rails.end(),[&](auto &c){return c.name==s.catapult;});
                    if(rail==r.rails.end() || !rails.insert(s.catapult).second)
                        throw runtime_error("Missing or reused catapult "+s.catapult);
                    s.point=rail->start;
                    s.heading=-rail->angle/rad;
                }else{
                    s.point={attr(item,"Forward"),attr(item,"Port"),0};
                    s.heading=number(item.attr("Heading","0"),"Heading");
                }
                l.stations.push_back(s);
            }else throw runtime_error("Unexpected placement element "+item.tag);
        }
        if(l.surfaces.empty())throw runtime_error("No surfaces on "+l.id);
        for(auto &s:l.stations)if(s.catapult.empty()){
            auto z=r.floorAt(l,s.point.x,s.point.y);
            if(!z)throw runtime_error("Station "+s.id+" is outside "+l.name);
            s.point.z=*z;
        }
        r.levels.push_back(move(l));
    }
}
