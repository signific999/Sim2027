// Munition visuals use the vehicle mesh cache. Release flight is owned by
// the world, never by the legacy autonomous aircraft motor or controls.
inline pair<Model,Rig::Store> munitionModel(const fs::path &file,const E &root,bool physicsOnly){
    auto &m=root.child("Munition");
    if(root.tag!="XMLObject" || count_if(root.children.begin(),root.children.end(),
            [](const E &e){return e.tag=="Munition";})!=1)
        throw runtime_error("Expected a single Munition in "+file.string());
    auto mode=m.attr("Guidance");
    Rig::Store store;
    store.label=m.attr("Label");
    store.radar=mode=="Radar";
    store.mass=attr(m,"MassKg");
    store.dragArea=attr(m,"DragArea");
    if((!store.radar && mode!="Infrared") || store.label.empty() || store.label.size()>32 ||
       store.mass<=0 || store.mass>10000 || store.dragArea<0 || store.dragArea>10)
        throw runtime_error("Invalid Munition in "+file.string());
    Model model;
    model.pcfs=true;
    model.options=vehicleOptions(file,root);
    model.native=store.model=make_shared<Rig>();
    model.native->engines.clear();
    model.spec.dry=store.mass;
    model.spec.fuel=model.spec.rating=0;
    model.spec.kind=Kind::Space;
    model.spec.engine=Engine::Rocket;
    prepareVehicle(file,root,model,false,false,false,{},physicsOnly);
    model.native->resolveAuxiliary(model.options);
    return {move(model),move(store)};
}

inline void loadMunitionStores(const fs::path &file,const E &weapons,Rig &rig,bool physicsOnly){
    auto &list=weapons.child("Missiles");
    auto enabled=list.attr("Enabled","false");
    if(enabled=="false")return;
    if(enabled!="true" || list.children.empty() || list.children.size()>32)
        throw runtime_error("Invalid Missiles profile");
    set<string> names,mounts;
    map<string,Rig::Store> types;
    bool missing=false;
    for(auto &item:list.children){
        auto name=item.attr("Name"),station=item.attr("MountName");
        if(item.tag!="XMLMissile" || station.empty() || name.empty() || !names.insert(name).second ||
           !mounts.insert(station).second)throw runtime_error("Invalid or repeated missile station "+station);
        const E *point=nullptr;
        for(auto &p:weapons.child("MountPoints").children)
            if(p.tag=="XMLMountPoint" && p.attr("Name")==station){
                if(point)throw runtime_error("Duplicate missile mount "+station);
                point=&p;
            }
        if(!point)throw runtime_error("Missing missile mount "+station);
        auto &angles=point->child("Orientation");
        double pitch=0,yaw=0,roll=0;
        if(!angles.tag.empty()){
            pitch=num(angles,"X");
            yaw=num(angles,"Y");
            roll=num(angles,"Z");
        }
        if(!(abs(pitch)<=360 && abs(yaw)<=360 && abs(roll)<=360))
            throw runtime_error("Invalid missile mount orientation "+station);
        string path=item.child("Loader").text;
        replace(path.begin(),path.end(),'\\','/');
        if(path.starts_with("Aircraft/"))path.erase(0,9);
        if(!storePath(path) || path.starts_with("./") || path.starts_with("../"))
            throw runtime_error("Invalid missile Loader "+path);
        auto [it,fresh]=types.try_emplace(path);
        if(fresh){
            auto source=file.parent_path().parent_path()/fs::u8path(path);
            // A separately packaged store family may be absent. Once its
            // folder exists, report broken definitions and meshes as errors.
            if(!fs::exists(source.parent_path())){
                cerr<<file<<": missing store family "<<source.parent_path()
                    <<", leaving all missile stations empty"<<endl;
                missing=true;
            }else it->second=munitionModel(source,resolvedVehicle(source),physicsOnly).second;
        }
        auto &store=rig.stores.emplace_back(it->second);
        store.name=name;
        store.orientation=Q::rotation(Z*(-yaw*rad))*Q::rotation(Y*(-pitch*rad))*Q::rotation(X*(roll*rad));
        store.position=position(point->child("Location"));
        if(store.position.length()>100)throw runtime_error("Invalid missile mount position "+station);
    }
    if(missing)rig.stores.clear();
}
