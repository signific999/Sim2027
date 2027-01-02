bool box(const E &e)
{
    return e.tag == "area" && e.children.size() == 1 && e.children[0].tag == "box";
}
double heading(const E &e)
{
    if(onDeck(e))return fleet::Attributes{e.attrs}.num("heading","0")*rad;
    if (e.tag == "vehicle")
        return location(e).yaw;
    return box(e) ? fleet::Attributes{e.children[0].attrs}.num("heading", "0") * rad : 0;
}
struct Gesture
{
    int mode = 0, index = -1;
    POINT center{}, start{};
    E item;
    double alt = 0, base = 0;
    bool changed = false, valid = false;
};
Gesture gesture;
live::DraftMarker previousMarker;
void cancelGesture()
{
    for (auto &m : live::draft)
        if (m.index == gesture.index)
            m = previousMarker;
    gesture = {};
}
bool begin(POINT mouse, int width, int height)
{
    if (!preview || doc.selected < 0 || !here())
        return false;
    for (auto &m : live::draft)
    {
        if (m.index != doc.selected)
            continue;
        POINT p;
        if (!live::project(m.u, width, height, p))
            return false;
        if(m.fixed)return false;
        int mode = live::handleAt(mouse, p, m.rotate);
        if(m.altitude && abs(mouse.x-p.x-65)<=11 && abs(mouse.y-p.y)<=30)mode=4;
        if (!mode)
            return false;
        auto &e = doc.root.children[doc.selected];
        if (!visible[kind(e)] || locked[kind(e)])
            return false;
        if (toolMode == 1 && mode != 1 && mode!=4)
            return false;
        if (toolMode == 2 && mode != 2)
            return false;
        if (toolMode == 3 && box(e))
            mode = 3;
        previousMarker = m;
        gesture = {mode, doc.selected, p, mouse, e, m.u.alt, heading(e)};
        v.zoom = 0;
        live::follow = -1;
        return true;
    }
    return false;
}
void updateGesture(POINT mouse, int width, int height, bool snap)
{
    auto &g = gesture;
    if (!g.mode)
        return;
    g.valid = false;
    g.changed = false;
    if (height <= 0)
        return;
    int dx = mouse.x - g.start.x, dy = mouse.y - g.start.y;
    if (!dx && !dy)
        return;
    auto &e = g.item;
    if(g.mode==4){
        auto &start=previousMarker.u;
        auto scale=v.map?v.span:(Chart(start.lon,start.lat).up*(v.radius()+start.alt)-v.eye()).length()*.62;
        double altitude=g.alt-dy*max(.05,scale*2/height);
        if(snap){
            double step=10/displayUnits::length();
            altitude=round(altitude/step)*step;
        }
        e.attrs["altitude"]=number(clamp(altitude,world->ground(start.lon,start.lat)+5.,50000000.));
    }
    else if (g.mode == 3)
    {
        auto &part = e.children[0];
        auto &original = doc.root.children[g.index].children[0];
        fleet::Attributes a{original.attrs};
        auto size = a.vec("size");
        double base = a.vec("offset", "0 0 0").z - size.z / 2;
        double factor = exp(clamp((dx - dy) / 120., -4., 4.));
        if (snap)
            factor = max(.1, round(factor * 10) / 10);
        size = size * factor;
        part.attrs["size"] = number(size.x) + " " + number(size.y) + " " + number(size.z);
        part.attrs["offset"] = "0 0 " + number(base + size.z / 2);
    }
    else if (g.mode == 2)
    {
        auto angle = [&](POINT p) { return atan2(double(p.x - g.center.x), double(g.center.y - p.y)); };
        double deg = (g.base + angle(mouse) - angle(g.start)) / rad;
        if (snap)
            deg = round(deg / 15) * 15;
        (box(e) ? e.children[0] : e).attrs["heading"] = number(fmod(wrap(deg) + 360, 360));
    }
    else
    {
        double x = (2. * (g.center.x + dx) - width) / height, y = 1. - 2. * (g.center.y + dy) / height;
        auto state = e.attr("state");
        if(onDeck(e)){
            auto ship=unitById(e.attr("host"));
            if(!ship)return;
            auto ray=v.ray(x,y);
            double t=v.hit(ray,v.radius()+g.alt);
            if(t<0)return;
            auto point=ray.origin+ray.dir*t;
            Camera c=ship->origin;
            c.lon=longitude(point);
            c.lat=latitude(point);
            c.alt=g.alt;
            auto local=ship->vehicle.body.attitude.inverse().rotate(fleet::delta(ship->origin,c));
            e.attrs["forward"]=number(local.x);
            e.attrs["port"]=number(local.y);
        }
        else if (state == "airborne" || state == "spaceborne")
        {
            auto r = v.ray(x, y);
            double t = v.hit(r, v.radius() + g.alt);
            if (t < 0)
                return;
            place(e, r.origin + r.dir * t);
        }
        else
        {
            auto original = location(doc.root.children[g.index]);
            double offset = g.alt - world->surfaceAt(original.lon, original.lat, g.alt);
            auto p = v.pick(*world, x, y, offset);
            if (!p)
                return;
            place(e, *p);
        }
    }
    g.valid = true;
    g.changed = true;
}
void finish()
{
    auto g = move(gesture);
    gesture = {};
    if (!g.changed || !g.valid)
        return;
    auto next = doc;
    auto &e=g.item;
    if(onDeck(e) && GetKeyState(VK_SHIFT)<0){
        auto ship=unitById(e.attr("host"));
        if(ship)if(auto level=ship->rig->level(e.attr("level"))){
            fleet::Attributes a{e.attrs};
            double best=3;
            for(auto &site:level->stations){
                double d=hypot(site.point.x-a.num("forward","0"),site.point.y-a.num("port","0"));
                if(d<best){best=d;e.attrs["station"]=site.id;}
            }
            if(pinned(e))for(auto key:{"forward","port","heading","height"})e.attrs.erase(key);
        }
    }
    next.root.children.at(g.index) = move(g.item);
    apply(move(next));
}
// Preview only the dragged object's transform. Do not load assets or write XML
// on mouse motion. Restore the underlying simulator state after drawing.
struct TemporaryPose
{
    fleet::Session *unit = nullptr;
    Camera original;
    dyn::Q attitude;
    struct Passenger { fleet::Session *unit; Camera origin; dyn::Q attitude; };
    vector<Passenger> passengers;
    pilot::SceneryArea *area = nullptr;
    optional<pilot::SceneryArea> saved;
    TemporaryPose()
    {
        if (!gesture.valid)
            return;
        auto &e = gesture.item;
        auto c = location(e);
        int slot = 0;
        for (int i = 0; i < gesture.index; i++)
            if (doc.root.children[i].tag == e.tag)
                ++slot;
        c.alt = world->ground(c.lon, c.lat);
        if (e.tag == "vehicle")
        {
            unit = preview->units.at(slot).sim.get();
            original = unit->origin;
            attitude = unit->vehicle.body.attitude;
            auto state = e.attr("state");
            if(onDeck(e)){
                auto ship=unitById(e.attr("host"));
                auto a=fleet::Attributes{e.attrs};
                auto arm=ship->vehicle.body.attitude.rotate({a.num("forward","0"),a.num("port","0"),0});
                c=ship->origin;
                c.translate(arm.x,arm.y);
                c.alt=original.alt;
            }
            else c.alt = state == "airborne" || state == "spaceborne"
                        ? fleet::Attributes{e.attrs}.num("altitude")
                        : world->startSurface(c.lon,c.lat,e.attr("roadDeck")=="1") + original.alt -
                              world->startSurface(original.lon,original.lat,
                                  doc.root.children[gesture.index].attr("roadDeck")=="1");
            unit->origin = c;
            auto turn=dyn::Q::rotation(dyn::Z * (gesture.base-heading(e)));
            unit->vehicle.body.attitude=turn*attitude;
            if(unit->isDeck()){
                for(auto &other:preview->units)if(other.sim->host==unit){
                    auto &rider=*other.sim;
                    passengers.push_back({&rider,rider.origin,rider.vehicle.body.attitude});
                    auto local=turn.rotate(fleet::delta(original,rider.origin));
                    rider.origin=c;
                    rider.origin.translate(local.x,local.y);
                    rider.origin.alt+=local.z;
                    rider.vehicle.body.attitude=turn*rider.vehicle.body.attitude;
                }
            }
        }
        else
        {
            map<string, int> slots;
            pilot::SceneryArea replacement(c, e, slots);
            area = &preview->areas.at(slot);
            saved.emplace(move(*area));
            *area = move(replacement);
        }
    }
    ~TemporaryPose()
    {
        if (unit)
        {
            unit->origin = original;
            unit->vehicle.body.attitude = attitude;
        }
        for(auto &r:passengers){
            r.unit->origin=r.origin;
            r.unit->vehicle.body.attitude=r.attitude;
        }
        if (area)
            *area = move(*saved);
    }
};
