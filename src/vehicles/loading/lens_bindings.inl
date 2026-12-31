// Resolve once before looking up the geometry cache. Each animated owner
// has its own draw constants. Identical switching rules can share a bit pair.
map<string,map<string,int>> switches;
for (const auto &lamp:root.child("Lights").children) {
    if (lamp.tag!="AircraftLight") continue;
    assets.lightSlots.push_back(-1);
    if (assets.lightSlots.size()>64) throw runtime_error("Too many AircraftLight fixtures");
    auto has=[&](string key){return lamp.attrs.count(key)!=0;};
    if (!has("LensObject")) {
        if (has("LensFaces") || has("LensPatch") || has("LensDuplicate"))
            throw runtime_error("AircraftLight lens selection requires LensObject");
        continue;
    }
    Assets::LensBinding lens{};
    lens.object=lamp.attr("LensObject");
    lens.owner=lamp.attr("Node");
    lens.duplicate=lamp.attr("LensDuplicate");
    istringstream rgb(lamp.attr("RGB")), at(lamp.attr("At"));
    if (car || assets.cruiser || lens.object.empty() || !(rgb>>lens.tint.x>>lens.tint.y>>lens.tint.z) ||
        !(at>>lens.at.x>>lens.at.y>>lens.at.z) || (has("Mesh") && attr(lamp,"Mesh")!=assets.exterior))
        throw runtime_error("Invalid AircraftLight LensObject");
    string rule;
    for (auto key:{"Role","Period","On","Phase","Gear","GearOverride","MinSweep","MaxSweep","Section","Low","High"}) {
        auto value=lamp.attr(key);
        rule+=to_string(value.size())+":"+value;
    }
    auto &owner=switches[lens.owner];
    lens.slot=owner.emplace(rule,int(owner.size())).first->second;
    if (lens.slot>=8) throw runtime_error("AircraftLight exceeds eight switching groups on one owner");
    assets.lightSlots.back()=lens.slot;
    if (has("LensPatch")) {
        lens.radius=.5*attr(lamp,"LensPatch");
        if (has("LensFaces") || !(lens.radius>=.0005 && lens.radius<=.5))
            throw runtime_error("Invalid AircraftLight LensPatch");
    }
    if (has("LensFaces")) {
        istringstream ranges(lamp.attr("LensFaces"));
        for (;;) {
            unsigned lo,hi;
            if (!(ranges>>lo)) throw runtime_error("Invalid AircraftLight LensFaces");
            hi=lo;
            if (ranges.peek()=='-') {
                ranges.get();
                if (!(ranges>>hi)) throw runtime_error("Invalid AircraftLight LensFaces");
            }
            if (hi<lo || hi>10000000 || (!lens.faces.empty() && lo<=lens.faces.back().second))
                throw runtime_error("Invalid AircraftLight LensFaces interval");
            lens.faces.emplace_back(lo,hi);
            if (ranges.eof()) break;
            if (ranges.get()!=',') throw runtime_error("Expected comma in AircraftLight LensFaces");
        }
    }
    if (has("LensDuplicate") && (lens.duplicate.empty() ||
        !assets.duplicates.emplace(lens.duplicate,lens.object).second))
        throw runtime_error("Invalid AircraftLight LensDuplicate");
    auto &ids=assets.lensObjects[lens.object];
    bool shared=false;
    for (auto id:ids) {
        auto &prior=assets.covers[id];
        if (prior.radius || lens.radius) {
            if ((!prior.radius && prior.faces.empty()) || (!lens.radius && lens.faces.empty()))
                throw runtime_error("AircraftLight LensPatch overlaps full LensObject "+lens.object);
            continue;
        }
        if (prior.faces!=lens.faces) {
            if (prior.faces.empty() || lens.faces.empty())
                throw runtime_error("AircraftLight LensFaces overlaps full LensObject "+lens.object);
            for (auto [a,b]:prior.faces) for (auto [c,d]:lens.faces)
                if (a<=d && c<=b) throw runtime_error("Overlapping AircraftLight LensFaces "+lens.object);
            continue;
        }
        if (!lens.duplicate.empty()) throw runtime_error("Repeated AircraftLight LensDuplicate");
        if (prior.slot!=lens.slot || prior.owner!=lens.owner || (prior.tint-lens.tint).length()>1e-7)
            throw runtime_error("Conflicting AircraftLight LensObject "+lens.object);
        shared=true;
    }
    if (!shared) {
        ids.push_back(assets.covers.size());
        assets.covers.push_back(lens);
    }
}
for (auto &[name,original]:assets.duplicates)
    if (assets.lensObjects.count(name) || assets.animated.count({assets.exterior,name}))
        throw runtime_error("Cannot remove bound LensDuplicate "+name);
