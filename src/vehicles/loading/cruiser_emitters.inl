// Bind light surfaces by mesh, material and optional bind-space centroid region.
// Cook ownership into the normal opaque batches, including moving door fittings.
{
    int ordinal=-1;
    for(auto &lamp:root.child("Lights").children){
        if(lamp.tag!="AircraftLight")continue;
        ++ordinal;
        if(!lamp.attrs.count("CoverDiameter") && !lamp.attrs.count("ShareEmitter") &&
           lamp.child("Emitter").tag.empty())continue;
        if(!assets.cruiser || !lamp.attrs.count("CoverDiameter") || ordinal>=64)
            throw runtime_error("CoverDiameter requires cruiser lighting");
        string node=lamp.attr("Node");
        int mesh=node.empty()?-1:index(attr(lamp,"Mesh"));
        if(!node.empty()){
            if(mesh<0 || mesh>=assets.bodyCount)throw runtime_error("Invalid emitter owner mesh");
            assets.animated.emplace(mesh,node);
        }
        bool bound=false;
        for(auto &face:lamp.children)if(face.tag=="Emitter"){
            bound=true;
            int file=index(attr(face,"Mesh"));
            auto mat=face.attr("Material");
            if(file<0 || file>=assets.bodyCount || mat.empty())throw runtime_error("Invalid cruiser emitter mesh or material");
            istringstream values(face.attr("Bounds","-200 -200 -200 200 200 200")+" "+face.attr("Tint",".06 .075 .09")+" "+face.attr("Shift","0 0 0")
                +" "+face.attr("Pivot","0 0 0")+" "+face.attr("Rotate","0 0 0"));
            V l,h,t,shift,pivot,rotation;
            string extra;
            if(!(values>>l.x>>l.y>>l.z>>h.x>>h.y>>h.z>>t.x>>t.y>>t.z>>shift.x>>shift.y>>shift.z>>pivot.x>>pivot.y>>pivot.z>>rotation.x>>rotation.y>>rotation.z) || values>>extra ||
               !(shift.length()<=10 && pivot.length()<=200 && rotation.length()<=3.142) ||
               !(l.x<h.x && l.y<h.y && l.z<h.z && min({t.x,t.y,t.z})>=0 && max({t.x,t.y,t.z})<=1))
                throw runtime_error("Invalid cruiser emitter bounds or tint");
            assets.emitters[{file,mat}].push_back({ordinal,l,h,t,shift,pivot,Q::rotation(rotation)});
            auto mount=face.attr("Mount");
            if(!mount.empty()){
                if(node.empty() || mesh>=file || !assets.mounts.emplace(Binding{file,mount},Binding{mesh,node}).second)
                    throw runtime_error("Invalid fixture mount "+mount);
            }
            ostringstream key;
            key<<ordinal<<" "<<file<<" "<<quoted(mat)<<" "<<quoted(face.attr("Bounds"))<<" "<<quoted(face.attr("Tint"))
               <<" "<<quoted(face.attr("Pivot"))<<" "<<quoted(face.attr("Rotate"))<<" "<<quoted(face.attr("Shift"))<<" "<<mesh<<" "<<quoted(node)<<" "<<quoted(mount);
            assets.emitterKeys.push_back(key.str());
        }
        if(bound==lamp.attrs.contains("ShareEmitter"))throw runtime_error("Expected either Emitter or ShareEmitter");
    }
}
