// Preserve unrelated legacy stores. Only named, explicitly typed mounts participate.
inline const E *cargoStore(const E &root,string role){
    const E *result=nullptr;
    for(auto &e:root.child("Stores").child("Items").children){
        if(e.tag!="XMLStore"||e.attr("Role")!=role)continue;
        if(result)throw runtime_error("Duplicate "+role+" store");
        result=&e;
    }
    return result;
}
inline const E &cargoPoint(const E &ship,const E &item){
    const E *result=nullptr;
    for(auto &p:ship.child("Stores").child("MountPoints").children){
        if(p.tag!="XMLMountPoint"||p.attr("Name")!=item.attr("MountName"))continue;
        if(result||p.attr("Name").empty())throw runtime_error("Invalid cargo mount");
        result=&p;
    }
    if(!result)throw runtime_error("Missing cargo mount");
    return *result;
}
inline bool storePath(const string &name){
    fs::path path(name);
    return !name.empty()&&name.find_first_of(":\\")==string::npos&&name.front()!='/'&&
        count(name.begin(),name.end(),'/')==1 && path.extension()==".veh" &&
        path.parent_path()!="."&&path.parent_path()!="..";
}
inline E cargoDefinition(const fs::path &file,E choice){
    string base=choice.attr("CarrierBase");
    auto item=cargoStore(choice,"DetachableCargo");
    if(!item&&base.empty())return choice;
    if(!base.empty()&&(!item||base.find_first_of("/\\:")!=string::npos||fs::path(base).extension()!=".veh"||
       choice.children.size()!=1))throw runtime_error("Invalid CarrierBase cargo choice");
    E ship=base.empty()?move(choice):E::read(file.parent_path()/base);
    if(ship.tag!="XMLObject"||!ship.attr("CarrierBase").empty()||!ship.child("RoverBay").tag.empty()||
       !ship.child("CargoMount").tag.empty()||ship.attr("FlightSystem")!="Raceta")
        throw runtime_error("Expected complete modular cruiser");
    if(!base.empty()){
        // The folder alias belongs to the selected file. Inheriting the
        // complete carrier's marker would promote every variant as well.
        ship.attrs.erase("DefaultVariant");
        for(auto &node:ship.children)if(node.tag=="Simulation")
            erase_if(node.children,[](const E &n){return n.tag=="DefaultVariant";});
        for(auto key:{"Name","Category","DefaultVariant"})
            if(choice.attrs.contains(key))ship.attrs[key]=choice.attr(key);

        // Expose the active store to all consumers, preserving unrelated stores.
        auto original=cargoStore(ship,"DetachableCargo");
        for(auto &stores:ship.children)if(stores.tag=="Stores"){
            auto items=find_if(stores.children.begin(),stores.children.end(),[](const E &n){return n.tag=="Items";});
            if(items==stores.children.end()){
                stores.children.emplace_back().tag="Items";
                items=prev(stores.children.end());
            }
            if(original){
                for(auto &entry:items->children)if(&entry==original)entry=*item;
            }else items->children.push_back(*item);
            break;
        }
    }
    auto &point=cargoPoint(ship,*item);
    auto loader=item->child("Loader").text;
    if(!storePath(loader))throw runtime_error("Invalid cargo Loader");
    E pod=E::read(file.parent_path()/loader);
    if(pod.tag!="XMLObject"||pod.attr("Type")!="Cargo")throw runtime_error("Expected cargo definition");
    E mount;mount.tag="CargoMount";
    mount.attrs["Node"]=point.attr("Node");mount.attrs["MassKg"]=point.attr("IncludedKg");
    mount.attrs["Carrier"]=base.empty()?file.filename().string():base;
    ship.children.push_back(mount);
    auto bay=pod.child("RoverBay");
    auto payload=cargoStore(pod,"Rover");
    if(bay.tag.empty()){
        if(payload||pod.child("RetainedMesh").attr("Node")!=mount.attr("Node"))
            throw runtime_error("Invalid retained cargo mesh");
        return ship;
    }
    if(!payload||!storePath(payload->child("Loader").text)||pod.child("XMLMeshLOD").tag.empty())
        throw runtime_error("Invalid rover Loader or lift mesh");
    cargoPoint(pod,*payload);
    bay.attrs["Payload"]=payload->child("Loader").text;
    auto list=find_if(ship.children.begin(),ship.children.end(),[](auto &n){return n.tag=="MeshList";});
    if(list==ship.children.end())throw runtime_error("Missing carrier MeshList");
    bay.attrs["Mesh"]=to_string(list->children.size());
    list->children.push_back(pod.child("XMLMeshLOD"));
    ship.children.push_back(move(bay));
    return ship;
}
