{
    Camera entry;
    entry.enter(placeIndex("runway"),w,0);
    fleet::Session jet("F14B",entry,w);
    auto &rig=*jet.rig;
    auto read=[&](string source){
        rig.evaluate(jet.u,jet.vehicle,jet.origin,jet.environment(),0);
        for(auto &group:rig.groups)
            if(group.source==source)
                for(auto &link:group.links)
                    if(link.scale!=0)return rig.sections.at(link.section).input/link.scale;
        throw runtime_error("Missing instrument "+source);
    };
    auto &sys=rig.damageSystems;
    double cold=read("EngineTemp");
    sys.active=true;
    sys.temperature=.8;
    check(read("EngineTemp")>cold,"cooling damage raises indicated EGT");
    sys.voltage=.1;
    check(read("EngineTemp")==0 && read("FuelQty")==0,"bus failure parks gauges");
    sys.voltage=1;
    check(read("EngineTemp")>cold,"bus recovery restores gauges");
}
