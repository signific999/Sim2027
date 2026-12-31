// Shared fixture parser after mesh and actuator resolution.
{
    using Lamp = Rig::AircraftLight;
    auto &bank = r.exteriorLights;
    bank = {};
    if (auto on=root.child("Lights").attr("FormationOnStart"); !on.empty()) {
        if (cruiser || (on!="true" && on!="false")) throw runtime_error("Invalid FormationOnStart");
        bank.formation=on=="true";
    }
    if (auto command = root.child("Lights").attr("RefuelCommand"); !command.empty())
    {
        for (auto &cmd : root.child("Commands").child("Cmds").children)
            if (cmd.attr("Id") == command && cmd.attr("Onpress") == "ToggleActuator")
                for (auto &arg : cmd.child("Arguments").children)
                    bank.refuelActuators.push_back(lookup(acts, arg.text));
        if (bank.refuelActuators.empty()) throw runtime_error("Invalid Lights RefuelCommand " + command);
    }
    constexpr string_view roles[]{"Position", "AntiCollision", "Formation", "Landing", "Taxi",
                                  "Recognition", "Refuel", "Flood", "Approach"};
    for (const auto &item : root.child("Lights").children)
    {
        if (item.tag != "AircraftLight") continue;
        auto invalid = [&](string why) {
            throw runtime_error("AircraftLight " + to_string(bank.lights.size() + 1) + ": " + why);
        };
        if (bank.lights.size() >= 64) invalid("more than 64 fixtures");
        auto has = [&](string key) { return item.attrs.count(key) != 0; };
        auto read = [&](string key, double fallback, double low, double high) {
            double x = has(key) ? attr(item, key) : fallback;
            if (x < low || x > high) invalid(key);
            return x;
        };
        auto triple = [&](string key, double low, double high) {
            istringstream fields(item.attr(key));
            V v;
            string extra;
            if (!(fields >> v.x >> v.y >> v.z) || fields >> extra ||
                !(min({v.x,v.y,v.z}) >= low && max({v.x,v.y,v.z}) <= high && isfinite(v.dot(v))))
                invalid("expected three numbers for " + key);
            return v;
        };
        Lamp f{};
        if(cruiser){
            auto &names=Rig::ShipLamps::names;
            auto it=find(begin(names),end(names),item.attr("Circuit"));
            if(it==end(names))invalid("unknown cruiser Circuit "+item.attr("Circuit"));
            f.circuit=int(it-begin(names));
        }else if(has("Circuit"))invalid("Circuit requires cruiser lighting");
        auto role = find(begin(roles), end(roles), item.attr("Role"));
        if (role == end(roles)) invalid("unknown Role " + item.attr("Role"));
        f.role = Lamp::Role(role - begin(roles));
        f.at = triple("At", -200, 200);
        f.rgb = triple("RGB", 0, 1);
        if (f.rgb.length() < .001) invalid("black RGB");
        f.size = read("Size", .05, .001, 1);
        f.strip = has("End");
        f.end = f.strip ? triple("End", -200, 200) : f.at;
        if (f.strip && ((f.end-f.at).length() < .005 || (f.end-f.at).length() > 10))
            invalid("strip length");
        if (has("Axis"))
        {
            f.axis = triple("Axis", -100, 100);
            if (f.axis.length() < .0001) invalid("zero Axis");
            f.axis = f.axis.unit();
        }
        else if (has("HalfAngle") || has("Range")) invalid("missing Axis");
        f.sector = cos(read("HalfAngle", has("Axis") ? 90 : 180, 1, 180) * rad);
        if (has("Range") != has("Beam") || (has("Range") && f.strip)) invalid("spot requires Range and Beam without End");
        f.range = has("Range") ? read("Range", 0, .1, 1000) : 0;
        f.beam = cos(read("Beam", 10, 1, 89) * rad);
        f.power = read("Power", 1, .001, f.range ? 50000 : 10);
        auto option = [&](const char *key) {
            if (!has(key) || item.attr(key)=="false") return false;
            if (item.attr(key)!="true") invalid(string(key)+" must be true or false");
            return true;
        };
        f.lens=option("Lens");
        if (option("Optical")) {
            if (cruiser || f.strip || !has("Aperture"))
                invalid("Optical requires a non-cruiser point fixture with Aperture");
            f.aperture=read("Aperture",0,.001,1);
        } else if (has("Aperture") || f.lens) invalid("Aperture and Lens require Optical");
        if (has("LensAxis") && !f.lens) invalid("LensAxis requires Lens");
        if (has("LensObject")) {
            if (!f.aperture || f.lens) invalid("LensObject requires Optical without a procedural Lens");
            f.coverSlot=assets.lightSlots.at(bank.lights.size());
        }
        if (f.lens) {
            V normal=has("LensAxis") ? triple("LensAxis",-100,100) : f.axis;
            if (normal.length()<.0001) invalid("Lens requires a nonzero Axis or LensAxis");
            f.lensN=normal.unit();
            f.lensU=f.lensN.cross(abs(f.lensN.z)<.9 ? Z : X).unit()*(.5*f.aperture);
            f.lensV=f.lensN.cross(f.lensU);
        }
        if (has("Period") != has("On") || (!has("Period") && has("Phase"))) invalid("flash requires Period and On");
        if (has("Period"))
        {
            f.period = read("Period", 0, .1, 60);
            f.on = read("On", 0, .005, f.period);
            f.phase = read("Phase", 0, 0, f.period);
        }
        if (has("Node") != has("Mesh")) invalid("Node and Mesh must be paired");
        if (has("Node"))
        {
            int mesh = index(attr(item, "Mesh"));
            auto it = assets.ids.find({mesh, item.attr("Node")});
            if (mesh < 0 || mesh >= r.bodyCount || it == assets.ids.end() ||
                !assets.animated.count({mesh, item.attr("Node")}))
                invalid("unknown animated Node " + item.attr("Node"));
            f.node = it->second;
        }
        if(has("CoverDiameter")){
            if(!cruiser)invalid("CoverDiameter requires cruiser lighting");
            f.diameter=read("CoverDiameter",0,.001,5);
            f.emitter=int(bank.lights.size());
            if(has("ShareEmitter")){
                int shared=index(attr(item,"ShareEmitter"));
                if(shared<0 || shared>=f.emitter)invalid("invalid ShareEmitter");
                auto &base=bank.lights[shared];
                if(base.emitter!=shared || f.circuit!=base.circuit || f.node!=base.node ||
                   (f.at-base.at).length()>.001 || f.strip || base.strip)invalid("mismatched shared lens");
                f.emitter=shared;
            }
            bank.physical=true;
        }
        if(has("RestAxis")){
            if(f.circuit!=Rig::ShipLamps::Search || f.node<0 || f.emitter<0 || bank.searchIndex>=0)
                invalid("RestAxis requires one movable search head");
            f.restAxis=triple("RestAxis",-1,1);
            if(f.restAxis.length()<.001)invalid("zero RestAxis");
            f.restAxis=f.restAxis.unit();
            bank.searchIndex=int(bank.lights.size());
        }
        if (has("Section")) f.section = lookup(sections, item.attr("Section"));
        else if (has("Low") || has("High")) invalid("section limits require Section");
        f.low = read("Low", -1e9, -1e9, 1e9);
        f.high = read("High", 1e9, -1e9, 1e9);
        if (f.low >= f.high) invalid("invalid section interval");
        f.minSweep = read("MinSweep", -1, -1, 90);
        f.maxSweep = read("MaxSweep", 90, 0, 90);
        if (f.minSweep >= f.maxSweep || ((has("MinSweep") || has("MaxSweep")) && r.sweepRate <= 0))
            invalid("invalid sweep interval or missing sweep control");
        auto gear = item.attr("Gear");
        if (has("Gear") && gear != "Up" && gear != "Down") invalid("Gear must be Up or Down");
        f.gear = gear == "Up" ? -1 : gear == "Down" ? 1 : 0;
        f.gearOverride = item.attr("GearOverride") == "true";
        if (has("GearOverride") && (!has("MinSweep") || (!f.gearOverride && item.attr("GearOverride") != "false")))
            invalid("GearOverride requires MinSweep and a boolean");
        if (f.gear || f.gearOverride)
        {
            bank.gearActuator = lookup(acts, r.gearName);
            const auto &a = r.actuators[bank.gearActuator];
            if (a.open == a.shut) invalid("zero gear travel");
        }
        bank.hasLanding |= f.role == Lamp::Landing;
        bank.hasTaxi |= f.role == Lamp::Taxi;
        bank.lights.push_back(f);
    }
}
