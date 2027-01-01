// Opt in explicitly. Legacy XMLGun counts and rates have incompatible semantics.
inline void loadFixedGuns(const E &weapons,Rig &rig){
    auto &profile=weapons.child("FixedGuns");
    if(profile.tag.empty())return;
    auto mechanism=profile.attr("Mechanism","Fixed");
    bool rotary=mechanism=="M61A1";
    if((!rotary&&mechanism!="Fixed")||(rotary&&profile.children.size()!=1))
        throw runtime_error("Invalid FixedGuns mechanism or belt count");
    double limit=rotary?100:30;
    auto rate=attr(profile,"RateHz"),speed=attr(profile,"SpeedMps"),mass=attr(profile,"ExpendedKg");
    int tracer=index(attr(profile,"TracerEvery"));
    if(rate<=0||rate>limit||speed<=0||speed>1500||mass<=0||mass>1||tracer<0||
       profile.children.empty()||profile.children.size()>16)
        throw runtime_error("Invalid FixedGuns profile");
    auto unique=[](const E &list,string tag,string name)->const E&{
        const E *match=nullptr;
        for(auto &e:list.children)if(e.tag==tag&&e.attr("Name")==name){
            if(match)throw runtime_error("Duplicate "+tag+" "+name);
            match=&e;
        }
        if(!match||name.empty())throw runtime_error("Missing "+tag+" "+name);
        return *match;
    };
    set<string> used;
    for(auto &belt:profile.children){
        auto &gun=unique(weapons.child("Guns"),"XMLGun",belt.attr("Gun"));
        auto name=gun.attr("MountName");
        auto &mount=unique(weapons.child("MountPoints"),"XMLMountPoint",name);
        int rounds=index(attr(belt,"Rounds"));
        if(belt.tag!="Belt"||rounds<=0||!used.insert(name).second)
            throw runtime_error("Invalid or repeated belt at "+name);
        auto &angles=mount.child("Orientation");
        double yaw=-num(angles,"Y")*rad,pitch=num(angles,"X")*rad;
        V direction{cos(yaw)*cos(pitch),sin(yaw)*cos(pitch),sin(pitch)};
        auto group=belt.attr("Group","MachineGun");
        auto read=[&](string key,double fallback){return belt.attrs.contains(key)?attr(belt,key):fallback;};
        double hz=read("RateHz",rate),velocity=read("SpeedMps",speed),kg=read("ExpendedKg",mass);
        int every=index(read("TracerEvery",tracer));
        if((group!="MachineGun"&&group!="Cannon")||hz<=0||hz>limit||(rotary&&group!="Cannon")||velocity<=0||velocity>1500||
           kg<=0||kg>1||every<0)throw runtime_error("Invalid FixedGuns belt profile at "+name);
        rig.guns.push_back({position(mount.child("Location")),direction,rounds,every,hz,velocity,kg,group=="Cannon",rotary});
    }
}
