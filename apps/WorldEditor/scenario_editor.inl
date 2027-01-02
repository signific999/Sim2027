// The document contains simulator XML elements. Preview is recreated transactionally
// with the same loader used by Sim2027, so a bad edit leaves the old scene intact.
namespace scenario
{
using E = pilot::Element;
using namespace std;
struct Document
{
    E root;
    int selected = -1;
    E &pilotNode()
    {
        for (auto &e : root.children)
            if (e.tag == "pilot")
                return e;
        throw runtime_error("Missing pilot");
    }
};
Document doc;
map<string,string> deckWarnings;
void checkDeckClearance();
string layoutHost,layoutLevel;
void leaveLayout(){
    layoutHost.clear();
    layoutLevel.clear();
    live::layoutOverlay=nullptr;
}
vector<size_t> pathInScene;
bool manipulable(const E &e)
{
    if(e.tag=="vehicle")return true;
    if(e.tag!="area" || e.children.size()!=1 || e.attr("id").empty())return false;
    auto &part=e.children.front();
    auto offset=fleet::Attributes{part.attrs}.vec("offset","0 0 0");
    return !part.attrs.contains("texture") && offset.x==0 && offset.y==0 &&
           (part.tag=="box" || (part.tag=="light" && part.attr("type")=="point"));
}

vector<Document> undo, redo;
unique_ptr<pilot::Scene> preview;
filesystem::path sourcePath;
// Compare editor state with normalized XML, but detect outside writes byte for byte.
string baseline, sourceBytes;
HMENU menu;

bool active()
{
    return !doc.root.tag.empty();
}
bool here()
{
    return active() && world && places[placeIndex(doc.root.attr("entry"))].body == v.c.planet;
}
string number(double x)
{
    ostringstream out;
    out << setprecision(15) << x;
    return out.str();
}
string escaped(const string &s)
{
    string out;
    for (char ch : s)
        switch (ch)
        {
        case '&':
            out += "&amp;";
            break;
        case '<':
            out += "&lt;";
            break;
        case '>':
            out += "&gt;";
            break;
        case '"':
            out += "&quot;";
            break;
        default:
            out += ch;
        }
    return out;
}
string xml(const E &e)
{
    string s = "<" + e.tag;
    for (auto &[key, value] : e.attrs)
        s += " " + key + "=\"" + escaped(value) + "\"";
    if (e.children.empty())
        return s + "/>\n";
    s += ">\n";
    for (auto &child : e.children)
        s += "  " + xml(child);
    return s + "</" + e.tag + ">\n";
}
string content(const Document &d)
{
    return "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n" + xml(d.root);
}
bool dirty()
{
    return active() && content(doc) != baseline;
}
bool discard(HWND h);
optional<Launch> previousEnvironment;
bool previousFog=false,previousClouds=false;
void clear()
{
    leaveLayout();
    if(previousEnvironment){
        updateEnvironment(*previousEnvironment);
        previousEnvironment.reset();
        previewFog=previousFog;
        previewClouds=previousClouds;
    }
    pathInScene.clear();
    doc = {};
    preview.reset();
    undo.clear();
    redo.clear();
    sourcePath.clear();
    sourceBytes.clear();
    baseline.clear();
}
void write(const filesystem::path &path, const string &text)
{
    ofstream out(path, ios::binary);
    out << text;
    out.close();
    if (!out)
        throw runtime_error("Cannot write " + path.string());
}
struct Scratch
{
    filesystem::path path;
    ~Scratch()
    {
        error_code ec;
        filesystem::remove(path, ec);
    }
};
void apply(Document next, bool remember = true, bool opening = false)
{
    int index = placeIndex(next.root.attr("entry"));
    if (places[index].body != v.c.planet)
        throw runtime_error("Return to the scenario planet before editing.");
    Scratch tmp{filesystem::path("build") / ("editor-preview-" + to_string(GetCurrentProcessId()) + ".xml")};
    write(tmp.path, content(next));
    Launch config;
    config.loadDensity();
    config.ignoreScenarioWeather=false;
    config.selectScenario(tmp.path.string());
    config.scenarioClouds();
    auto scene = make_unique<pilot::Scene>();
    auto skyNodes=[](const Document &d){
        string result;
        for(auto &e:d.root.children)
            if(e.tag=="dynamicWeather" || e.tag=="Water" || e.tag=="cloudLayer" || e.tag=="airRegion" || e.tag=="surfaceWeather" || e.tag=="volumetrics")result+=xml(e);
        return result;
    };
    bool hasConditions=next.root.attr("conditions")=="1" || doc.root.attr("conditions")=="1";
    bool skyChanged=opening || skyNodes(next)!=skyNodes(doc) || (hasConditions && next.root.attrs!=doc.root.attrs);
    if(!next.root.attr("startUtc").empty() && (opening || next.root.attr("startUtc")!=doc.root.attr("startUtc")))
    {
        v.c.hour=config.epochHours();
        v.c.startHour=v.c.hour-config.editor.meltOffset;
    }
    pilot::Scene::PreviewUnits reusable;
    if(preview && !skyChanged && next.root.attr("entry")==doc.root.attr("entry")){
        // Use the complete authored element as the key. A profile, transform
        // or type change invalidates the old instance, even if its ID matches.
        map<string,shared_ptr<fleet::Session>> byElement;
        size_t slot=0;
        for(auto &e:doc.root.children)if(e.tag=="vehicle"){
            auto &unit=preview->units.at(slot++);
            if(e.attr("state")!="deck" && all_of(e.children.begin(),e.children.end(),[](auto &a){return a.tag=="platform";}))byElement.emplace(xml(e),unit.sim);
        }
        for(auto &e:next.root.children)if(e.tag=="vehicle"){
            auto found=byElement.find(xml(e));
            if(found!=byElement.end())reusable.emplace(e.attr("id"),found->second);
        }
    }
    scene->init(config,*world,pilot::Actor{},&reusable);
    if(skyChanged){
        if(!previousEnvironment){
            previousEnvironment=environment;
            previousFog=previewFog;
            previousClouds=previewClouds;
        }
        updateEnvironment(config);
        environment.scenario.clear(); // scratch file expires after loading
        if(any_of(next.root.children.begin(),next.root.children.end(),[](auto &e){return e.tag=="cloudLayer";}))
            environment.weather.custom=true;
        if(!skyNodes(next).empty()){
            previewFog=previewClouds=true;
        }
    }
    if (remember)
    {
        if (undo.size() >= 64)
            undo.erase(undo.begin());
        undo.push_back(doc);
        redo.clear();
    }
    live::draftLabels.clear();
    doc = move(next);
    preview = move(scene);
    checkDeckClearance();
}
void writeCloudLayer(Document &next)
{
    auto &children=next.root.children;
    auto it=find_if(children.begin(),children.end(),[](auto &e){return e.tag=="cloudLayer";});
    if(it==children.end()){
        children.emplace_back();
        it=prev(children.end());
        it->tag="cloudLayer";
    }
    auto &c=environment;
    auto &a=c.weather;
    const char *modes[]={"global","local","natural"};
    auto &attrs=it->attrs;
    attrs["mode"]=modes[a.mode];
    attrs["base"]=number(c.cloudBase);
    attrs["top"]=number(c.cloudTop);
    attrs["coverage"]=number(c.cloudCover);
    attrs["density"]=number(c.cloudDensity);
    attrs["east"]=number(c.cloudEast);
    attrs["north"]=number(c.cloudNorth);
    attrs["radius"]=number(a.region);
    attrs["transition"]=number(a.fade);
    attrs["seed"]=to_string(a.seed);
    attrs["evolution"]=number(a.rate);
    attrs["seasonal"]=to_string(a.seasonal);
    attrs["motion"]=to_string(a.motion);
    attrs["layers"]=to_string(a.layers);
}
void storeCloudLayer(){
    auto next=doc;
    writeCloudLayer(next);
    scenario::apply(move(next));
}
void writeGround(Document &next)
{
    auto &children=next.root.children;
    auto ground=find_if(children.begin(),children.end(),[](auto &e){return e.tag=="surfaceWeather";});
    if(ground==children.end()){
        children.emplace_back();
        ground=prev(children.end());
        ground->tag="surfaceWeather";
    }
    auto &g=environment.weather.ground;
    auto &values=ground->attrs;
    values["mode"]=to_string(g.mode);
    values["line"]=number(g.line);
    values["snow"]=number(g.snow);
    values["wet"]=number(g.wet);
    values["cleared"]=number(g.cleared);
    values["lat"]=number(g.lat);
    values["lon"]=number(g.lon);
    values["radius"]=number(g.radius);
    values["fade"]=number(g.fade);
    values["rise"]=number(g.rise);
    values["meltHours"]=number(g.meltHours);
    values["snowWidth"]=number(g.width);
    auto &ap=g.airport;
    values["airportOverride"]=ap.enabled?"1":"0";
    auto writeAirport=[](auto &attrs,const auto &r){
        attrs["airport"]=r.id;
        attrs["taxiMode"]=to_string(r.taxiMode);
        for(auto p:{&r.runway,&r.taxi}){
            string prefix=p==&r.runway?"runway":"taxi";
            attrs[prefix+"Wet"]=number(p->wet);
            attrs[prefix+"WaterMm"]=number(p->water);
            attrs[prefix+"Snow"]=number(p->snow);
            attrs[prefix+"Ice"]=number(p->ice);
            attrs[prefix+"Treatment"]=to_string(p->treatment);
        }
    };
    writeAirport(values,ap.rule(0));
    auto &rules=ground->children;
    int index=1;
    for(auto it=rules.begin();it!=rules.end();){
        if(it->tag!="airportSurface"){++it;continue;}
        if(index>=ap.count)it=rules.erase(it);
        else{writeAirport(it->attrs,ap.rule(index++));++it;}
    }
    while(index<ap.count){
        auto &child=rules.emplace_back();
        child.tag="airportSurface";
        writeAirport(child.attrs,ap.rule(index++));
    }
}
void storeSurfaceWeather()
{
    auto next=doc;
    writeGround(next);
    if(content(next)==content(doc))return;
    // Ground sliders update the live renderer directly. Avoid reloading vehicles during a drag.
    if(undo.size()>=64)undo.erase(undo.begin());
    undo.push_back(doc);
    redo.clear();
    doc=move(next);
}
void captureConditions()
{
    auto next=doc;
    writeCloudLayer(next);
    writeGround(next);
    auto &a=environment.weather;
    auto &p=next.root.attrs;
    auto date=Astronomy_UtcFromTime(Astronomy_AddDays(Astronomy_MakeTime(2026,6,21,0,0,0),v.c.hour/24+.000000001));
    char time[48];
    sprintf_s(time,"%04d-%02d-%02dT%02d:%02dZ",date.year,date.month,date.day,date.hour,date.minute);
    p["startUtc"]=time;
    p["conditions"]="1";
    if(a.humidity>=0)p["humidity"]=number(a.humidity);else p.erase("humidity");
    auto &d=a.dynamic;
    auto &profile=a.windProfile;
    erase_if(next.root.children,[](const E &e){return e.tag=="dynamicWeather";});
    E timeline;
    timeline.tag="dynamicWeather";
    timeline.attrs={{"elapsedHours",number(v.c.hour-v.c.startHour)},{"enabled",to_string(d.enabled)},{"autoSurface",to_string(d.autoSurface)},{"autoFog",to_string(d.autoFog)},
        {"temperature",number(d.temperature)},{"lapse",number(d.lapse)},{"precipitation",number(d.precipitation)},
        {"drying",number(d.drying)},{"lon",number(d.lon)},{"lat",number(d.lat)},{"radius",number(d.radius)},
        {"fade",number(d.fade)},{"east",number(d.east)},{"north",number(d.north)},
        {"gustKts",number(profile.gustKts)},{"gustRate",number(profile.gustRate)},{"variability",number(profile.variability)},
        {"vertical",number(profile.vertical)},{"turbulence",number(profile.turbulence)}};
    {
        auto &m=a.thermal;
        E e;e.tag="temperature";
        e.attrs={
            {"mode",to_string(m.mode)},
            {"inversion",to_string(m.inversion)},
            {"daily",to_string(m.daily)},
            {"surfaces",to_string(m.surfaces)},
            {"solar",to_string(m.solar)},
            {"adjustment",number(m.adjustment)},
            {"range",number(m.range)},
            {"strength",number(m.strength)},
            {"ceiling",number(m.ceiling)},
            {"anomaly",number(m.anomaly)},
            {"lon",number(m.lon)},
            {"lat",number(m.lat)},
            {"radius",number(m.radius)},
            {"fade",number(m.fade)},
            {"east",number(m.east)},
            {"north",number(m.north)},
            {"start",number(m.start)},
            {"duration",number(m.duration)},
        };
        timeline.children.push_back(move(e));
    }
    for(int i=0;i<d.count;i++){
        auto &k=d.keys[i];
        E e;e.tag="key";
        e.attrs={{"hour",number(k.hour)},{"temperature",number(k.temperature)},{"humidity",number(k.humidity)},
            {"precipitation",number(k.precipitation)},{"cover",number(k.cover)},{"speed",number(k.speed)},
            {"from",number(k.from)},{"visibility",number(k.visibility)}};
        timeline.children.push_back(move(e));
    }
    for(int i=0;i<profile.count;i++){
        auto &l=profile.layers[i];
        E e;e.tag="windLayer";
        e.attrs={{"height",number(l.height)},{"speed",number(l.speed)},{"from",number(l.from)}};
        timeline.children.push_back(move(e));
    }
    next.root.children.push_back(move(timeline));
    p["seaState"]=number(environment.seaState);
    p["whitecaps"]=number(environment.whitecaps);
    p["windMode"]=number(a.windMode);
    p["windKts"]=number(a.windKts);
    p["windFrom"]=number(a.windFrom);
    p["clarity"]=number(a.clarity);
    p["airPreset"]=number(a.airPreset);
    p["visibilityKm"]=number(a.visibilityKm);
    p["ceilingM"]=number(a.ceilingM);
    p["depthM"]=number(a.depthM);
    p["featherM"]=number(a.featherM);
    p["confined"]=number(a.confined);
    auto &children=next.root.children;
    erase_if(children,[](const E &e){return e.tag=="airRegion";});
    for(auto &r:a.regions)if(r.mode){
        const char *modes[]={"","departure","fixed","basin"};
        E e;
        e.tag="airRegion";
        e.attrs={{"mode",modes[r.mode]},{"lat",number(r.lat)},{"lon",number(r.lon)},
            {"radius",number(r.radiusKm)},{"fade",number(r.fadeKm)},{"visibility",number(r.visibility)},
            {"ceiling",number(r.ceiling)},{"depth",number(r.depth)},{"transition",number(r.transition)},
            {"valleys",number(r.valleys)}};
        children.push_back(move(e));
    }
    if(content(next)==content(doc))return;
    pathInScene.clear();
    next.selected=-1;
    scenario::apply(move(next));
}
void history(bool back)
{
    auto &from = back ? undo : redo;
    auto &to = back ? redo : undo;
    if (from.empty())
        return;
    Document old = doc;
    apply(from.back(), false);
    from.pop_back();
    to.push_back(move(old));
}
Camera location(const E &e);
void place(E &e, V point);
int toolMode = 0;
bool visible[3] = {true, true, true}, locked[3] = {};
int kind(const E &e)
{
    return e.tag == "vehicle" ? 0 : e.children[0].tag == "box" ? 1 : 2;
}
fleet::Session *unitById(const string &id)
{
    if(preview)for(auto &u:preview->units)if(u.id==id)return u.sim.get();
    return nullptr;
}
E *expertNode(E &vehicle)
{
    for(auto &node:vehicle.children)if(node.tag=="expertPilot")return &node;
    return nullptr;
}
void addExpert(int index)
{
    auto next=doc;
    auto &item=next.root.children.at(index);
    auto sim=unitById(item.attr("id"));
    if(!sim || item.attr("state")!="airborne" || sim->vehicle.spec.kind!=dyn::Kind::Wing ||
       sim->hold.configured || sim->hold.legacySteering || sim->recovery.active)
        throw runtime_error("Choose an airborne fixed wing without a drone, flight profile hold or recovery.");
    E pilot;
    pilot.tag="expertPilot";
    pilot.attrs["objective"]="route";
    auto tas=(sim->vehicle.body.velocity-sim->environment().wind).length();
    pilot.attrs["airspeed"]=number(tas);
    item.children.push_back(move(pilot));
    scenario::apply(move(next));
}
void removeExpert(int index)
{
    auto next=doc;
    erase_if(next.root.children.at(index).children,[](auto &n){return n.tag=="expertPilot";});
    scenario::apply(move(next));
}
void editExpert(int index,const string &key,const string &value,const string &subject={})
{
    auto next=doc;
    auto &item=next.root.children.at(index);
    auto pilot=expertNode(item);
    if(!pilot)throw runtime_error("Expert pilot not found");
    if(key=="objective"){
        if(value!="pursue" && value!="evade")pilot->attrs.erase("decisionSeed");
        if(value=="escort")pilot->attrs["subject"]=subject;
        else pilot->attrs.erase("subject");
    }
    pilot->attrs[key]=value;
    scenario::apply(move(next));
}
// Start on a circle tangent to the starting heading. Give the pilot twice
// the still-air turn radius at 20 degrees of bank to acquire each leg.
void createPatrol(int index)
{
    auto next=doc;
    auto &item=next.root.children.at(index);
    auto pilot=expertNode(item);
    auto sim=unitById(item.attr("id"));
    if(!pilot || !pilot->children.empty() || !sim || !sim->expert)
        throw runtime_error("A sample patrol needs an empty route.");
    double speed=sim->expert->speed;
    double r=max(1000.,2*speed*speed/(sim->environment().gravity*tan(20*rad)));
    if(!(r<=99000))throw runtime_error("Lower the target airspeed before creating a patrol within 200 km.");
    double course=sim->heading;
    for(int i=1;i<=16;++i){
        double angle=i*2*dyn::pi/16;
        double forward=r*sin(angle),right=r*(1-cos(angle));
        E point;
        point.tag="waypoint";
        point.attrs={{"east",number(forward*sin(course)+right*cos(course))},
                     {"north",number(forward*cos(course)-right*sin(course))},
                     {"altitude",item.attr("altitude")},{"radius",number(min(5000.,.12*r))}};
        pilot->children.push_back(move(point));
    }
    pilot->attrs["objective"]="patrol";
    pilot->attrs.erase("decisionSeed");
    pilot->attrs.erase("subject");
    scenario::apply(move(next));
}
// Edit only the selected aircraft's overrides. Keep the vehicle profile and
// any legacy airTarget geometry intact, including when the master is off.
void setFlightControl(int index,const string &key,const string &value)
{
    auto next=doc;
    auto &aircraft=next.root.children.at(index);
    if(expertNode(aircraft))throw runtime_error("Remove the expert pilot before using drone controls.");
    auto &items=aircraft.children;
    auto overrideNode=find_if(items.begin(),items.end(),[](auto &n){return n.tag=="autopilot";});
    if(overrideNode==items.end()){
        auto sim=unitById(aircraft.attr("id"));
        if(!sim || !sim->canHold())throw runtime_error("Flight control unavailable");
        items.emplace_back();
        overrideNode=prev(items.end());
        overrideNode->tag="autopilot";
        // Setting power alone must not silently engage the autopilot.
        if(!sim->hold.configured){
            if(!sim->hold.legacySteering && key!="enabled")overrideNode->attrs["enabled"]="0";
            if(key=="throttle")overrideNode->attrs["autoTrim"]="0";
        }
    }
    overrideNode->attrs[key]=value;
    scenario::apply(move(next));
}
void resetFlightControls(int index)
{
    auto next=doc;
    erase_if(next.root.children.at(index).children,[](auto &n){return n.tag=="autopilot";});
    scenario::apply(move(next));
}
void toggleStartPaused()
{
    auto next=doc;
    if(next.root.attr("startPaused")=="1")next.root.attrs.erase("startPaused");
    else next.root.attrs["startPaused"]="1";
    scenario::apply(move(next));
}
bool onDeck(const E &e){return e.attr("state")=="deck";}
bool flying(const E &e){return e.attr("state")=="airborne" || e.attr("state")=="spaceborne";}
bool pinned(const E &e){return onDeck(e) && (!e.attr("catapult").empty() || !e.attr("station").empty());}
string uniqueId(string base)
{
    base.erase(remove_if(base.begin(),base.end(),[](unsigned char c){
        return !isalnum(c) && c!='_' && c!='-';
    }),base.end());
    if(base.empty())base="Vehicle";
    base=base.substr(0,50);
    for(int n=1;;++n){
        string id=base+to_string(n);
        if(none_of(doc.root.children.begin(),doc.root.children.end(),[&](auto &e){return e.attr("id")==id;}))
            return id;
    }
}
// Test the camera ray against the same walkable triangles used by the simulator.
// The resulting coordinates remain relative to the ship when it moves.
void checkDeckClearance()
{
    deckWarnings.clear();
    for(auto &e:doc.root.children){
        if(!onDeck(e))continue;
        auto id=e.attr("id");
        auto ship=unitById(e.attr("host")),guest=unitById(id);
        if(!ship || !guest)continue;
        auto level=ship->rig->level(e.attr("level"));
        if(!level)continue;
        auto q=ship->vehicle.body.attitude.inverse();
        auto p=q.rotate(fleet::delta(ship->origin,guest->origin));
        for(auto &wheel:guest->vehicle.spec.wheels){
            auto contact=p+q.rotate(guest->vehicle.body.attitude.rotate(wheel.mount));
            if(!ship->rig->floorAt(*level,contact.x,contact.y)){
                deckWarnings[id]="Check wheel support at edge";
                break;
            }
        }
        for(auto &other:doc.root.children){
            if(other.attr("host")!=e.attr("host") || other.attr("level")!=level->id || other.attr("id")==id)continue;
            auto unit=unitById(other.attr("id"));
            if(!unit)continue;
            double radius=guest->vehicle.spec.bodyRadius+unit->vehicle.spec.bodyRadius;
            if(fleet::delta(guest->origin,unit->origin).length()<radius){
                deckWarnings[id]="Check spacing with "+other.attr("id");
                break;
            }
        }
    }
}
void releaseStation(int index)
{
    auto next=doc;
    auto &e=next.root.children.at(index);
    auto ship=unitById(e.attr("host")),guest=unitById(e.attr("id"));
    auto q=ship->vehicle.body.attitude.inverse();
    auto p=q.rotate(fleet::delta(ship->origin,guest->origin));
    auto nose=q.rotate(guest->vehicle.body.attitude.rotate(dyn::X));
    e.attrs.erase("station");
    e.attrs.erase("catapult");
    e.attrs["forward"]=number(p.x);
    e.attrs["port"]=number(p.y);
    e.attrs["heading"]=number(-atan2(nose.y,nose.x)/rad);
    scenario::apply(move(next));
}
const fleet::Rig::Level *activeLevel()
{
    auto ship=unitById(layoutHost);
    return ship && ship->rig ? ship->rig->level(layoutLevel):nullptr;
}
void drawLayout(HDC dc,int w,int h)
{
    auto l=activeLevel();
    if(!l)return;
    auto ship=unitById(layoutHost);
    auto screen=[&](double x,double y,POINT &p){
        auto c=ship->origin;
        auto a=ship->vehicle.body.attitude.rotate({x,y,l->high.z});
        c.translate(a.x,a.y);
        telemetry::Vehicle u{};
        u.body=int(c.planet);u.lon=c.lon;u.lat=c.lat;u.alt=c.alt+a.z;
        return live::project(u,w,h,p);
    };
    auto pen=CreatePen(PS_DOT,1,RGB(72,121,134));
    auto old=SelectObject(dc,pen);
    int mode=SetBkMode(dc,TRANSPARENT);
    int grid=(v.span>100?20:5)*(displayUnits::imperial?3:1);
    double step=grid/displayUnits::length();
    auto line=[&](double x,double y,double dx,double dy){
        POINT a,b;
        if(screen(x,y,a) && screen(x+dx,y+dy,b)){
            MoveToEx(dc,a.x,a.y,nullptr);LineTo(dc,b.x,b.y);
        }
    };
    auto lo=l->low,hi=l->high;
    for(double x=ceil(lo.x/step)*step;x<=hi.x;x+=step)line(x,lo.y,0,hi.y-lo.y);
    for(double y=ceil(lo.y/step)*step;y<=hi.y;y+=step)line(lo.x,y,hi.x-lo.x,0);
    SelectObject(dc,old);DeleteObject(pen);
    SetBkMode(dc,mode);
    SetTextColor(dc,RGB(108,241,216));
    auto title="  "+layoutHost+"  /  "+l->name+"   |   "+to_string(grid)+" "+displayUnits::unit()+" grid   |   Shift-drag to snap   |   Esc to exit  ";
    TextOutA(dc,12,12,title.c_str(),int(title.size()));
    if(doc.selected>=0){
        auto warning=deckWarnings.find(doc.root.children.at(doc.selected).attr("id"));
        if(warning!=deckWarnings.end()){
            SetTextColor(dc,RGB(255,193,100));
            TextOutA(dc,12,32,warning->second.c_str(),int(warning->second.size()));
        }
    }
    for(auto &site:l->stations){
        POINT p;
        if(!screen(site.point.x,site.point.y,p))continue;
        bool used=false;
        for(auto &e:doc.root.children)if(e.attr("host")==layoutHost &&
            ((e.attr("level")==l->id && e.attr("station")==site.id) ||
             (!site.catapult.empty() && e.attr("catapult")==site.catapult)))used=true;
        SetTextColor(dc,used?RGB(255,193,100):RGB(108,241,216));
        auto text="+ "+site.name+(used?" (occupied)":"");
        TextOutA(dc,p.x-3,p.y-7,text.c_str(),int(text.size()));
    }
}
void editLevel(string host,string key)
{
    layoutHost=host;layoutLevel=key;
    auto l=activeLevel();
    if(!l){leaveLayout();return;}
    auto ship=unitById(host);
    live::follow=-1;
    v.map=true;v.fly=false;v.focus.reset();v.zoom=0;
    auto q=ship->vehicle.body.attitude;
    auto a=q.rotate((l->low+l->high)*.5),nose=q.rotate(dyn::X);
    v.c.lon=ship->origin.lon;v.c.lat=ship->origin.lat;
    v.c.translate(a.x,a.y);
    v.c.pitch=-90*rad;v.c.yaw=atan2(nose.x,nose.y)-90*rad;
    auto size=l->high-l->low;
    v.span=max(size.x,size.y)*.6;
    v.c.alt=ship->origin.alt+35+v.span/.62;
    live::layoutOverlay=drawLayout;
}
bool pickDeck(E &e,Ray ray)
{
    if(!preview || !here() || !visible[0])return false;
    double nearest=1e12;
    string id,level;
    V point{};
    for(auto &u:preview->units){
        auto &ship=*u.sim;
        if(!ship.isDeck() || u.id==e.attr("id"))continue;
        Chart b(ship.origin.lon,ship.origin.lat);
        auto local=[&](V d){
            return ship.vehicle.body.attitude.inverse().rotate({d.dot(b.east),d.dot(b.north),d.dot(b.up)});
        };
        V start=local(ray.origin-b.up*(v.radius()+ship.origin.alt)),dir=local(ray.dir);
        for(auto &panel:ship.panels){
            auto node=ship.rig->deckFaces.at(&panel-ship.panels.data()).node;
            if(auto l=activeLevel();l && (u.id!=layoutHost || !l->owns(node)))continue;
            double slope=dir.dot(panel.normal);
            if(!panel.inv || panel.normal.z<.5 || slope>=-1e-6)continue;
            double t=(panel.a-start).dot(panel.normal)/slope;
            if(t<=0 || t>=nearest)continue;
            V d=start+dir*t-panel.a;
            double a=d.cross(panel.v).z*panel.inv,bary=panel.u.cross(d).z*panel.inv;
            if(min({a,bary,1-a-bary})< -1e-7)continue;
            nearest=t;
            point=start+dir*t;
            id=u.id;
            level.clear();
            for(auto &l:ship.rig->levels)if(l.owns(node)){level=l.id;break;}
        }
    }
    if(id.empty())return false;
    e.attrs.erase("roadDeck");
    e.attrs["state"]="deck";
    e.attrs["host"]=id;
    e.attrs["forward"]=number(point.x);
    e.attrs["port"]=number(point.y);
    if(level.empty())e.attrs["height"]=number(point.z+.25);
    else e.attrs["level"]=level;
    e.attrs["heading"]="0";
    return true;
}
#include "editor_gizmo.inl"
void draw()
{
    live::draft.clear();
    // Scene::draw begins its own object pass. A second pass would age out
    // the previous frame's cached meshes before they can be reused.
    if (!preview || !here())
    {
        gpu->beginObjects();
        gpu->lights.clear();
        return;
    }
    auto c = v.c;
    TemporaryPose pose;
    // A pilot starts the simulator in Follow. Orbiting the walker here would
    // offset every scene mesh from the camera used for terrain and markers.
    preview->mode = "Normal";
    preview->walker = c;
    preview->viewed = -1;
    if(!v.map || !activeLevel())leaveLayout();
    auto level=activeLevel();
    auto included=[&](const E &e){
        if(!level)return true;
        if(e.attr("host")!=layoutHost)return false;
        if(!e.attr("level").empty())return e.attr("level")==layoutLevel;
        for(auto &s:level->stations)if(!s.catapult.empty() && s.catapult==e.attr("catapult"))return true;
        return false;
    };
    if (!level && visible[0] && visible[1] && visible[2])
        preview->draw(c, *gpu, *world, false);
    else
    {
        // Filter the display copy only. Scenario data and pilot assignment remain intact.
        auto filtered = make_unique<pilot::Scene>();
        filtered->walker = c;
        filtered->viewed = -1;
        if (visible[0]){
            size_t slot=0;
            for(auto &e:doc.root.children)if(e.tag=="vehicle"){
                auto &unit=preview->units.at(slot++);
                if(included(e) || unit.id==layoutHost)filtered->units.push_back(unit);
            }
        }
        struct Restore { fleet::Rig *rig=nullptr; ~Restore(){if(rig)rig->isolatedLevel=-1;} } restore;
        if(level){
            restore.rig=unitById(layoutHost)->rig.get();
            restore.rig->isolatedLevel=int(level-restore.rig->levels.data());
        }
        for (auto &area : preview->areas)
            if (!level && visible[area.items.front().light ? 2 : 1])
                filtered->areas.push_back(area);
        filtered->draw(c, *gpu, *world, false);
    }
    size_t j = 0, k = 0;
    for (int i = 0; i < int(doc.root.children.size()); i++)
    {
        auto &e = gesture.valid && gesture.index == i ? gesture.item : doc.root.children[i];
        if(!included(e) || !manipulable(e)){
            j+=e.tag=="vehicle";
            k+=e.tag=="area";
            continue;
        }
        live::DraftMarker m{};
        m.index = i;
        m.selected = i == doc.selected;
        auto &u = m.u;
        u.body = int(v.c.planet);
        u.heading = heading(e);
        strncpy_s(u.id, e.attr("id").c_str(), _TRUNCATE);
        if (e.tag == "area")
        {
            auto &area = preview->areas.at(k++);
            u.lon = area.center.lon;
            u.lat = area.center.lat;
            u.alt = area.center.alt + area.items[0].offset.z;
            m.rotate = box(e);
            strncpy_s(u.type, m.rotate ? "Box" : "Light", _TRUNCATE);
        }
        else
        {
            auto &sim = *preview->units.at(j++).sim;
            m.altitude=flying(e);
            m.fixed=pinned(e);
            if(onDeck(e)){
                auto nose=sim.vehicle.body.attitude.rotate(dyn::X);
                u.heading=atan2(nose.x,nose.y);
            }
            u.lon = sim.origin.lon;
            u.lat = sim.origin.lat;
            u.alt = sim.origin.alt;
            strncpy_s(u.type, sim.type.c_str(), _TRUNCATE);
        }
        if (visible[kind(e)] && !locked[kind(e)])
            live::draft.push_back(m);
    }
}
void open(const filesystem::path &path)
{
    // Keep the source stable while the XML reader and the overwrite guard read it.
    ifstream file(path.c_str(),ios::binary,_SH_DENYWR);
    if(!file)throw runtime_error("Cannot open "+path.string());
    auto root=E::read(path);
    string bytes(istreambuf_iterator<char>(file),{});
    file.close();
    leaveLayout();
    if (root.tag != "scenario")
        throw runtime_error("Expected a scenario.");
    int index = placeIndex(root.attr("entry"));
    live::follow = -1;
    go(index);
    apply({root}, false, true);
    pathInScene.clear();
    sourcePath=path;
    sourceBytes=move(bytes);
    baseline=content(doc);
    undo.clear();
    redo.clear();
    for (int i = 0; i < int(doc.root.children.size()); i++)
        if (manipulable(doc.root.children[i]))
        {
            doc.selected = i;
            if(doc.root.children[i].tag=="vehicle"){
                auto &sim=*preview->units.front().sim;
                v.c.lon=sim.origin.lon;
                v.c.lat=sim.origin.lat;
                v.c.alt=sim.origin.alt;
                double distance=sim.isDeck()?370:52;
                v.c.translate(0,-distance);
                v.c.alt+=distance*.65;
                v.c.pitch=-atan(.65);
                v.c.yaw=0;
                v.focus.reset();
            }
            break;
        }
}
Camera location(const E &e)
{
    if(onDeck(e)){
        if(auto unit=unitById(e.attr("id")))return unit->origin;
    }
    auto &p = places[placeIndex(doc.root.attr("entry"))];
    Camera c;
    c.planet = p.body;
    c.lat = p.lat;
    c.lon = p.lon;
    c.yaw = p.heading * rad;
    return pilot::Scene::location(e, c);
}
void setRoadSurface(E &e,double altitude)
{
    if(e.tag!="vehicle")return;
    if(e.attr("state","parked")=="parked"){
        auto c=location(e);
        if(world->picksRoadDeck(c.lon,c.lat,altitude)){
            e.attrs["roadDeck"]="1";
            return;
        }
    }
    e.attrs.erase("roadDeck");
}
void place(E &e, V point)
{
    e.attrs.erase("east");
    e.attrs.erase("north");
    e.attrs["lat"] = number(latitude(point));
    e.attrs["lon"] = number(longitude(point));
    // Use the picked elevation even if the camera moved before Add.
    setRoadSurface(e,point.length()-v.radius());
}
void focus()
{
    if (doc.selected < 0 || !here())
        return;
    auto &e=doc.root.children[doc.selected];
    auto c = location(e);
    if(e.tag=="vehicle")if(auto unit=unitById(e.attr("id")))c=unit->origin;
    live::follow = -1;
    v.map = true;
    v.c.lat = c.lat;
    v.c.lon = c.lon;
    v.c.yaw = 0;
    v.c.pitch = -90 * rad;
    v.span = 120;
    if(e.tag=="vehicle"){
        auto unit=unitById(e.attr("id"));
        if(unit)v.span=clamp(double(unit->model.spec.bodyRadius)*1.6,25.,500.);
        if(flying(e)){
            v.map=false;
            v.c.alt=c.alt+v.span/.62;
        }
    }
    if(v.map)v.c.alt=max(c.alt,world->ground(c.lon,c.lat))+v.span/.62;
    v.zoom = 0;
    v.focus.reset();
}
string field(HWND h, int id)
{
    char text[512];
    GetDlgItemTextA(h, id, text, sizeof(text));
    return text;
}
void requireID(const string &id)
{
    if (id.empty() || id.size() > 64 ||
        id.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_-") != string::npos)
        throw runtime_error("Use 1-64 letters, digits, underscores or hyphens.");
}
void persist(Document next, const string &name, filesystem::path dir = "scenarios")
{
    bool replace=!sourcePath.empty() && dir==sourcePath.parent_path() && name==sourcePath.stem().string();
    if(!replace)requireID(name);
    filesystem::path dest = replace ? sourcePath : dir / (name+".xml");
    auto text = content(next);
    Scratch temp{dir / (".world-editor-" + to_string(GetCurrentProcessId()) + ".tmp")};
    write(temp.path, text);
    auto check = E::read(temp.path);
    if (check.tag != "scenario" || check.children.size() != next.root.children.size())
        throw runtime_error("Invalid scenario XML");
    if (replace)
    {
        ifstream in(dest, ios::binary);
        if (!in || string(istreambuf_iterator<char>(in), {}) != sourceBytes)
            throw runtime_error("File changed externally. Use Save As.");
    }
    if (!MoveFileExW(temp.path.c_str(), dest.c_str(),
                     MOVEFILE_WRITE_THROUGH | (replace ? MOVEFILE_REPLACE_EXISTING : 0)))
        throw runtime_error("Could not save. Choose a new file name or check write permissions.");
    sourcePath=dest;
    sourceBytes=baseline=text;
    doc = move(next);
}
struct Form
{
    bool saving, adding;
    E item;
};
void choices(HWND h,int control,const vector<string> &items,string value)
{
    SendDlgItemMessage(h,control,CB_RESETCONTENT,0,0);
    int selected=0;
    for(auto &item:items){
        auto i=SendDlgItemMessage(h,control,CB_ADDSTRING,0,LPARAM(item.c_str()));
        if(item==value)selected=int(i);
    }
    SendDlgItemMessage(h,control,CB_SETCURSEL,selected,0);
}
void profileChoices(HWND h,string current)
{
    vector<string> list={"Automatic"};
    auto info=fleet::startInfo(field(h,302));
    list.insert(list.end(),info.names.begin(),info.names.end());
    choices(h,311,list,current);
    EnableWindow(GetDlgItem(h,311),list.size()>1);
}
const fleet::Rig::Level *chosenLevel(HWND h)
{
    int i=int(SendDlgItemMessage(h,319,CB_GETCURSEL,0,0))-1;
    auto ship=unitById(field(h,315));
    return ship && ship->rig && i>=0 ? &ship->rig->levels.at(i):nullptr;
}
void levelChoices(HWND h,string key,bool first)
{
    vector<string> list={"Automatic"};
    int index=0;
    if(auto ship=unitById(field(h,315)))
        if(ship->rig)for(auto &l:ship->rig->levels){
            list.push_back(l.name);
            if(key==l.id || (first && list.size()==2))index=int(list.size())-1;
        }
    choices(h,319,list,"");
    SendDlgItemMessage(h,319,CB_SETCURSEL,index,0);
}
void stationChoices(HWND h,string station,bool center=false)
{
    vector<string> list={"Free on deck"};
    if(auto l=chosenLevel(h)){
        int index=0;
        for(auto &site:l->stations){
            list.push_back(site.name);
            if(site.id==station)index=int(list.size())-1;
        }
        choices(h,316,list,"");
        SendDlgItemMessage(h,316,CB_SETCURSEL,index,0);
        if(center){
            auto p=(l->low+l->high)*.5;
            SetDlgItemTextA(h,317,number(p.x*displayUnits::length()).c_str());
            SetDlgItemTextA(h,318,number(p.y*displayUnits::length()).c_str());
        }
    }else{
        if(auto ship=unitById(field(h,315)))
            if(ship->rig)for(auto &rail:ship->rig->rails)list.push_back(rail.name);
        choices(h,316,list,station);
    }
}
void enableFields(HWND h)
{
    string state=field(h,303);
    bool flight=state=="airborne" || state=="spaceborne", deck=state=="deck";
    bool freeDeck=deck && SendDlgItemMessage(h,316,CB_GETCURSEL,0,0)==0;
    for(int id:{307,309,312,313})EnableWindow(GetDlgItem(h,id),flight);
    for(int id:{304,305})EnableWindow(GetDlgItem(h,id),!deck);
    for(int id:{315,316,319})EnableWindow(GetDlgItem(h,id),deck);
    for(int id:{317,318})EnableWindow(GetDlgItem(h,id),freeDeck);
    EnableWindow(GetDlgItem(h,306),!deck || freeDeck);
    EnableWindow(GetDlgItem(h,308),flight || state=="floating");
    EnableWindow(GetDlgItem(h,314),state=="floating");
    for(int id:{304,305,306,309,313,314})
        EnableWindow(GetDlgItem(h,id+1000),IsWindowEnabled(GetDlgItem(h,id)));
    SetDlgItemText(h,206,deck?"Relative HDG (deg)":"Heading (deg)");
    SetDlgItemText(h,320,deck?"Choose host, level and station. Free placement uses ship-relative offsets.":
        state=="airborne"?"Blank speed is automatic. Set throttle and drone autopilot in the Inspector.":
        flight?"Altitude is above sea level. Positive climb values move up.":
        state=="floating"?"Place a buoyant vessel on water. Speed is along its heading.":
        "The vehicle rests on the surface. Heading is clockwise from north.");
}
// Native dialog sliders mirror exact text fields. Trackbar notifications
// come from user input only, so synchronizing typed values cannot round them.
bool dialogSliders(HWND h,UINT msg,WPARAM key,LPARAM arg)
{
    if(msg!=WM_HSCROLL && !(msg==WM_COMMAND && HIWORD(key)==EN_CHANGE))return false;
    if(!arg)return false;
    bool sliding=msg==WM_HSCROLL;
    int control=GetDlgCtrlID(HWND(arg));
    int id=sliding?control-1000:control;
    if(id>=410 && id<=412)id=407;
    bool rgb=id==407;
    int first=rgb?1410:id+1000;
    if(!GetDlgItem(h,first))return false;
    int limit;
    switch(id){
    case 103:case 107:case 304:case 309:case 402:limit=90;break;
    case 104:case 305:case 313:case 403:limit=180;break;
    case 106:case 306:case 406:limit=360;break;
    case 314:case 407:limit=1;break;
    default:return false;
    }
    if(sliding && LOWORD(key)==TB_ENDTRACK)return true;
    int scale=limit==1?1000:10;
    istringstream input(field(h,id));
    string value;
    for(int i=0;i<(rgb?3:1);++i){
        int track=first+i;
        string part;
        if(!(input>>part))part="0";
        if(sliding && track==control)
            part=number(int(SendDlgItemMessage(h,track,TBM_GETPOS,0,0))/double(scale));
        if(!sliding){
            double n;
            if(!(istringstream(part)>>n) || !isfinite(n))continue;
            int low=limit==1?0:-limit;
            SendDlgItemMessage(h,track,TBM_SETRANGE,FALSE,MAKELONG(low*scale,limit*scale));
            SendDlgItemMessage(h,track,TBM_SETPOS,TRUE,lround(clamp(n,double(low),double(limit))*scale));
        }
        if(i)value+=" ";
        value+=part;
    }
    if(sliding)SetDlgItemText(h,id,value.c_str());
    return true;
}
bool exerciseDialog = false;
string testError;
INT_PTR CALLBACK dialog(HWND h, UINT msg, WPARAM key, LPARAM arg)
{
    try
    {
        if(dialogSliders(h,msg,key,arg))return TRUE;
        if (msg == WM_INITDIALOG)
        {
            SetWindowLongPtr(h, DWLP_USER, arg);
            auto &f = *reinterpret_cast<Form *>(arg);
            if (f.saving)
            {
                SetDlgItemText(h, 301, sourcePath.stem().string().c_str());
                SetDlgItemText(h, 302, doc.root.attr("description").c_str());
                return TRUE;
            }
            auto &e = f.item;
            auto c = location(e);
            auto set = [&](int id, string text) { SetDlgItemText(h, id, text.c_str()); };
            set(301, e.attr("id"));
            set(304, number(c.lat));
            set(305, number(c.lon));
            set(306, number(c.yaw / rad));
            if (displayUnits::imperial)
            {
                set(207, "Altitude MSL (ft)");
                set(208, "Speed (mph)");
            }
            set(307, displayUnits::scaled(e.attr("altitude", number(world->ground(c.lon, c.lat) + 500)), displayUnits::length()));
            set(308, e.attrs.contains("speed") ? displayUnits::scaled(e.attr("speed"),displayUnits::speed()) : "");

            set(309, e.attr("pitch", "0"));
            SetWindowText(h,f.adding?"Add vehicle to scenario":"Edit scenario vehicle");
            SetDlgItemText(h,IDOK,f.adding?"Add vehicle":"Apply");
            choices(h,302,fleet::catalog(),e.attr("type","Trainer"));
            profileChoices(h,e.attr("profile"));
            vector<string> hosts;
            if(preview)for(auto &u:preview->units){
                if(!f.adding && u.id==e.attr("id"))break;
                if(u.sim->isDeck())hosts.push_back(u.id);
            }
            vector<string> states={"parked","airborne","floating","spaceborne"};
            if(!hosts.empty())states.push_back("deck");
            choices(h,303,states,e.attr("state","parked"));
            choices(h,315,hosts,e.attr("host"));
            levelChoices(h,e.attr("level"),!onDeck(e));
            stationChoices(h,e.attr("station",e.attr("catapult")));
            if(onDeck(e))set(306,e.attr("heading","0"));
            if(pinned(e)){
                auto ship=unitById(e.attr("host")),unit=unitById(e.attr("id"));
                if(ship && unit){
                    auto inverse=ship->vehicle.body.attitude.inverse();
                    auto offset=inverse.rotate(fleet::delta(ship->origin,unit->origin));
                    auto forward=inverse.rotate(unit->vehicle.body.attitude.rotate(dyn::X));
                    set(306,number(-atan2(forward.y,forward.x)/rad));
                    set(317,number(offset.x*displayUnits::length()));
                    set(318,number(offset.y*displayUnits::length()));
                }
            }
            set(312,displayUnits::scaled(e.attr("verticalSpeed","0"),displayUnits::speed()));
            set(313,e.attr("bank","0"));
            set(314,e.attr("throttle","0"));
            if(!pinned(e))set(317,displayUnits::scaled(e.attr("forward","0"),displayUnits::length()));
            if(!pinned(e))set(318,displayUnits::scaled(e.attr("port","0"),displayUnits::length()));
            if(displayUnits::imperial){
                set(212,"Climb (mph)");
                set(217,"Forward (ft)");
                set(218,"Port (ft)");
            }
            bool first=none_of(doc.root.children.begin(),doc.root.children.end(),[](auto &n){return n.tag=="vehicle";});
            CheckDlgButton(h,310,(f.adding?first:doc.pilotNode().attr("vehicle")==e.attr("id"))?BST_CHECKED:BST_UNCHECKED);
            enableFields(h);
            if (exerciseDialog)
                PostMessage(h, WM_COMMAND, IDOK, 0);
            return TRUE;
        }
        if (msg != WM_COMMAND)
            return FALSE;
        if (LOWORD(key) == IDCANCEL)
        {
            EndDialog(h, IDCANCEL);
            return TRUE;
        }
        if(HIWORD(key)==CBN_SELCHANGE){
            int id=LOWORD(key);
            if(id==302)profileChoices(h,"");
            if(id==315)levelChoices(h,"",true);
            if(id==315 || id==319)stationChoices(h,"",true);
            enableFields(h);
            return TRUE;
        }
        if (LOWORD(key) != IDOK)
            return FALSE;
        auto &f = *reinterpret_cast<Form *>(GetWindowLongPtr(h, DWLP_USER));
        auto next = doc;
        auto id = field(h, 301);
        requireID(id);
        if (f.saving)
        {
            next.root.attrs["description"] = field(h, 302);
            persist(next, id);
        }
        else
        {
            auto e = f.item;
            auto &a = e.attrs;
            string state = field(h, 303);
            auto num = [&](int control, double limit) {
                double factor = control==307 || control==317 || control==318 ? displayUnits::length() :
                                control==308 || control==312 ? displayUnits::speed() : 1.;
                istringstream in(displayUnits::scaled(field(h, control), 1 / factor));
                double x;
                string extra;
                if (!(in >> x) || in >> extra || !(abs(x) <= limit))
                    throw runtime_error("Invalid coordinate, angle, altitude or speed.");
                return number(x);
            };
            if (IsDlgButtonChecked(h, 310) == BST_CHECKED)
                next.pilotNode().attrs["vehicle"] = id;
            else if (!f.adding && next.pilotNode().attr("vehicle") == e.attr("id"))
                next.pilotNode().attrs.erase("vehicle");
            a["id"] = id;
            a["type"] = field(h, 302);
            a["state"] = state;
            if(SendDlgItemMessage(h,311,CB_GETCURSEL,0,0)>0)a["profile"]=field(h,311);
            else a.erase("profile");
            if(!f.adding && id!=f.item.attr("id"))
                for(auto &other:next.root.children){
                    if(other.attr("host")==f.item.attr("id"))other.attrs["host"]=id;
                    if(auto p=expertNode(other);p && p->attr("subject")==f.item.attr("id"))p->attrs["subject"]=id;
                }
            if (state != f.item.attr("state", "parked"))
            {
                a.erase("verticalSpeed");
                a.erase("bank");
                a.erase("throttle");
                if(state!="airborne")
                    erase_if(e.children,[](auto &n){return n.tag=="autopilot";});
            }
            if (!onDeck(e) && (f.adding || onDeck(f.item) || field(h, 304) != number(location(f.item).lat) ||
                field(h, 305) != number(location(f.item).lon)))
            {
                a.erase("east");
                a.erase("north");
                a["lat"] = num(304, 90);
                a["lon"] = num(305, 180);
            }
            if(state!="parked")a.erase("roadDeck");
            else if(f.item.attr("state","parked")!=state ||
                    field(h,304)!=number(location(f.item).lat) || field(h,305)!=number(location(f.item).lon))
                setRoadSurface(e,v.c.alt);
            a["heading"] = num(306, 360);
            if (state == "spaceborne" || state == "airborne")
            {
                a["altitude"] = num(307, 50000000);
                a["pitch"] = num(309, 90);
            }
            else
            {
                a.erase("altitude");
                a.erase("pitch");
            }
            if(flying(e)){
                a["verticalSpeed"]=num(312,100000);
                a["bank"]=num(313,180);
            }
            if(flying(e) || state=="floating"){
                if(field(h,308).empty()){
                    if(state=="airborne")a.erase("speed");
                    else a["speed"]="0";
                }else a["speed"]=num(308,100000);
            }else a.erase("speed");
            if(state=="floating"){
                a["throttle"]=num(314,1);
                if(stod(a["throttle"])<0)throw runtime_error("Throttle must be between 0 and 1.");
            }
            if(onDeck(e)){
                for(auto name:{"east","north","lat","lon"})a.erase(name);
                a["host"]=field(h,315);
                if(a["host"]!=f.item.attr("host"))a.erase("height");
                auto level=chosenLevel(h);
                for(auto key:{"catapult","station","level"})a.erase(key);
                if(level){a["level"]=level->id;a.erase("height");}
                int site=int(SendDlgItemMessage(h,316,CB_GETCURSEL,0,0))-1;
                if(site>=0){
                    if(level)a["station"]=level->stations.at(site).id;
                    else a["catapult"]=field(h,316);
                    for(auto name:{"forward","port","heading","height"})a.erase(name);
                }else{
                    a["forward"]=num(317,10000);
                    a["port"]=num(318,10000);
                }
            }else for(auto name:{"host","catapult","level","station","forward","port","height"})a.erase(name);
            if (f.adding)
            {
                next.selected = int(next.root.children.size());
                next.root.children.push_back(e);
            }
            else
                next.root.children[next.selected] = e;
            apply(move(next));
        }
        EndDialog(h, IDOK);
    }
    catch (const exception &e)
    {
        if (exerciseDialog)
        {
            testError = e.what();
            EndDialog(h, IDCANCEL);
            return TRUE;
        }
        MessageBox(h, e.what(), "Scenario", MB_ICONWARNING);
        if (msg == WM_INITDIALOG)
            EndDialog(h, IDCANCEL);
    }
    return TRUE;
}

bool form(HWND h, Form f)
{
    auto rc = DialogBoxParam(GetModuleHandle(nullptr), MAKEINTRESOURCE(f.saving ? 203 : 202), h, dialog, LPARAM(&f));
    if (rc == -1)
        throw runtime_error("Cannot open scenario dialog.");
    return rc == IDOK;
}
bool save(HWND h, bool as = false)
{
    if (as || sourcePath.empty())
        return form(h, {true, false, {}});
    if (dirty())
        persist(doc,sourcePath.stem().string(),sourcePath.parent_path());
    return true;
}
INT_PTR CALLBACK changesDialog(HWND h,UINT msg,WPARAM key,LPARAM run)
{
    if(msg==WM_INITDIALOG){
        SetDlgItemTextW(h,301,sourcePath.empty()?L"Untitled scenario":sourcePath.filename().c_str());
        if(!run){
            SetDlgItemTextA(h,302,"Save your changes before closing?");
            SetDlgItemTextA(h,IDYES,"&Save");
            SetDlgItemTextA(h,IDNO,"&Don't save");
        }
        return TRUE;
    }
    if(msg!=WM_COMMAND)return FALSE;
    int id=LOWORD(key);
    if(id!=IDYES && id!=IDNO && id!=IDCANCEL)return FALSE;
    EndDialog(h,id);
    return TRUE;
}
int askChanges(HWND h,bool run)
{
    auto result=DialogBoxParamA(GetModuleHandle(nullptr),MAKEINTRESOURCEA(207),h,changesDialog,run);
    if(result==-1)throw runtime_error("Cannot open scenario confirmation.");
    return int(result);
}
bool discard(HWND h)
{
    if(!dirty())return true;
    try{
        int answer=askChanges(h,false);
        return answer==IDNO || (answer==IDYES && save(h));
    }catch(const exception &e){
        MessageBoxA(h,e.what(),"Save scenario",MB_ICONWARNING);
        return false;
    }
}
bool prepareRun(HWND h,int (*prompt)(HWND,bool)=askChanges)
{
    if(sourcePath.empty())return save(h);
    if(dirty()){
        int answer=prompt(h,true);
        if(answer==IDYES)return save(h);
        if(answer!=IDNO)return false;
    }
    if(!filesystem::is_regular_file(sourcePath))
        throw runtime_error("The scenario file is missing. Use Save As to save a new copy.");
    return true;
}
void launch(HWND h)
{
    if (!prepareRun(h))
        return;
    auto date =
        Astronomy_UtcFromTime(Astronomy_AddDays(Astronomy_MakeTime(2026, 6, 21, 0, 0, 0), v.c.hour / 24 + .000000001));
    char timeArgs[96];
    sprintf_s(timeArgs," --zone UTC --date %04d-%02d-%02d --time %02d:%02d",date.year,
              date.month,date.day,date.hour,date.minute);
    string args="--scenario \""+sourcePath.filename().string()+"\"";
    if(E::read(sourcePath).attr("startUtc").empty())args+=timeArgs;
    auto exe = filesystem::absolute("build/Release/Sim2027.exe");
    if (INT_PTR(ShellExecuteA(h, "open", exe.string().c_str(), args.c_str(), filesystem::current_path().string().c_str(),
                              SW_SHOWNORMAL)) <= 32)
        throw runtime_error("Unable to start Sim2027.");
}
#include "editor_scenery.inl"
void populate()
{
    while (GetMenuItemCount(menu) > 0)
        DeleteMenu(menu, 0, MF_BYPOSITION);
    auto add = [](int id, string text, bool enabled = true) {
        AppendMenu(menu, enabled ? MF_STRING : MF_GRAYED, id, text.c_str());
    };
    add(50, "Undo scenario edit\tCtrl+Z", here() && !undo.empty());
    add(51, "Redo scenario edit\tCtrl+Y", here() && !redo.empty());
    AppendMenu(menu, MF_SEPARATOR, 0, nullptr);
    add(45, "Add vehicle at selected point...\tA", here() && v.focus.has_value());
    add(52, "Add scenery box...\tB", here() && v.focus.has_value());
    add(53, "Add point light...\tL", here() && v.focus.has_value());
    bool ok = here() && doc.selected >= 0;
    add(46, "Edit selection...\tEnter", ok);
    add(47, "Move selection to point\tM", ok && v.focus.has_value());
    add(48, "Remove selection\tDel", ok);
    add(49, "Frame selection\tF", ok);
}
string title()
{
    if (!active())
        return {};
    string t = sourcePath.empty() ? "Untitled" : sourcePath.filename().string();
    if (dirty())
        t += " *";
    if (gesture.valid && gesture.mode == 2)
        t += "  " + number(round(heading(gesture.item) / rad * 10) / 10) + " deg";
    if (doc.selected >= 0)
        t += " / " + doc.root.children[doc.selected].attr("id");
    return t + "   |   ";
}
void command(HWND h, int id)
{
    try
    {
        if (!world)
            return;
        if (id == 40)
        {
            if (!discard(h))
                return;
            clear();
            doc.root.tag = "scenario";
            doc.root.attrs["entry"] = places[v.c.homeIndex].id;
            E pilot;
            pilot.tag = "pilot";
            doc.root.children.push_back(pilot);
            if(environment.weather.ground.mode || environment.weather.ground.airport.enabled)writeGround(doc);
            live::follow = -1;
            return;
        }
        if (!active())
            return;
        if (id == 41 || id == 42)
        {
            save(h, id == 42);
            return;
        }
        if (id == 43)
        {
            launch(h);
            return;
        }
        if (id == 44)
        {
            if (discard(h))
                clear();
            return;
        }
        if (!here())
            throw runtime_error("Return to the scenario planet to edit vehicles.");
        if (id == 50 || id == 51)
        {
            history(id == 50);
            return;
        }
        if (id == 45 || id == 47 || id == 52 || id == 53)
            if (!v.focus)
                throw runtime_error("Left-click the ground first.");
        if (id == 52 || id == 53)
        {
            sceneryForm(h, sceneryItem(id == 53, *v.focus), true);
            return;
        }
        if (id == 45)
        {
            E e;
            e.tag = "vehicle";
            e.attrs["id"]=uniqueId("Vehicle");
            place(e, *v.focus);
            form(h, {false, true, e});
            return;
        }
        if (doc.selected < 0)
            return;
        auto next = doc;
        auto &e = next.root.children[next.selected];
        if (!visible[kind(e)] || locked[kind(e)])
            throw runtime_error("Show and unlock the object layer first.");
        if (id == 46 && e.tag == "area")
        {
            sceneryForm(h, e, false);
            return;
        }
        if (id == 46)
            form(h, {false, false, e});
        if (id == 47)
        {
            if(onDeck(e))throw runtime_error("Use the deck handles or choose a station in Edit vehicle.");
            place(e, *v.focus);
            apply(move(next));
        }
        if (id == 48)
        {
            if(e.tag=="vehicle")
                for(auto &child:next.root.children)if(child.attr("host")==e.attr("id"))
                    throw runtime_error("Move or remove "+child.attr("id")+" before removing its host ship.");
            if (e.tag == "vehicle" && next.pilotNode().attr("vehicle") == e.attr("id"))
                next.pilotNode().attrs.erase("vehicle");
            next.root.children.erase(next.root.children.begin() + next.selected);
            next.selected = -1;
            apply(move(next));
        }
        if (id == 49)
            focus();
    }
    catch (const exception &e)
    {
        MessageBox(h, e.what(), "Scenario", MB_ICONWARNING);
    }
}
void testHandles(HWND h)
{
    RECT rc;
    GetClientRect(h, &rc);
    auto cursor = [&]() {
        v.c.alt = world->ground(v.c.lon, v.c.lat) + v.span / .62;
        draw();
        for (auto &m : live::draft)
            if (m.selected)
            {
                POINT p;
                if (live::project(m.u, rc.right, rc.bottom, p))
                    return p;
            }
        throw runtime_error("No projected handle");
    };
    auto p = cursor();
    auto mouse = [&](UINT type, int x, int y, bool snap = false) {
        SendMessage(h, type, snap ? MK_SHIFT : 0, MAKELPARAM(p.x + x, p.y + y));
    };
    auto start = content(doc);
    auto count = undo.size();
    mouse(WM_LBUTTONDOWN, 0, 0);
    mouse(WM_MOUSEMOVE, 60, 20);
    if (!gesture.valid)
        throw runtime_error("No translation preview");
    POINT moved = cursor();
    if (abs(moved.x - p.x - 60) > 2 || abs(moved.y - p.y - 20) > 2)
        throw runtime_error("Preview drift");
    SendMessage(h, WM_KEYDOWN, VK_ESCAPE, 0);
    if (gesture.mode || content(doc) != start || undo.size() != count)
        throw runtime_error("Gesture cancellation");
    mouse(WM_LBUTTONDOWN, 0, 0);
    mouse(WM_MOUSEMOVE, 30, 10);
    mouse(WM_LBUTTONUP, 60, 20);
    if (undo.size() != count + 1 || content(doc) == start)
        throw runtime_error("Drag commit");
    history(true);
    if (content(doc) != start)
        throw runtime_error("Drag undo");
    p = cursor();
    mouse(WM_LBUTTONDOWN, 0, -43);
    mouse(WM_MOUSEMOVE, 43, 0, true);
    mouse(WM_LBUTTONUP, 43, 0, true);
    double angle = heading(doc.root.children[doc.selected]) / rad;
    if (undo.size() != count + 1 || abs(angle - 90) > 1e-5)
        throw runtime_error("Heading snap: " + number(angle));
    history(true);
    if (content(doc) != start)
        throw runtime_error("Rotation undo");
}
void testStartControls(HWND h,string name)
{
    if(name=="F16Range"){
        auto original=content(doc);
        int index=doc.selected;
        auto id=doc.root.children.at(index).attr("id");
        if(id!=doc.pilotNode().attr("vehicle"))throw runtime_error("Expected pilot startup aircraft");
        auto initial=unitById(id)->hold.enabled;
        setFlightControl(index,"throttle","0.67");
        if(unitById(id)->hold.enabled!=initial)throw runtime_error("Throttle edit changed drone state");
        setFlightControl(index,"enabled","1");
        setFlightControl(index,"altitude","4580");
        setFlightControl(index,"heading","24");
        auto &hold=unitById(id)->hold;
        if(!hold.enabled || hold.throttle!=.67 || hold.heading!=24 || hold.altitude!=4580)
            throw runtime_error("Flight control overrides were not applied");
        resetFlightControls(index);
        if(content(doc)!=original)throw runtime_error("Reset changed the startup profile");
        int legacy=int(doc.root.children.size())-1;
        auto other=doc.root.children.at(legacy).attr("id");
        setFlightControl(legacy,"enabled","0");
        auto &overrideHold=unitById(other)->hold;
        if(overrideHold.enabled || overrideHold.legacySteering)throw runtime_error("Legacy drone override ignored");
        history(true);
        toggleStartPaused();
        if(doc.root.attr("startPaused")!="1")throw runtime_error("Start paused toggle failed");
        history(true);
        if(content(doc)!=original)throw runtime_error("Undo changed the range setup");
    }
    if(name=="ExpertPilot"){
        auto original=content(doc);
        int index=doc.selected;
        auto id=doc.root.children.at(index).attr("id");
        auto other=doc.root.children.back().attr("id");
        addExpert(index);
        createPatrol(index);
        if(auto &p=unitById(id)->expert;!p || !p->mind || p->route.size()!=16 || p->mind->objective!="patrol")
            throw runtime_error("Editor patrol failed to load");
        editExpert(index,"objective","escort",other);
        editExpert(index,"caution","0.8");
        editExpert(index,"commitment","0.25");
        editExpert(index,"airspeed","121");
        if(auto &p=unitById(id)->expert;!p || !p->mind || p->mind->subject!=other || p->mind->caution!=.8 ||
           p->mind->commitment!=.25 || p->speed!=121 || p->route.size()!=16)
            throw runtime_error("Expert edit lost a setting or route");
        bool rejected=false;
        try{setFlightControl(index,"enabled","1");}catch(const runtime_error &){rejected=true;}
        if(!rejected)throw runtime_error("Expert and drone both enabled");
        editExpert(index,"objective","route");
        if(expertNode(doc.root.children.at(index))->attrs.contains("subject"))
            throw runtime_error("Stale escort subject after objective change");
        removeExpert(index);
        if(content(doc)!=original)throw runtime_error("Removing the expert changed the scenario");
    }
    if(name=="TrumanElevator"){
        double upper=unitById("Sedan")->origin.alt;
        auto next=doc;
        E platform;
        platform.tag="platform";
        platform.attrs={{"level","Elevator1"},{"position","lower"}};
        next.root.children.at(2).children.push_back(platform);
        next.root.children.at(3).attrs["level"]="Elevator1";
        apply(move(next));
        double drop=upper-unitById("Sedan")->origin.alt;
        if(abs(drop-15.545)>.2)throw runtime_error("Elevator drop "+number(drop));
        history(true);
    }
    if(name=="MauiAirWing"){
        auto saved=v;
        editLevel("Truman","Hangar");
        draw();
        if(live::draft.size()!=1 || live::draft.front().index!=3)throw runtime_error("Hangar isolation");
        leaveLayout();v=saved;
        releaseStation(3);
        if(pinned(doc.root.children.at(3)) || abs(stod(doc.root.children.at(3).attr("forward"))+60)>.1)
            throw runtime_error("Releasing a hangar station moved the aircraft");
        history(true);
        auto ship=unitById("Truman");
        for(int i:{2,3}){
            doc.selected=i;
            auto e=doc.root.children.at(i);
            double z=unitById(e.attr("id"))->origin.alt-ship->origin.alt;
            if(abs(z-(i==2?25.32:9.81))>4 || preview->occupied!=1)throw runtime_error("Maui start height "+number(z));
            exerciseDialog=true;
            bool ok=form(h,{false,false,e});
            exerciseDialog=false;
            if(!ok || doc.root.children.at(i).attr("station")!=e.attr("station"))throw runtime_error("Maui station "+testError);
        }
    }
    if(name=="TrumanLaunch"){
        doc.selected=int(doc.root.children.size())-1;
        auto e=doc.root.children.at(doc.selected);
        if(!pinned(e))throw runtime_error("Expected a catapult start");
        auto camera=unitById(e.attr("id"))->origin;
        auto up=Chart(camera.lon,camera.lat).up;
        E picked;
        if(!pickDeck(picked,{up*(v.radius()+camera.alt+100),up*(-1)}) ||
           picked.attr("host")!=e.attr("host"))throw runtime_error("Picking the carrier deck failed");
        auto carrier=preview->units.front().sim;
        e.attrs["profile"]="Ready for Takeoff";
        exerciseDialog=true;
        bool ok=form(h,{false,false,e});
        exerciseDialog=false;
        if(!ok || preview->units.front().sim!=carrier || doc.root.children.at(doc.selected).attr("profile")!="Ready for Takeoff" ||
           !pinned(doc.root.children.at(doc.selected)))
            throw runtime_error("Carrier profile and station: "+testError);
        history(true);
    }
    if(name=="SaltLake"){
        auto saved=v;
        doc.selected=int(doc.root.children.size())-1;
        auto original=content(doc);
        focus();
        draw();
        auto &m=live::draft.back();
        POINT p{};
        if(!m.altitude || !live::project(m.u,800,600,p) || !begin({p.x+65,p.y},800,600))
            throw runtime_error("Altitude handle unavailable");
        double start=m.u.alt;
        updateGesture({p.x+65,p.y-25},800,600,false);
        draw();
        if(live::draft.back().u.alt<=start)throw runtime_error("Altitude preview failed");
        finish();
        if(stod(doc.root.children.at(doc.selected).attr("altitude"))<=start)
            throw runtime_error("Altitude commit failed");
        history(true);
        if(content(doc)!=original)throw runtime_error("Altitude undo failed");
        v=saved;
    }
}
void testBridgePlacement()
{
    constexpr double lon=7.86514482586,lat=46.6901843174;
    if(!scenery::RiverPatch::at(lon,lat) || !roads::region(lon,lat))return;
    auto saved=v;
    const double surface=world->startSurface(lon,lat,true);
    v.map=true;
    v.c.lon=lon;v.c.lat=lat;v.c.alt=surface+60;
    auto point=v.pick(*world,0,0);
    if(!point)throw runtime_error("Missing scenario bridge pick");
    E car;
    car.tag="vehicle";
    car.attrs={{"id","BridgeCar"},{"type","Corvette"},{"heading","175.1"}};
    if(filesystem::exists("vehicles/VesperGT/VesperGT.veh"))car.attrs["type"]="VesperGT";
    place(car,*point);
    exerciseDialog=true;
    bool added=form(nullptr,{false,true,car});
    exerciseDialog=false;
    auto checkDeck=[&]{
        auto s=unitById("BridgeCar");
        if(!s || s->origin.alt<=surface || s->origin.alt>surface+2 || s->flooding ||
           doc.root.children.at(doc.selected).attr("roadDeck")!="1")
            throw runtime_error("Scenario vehicle missed the bridge deck");
    };
    if(!added)throw runtime_error("Bridge vehicle dialog failed: "+testError);
    checkDeck();
    Scratch file{filesystem::path("build")/("bridge-start-"+to_string(GetCurrentProcessId())+".xml")};
    write(file.path,content(doc));
    open(file.path);
    checkDeck();
    if(preview->occupied<0)throw runtime_error("Bridge test needs a pilot");
    auto carOrigin=unitById("BridgeCar")->origin;
    v.map=false;
    for(double bearing:{55.,235.}){
        v.c=carOrigin;
        v.c.translate(-sin(bearing*rad)*7,-cos(bearing*rad)*7);
        v.c.alt+=3;
        v.c.pitch=-atan2(3.,7.);
        v.c.yaw=bearing*rad;
        draw();
        if(gpu->meshes.empty())throw runtime_error("Missing bridge car mesh");
        auto p=gpu->meshes.front().transform.origin;
        // Hiding an unrelated layer uses the filtered scene, which has no
        // active pilot. Both paths must submit the same world-space pose.
        visible[2]=false;
        draw();
        visible[2]=true;
        auto q=gpu->meshes.at(0).transform.origin;
        if(abs(p.x-q.x)+abs(p.y-q.y)+abs(p.z-q.z)>.001f)
            throw runtime_error("Pilot camera displaced the bridge car");
        captureBridgeView(bearing<180?"bridge-front":"bridge-rear");
    }
    auto next=doc;
    next.pilotNode().attrs.erase("vehicle");
    apply(move(next));
    if(!preview->units.front().parked)throw runtime_error("Cached bridge vehicle not anchored");
    auto below=Chart(lon,lat).up*(v.radius()+world->ground(lon,lat));
    place(car,below);
    if(car.attrs.contains("roadDeck"))throw runtime_error("Under-bridge pick raised onto deck");
    auto invalid=doc;
    invalid.root.children.at(doc.selected).attrs["roadDeck"]="invalid";
    bool rejected=false;
    try{apply(move(invalid));}catch(const runtime_error &){rejected=true;}
    if(!rejected)throw runtime_error("Invalid scenario roadDeck accepted");
    checkDeck();
    clear();
    v=saved;
}
void test(HWND h)
{
    go(placeIndex("runway"));
    command(nullptr, 40);
    testBridgePlacement();
    if(!active())command(nullptr,40);
    E item;
    item.tag = "vehicle";
    item.attrs["id"] = "EditorTest";
    place(item, Chart(v.c.lon, v.c.lat).up);
    exerciseDialog = true;
    bool added = form(nullptr, {false, true, item});
    exerciseDialog = false;
    if (!added || !preview || preview->units.size() != 1 || preview->occupied != 0 ||
        preview->units[0].sim->type != "Trainer")
        throw runtime_error("New vehicle dialog failed: " + testError);
    focus();
    testHandles(h);
    command(nullptr, 48);
    if (!preview->units.empty() || !doc.pilotNode().attr("vehicle").empty())
        throw runtime_error("Vehicle removal failed");
    exerciseDialog = true;
    auto point = Chart(v.c.lon, v.c.lat).up;
    bool made = sceneryForm(h, sceneryItem(false, point), true);
    exerciseDialog = false;
    if (!made || preview->areas.size() != 1)
        throw runtime_error("Box creation " + testError);
    testHandles(h);
    toolMode = 3;
    draw();
    RECT bounds;
    GetClientRect(h, &bounds);
    POINT center;
    if (!live::project(live::draft[0].u, bounds.right, bounds.bottom, center) ||
        !begin(center, bounds.right, bounds.bottom))
        throw runtime_error("Scale handle");
    updateGesture({center.x + 48, center.y}, bounds.right, bounds.bottom, true);
    finish();
    if (abs(preview->areas[0].items[0].offset.z - 3) > 1e-5)
        throw runtime_error("Scaled box base");
    history(true);
    toolMode = 0;
    exerciseDialog = true;
    made = sceneryForm(h, sceneryItem(true, Chart(v.c.lon + .0001, v.c.lat).up), true);
    exerciseDialog = false;
    if (!made || preview->areas.size() != 2)
        throw runtime_error("Light creation " + testError);
    Scratch sceneryFile{filesystem::path("build") / ("scenery-test-" + to_string(GetCurrentProcessId()) + ".xml")};
    write(sceneryFile.path, content(doc));
    open(sceneryFile.path);
    if (preview->areas.size() != 2 || !preview->areas[1].items[0].light)
        throw runtime_error("Scenery round trip");
    clear();
    open("scenarios/SaltLake.xml");
    if (preview->units.size() != 4 || preview->occupied != 0)
        throw runtime_error("Pilot load failed");
    auto next = doc;
    auto &e = next.root.children[next.selected];
    auto c = location(e);
    place(e, Chart(c.lon, c.lat + .0001).up);
    // Scene::init advances parked suspension for one second. Check exact authored
    // coordinates separately from the settled model, which can roll on a grade.
    auto checkPlacement = [&](double expected) {
        double authored = location(doc.root.children.at(doc.selected)).lat;
        double settled = preview->units[0].sim->origin.lat;
        if (abs(authored - expected) > 1e-10 || abs(settled - expected) * rad * v.radius() > 1.)
            throw runtime_error("Vehicle placement failed. Requested " + number(expected) + " authored " +
                                number(authored) + " settled " + number(settled));
    };
    apply(next);
    checkPlacement(c.lat + .0001);
    history(true);
    checkPlacement(c.lat);
    history(false);
    checkPlacement(c.lat + .0001);
    string name = "testScenario" + to_string(GetCurrentProcessId());
    Scratch saved{filesystem::path("build") / (name + ".xml")};
    if (filesystem::exists(saved.path))
    {
        saved.path.clear();
        throw runtime_error("Test file already exists");
    }
    persist(doc, name, "build");
    if (content({E::read(saved.path)}) != content(doc))
        throw runtime_error("Scenario save failed");
    write(saved.path, "<!-- original formatting -->\n" + xml(doc.root));
    open(saved.path);
    auto noPrompt = [](HWND,bool)->int { throw runtime_error("Unexpected save prompt"); };
    if (dirty() || sourcePath != saved.path || !prepareRun(nullptr,noPrompt))
        throw runtime_error("Opened scenario should run unchanged");
    next = doc;
    next.root.attrs["description"] = "Salt Lake & test";
    apply(next);
    if (!dirty() || prepareRun(nullptr,[](HWND,bool){return IDCANCEL;}) ||
        !prepareRun(nullptr,[](HWND,bool){return IDNO;}) || !dirty() ||
        E::read(saved.path).attr("description") == "Salt Lake & test")
        throw runtime_error("Cancel or run saved version lost edits or changed disk");
    history(true);
    if (dirty()) throw runtime_error("Undo should restore saved state");
    history(false);
    if (!prepareRun(nullptr,[](HWND,bool){return IDYES;}) || dirty())
        throw runtime_error("Save and run failed");
    if (E::read(saved.path).attr("description") != "Salt Lake & test")
        throw runtime_error("Scenario overwrite failed");
    write(saved.path, "<!-- external edit -->\n" + xml(doc.root));
    bool rejected = false;
    try { persist(doc,name,"build"); }
    catch (const runtime_error &) { rejected = true; }
    if (!rejected) throw runtime_error("External edit overwritten");
    environment.weather.ground.mode=2;
    environment.weather.ground.wet=1;
    environment.weather.ground.snow=0;
    auto &airport=environment.weather.ground.airport;
    airport.enabled=true;airport.id="KSLC";airport.taxiMode=2;
    airport.runway.water=4;airport.runway.treatment=1;airport.taxi.ice=.5f;
    airport.count=2;airport.rule(1).id="KPVU";airport.rule(1).runway.snow=.8f;
    environment.weather.dynamic.enabled=true;
    environment.weather.dynamic.count=2;
    environment.weather.dynamic.keys[1].hour=5;
    environment.weather.dynamic.keys[1].precipitation=3;
    environment.weather.humidity=.8f;
    environment.weather.windProfile.count=1;
    environment.weather.windProfile.layers[0].speed=28;
    environment.weather.windKts=24;
    environment.weather.airPreset=3;
    environment.seaState=4;
    environment.weather.thermal.mode=2;environment.weather.thermal.anomaly=-7;
    environment.weather.thermal.inversion=1;environment.weather.thermal.start=1;
    v.c.hour=37.5;v.c.startHour=36;
    captureConditions();
    Launch restored;
    write(saved.path,content(doc));
    restored.selectScenario(saved.path.string());
    restored.scenarioClouds();
    auto &g=restored.weather.ground;
    if(abs(restored.epochHours()-37.5)>.001 || restored.weather.windKts!=24 ||
       restored.weather.airPreset!=3 || restored.seaState!=4 || restored.editor.meltOffset!=1.5 ||
       restored.weather.thermal.mode!=2 || restored.weather.thermal.anomaly!=-7 ||
       restored.weather.thermal.inversion!=1 || restored.weather.thermal.start!=1 ||
       restored.weather.dynamic.count!=2 || restored.weather.dynamic.keys[1].precipitation!=3 ||
       restored.weather.windProfile.layers[0].speed!=28 || restored.weather.humidity!=.8f ||
       !g.airport.enabled || g.airport.id!="KSLC" || g.airport.taxiMode!=2 ||
       g.airport.runway.water!=4 || g.airport.runway.treatment!=1 || g.airport.taxi.ice!=.5f ||
       g.airport.count!=2 || g.airport.rule(1).id!="KPVU" || g.airport.rule(1).runway.snow!=.8f ||
       g.roadContact(0,0,100,0,1800,0).wetness!=1)
        throw runtime_error("Scenario conditions did not survive launch");
    history(true); // Leave the unconfigured document for the panel tests.
    if(dirty())throw runtime_error("Undo capture did not restore the scenario");
    focus();
}
} // namespace scenario
