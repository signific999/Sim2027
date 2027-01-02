// Native definitions and old range overrides share the same topology checks.
inline Rig::DamageProfile damageProfile(const E &item,const Rig &rig,bool legacy){
    Attributes a{item.attrs};
    Rig::DamageProfile p;
    if(!legacy&&item.attr("type")=="Body"){
        if(item.attrs.size()!=1||item.children.size()!=1)
            throw runtime_error("Body damage requires one component");
        auto &part=item.children.front();
        auto id=part.attr("Id");
        if(part.tag!="Component"||part.attrs.size()!=2||part.attr("Role")!="Body"||
           !part.children.empty()||id.empty()||id.size()>64)
            throw runtime_error("Invalid Body damage component");
        p.ids={id};p.bodyOnly=true;
        return p;
    }
    p.root=a.num("wingRoot");p.aft=a.num("tailStart");p.nose=a.num("engineStart");
    auto propulsion=a.get("propulsion","Propeller");
    p.jet=propulsion=="Jet";
    auto &engines=rig.engines;
    p.twin=engines.size()==2;
    if((!p.jet&&propulsion!="Propeller")||(p.jet?!rig.hasJets:!rig.hasProps)||
       !(p.root>0&&p.root<10&&p.aft<0&&p.aft>-20&&
         (p.jet?(p.nose<0&&p.nose>p.aft):(p.nose>0&&p.nose<10)))||
       engines.size()!=(p.twin?2:1))
        throw runtime_error("Invalid aircraft damage profile or propulsion");
    if(p.twin||p.jet)p.nacelleRadius=a.num("nacelleRadius");
    if(!a.fields.empty())throw runtime_error("Unknown damage field "+a.fields.begin()->first);
    for(int i=0;i<int(engines.size());i++){
        auto &engine=engines[i];
        if(p.jet?(!engine.jet||engine.outlets.size()!=1):engine.prop.disks.size()!=1)
            throw runtime_error("Damage profile requires one nozzle or propeller per engine");
        V hub=p.jet?engine.outlets.front().position:engine.prop.disks.front().hub;
        auto &side=p.mounts[!p.twin||hub.y>0?0:1];
        if(side.engine>=0||((p.twin||p.jet)&&!(p.nacelleRadius>0&&p.nacelleRadius<(p.twin?abs(hub.y):p.root)&&
            (p.jet?hub.x<p.nose:hub.x>p.nose))))
            throw runtime_error("Invalid or overlapping damage nacelles");
        side={hub,i};
    }
    vector<string> roles={"Port","Starboard","Tail","Center",p.twin?"PortEngine":"Engine"};
    if(p.twin)roles.push_back("StarboardEngine");
    if(legacy){p.ids=roles;return p;}
    p.ids.resize(roles.size());
    for(auto &node:item.children){
        auto id=node.attr("Id"),role=node.attr("Role");
        auto it=find(roles.begin(),roles.end(),role);
        if(node.tag!="Component"||node.attrs.size()!=2||!node.children.empty()||id.empty()||id.size()>64||
           it==roles.end()||!p.ids[it-roles.begin()].empty()||find(p.ids.begin(),p.ids.end(),id)!=p.ids.end())
            throw runtime_error("Invalid or duplicate damage component "+id+" / "+role);
        p.ids[it-roles.begin()]=id;
    }
    if(find(p.ids.begin(),p.ids.end(),string{})!=p.ids.end())throw runtime_error("Incomplete DamageModel");
    return p;
}

// Separable controls must move as one rigid assembly.
// Reject ambiguous ownership before the simulation or editor starts.
inline void loadStructure(const E &root,Rig &r,const Spec &spec,bool physicsOnly){
    auto &out=r.damageProfile.surfaces;
    using F=Rig::DamageProfile::Surface;
    using R=Rig::Section::SurfaceRole;
    if(root.children.empty()||root.children.size()>24||!root.attrs.empty())
        throw runtime_error("Expected 1-24 fixed-wing structural bindings");
    V remaining=spec.inertia;
    double mass=0;
    for(auto &child:root.children){
        Attributes a{child.attrs};
        F f;
        f.id=a.get("Id");
        f.center=a.vec("CenterM");f.mass=a.num("MassKg");f.span=a.num("SpanM");f.chord=a.num("ChordM");
        if(child.tag=="Elevator")f.role=F::Elevator;
        else if(child.tag=="Rudder")f.role=F::Rudder;
        else if(child.tag=="Flap")f.role=F::Flap;
        else if(child.tag=="GearDoor")f.role=F::Door;
        else if(child.tag=="Wing")f.role=F::Wing;
        else if(child.tag!="Aileron")throw runtime_error("Unknown structural role "+child.tag);
        f.vertical=f.role==F::Rudder||f.role==F::Door;
        if(f.role==F::Wing){
            double cut=a.num("CutM");
            int mesh=index(a.num("Mesh"));
            if(a.fields.count("DetailMesh"))index(a.num("DetailMesh"));
            f.fraction=a.num("AreaFraction");
            if(!(cut*f.center.y>0&&abs(f.center.y)>abs(cut)&&f.fraction>0&&f.fraction<1))
                throw runtime_error("Invalid outer wing dimensions");
            auto controlNode=[&](string key,bool sweep){
                if(!a.fields.count(key))return -1;
                auto name=a.get(key);
                for(auto &s:r.sections)if(s.name==name&&s.nodes.size()==1&&s.behavior=="Rotate"&&
                    (sweep?(r.sweepRate>0&&s.item=="Angle"):s.item=="LeadingAppendage")){
                    int node=s.nodes.front();
                    if(r.nodes[node].parent<0&&r.nodes[node].mesh==mesh)return node;
                }
                throw runtime_error("Invalid wing animation "+name);
            };
            f.sweepNode=controlNode("Section",true);
            int slat=controlNode("SlatSection",false);
            if(a.fields.count("SpoilerPanel")){
                f.spoiler=index(a.num("SpoilerPanel"));
                if(f.sweepNode<0||f.spoiler<0||f.spoiler>=int(spec.panels.size())||
                    !spec.panels[f.spoiler].spoiler||spec.panels[f.spoiler].arm.y*cut<=0)
                    throw runtime_error("Invalid wing spoiler panel");
            }
            auto resolve=[&](string name){
                for(int i=0;i<int(r.nodes.size());i++)if(r.nodes[i].name==name&&r.nodes[i].mesh==mesh)return i;
                if(!physicsOnly)throw runtime_error("Missing cooked wing "+name);
                auto &n=r.nodes.emplace_back();n.name=name;n.mesh=mesh;n.parent=f.sweepNode;n.pivot={0,cut,0};
                return int(r.nodes.size())-1;
            };
            f.node=resolve("@wing."+f.id);f.cap=resolve("@rib."+f.id);
            if(r.nodes[f.node].parent!=f.sweepNode||r.nodes[f.cap].parent!=f.sweepNode)
                throw runtime_error("Incorrect cooked wing pivot "+f.id);
            if(f.sweepNode>=0||slat>=0){
                for(int i=0;i<f.node;i++){
                    if(i!=slat&&(f.sweepNode<0||r.nodes[i].parent!=f.sweepNode))continue;
                    string key="@member."+f.id+"."+to_string(i);
                    for(int j=f.cap+1;j<int(r.nodes.size());j++)if(r.nodes[j].name==key&&r.nodes[j].mesh==mesh){
                        if(r.nodes[j].parent!=f.sweepNode)throw runtime_error("Invalid wing control pivot");
                        f.members.emplace_back(j,i);r.nodes[j].motionSource=i;r.partitionNodes++;
                        break;
                    }
                }
                if(!physicsOnly&&f.members.empty())throw runtime_error("Missing moving wing controls "+f.id);
            }
            r.nodes[f.cap].separated=true;
            r.partitionNodes+=2;
            if(!spec.panels.empty()){
                f.panel=index(a.num("Panel"));
                if(f.panel<0||f.panel>=int(spec.panels.size())||spec.panels[f.panel].arm.y*f.center.y<=0||
                   spec.panels[f.panel].control!=Panel::Flap)throw runtime_error("Invalid outer wing panel");
            }
        }else{
            auto section=a.get("Section");
            for(int i=0;i<int(r.sections.size());i++)if(r.sections[i].name==section){
                auto &s=r.sections[i];
                auto role=f.role==F::Aileron?R::Aileron:f.role==F::Elevator?R::Elevator:
                    f.role==F::Rudder?R::Rudder:f.role==F::Flap?R::Flap:R::Other;
                bool paired=f.role==F::Rudder&&s.nodes.size()==2;
                if(f.section>=0||s.surface!=role||(!paired&&s.nodes.size()!=1)||s.behavior!="Rotate"||(s.visualMap&&f.role!=F::Door)||
                   (f.role==F::Aileron&&s.side*f.center.y<=0)||(f.role==F::Door&&s.target!="None"))
                    throw runtime_error("Invalid structural section "+section);
                f.section=i;f.node=s.nodes.front();
                if(paired){
                    // Some rudders split the skin across two mesh leaves.
                    // Only coincident, co-oriented hinges can share a body.
                    int member=s.nodes.back();
                    auto &first=r.nodes.at(f.node);
                    auto &second=r.nodes.at(member);
                    if(member==f.node||first.mesh!=second.mesh||(first.pivot-second.pivot).length()>1e-5||
                       (first.axis[s.axis]-second.axis[s.axis]).length()>1e-5)
                        throw runtime_error("Mismatched rudder hinges "+section);
                    f.members.emplace_back(member,member);
                }
                if(!spec.panels.empty()&&f.role!=F::Door){
                    f.panel=s.index;
                    auto control=f.role==F::Aileron?Panel::Roll:f.role==F::Elevator?Panel::Pitch:
                        f.role==F::Rudder?Panel::Yaw:Panel::Flap;
                    f.sharedPanel=r.flcs.installed&&f.role==F::Aileron&&spec.panels.at(f.panel).control==Panel::Flap;
                    if(!f.sharedPanel&&spec.panels.at(f.panel).control!=control)throw runtime_error("Invalid panel "+section);
                }
            }
        }
        if(!a.fields.empty()||!child.children.empty()||f.id.empty()||f.id.size()>64||
           !(f.mass>0&&f.mass<spec.dry*.05&&f.span>.1&&f.span<spec.span&&f.chord>.05&&f.chord<=f.span)||
           find(r.damageProfile.ids.begin(),r.damageProfile.ids.end(),f.id)!=r.damageProfile.ids.end())
            throw runtime_error("Invalid separable "+string(f.role==F::Aileron?"aileron ":"part ")+f.id);
        auto pivotDistance=[&]{
            auto &n=r.nodes.at(f.node);
            V arm=f.center-n.pivot;
            if(f.section>=0){
                auto axis=n.axis[r.sections[f.section].axis];
                arm=arm-axis*arm.dot(axis);
            }else arm.y=0;
            return arm.length();
        };
        auto invalidLeaf=[&](int node){
            return node<0||r.nodes.at(node).parent!=f.sweepNode||
                any_of(r.nodes.begin(),r.nodes.end(),[&](auto &n){return n.parent==node;})||
                any_of(out.begin(),out.end(),[&](auto &o){return o.owns(node);})||
                (!physicsOnly&&none_of(r.batches.begin(),r.batches.end(),[&](auto &b){return b.node==node&&b.mesh<r.bodyCount&&!b.glass&&b.count;}));
        };
        if(invalidLeaf(f.node)||pivotDistance()>f.span||
           any_of(out.begin(),out.end(),[&](auto &o){return o.id==f.id;})||
           any_of(f.members.begin(),f.members.end(),[&](auto &m){return invalidLeaf(m.first);}))
            throw runtime_error("Unresolved or overlapping "+string(f.role==F::Aileron?"aileron ":"part ")+f.id);
        mass+=f.mass;
        remaining=remaining-V{1,1,1}*(f.mass*(f.center.dot(f.center)+(f.span*f.span+f.chord*f.chord)/12));
        if(mass>spec.dry*.2||min({remaining.x,remaining.y,remaining.z})<=0)throw runtime_error("Invalid structural mass budget");
        out.push_back(f);
    }
    for(auto &f:out)if(f.role==F::Wing){
        for(auto &a:out)if(a.role==F::Aileron&&a.center.y*f.center.y>0)f.aileron=a.node;
        auto &wing=r.nodes[f.node];
        for(auto &lamp:r.exteriorLights.lights)
            if(lamp.node==wing.parent&&(lamp.at.y-wing.pivot.y)*wing.pivot.y>0)lamp.node=f.node;
        string key="@fold."+f.id+".0";
        for(int i=0;i<int(r.nodes.size());i++)if(r.nodes[i].mesh==wing.mesh&&r.nodes[i].name==key)f.folds=i;
        if(f.folds<0){
            if(!physicsOnly)cerr<<"Older cooked wing without buckle strips: "<<f.id<<endl;
            continue;
        }
        for(int j=0;j<Rig::foldCount;j++){
            auto &n=r.nodes.at(f.folds+j);
            if(n.mesh!=wing.mesh||n.name!="@fold."+f.id+"."+to_string(j)||n.parent!=f.sweepNode)
                throw runtime_error("Invalid wing fold sequence "+f.id);
        }
        r.partitionNodes+=Rig::foldCount;
    }
}
