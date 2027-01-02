#include "src/core/display_units.h"
#include "src/core/diagnostics/live_telemetry.h"
#include "src/vehicles/drive.h"
#include "src/world/planetary/planet_site.h"
#include "src/world/scene.h"
#include "src/input/water_controls.h"
#include "src/rendering/vehicles/vehicle_viewport.h"
#include "src/recording.h"
#include "src/world/editor_launch.h"
#include <dwmapi.h>
#include <functional>
#pragma comment(lib, "dwmapi.lib")
#include <shellapi.h>
#include <windowsx.h>
#include <commctrl.h>
#include <commdlg.h>
#pragma comment(lib, "comdlg32.lib")
#include "src/environment/weather_presets.h"
#include "src/world/weather_probe.h"
namespace editor
{
using dyn::V;
using Clock = chrono::steady_clock;
struct Chart
{
    V up, east, north;
    Chart(double lon, double lat)
    {
        double a = lon * rad, b = lat * rad;
        up = {cos(a) * cos(b), sin(a) * cos(b), sin(b)};
        east = {-sin(a), cos(a), 0};
        north = up.cross(east);
    }
};
double longitude(V p)
{
    return atan2(p.y, p.x) / rad;
}
double latitude(V p)
{
    return atan2(p.z, hypot(p.x, p.y)) / rad;
}
struct Ray
{
    V origin, dir;
};
struct View
{
    Camera c;
    bool map = false, fly = false;
    double span = 1000, zoom = 0;
    POINT cursor{}, last{};
    int drag = 0;
    optional<V> anchor, focus;
    bool orbitVehicle=false;
    double radius()
    {
        return bodyRadius(c.planet);
    }
    V eye()
    {
        return Chart(c.lon, c.lat).up * (radius() + c.alt);
    }
    void position(V p)
    {
        c.lon = longitude(p);
        c.lat = latitude(p);
        c.alt = p.length() - radius();
    }
    Ray ray(double x, double y)
    {
        Chart b(c.lon, c.lat);
        V right = b.east * cos(c.yaw) - b.north * sin(c.yaw);
        V ahead = b.east * sin(c.yaw) + b.north * cos(c.yaw);
        if (map)
            return {eye() + (right * x + ahead * y) * span, b.up * (-1)};
        V up = b.up * cos(c.pitch) - ahead * sin(c.pitch);
        V forward = ahead * cos(c.pitch) + b.up * sin(c.pitch);
        return {eye(), (forward + (right * x + up * y) * .62).unit()};
    }
    static double hit(Ray r, double radius)
    {
        double along = -r.origin.dot(r.dir);
        double disc = radius * radius - r.origin.cross(r.dir).dot(r.origin.cross(r.dir));
        return disc < 0 ? -1 : along - sqrt(disc);
    }
    optional<V> pick(World &w, double x, double y, double offset = 0)
    {
        Ray r = ray(x, y);
        // March from the highest possible terrain shell, then bisect the first crossing.
        double start = max(0., hit(r, radius() + 30000));
        double end = -r.origin.dot(r.dir);
        if (end <= 0 || hit(r, radius() + 30000) < 0 && r.origin.length() > radius() + 30000)
            return {};
        int steps = 0;
        double prev = start;
        auto gap = [&](double t) {
            V p = r.origin + r.dir * t;
            return p.length() - radius() - w.surfaceAt(longitude(p), latitude(p), c.alt) - offset;
        };
        for (double t = start; t < end;)
        {
            double h = gap(t);
            if (h <= 0)
            {
                for (int i = 0; i < 28; i++)
                {
                    double m = (prev + t) * .5;
                    if (gap(m) > 0)
                        prev = m;
                    else
                        t = m;
                }
                return r.origin + r.dir * t;
            }
            prev = t;
            t += max(.05, h * .65);

            if (t == prev)
                break;
            if (++steps > 512)
                break;
        }
        return {};
    }
    // Rotate the camera's local frame so the same surface point stays under the pointer.
    void lock(V target, double x, double y)
    {
        Ray r = ray(x, y);
        double t = hit(r, target.length());
        if (t < 0)
            return;
        alignPivot(r.origin + r.dir * t, target);
    }
    void alignPivot(V point, V target)
    {
        V a = point.unit(), b = target.unit();
        V axis = a.cross(b);
        auto q = dyn::Q::rotation(axis.unit() * atan2(axis.length(), a.dot(b)));
        Chart old(c.lon, c.lat);
        V north = q.rotate(old.north);
        position(q.rotate(eye()));
        Chart now(c.lon, c.lat);
        c.yaw += atan2(north.dot(now.east), north.dot(now.north));
    }
    void toggle(World &w)
    {
        zoom = 0;
        fly = false;
        if (!map)
        {
            auto p = pick(w, 0, 0);
            if (!p)
                p = Chart(c.lon, c.lat).up * (radius() + w.ground(c.lon, c.lat));
            span = clamp((eye() - *p).length() * .62, .1, 3 * radius());
            position(p->unit() * (p->length() + span / .62));
            oldYaw = c.yaw;
            oldPitch = c.pitch;
            c.pitch = -90 * rad;
            c.yaw = 0;
            map = true;
        }
        else
        {
            auto p = pick(w, 0, 0);
            map = false;
            c.yaw = oldYaw;
            c.pitch = oldPitch;
            if (p)
                orbit(*p, span / .62);
        }
    }
    double oldYaw = 0, oldPitch = -.7;
    // Rotate the camera and its entire sight line together. Keep the pivot's
    // screen coordinates and range even when it is away from the view centre.
    void orbitDrag(World &w, V target, double dx, double dy, double scale = 1)
    {
        if (dx == 0 && dy == 0 && scale == 1)
            return;
        Chart b(c.lon, c.lat);
        V right = b.east * cos(c.yaw) - b.north * sin(c.yaw);
        double pitch = clamp(c.pitch - dy, -90 * rad, 90 * rad);
        V offset = dyn::Q::rotation(right * (pitch - c.pitch)).rotate(target - eye());
        offset = dyn::Q::rotation(b.up * (-dx)).rotate(offset) * scale;
        V tangent = offset - b.up * offset.dot(b.up);
        double r2 = target.dot(target) - tangent.dot(tangent);
        if (r2 <= 0)
            return;
        double height = sqrt(r2) - offset.dot(b.up) - radius();
        Camera before = c;
        c.alt = height;
        c.yaw += dx;
        c.pitch = pitch;
        alignPivot(eye() + offset, target);
        if (c.alt < w.surfaceAt(c.lon, c.lat, c.alt) + c.clearance)
            c = before;
    }
    void orbit(V p, double distance)
    {
        Chart b(longitude(p), latitude(p));
        V ahead = b.north * cos(c.yaw) + b.east * sin(c.yaw);
        V at = p - (ahead * cos(c.pitch) + b.up * sin(c.pitch)) * distance;
        position(at);
        V d = (p - at).unit();
        Chart local(c.lon, c.lat);
        c.pitch = asin(clamp(d.dot(local.up), -1., 1.));
        if (abs(cos(c.pitch)) > 1e-7)
            c.yaw = atan2(d.dot(local.east), d.dot(local.north));
    }
    // In satellite view preserve the pivot's projected position, even for
    // aircraft above the terrain or a vehicle selected in the Explorer.
    void mapPivot(V target, double turn, double factor)
    {
        Chart b(c.lon,c.lat);
        auto offset=target-eye();
        double east=offset.dot(b.east), north=offset.dot(b.north);
        double x=(east*cos(c.yaw)-north*sin(c.yaw))/span;
        double y=(east*sin(c.yaw)+north*cos(c.yaw))/span;
        c.yaw+=turn;
        span=clamp(span*factor,.1,3*radius());
        c.alt=target.length()-radius()+span/.62;
        lock(target,x,y);
    }
    void wheel(World &w, double x, double y, double factor, optional<V> vehicle={})
    {
        if(vehicle){
            if(map){
                mapPivot(*vehicle,0,factor);
                c.alt=max(c.alt,w.ground(c.lon,c.lat)+span/.62);
            }else{
                double distance=(eye()-*vehicle).length();
                if(distance>1e-6)
                    orbitDrag(w,*vehicle,0,0,clamp(distance*factor,.2,8*radius())/distance);
            }
            return;
        }
        auto p = pick(w, x, y);
        if (!p)
        {
            p = pick(w, 0, 0);
            x = y = 0;
        }
        if (map)
        {
            span = clamp(span * factor, .1, 3 * radius());
            c.alt = w.ground(c.lon, c.lat) + span / .62;
        }
        else if (p)
        {
            V d = eye() - *p;
            position(*p + d.unit() * clamp(d.length() * factor, .2, 8 * radius()));
        }
        else
            c.alt = w.ground(c.lon, c.lat) + max(.2, (c.alt - w.ground(c.lon, c.lat)) * factor);
        c.alt = max(c.alt, w.ground(c.lon, c.lat) + .15);
        if (p)
            lock(*p, x, y);
    }
} v;

unique_ptr<World> world;
unique_ptr<GPU> gpu;
unique_ptr<fleet::PlanetSite> site;
int pending = 0;
bool running = true;
struct Bookmark
{
    View view;
    string id;
};
Bookmark history[worldCount];
bool showEntries = false, localClock = false, pickingStart = false;
struct StartPreview {
    optional<entries::Record> point;
    int entry=-1;
    bool dragging=false,aimed=false;
    POINT down{};
    optional<V> target;
    optional<POINT> tip;
    string hint;
    bool selected()const{return point.has_value() || entry>=0;}
} startPreview;
void drawStartPreview(HDC dc,int w,int h);
bool placingWeather();
void drawWeatherBrush(HDC dc,int w,int h);
bool showTemperatureMap();
void drawTemperatureMap(HDC dc,int w,int h);
void remember()
{
    if (world)
        history[int(v.c.planet)] = {v, places[v.c.homeIndex].id};
}
// Preview overrides persist independently from the simulator profile.
bool previewFog=false,previewClouds=false;
int mercuryLayer=0;
constexpr const char* mercuryLayers[]={"Natural","Neutral material","MDIS reflectance","Elevation","Normals",
    "Regional coverage","Prokofiev shadow","Local minus global relief"};
int venusLayer=0;
constexpr const char* venusLayers[]={"Natural","Global elevation","Stereo correction","Normals",
                                     "Coordinate grid","Local height difference","GTDR coverage","Terrain pages",
                                     "Radar","Combined elevation","Stereo support","Regional radar coverage"};
int previewOrbit=1;
bool previewOzone=true;
constexpr const char *orbitNames[]={"Previous Sim2027","Earth scattering","GlobeDemo"};
HMENU orbitMenu=nullptr;
HMENU toneMenu=nullptr;
enum PreviewTone { Unmapped, Automatic, Locked, Manual, DemoTone, ToneCount };
constexpr const char *toneNames[]={"Original clamp","Simulator auto","Lock meter","Manual EV","GlobeDemo HDR"};
int previewTone=Automatic;
float previewEV=0;
Launch environment;
bool cloudsEnabled(){return previewClouds && (v.c.planet!=Body::Earth || environment.clouds>0);}
bool regionsDirty=true;
sea::Weather scenarioWater;

void updateEnvironment(Launch next,bool manual=false)
{
    next.weather.ground.airport.resolve(airfield::catalog().sites);
    next.weather.validate();
    next.weather.validateAir();
    for(auto &r:next.weather.regions) if(r.mode)r.check();
    auto previous=sea::weather;
    auto previousField=windField;
    if(!manual){
        sea::Controls controls;
        auto sky=next.weather;
        sky.windKts=-1;
        controls.start(next.ignoreScenarioWeather ? "" : next.scenario,sky);
        scenarioWater=sea::weather;
    }
    windField={next.weather.windMode,next.weather.seed,next.weather.windProfile};
    sea::weather=scenarioWater;
    if(next.weather.windKts>=0){
        sea::weather.wind=next.weather.windKts;
        sea::weather.east=float(sin(rad*next.weather.windFrom));
        sea::weather.north=float(cos(rad*next.weather.windFrom));
    }
    gpu->windChanged(previous,previousField);
    environment=move(next);
    regionsDirty=true;
}

int previewDensity=-1, simulatorDensity=2;
GPU::BuildingDetail previewDetail=GPU::BuildingDetail::Automatic;
HMENU densityMenu=nullptr, detailMenu=nullptr;
void applyBuildingPreview()
{
    gpu->density[1]=previewDensity<0 ? simulatorDensity : previewDensity;
    gpu->buildingDetail=previewDetail;
}
void readSimulatorDensity()
{
    Launch settings;
    settings.loadDensity();
    simulatorDensity=settings.density[1];
}
const char *prefs = "build/world-editor-session.txt";
void saveWeather(ostream &out)
{
    auto &c=environment;
    auto &a=c.weather;
    auto &g=a.ground;
    out<<"Weather1 "<<previewFog<<' '<<previewClouds<<' '<<previewOrbit<<' '<<previewOzone<<' '<<previewTone<<' '<<previewEV
       <<' '<<c.seaState<<' '<<c.whitecaps<<' '<<c.clouds<<' '<<c.cloudPreset<<' '<<c.ignoreScenarioWeather
       <<' '<<c.cloudBase<<' '<<c.cloudTop<<' '<<c.cloudCover<<' '<<c.cloudDensity<<' '<<c.cloudEast<<' '<<c.cloudNorth
       <<' '<<a.mode<<' '<<a.seed<<' '<<a.region<<' '<<a.fade<<' '<<a.rate<<' '<<a.seasonal<<' '<<a.motion<<' '<<a.layers<<' '<<a.custom
       <<' '<<a.airPreset<<' '<<a.visibilityKm<<' '<<a.ceilingM<<' '<<a.depthM<<' '<<a.featherM<<' '<<a.confined
       <<' '<<g.mode<<' '<<g.line<<' '<<g.snow<<' '<<g.wet<<' '<<g.cleared<<' '<<g.lat<<' '<<g.lon
       <<' '<<g.radius<<' '<<g.fade<<' '<<g.rise<<' '<<g.meltHours<<' '<<g.width;
    a.writeRegions(out);
    g.airport.write(out);
    out<<" DYNAMIC1 "<<a.extendedWeather();
    out<<" end\n";
}
bool loadWeather(istream &in)
{
    auto c=environment;
    auto &a=c.weather;
    auto &g=a.ground;
    bool fog,clouds,ozone;
    int orbit,tone;
    float ev;
    array<string,6> layer;
    if(!(in>>fog>>clouds>>orbit>>ozone>>tone>>ev>>c.seaState>>c.whitecaps>>c.clouds>>c.cloudPreset>>c.ignoreScenarioWeather)
        || orbit<0 || orbit>2 || tone<0 || tone>=ToneCount || !(ev>=-8 && ev<=8)
        || c.seaState<0 || c.seaState>4 || c.clouds<0 || c.clouds>3 || c.cloudPreset<0 || c.cloudPreset>4)return false;
    for(auto &field:layer)if(!(in>>field))return false;
    if(!(in>>a.mode>>a.seed>>a.region>>a.fade>>a.rate>>a.seasonal>>a.motion>>a.layers>>a.custom
         >>a.airPreset>>a.visibilityKm>>a.ceilingM>>a.depthM>>a.featherM>>a.confined
         >>g.mode>>g.line>>g.snow>>g.wet>>g.cleared>>g.lat>>g.lon>>g.radius>>g.fade>>g.rise>>g.meltHours>>g.width))return false;
    try{
        c.setCloudLayer(layer);
        a.validate();
        a.validateAir();
        a.readRegions(in);
        string end;
        g.airport={};
        if(!(in>>end))return false;
        if(end=="AIRPORT1" || end=="AIRPORT2"){
            g.airport.read(in,end=="AIRPORT2");
            g.airport.resolve(airfield::catalog().sites);
            if(!(in>>end))return false;
        }
        a.dynamic={};a.thermal={};a.windProfile={};a.humidity=-1;
        if(end=="DYNAMIC1"){
            a.readExtended(in);
            if(!(in>>end))return false;
        }
        if(end!="end")return false;
    }catch(const exception &){return false;}
    environment=move(c);
    previewFog=fog; previewClouds=clouds; previewOrbit=orbit;
    previewOzone=ozone; previewTone=tone; previewEV=ev;
    return true;
}
void saveSession(HWND frame)
{
    remember();
    WINDOWPLACEMENT wp{sizeof(wp)};
    if (!GetWindowPlacement(frame, &wp)) return;
    auto a = wp.rcNormalPosition;
    string tmp = string(prefs) + ".tmp";
    ofstream out(tmp);
    out.precision(17);
    out << "WE1 " << int(v.c.planet) << ' ' << a.left << ' ' << a.top << ' ' << a.right << ' ' << a.bottom
        << ' ' << (wp.showCmd == SW_SHOWMAXIMIZED || (wp.flags & WPF_RESTORETOMAXIMIZED))
        << ' ' << showEntries << ' ' << localClock << '\n';
    out << "Buildings " << previewDensity << ' ' << int(previewDetail) << '\n';
    saveWeather(out);
    for (auto &b : history)
    {
        if (b.id.empty()) continue;
        auto &p = b.view;
        auto &c = p.c;
        out << int(c.planet) << ' ' << b.id << ' ' << c.lon << ' ' << c.lat << ' ' << c.alt << ' '
            << c.yaw << ' ' << c.pitch << ' ' << c.hour << ' ' << p.map << ' ' << p.span << ' '
            << p.oldYaw << ' ' << p.oldPitch << ' ' << p.fly << '\n';
    }
    out.close();
    if (!out || !MoveFileExA(tmp.c_str(), prefs, MOVEFILE_REPLACE_EXISTING))
        MessageBox(frame, "Could not save WorldEditor session.", "WorldEditor", MB_ICONWARNING);
}
int loadSession(HWND frame)
{
    ifstream in(prefs);
    string version, line;
    RECT a{};
    int active;
    bool maximized, entriesOn, local;
    if (!(in >> version >> active >> a.left >> a.top >> a.right >> a.bottom >> maximized >> entriesOn >> local)
        || version != "WE1" || active < 0 || active >= worldCount) return -1;
    showEntries = entriesOn;
    localClock = local;
    if (frame && double(a.right)-a.left >= 300 && double(a.bottom)-a.top >= 200 &&
        double(a.right)-a.left < 32768 && double(a.bottom)-a.top < 32768 && MonitorFromRect(&a, MONITOR_DEFAULTTONULL))
    {
        WINDOWPLACEMENT wp{sizeof(wp)};
        wp.rcNormalPosition = a;
        wp.showCmd = maximized ? SW_SHOWMAXIMIZED : SW_SHOWNORMAL;
        SetWindowPlacement(frame, &wp);
    }
    previewDensity=-1;
    previewDetail=GPU::BuildingDetail::Automatic;
    while (getline(in, line))
    {
        if(line.starts_with("Weather1 ")){
            istringstream values(line.substr(9));
            if(!loadWeather(values))cerr<<"Ignoring invalid WorldEditor weather preferences\n";
            continue;
        }
        if(line.starts_with("Buildings ")){
            int density,detail;
            istringstream values(line.substr(10));
            if(values>>density>>detail && density>=-1 && density<=3 && detail>=0 && detail<=2){
                previewDensity=density;
                previewDetail=GPU::BuildingDetail(detail);
            }
            continue;
        }
        istringstream row(line);
        int i;
        Bookmark b;
        auto &p = b.view;
        auto &c = p.c;
        if (!(row >> i >> b.id >> c.lon >> c.lat >> c.alt >> c.yaw >> c.pitch >> c.hour >>
              p.map >> p.span >> p.oldYaw >> p.oldPitch >> p.fly) || i < 0 || i >= worldCount ||
            !(abs(c.lon)<=180 && abs(c.lat)<=90 && c.alt>=-50000 && c.alt<=1e10 &&
              abs(c.pitch)<=1.571 && abs(c.hour)<1e8 && p.span>=.1 && p.span<=2e7 &&
              abs(c.yaw)<1e9 && abs(p.oldYaw)<1e9 && abs(p.oldPitch)<=1.571)) continue;
        c.planet = Body(i);
        history[i] = b;
    }
    return active;
}
void go(int id, bool resume = false)
{
    pickingStart=false;startPreview={};
    auto &p = places[id];
    if (world && world->body != p.body) remember();
    auto &b = history[int(p.body)];
    resume = resume && !b.id.empty();
    if (resume)
        for (int j = 0; j < int(places.size()); ++j)
            if (places[j].body == p.body && places[j].id == b.id) id = j;
    // Venus has global terrain. Keep the orbital entry on the same camera
    // as the surface so cursor picking and rendering agree at every altitude.
    const bool surveyOrbit = (p.body==Body::Venus || p.body==Body::Mercury) && orbitEntry(places[id]);
    if (!world || world->body != p.body || outerWorld(p.body))
    {
        world = make_unique<World>(p.body);
        site = make_unique<fleet::PlanetSite>();
        bool cached=resume&&!outerWorld(p.body);
        world->init(*gpu,cached?b.view.c.lon:places[id].lon,cached?b.view.c.lat:places[id].lat,
                    surveyOrbit || !orbitEntry(places[id]));
    }
    double hour = world && p.body != v.c.planet && !b.id.empty() ? b.view.c.hour : v.c.hour;
    v = View{};
    v.c.enter(id, *world, hour);
    if (resume)
    {
        auto &s = b.view;
        v.c.lon = s.c.lon;
        v.c.lat = s.c.lat;
        v.c.alt = s.c.alt;
        v.c.yaw = s.c.yaw;
        v.c.pitch = s.c.pitch;
        v.c.hour = v.c.startHour = s.c.hour;
        v.map = s.map;
        v.span = s.span;
        v.oldYaw = s.oldYaw;
        v.oldPitch = s.oldPitch;
        v.fly = s.fly && !v.map;
    }
    // The old globe preview ignored pitch and saved zero even when looking down.
    if (surveyOrbit && (!resume || (v.c.pitch == 0 && v.c.alt > 40000)))
        v.c.pitch = -90 * rad;
    if(!resume && (p.body==Body::Venus || p.body==Body::Mercury) && !surveyOrbit && world->native)
        world->native->seekDay=true;
    v.c.clearance = .12;
    pending = -1;
}
void home()
{
    if(world&&world->native&&world->native->surface){
        for(int i=0;i<int(places.size());++i)
            if(places[i].body==v.c.planet&&orbitEntry(places[i])){go(i);return;}
    }
    v.fly = false;
    v.map = false;
    v.c.pitch = -90 * rad;
    v.c.yaw = 0;
    v.c.alt = v.radius() * 1.2;
    if(outerWorld(v.c.planet))v.c.pitch=0;
    v.zoom = 0;
    v.focus.reset();
}
void switchWorld(int i)
{
    if (world && int(v.c.planet) == i) return;
    if(i>=3){go(firstWorldEntry(i),true);return;}
    go(placeIndex(i == 0 ? "slc" : i == 1 ? "tycho" : "olympus"), true);
    if (history[i].id.empty()) home();
}
#include "live_view.inl"
void toggleFlight()
{
    live::follow = -1;
    if (v.map) v.toggle(*world);
    v.fly = !v.fly;
    v.zoom = 0;
}
template<class Held>
void moveFlight(double dt, Held held)
{
    auto &c = v.c;
    Chart b(c.lon,c.lat);
    V right = b.east*cos(c.yaw) - b.north*sin(c.yaw);
    V d = v.ray(0,0).dir*(held('W')-held('S')) + right*(held('D')-held('A')) + b.up*(held('E')-held('Q'));
    if (d.length() > .0001)
        v.position(v.eye()+d.unit()*(dt*(held(VK_SHIFT)?15.:held('Z')?.2:1.8)));
}
void flyStep(HWND h, double dt)
{
    if (!v.fly || v.map || GetFocus()!=h || GetKeyState(VK_CONTROL)<0 || live::follow>=0) return;
    moveFlight(dt, [](int key) { return int(GetAsyncKeyState(key)<0); });
}
bool orbitalViewport()
{
    // Above the final siteGround blend (26 km), with room for relief.
    return world->native && world->native->surface && v.c.alt>40000 &&
           v.c.alt-world->ground(v.c.lon,v.c.lat)>30000;
}
void streamViewport(bool allowOverview=true)
{
    auto &c=v.c;
    if(allowOverview && orbitalViewport())return;
    // A surface session can cross into another reconstruction without
    // selecting its entry. Switch before the site reaches the local rings.
    if(c.planet==Body::Titan && world->native && world->native->surface){
        auto &a=*world->native;
        int slot=siteNumber(c.planet,c.lat);
        if(slot!=a.site){
            auto spec=findSite(c.planet,slot);
            roaming::Chart origin{spec->longitude,spec->latitude,v.radius()};
            auto [x,z]=origin.xy(c.lon,c.lat);
            if(max(abs(x),abs(z))<35000){
                a.site=slot;
                a.land(*gpu);
                a.seekDay=false;
            }
        }
    }
    // The Mercury mesh fades to the resident wide page as the fine page
    // falls behind. Do not stall an airborne pan waiting for contact detail.
    double overviewHeight=c.planet==Body::Mercury && world->native && world->native->mercurySurvey?150.:1800.;
    bool overview=allowOverview && world->native && world->native->surface &&
                  c.alt-world->ground(c.lon,c.lat)>overviewHeight;
    // The editor has its own orbital cutoff above. Within the local
    // volume, an overview pan can lag by one wide page, but a teleport
    // or an explicit settle must finish its page before drawing.
    world->stream(*gpu,c.lon,c.lat,c.alt,overview,c.viewZoom,true);
}
Frame viewportFrame(float aspect)
{
    Frame f=v.c.frame(*world,aspect,0,false,!v.fly||v.map,orbitalViewport());
    const bool earth=v.c.planet==Body::Earth;
    const bool titan=v.c.planet==Body::Titan;
    const bool supported=earth||titan||v.c.planet==Body::Mars;
    bool fog=previewFog&&!v.map,cloud=previewClouds&&!v.map;
    gpu->editorClearAir=supported&&!fog;
    gpu->orbitalAirMode=previewOrbit;
    gpu->orbitalOzone=previewOzone;
    const int tone=earth&&!v.map ? previewTone : Unmapped;
    gpu->autoExposure=tone==Automatic || tone==Locked;
    gpu->exposureLock=tone==Locked;
    gpu->exposureBias=tone==Unmapped ? 0 : previewEV;
    gpu->fixedTone=tone==Manual ? GPU::FixedTone::Simulator :
                   tone==DemoTone ? GPU::FixedTone::GlobeDemo : GPU::FixedTone::Clamp;
    gpu->editorCloudLayer=cloud&&!earth&&supported;
    auto &a=environment;
    gpu->clouds=earth&&cloud?a.clouds:0;
    gpu->planetaryWeather=earth;
    gpu->weather=a.weather;
    auto &site=places[v.c.homeIndex];
    if(gpu->weatherLon!=site.lon || gpu->weatherLat!=site.lat)regionsDirty=true;
    gpu->weatherLon=site.lon;
    gpu->weatherLat=site.lat;
    gpu->cloudBase=a.cloudBase; gpu->cloudTop=a.cloudTop;
    gpu->cloudCover=a.cloudCover; gpu->cloudDensity=a.cloudDensity;
    gpu->cloudEast=a.cloudEast; gpu->cloudNorth=a.cloudNorth;
    gpu->seaState=world->seaState=a.seaState;
    gpu->whitecaps=a.whitecaps;
    if(earth && regionsDirty){
        world->uploadRegions(*gpu);
        regionsDirty=false;
    }
    if(earth)gpu->updateWeather(a.weather,v.c.lon,v.c.lat,v.c.alt,v.c.hour,v.c.hour-v.c.startHour,a.cloudCover);
    if(earth && a.weather.thermal.mode)gpu->prepareClimate(*world,v.c.lon,v.c.lat);
    if(!earth || !fog)gpu->weather.presetAir(0);
    // The editor clock already includes playback and manual time changes.
    gpu->weatherEpoch=v.c.hour-gpu->waterTime/3600.;
    gpu->surfaceClockOffset=v.c.hour-v.c.startHour-gpu->waterTime/3600.;
    if(titan&&f.solar[17].w==43)f.solar[13].w=fog?0.f:-1.f;
    if(v.c.planet==Body::Mercury && f.solar[10].w<0)f.solar[10].z=float(mercuryLayer);
    if(v.c.planet==Body::Venus){
        int layer=f.solar[10].w>0 ? venusLayer : 0;
        f.solar[10].x=cloud && !layer ? 0.f : 1.f;
        f.solar[10].y=fog && !layer ? 0.f : 1.f;
        f.solar[10].z=(layer<=7 || layer>=10) ? float(layer) : 0.f;
        f.solar[11].x=layer==8 ? 2.f : layer==9 ? 3.f : layer||(!cloud&&!fog) ? 6.f : 0.f;
    }
    return f;
}
void verifyCopernicusFlight()
{
    auto saved = v;
    v.c.lon = world->siteLon();
    v.c.lat = world->siteLat();
    v.c.alt = -3493.2;
    v.c.pitch = -.5;
    v.map = v.fly = false;
    toggleFlight();
    double start = v.c.alt;
    for (int key : {'Q','E'})
    {
        for (int i=0; i<50; ++i)
        {
            moveFlight(.1, [key](int k) { return int(k == key); });
            double requested = v.c.alt;
            auto frame = viewportFrame(1);
            if (abs(frame.geo.z-requested)>.001 || abs(v.c.alt-requested)>.001)
                throw runtime_error("Fly altitude clamped during frame preparation");
        }
        if (abs(v.c.alt - (key=='Q' ? start-9 : start))>.001)
            throw runtime_error("Copernicus vertical flight distance");
    }
    v.c.alt = world->water(v.c.lon,v.c.lat).level - 7;
    viewportFrame(1);
    if (v.c.alt >= world->water(v.c.lon,v.c.lat).level)
        throw runtime_error("Underground flight blocked");
    toggleFlight();
    viewportFrame(1);
    if (v.c.alt < world->water(v.c.lon,v.c.lat).level)
        throw runtime_error("Normal camera clearance not restored");
    v = saved;
}
void saveReview(const Resource &target,UINT width,UINT height,const filesystem::path &path)
{
    auto buf=gpu->buffer(width*height*4,true);
    gpu->begin();
    gpu->barrier(target.Get(),D3D12_RESOURCE_STATE_COMMON,D3D12_RESOURCE_STATE_COPY_SOURCE);
    D3D12_TEXTURE_COPY_LOCATION to={buf.Get(),D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT};
    to.PlacedFootprint.Footprint={gpu->format,width,height,1,width*4};
    D3D12_TEXTURE_COPY_LOCATION from={target.Get(),D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX};
    gpu->list->CopyTextureRegion(&to,0,0,0,&from,nullptr);
    gpu->barrier(target.Get(),D3D12_RESOURCE_STATE_COPY_SOURCE,D3D12_RESOURCE_STATE_COMMON);
    gpu->finish();
    char* bytes;
    DX(buf->Map(0,nullptr,(void**)&bytes));
    ofstream out(path,ios::binary);
    out.write(bytes,width*height*4);
    buf->Unmap(0,nullptr);
    if(!out)throw runtime_error("Cannot save surface review");
}
void captureBridgeView(const char *name);
#include "scenario_editor.inl"
HMENU unitsMenu, fileMenu, simulationMenu;
using WorldEntries = array<vector<int>,worldCount>;
WorldEntries entriesByWorld()
{
    WorldEntries groups;
    for(int i=0;i<int(places.size());++i)
        groups.at(int(places[i].body)).push_back(i);
    return groups;
}
string entryLabel(int index)
{
    const auto &p=places[index];
    if(entries::isUserEntry(index))return string("My / ")+p.name;
    string_view name=p.name;
    string prefix=string(bodyNames[int(p.body)])+" - ";
    if(name.starts_with(prefix))name.remove_prefix(prefix.size());
    return string(name);
}
HMENU menus()
{
    HMENU bar = CreateMenu();
    auto menu = [](HMENU parent, const char *name) {
        HMENU m = CreatePopupMenu();
        AppendMenu(parent, MF_POPUP, UINT_PTR(m), name);
        return m;
    };
    auto add = [](HMENU m, int id, const char *s) { AppendMenu(m, MF_STRING, id, s); };
    auto divider=[](HMENU m){AppendMenu(m,MF_SEPARATOR,0,nullptr);};
    fileMenu=menu(bar,"&File");
    add(fileMenu,40,"&New scenario\tCtrl+N");
    add(fileMenu,13,"&Browse scenarios\tCtrl+O");
    divider(fileMenu);
    add(fileMenu,41,"&Save scenario\tCtrl+S");
    add(fileMenu,42,"Save scenario &as...\tCtrl+Shift+S");
    add(fileMenu,44,"&Close scenario\tCtrl+W");
    divider(fileMenu);
    add(fileMenu,14,"E&xit\tAlt+F4");
    scenario::menu=menu(bar,"&Edit");
    HMENU views = menu(bar, "&View");
    unitsMenu = menu(views, "&Units");
    add(unitsMenu, 67, "Metric");
    add(unitsMenu, 68, "Imperial");
    CheckMenuRadioItem(unitsMenu, 67, 68, displayUnits::imperial ? 68 : 67, MF_BYCOMMAND);
    auto air=menu(views,"&Atmosphere");
    add(air,84,"Weather inspector");
    add(air,81,"&Atmosphere (fog and haze)");
    add(air,82,"&Clouds");
    add(air,83,"&Clear both");
    add(views,98,"Venus terrain layer");
    orbitMenu=menu(air,"&Orbital atmosphere");
    for(int i=0;i<3;++i)add(orbitMenu,85+i,orbitNames[i]);
    AppendMenu(orbitMenu,MF_SEPARATOR,0,nullptr);
    add(orbitMenu,88,"&Ozone absorption");
    toneMenu=menu(air,"Earth &exposure");
    for(int i=0;i<ToneCount;++i)add(toneMenu,90+i,toneNames[i]);
    AppendMenu(toneMenu,MF_SEPARATOR,0,nullptr);
    add(toneMenu,95,"Darker (-0.5 EV)");
    add(toneMenu,96,"Brighter (+0.5 EV)");
    add(toneMenu,97,"Reset to 0 EV");
    auto buildings=menu(views,"&Buildings");
    densityMenu=menu(buildings,"&Density");
    add(densityMenu,73,"Match simulator");
    add(densityMenu,74,"Off");
    add(densityMenu,75,"Light");
    add(densityMenu,76,"Standard");
    add(densityMenu,77,"Dense");
    detailMenu=menu(buildings,"&Architectural detail");
    add(detailMenu,78,"Automatic (by density)");
    add(detailMenu,79,"Basic (textured buildings)");
    add(detailMenu,80,"Full (nearby 3D details)");
    divider(views);
    add(views, 1, "Perspective / Satellite\tTab");
    add(views, 2, "Whole planet\tHome");
    add(views, 3, "North up\tN");
    add(views, 70, "Fly through walls and terrain\tG");
    add(views, 71, "Entry markers, headings and Titan detail areas");
    add(views, 4, "Return to entry\tR");
    divider(views);
    add(views, 60, "World Explorer");
    add(views, 61, "Object Library");
    add(views, 62, "Inspector");
    add(views, 63, "Layers");
    add(views, 64, "Timeline");
    add(views, 65, "Viewport only\tF11");
    add(views, 66, "Reset panel layout");
    HMENU time = menu(bar, "&Time");
    add(time, 72, "Toggle Earth local time / UTC");
    add(time, 5, "Previous day\tPage Down");
    add(time, 6, "Next day\tPage Up");
    add(time, 7, "Previous hour\t[");
    add(time, 8, "Next hour\t]");
    add(time, 9, "Current UTC");
    add(time, 10, "Back 30 days");
    add(time, 11, "Forward 30 days");
    HMENU entriesMenu = menu(bar, "E&ntry");
    add(entriesMenu, 20, "Save current view...");
    add(entriesMenu, 23, "New at selected point...");
    add(entriesMenu, 24, "Update current entry from view...");
    add(entriesMenu, 21, "Edit current entry...");
    add(entriesMenu, 22, "Delete current entry...");
    simulationMenu=menu(bar,"&Simulation");
    add(simulationMenu,43,"Run scenario\tF5");
    add(simulationMenu,25,"Launch from entry...");
    add(simulationMenu,26,"Set start in viewport\tCtrl+F5");
    live::menu = menu(bar, "&Live");
    live::populate();
    add(menu(bar,"&Help"),12,"&Controls\tF1");
    return bar;
}
struct EntryDialog
{
    entries::Record row;
    int index;
    bool temporary=false;
};
INT_PTR CALLBACK entryDialog(HWND h, UINT msg, WPARAM key, LPARAM l)
{
    if(scenario::dialogSliders(h,msg,key,l))return TRUE;
    if (msg == WM_INITDIALOG)
    {
        auto &d = *reinterpret_cast<EntryDialog *>(l);
        SetWindowLongPtr(h, DWLP_USER, l);
        auto &r = d.row;
        SetWindowText(h, (string(d.temporary ? "Start details - " :
            d.index < 0 ? "New entry - " : "Edit entry - ") + bodyNames[r.body]).c_str());
        SetDlgItemText(h, 101, r.id.c_str());
        EnableWindow(GetDlgItem(h, 101), d.index < 0);
        SetDlgItemText(h, 102, r.name.c_str());
        if (displayUnits::imperial)
            SetDlgItemText(h, 205, "Clearance (ft)");
        int id = 103;
        for (double n : {r.lat, r.lon, r.clearance * displayUnits::length(), r.heading, r.pitch})
        {
            ostringstream out;
            out << setprecision(15) << n;
            SetDlgItemText(h, id++, out.str().c_str());
        }
        SetDlgItemText(h, 108, r.zone.c_str());
        return TRUE;
    }
    if (msg != WM_COMMAND)
        return FALSE;
    if (LOWORD(key) == IDCANCEL)
    {
        EndDialog(h, IDCANCEL);
        return TRUE;
    }
    if (LOWORD(key) != IDOK)
        return FALSE;
    try
    {
        auto &d = *reinterpret_cast<EntryDialog *>(GetWindowLongPtr(h, DWLP_USER));
        auto field = [&](int id) {
            char buf[256];
            GetDlgItemText(h, id, buf, sizeof(buf));
            return string(buf);
        };
        auto number = [&](int id) {
            istringstream in(field(id));
            double n;
            string extra;
            if (!(in >> n) || in >> extra)
                throw runtime_error("Enter a number in each coordinate and orientation field.");
            return n;
        };
        entries::Record r{field(101),  field(102),  d.row.body,  number(103), number(104),
                          number(105) / displayUnits::length(), number(106), number(107), field(108)};
        if(d.temporary){
            r.id="picked_point";r.name="Picked point";
            entries::validate(r,{});
            r.roadDeck=d.row.roadDeck;
            if(abs(r.lon-d.row.lon)>1e-10 || abs(r.lat-d.row.lat)>1e-10)
                r.roadDeck=world->picksRoadDeck(r.lon,r.lat,v.c.alt);
            d.row=move(r);
            EndDialog(h,IDOK);
            return TRUE;
        }
        auto rows = entries::saved;
        if (d.index < 0)
            rows.push_back(r);
        else
            rows.at(d.index) = r;
        entries::save(rows);
        EndDialog(h, IDOK);
    }
    catch (const exception &e)
    {
        MessageBox(h, e.what(), "Entry", MB_ICONWARNING);
    }
    return TRUE;
}
namespace ui { const Zone *viewZone(); const Zone *pointZone(double lon,double lat); }
void manageEntry(HWND h, int action)
{
    try
    {
        int current = v.c.homeIndex;
        int index = entries::isUserEntry(current) ? current - int(size(defaultPlaces)) : -1;
        if ((action == 21 || action == 22 || action == 24) && scenario::active() &&
            scenario::doc.root.attr("entry") == places[current].id)
            throw runtime_error("Close the active scenario before changing its entry.");
        if (index < 0 && (action == 21 || action == 22 || action == 24))
            throw runtime_error("Built-in entries are read-only. Save the view as a new entry first.");
        auto p = places.at(current);
        if (action == 22)
        {
            string prompt = string("Delete ") + p.name + " (" + p.id + ")?";
            for (auto &file : filesystem::recursive_directory_iterator("scenarios"))
                if (file.is_regular_file() && !_stricmp(file.path().extension().string().c_str(), ".xml"))
                {
                    auto root = pilot::Element::read(file.path());
                    if (root.tag == "scenario" && root.attr("entry") == p.id)
                        throw runtime_error("Entry used by " + file.path().string());
                }
            if (MessageBox(h, prompt.c_str(), "Delete entry", MB_YESNO | MB_DEFBUTTON2 | MB_ICONWARNING) != IDYES)
                return;
            auto rows = entries::saved;
            rows.erase(rows.begin() + index);
            entries::save(rows);
            v.c.homeIndex = outerWorld(v.c.planet)?firstWorldEntry(int(v.c.planet)):placeIndex(v.c.planet == Body::Earth  ? "slc"
                                       : v.c.planet == Body::Moon ? "tycho"
                                                                  : "olympus");
        }
        else
        {
            EntryDialog d{};
            d.index = (action == 21 || action == 24) ? index : -1;
            if (action == 21)
                d.row = entries::saved.at(index);
            else
            {
                auto &c = v.c;
                d.row = {"",
                         "",
                         int(c.planet),
                         c.lat,
                         c.lon,
                         max(.0, c.alt - world->ground(c.lon, c.lat)),
                         wrap(c.yaw / rad),
                         c.pitch / rad,
                         "UTC"};
                if (c.planet == Body::Earth)
                    if (auto zone = ui::viewZone()) d.row.zone = zone->name;
                if(action==24){
                    auto &saved=entries::saved.at(index);
                    d.row.id=saved.id;
                    d.row.name=saved.name;
                    d.row.zone=saved.zone;
                }
                if (action == 23)
                {
                    if (!v.focus)
                        throw runtime_error("Left-click a surface point first.");
                    d.row.lat = latitude(*v.focus);
                    d.row.lon = longitude(*v.focus);
                    d.row.clearance = 2;
                }
            }
            auto result = DialogBoxParam(GetModuleHandle(nullptr), MAKEINTRESOURCE(201), h, entryDialog, LPARAM(&d));
            if (result == -1)
                throw runtime_error("Cannot open entry dialog");
            if (result != IDOK)
                return;
            v.c.homeIndex = d.index < 0 ? int(size(defaultPlaces)+entries::saved.size()) - 1 : current;
        }
        HMENU old = GetMenu(h);
        SetMenu(h, menus());
        DestroyMenu(old);
        DrawMenuBar(h);
    }
    catch (const exception &e)
    {
        MessageBox(h, e.what(), "Entry", MB_ICONWARNING);
    }
}
#include "launch_sim.inl"
#include "weather_tools.inl"
bool placingWeather(){return weatherBrush.target!=WeatherBrush::None;}
void action(HWND h, int id)
{
    if(id==26 && world){
        startPreview={};
        pickingStart=!pickingStart;
        if(pickingStart)SetFocus(h);
        return;
    }
    if(id==25 && world){
        pickingStart=false;
        if(DialogBoxParamA(GetModuleHandle(nullptr),MAKEINTRESOURCEA(205),h,launchSimDialog,0)==-1)
            MessageBoxA(h,"Cannot create the launch dialog.","Launch Sim2027",MB_ICONERROR);
        return;
    }
    if(id==390){
        live::toggleTape(h);
        return;
    }
    if (id >= 40 && id <= 53)
    {
        scenario::command(h, id);
        return;
    }
    if (id >= 40000)
    {
        live::select(id - 40000);
        return;
    }
    if(id==98){
        if(v.c.planet==Body::Mercury)mercuryLayer=(mercuryLayer+1)%size(mercuryLayers);
        if(v.c.planet==Body::Venus)venusLayer=(venusLayer+1)%size(venusLayers);
        return;
    }
    if(id==81){previewFog=!previewFog;return;}
    if(id==82){
        previewClouds=!cloudsEnabled();
        if(previewClouds && v.c.planet==Body::Earth && !environment.clouds)environment.clouds=2;
        return;
    }
    if(id==83){previewFog=previewClouds=false;return;}
    if(id>=85 && id<=87){previewOrbit=id-85;return;}
    if(id==88){if(previewOrbit==1)previewOzone=!previewOzone;return;}
    if(id>=90 && id<90+ToneCount){previewTone=id-90;return;}
    if(id>=95 && id<=97){
        previewEV=id==97 ? 0 : clamp(previewEV+(id==95?-.5f:.5f),-8.f,8.f);
        return;
    }
    if(id>=73 && id<=80){
        if(id<=77){
            if(id==73)readSimulatorDensity();
            previewDensity=id-74;
        }else previewDetail=GPU::BuildingDetail(id-78);
        applyBuildingPreview();
        return;
    }
    if (id == 70 && world) { toggleFlight(); return; }
    if (id == 71) { showEntries = !showEntries; return; }
    if (id == 72) { localClock = !localClock; return; }
    if (id == 30)
    {
        live::markers = !live::markers;
        return;
    }
    if (id == 31)
    {
        live::clockSync = !live::clockSync;
        return;
    }
    if(id==1 && live::inspecting() && live::follow==live::inspected){
        v.map=!v.map;
        v.c.pitch=-90*rad;
        live::frameRecording();
        return;
    }
    if (id == 32 || id == 1 || id == 2 || id == 4 || id >= 100)
        live::follow = -1;
    if (id >= 5 && id <= 11)
        live::clockSync = false;
    if (id >= 100)
    {
        pending = id - 100;
        return;
    }
    if (!world)
        return;
    if (id >= 20 && id <= 24)
    {
        manageEntry(h, id);
        return;
    }
    switch (id)
    {
    case 1:
        v.toggle(*world);
        break;
    case 2:
        home();
        break;
    case 3:
        v.c.yaw = 0;
        break;
    case 4:
        pending = v.c.homeIndex;
        break;
    case 5:
    case 6:
        v.c.hour += id == 5 ? -24 : 24;
        break;
    case 7:
    case 8:
        v.c.hour += id == 7 ? -1 : 1;
        break;
    case 9:
        v.c.hour = (Astronomy_CurrentTime().ut - Astronomy_MakeTime(2026, 6, 21, 0, 0, 0).ut) * 24;
        break;
    case 10:
    case 11:
        v.c.hour += id == 10 ? -720 : 720;
        break;
    case 12:
        MessageBox(
            h,
            "Left drag: grab terrain\nLeft click: select placement point\nMiddle drag: orbit selected vehicle or clicked "
            "terrain\nRight drag: look around\nCtrl+Shift+right click: preview start\nWheel: zoom to selected vehicle or cursor\nEsc: clear selection\nTab: satellite / "
            "perspective\nG: fly through terrain, WASD move, Q down/E up, Shift fast, Z slow, wheel steps\nHome: whole planet\nR: return to entry\n\nScenario: Ctrl+N to start, then click terrain.\n"
            "A: vehicle    B: box    L: point light\nDrag centre to move, ring to rotate. Shift snaps to 15 degrees.\n"
            "Enter: properties    F: frame    Esc: cancel drag\nCtrl+Z/Y: undo/redo    Ctrl+S: save    F5: run scenario or choose entry\nCtrl+O: browse scenarios    Ctrl+F5: set start",
            "World Editor", MB_OK);
        break;
    }
}
#include "world_ui.inl"
bool showTemperatureMap(){
    return world && v.c.planet==Body::Earth && !live::tape.active() && !pickingStart &&
           ui::inspectorPage==1 && !ui::full && !ui::collapsed[ui::side[2]] && ui::tab[ui::side[2]]==2 &&
           (ui::weatherPage==11 || ui::weatherPage==12 || ui::weatherPage==9) && temperatureMap;
}
optional<V> vehiclePivot()
{
    if(v.fly || pickingStart || ui::placing)return {};
    if(unsigned(live::follow)<live::frame.count){
        auto &u=live::frame.vehicles[live::follow];
        if(u.body==int(v.c.planet))return Chart(u.lon,u.lat).up*(v.radius()+u.alt);
    }
    if(live::tape.active()){
        if(live::inspecting() && unsigned(live::inspected)<live::frame.count){
            auto &u=live::frame.vehicles[live::inspected];
            if(u.body==int(v.c.planet))return live::positionOf(u);
        }
        return {};
    }
    if(!ui::vehicleSelected() || !scenario::visible[0])return {};
    auto &e=scenario::doc.root.children.at(scenario::doc.selected);
    auto unit=scenario::unitById(e.attr("id"));
    if(!unit)return {};
    auto &c=unit->origin;
    return Chart(c.lon,c.lat).up*(v.radius()+c.alt);
}
LRESULT CALLBACK events(HWND h, UINT msg, WPARAM key, LPARAM l)
{
    if (msg == WM_KEYDOWN && key == VK_F11 && !scenario::gesture.mode)
    {
        ui::toggleFull();
        return 0;
    }
    if (msg == WM_LBUTTONDOWN || msg == WM_RBUTTONDOWN || msg == WM_MBUTTONDOWN)
    {
        ui::hideEdit();
        SetFocus(h);
    }
    if (scenario::gesture.mode)
    {
        if (msg == WM_MOUSEMOVE || msg == WM_LBUTTONUP)
        {
            RECT bounds;
            GetClientRect(h, &bounds);
            try
            {
                scenario::updateGesture({GET_X_LPARAM(l), GET_Y_LPARAM(l)}, bounds.right, bounds.bottom,
                                        (key & MK_SHIFT) != 0);
                if (msg == WM_LBUTTONUP)
                {
                    scenario::finish();
                    ReleaseCapture();
                }
            }
            catch (const exception &e)
            {
                scenario::cancelGesture();
                ReleaseCapture();
                MessageBox(h, e.what(), "Placement", MB_ICONWARNING);
            }
            return 0;
        }
        if (msg == WM_CAPTURECHANGED || msg == WM_CANCELMODE || msg == WM_KILLFOCUS || msg == WM_CLOSE ||
            (msg == WM_KEYDOWN && key == VK_ESCAPE))
        {
            scenario::cancelGesture();
            if (GetCapture() == h)
                ReleaseCapture();
            if (msg == WM_KEYDOWN)
                return 0;
        }
        else if (msg == WM_KEYDOWN || msg == WM_COMMAND || msg == WM_MOUSEWHEEL || msg == WM_RBUTTONDOWN ||
                 msg == WM_MBUTTONDOWN)
            return 0;
    }
    if (msg == WM_CLOSE)
    {
        if (!scenario::discard(h))
            return 0;
        running = false;
        return 0;
    }
    if (msg == WM_INITMENUPOPUP)
    {
        auto mark = [&](int id, bool enabled) {
            CheckMenuItem(HMENU(key), id, MF_BYCOMMAND | (enabled ? MF_CHECKED : MF_UNCHECKED));
        };
        if(HMENU(key)==densityMenu){
            const char *names[]={"Off","Light","Standard","Dense"};
            string label=string("Match simulator (")+names[simulatorDensity]+")";
            ModifyMenu(densityMenu,73,MF_BYCOMMAND|MF_STRING,73,label.c_str());
            CheckMenuRadioItem(densityMenu,73,77,74+previewDensity,MF_BYCOMMAND);
        }
        if(HMENU(key)==detailMenu)
            CheckMenuRadioItem(detailMenu,78,80,78+int(previewDetail),MF_BYCOMMAND);
        if(HMENU(key)==fileMenu)
            for(int id:{41,42,44})EnableMenuItem(fileMenu,id,scenario::active()?MF_ENABLED:MF_GRAYED);
        if(HMENU(key)==simulationMenu){
            bool draft=scenario::active();
            ModifyMenu(simulationMenu,43,MF_BYCOMMAND|MF_STRING|(draft?MF_ENABLED:MF_GRAYED),
                       43,draft?"Run scenario\tF5":"Run scenario");
            ModifyMenu(simulationMenu,25,MF_BYCOMMAND|MF_STRING,25,
                       draft?"Launch from entry...":"Launch from entry...\tF5");
        }
        mark(81,previewFog);
        if(GetMenuState(HMENU(key),98,MF_BYCOMMAND)!=UINT(-1)){
            bool mercury=v.c.planet==Body::Mercury;
            string label=(mercury?string("Mercury terrain layer / ")+mercuryLayers[mercuryLayer]:
                                  string("Venus terrain layer / ")+venusLayers[venusLayer])+"  (cycle)";
            bool enabled=world && world->native && (mercury?world->native->mercurySurvey:
                v.c.planet==Body::Venus && world->native->venusSurvey);
            ModifyMenu(HMENU(key),98,MF_BYCOMMAND|MF_STRING|(enabled?MF_ENABLED:MF_GRAYED),
                98,label.c_str());
        }
        if(HMENU(key)==orbitMenu){
            CheckMenuRadioItem(orbitMenu,85,87,85+previewOrbit,MF_BYCOMMAND);
            mark(88,previewOrbit==1 && previewOzone);
            EnableMenuItem(orbitMenu,88,MF_BYCOMMAND|(previewOrbit==1?MF_ENABLED:MF_GRAYED));
        }
        if(HMENU(key)==toneMenu){
            CheckMenuRadioItem(toneMenu,90,90+ToneCount-1,90+previewTone,MF_BYCOMMAND);
            for(int i=95;i<=96;++i)EnableMenuItem(toneMenu,i,MF_BYCOMMAND|(previewTone==Unmapped?MF_GRAYED:MF_ENABLED));
        }
        mark(82,cloudsEnabled());
        mark(70, v.fly);
        mark(71, showEntries);
        mark(26, pickingStart);
        mark(72, localClock);
    }
    if (msg == WM_INITMENUPOPUP && HMENU(key) == scenario::menu)
    {
        try
        {
            scenario::populate();
        }
        catch (const exception &e)
        {
            MessageBox(h, e.what(), "Scenario", MB_ICONWARNING);
        }
        return 0;
    }
    if (msg == WM_INITMENUPOPUP && HMENU(key) == live::menu)
    {
        live::populate();
        return 0;
    }
    if (msg == WM_COMMAND)
    {
        ui::run(LOWORD(key));
        return 0;
    }
    if (!world)
        return DefWindowProc(h, msg, key, l);
    RECT rc;
    GetClientRect(h, &rc);
    POINT pt{GET_X_LPARAM(l), GET_Y_LPARAM(l)};
    double x = (2. * pt.x - rc.right) / max(1L, rc.bottom), y = 1. - 2. * pt.y / max(1L, rc.bottom);
    static POINT down;
    static bool startShortcut=false;
    static int recordingPress=-1;
    constexpr WPARAM startKeys=MK_CONTROL | MK_SHIFT;
    if(placingWeather()){
        if(v.c.planet!=Body::Earth || live::tape.active() || msg==WM_CANCELMODE ||
           (msg==WM_KEYDOWN && key==VK_ESCAPE)){
            weatherBrush={};
            if(GetCapture()==h)ReleaseCapture();
            ui::refresh();
            if(msg==WM_KEYDOWN)return 0;
        }else if(msg==WM_CAPTURECHANGED && weatherBrush.dragging){
            weatherBrush={};
            ui::refresh();
        }else if(msg==WM_LBUTTONDOWN){
            weatherBrush.press(h,pt,x,y);
            return 0;
        }else if(weatherBrush.dragging && (msg==WM_MOUSEMOVE || msg==WM_LBUTTONUP)){
            weatherBrush.drag(pt,x,y);
            if(msg==WM_LBUTTONUP){
                auto brush=weatherBrush;
                weatherBrush={};
                if(GetCapture()==h)ReleaseCapture();
                if(!brush.miss)try{
                    brush.apply();
                    if(brush.target==WeatherBrush::Surface && scenario::here())scenario::storeSurfaceWeather();
                }catch(const exception &e){ui::warn(e);}
                ui::refresh();
            }
            return 0;
        }else if(msg==WM_RBUTTONDOWN && (key & startKeys)==startKeys)weatherBrush={};
    }
    switch (msg)
    {
    case WM_SETCURSOR:
        if(LOWORD(l)==HTCLIENT){
            POINT cursor;
            GetCursorPos(&cursor);
            ScreenToClient(h,&cursor);
            auto shape=ui::placing||pickingStart||placingWeather()?IDC_CROSS:IDC_ARROW;
            if(!ui::placing && !pickingStart && !placingWeather()){
                if(live::recordedHit(cursor,rc.right,rc.bottom)>=0 || live::draftHit(cursor,rc.right,rc.bottom)>=0 || live::venusHit(cursor)>=0)shape=IDC_HAND;
                for(auto &marker:live::draft)if(marker.selected && !marker.fixed){
                    POINT center;
                    if(!live::project(marker.u,rc.right,rc.bottom,center))continue;
                    int handle=live::handleAt(cursor,center,marker.rotate);
                    if(handle==1 && scenario::toolMode!=2)shape=IDC_SIZEALL;
                    if(handle==2 && scenario::toolMode!=1)shape=IDC_HAND;
                    if(marker.altitude && abs(cursor.x-center.x-65)<=11 && abs(cursor.y-center.y)<=30 &&
                       scenario::toolMode!=2)shape=IDC_SIZENS;
                }
            }
            SetCursor(LoadCursor(nullptr,shape));
            return TRUE;
        }
        break;
    case WM_KEYDOWN:
        if(pickingStart && (key==VK_ESCAPE || key==VK_RETURN)){
            if(key==VK_ESCAPE){pickingStart=false;startPreview={};if(GetCapture()==h)ReleaseCapture();}
            else if(!(l&(1<<30)) && !startPreview.dragging)launchPreview(h);
            ui::refresh();return 0;
        }
        if(live::inspecting() && (key=='F' || key==VK_ESCAPE)){
            if(key=='F')live::frameRecording();
            else live::clearInspection();
            ui::refresh();
            return 0;
        }
        if(key==VK_ESCAPE && !ui::placing && scenario::activeLevel()){scenario::leaveLayout();ui::refresh();return 0;}
        if(key==VK_ESCAPE && ui::placing){ui::cancelPlacement();ui::refresh();return 0;}
        if(key==VK_F1 || key==VK_F5){
            if(!(l&(1<<30))){
                if(key==VK_F1)ui::run(12);
                else if(GetKeyState(VK_CONTROL)<0)ui::run(26);
                else if(pickingStart){if(!startPreview.dragging && startPreview.selected())launchPreview(h);}
                else ui::run(scenario::active()?43:25);
            }
            return 0;
        }
        if (GetKeyState(VK_CONTROL) & 0x8000)
        {
            if(key=='D'){
                if(!(l&(1<<30)))try{ui::duplicateVehicle();}catch(const exception &e){ui::warn(e);}
                return 0;
            }
            int id = key == 'N' ? 40 : key == 'O' ? 13 : key == 'W' ? 44 :
                     key == 'S' ? (GetKeyState(VK_SHIFT)<0 ? 42 : 41) : key == 'Z' ? 50 : key == 'Y' ? 51 : 0;
            if (id)
            {
                ui::run(id);
                return 0;
            }
        }
        if (key == 'G' && world)
        {
            if (!(l & (1 << 30))) toggleFlight();
            return 0;
        }
        if (v.fly && (key == 'A' || key == 'Z')) return 0;
        if (scenario::active())
        {
            int id = key == 'B'       ? 52
                     : key == 'L'       ? 53
                     : key == 'A'       ? 45
                     : key == VK_RETURN ? 46
                     : key == 'M'       ? 47
                     : key == VK_DELETE ? 48
                     : key == 'F'       ? 49
                                        : 0;
            if (id)
            {
                if (!(l & (1 << 30)))
                    ui::run(id);
                return 0;
            }
        }
        switch (key)
        {
        case VK_TAB:
            action(h, 1);
            break;
        case VK_HOME:
            home();
            break;
        case VK_ESCAPE:
            v.focus.reset();
            break;
        case 'N':
            action(h, 3);
            break;
        case 'R':
            action(h, 4);
            break;
        case VK_PRIOR:
            action(h, 6);
            break;
        case VK_NEXT:
            action(h, 5);
            break;
        case VK_OEM_4:
            action(h, 7);
            break;
        case VK_OEM_6:
            action(h, 8);
            break;
        }
        return 0;
    case WM_MOUSEWHEEL:
        ScreenToClient(h, &pt);
        v.cursor = pt;
        if (v.fly)
        {
            live::follow = -1;
            v.position(v.eye()+v.ray(0,0).dir*(GET_WHEEL_DELTA_WPARAM(key)/120.*.25));
            return 0;
        }
        v.zoom = clamp(v.zoom - GET_WHEEL_DELTA_WPARAM(key) / 120. * .24, -4., 4.);
        return 0;
    case WM_LBUTTONDOWN:
    case WM_MBUTTONDOWN:
    case WM_RBUTTONDOWN:
        if(msg==WM_LBUTTONDOWN && pickingStart){
            startGesture(h,pt,x,y);
            ui::refresh();
            return 0;
        }
        if(msg==WM_LBUTTONDOWN && !live::tape.active() && !ui::placing && live::draftHit(pt,rc.right,rc.bottom)<0){
            int entry=live::venusHit(pt);
            if(entry>=0){ui::run(100+entry);return 0;}
        }
        if (msg == WM_LBUTTONDOWN && !live::tape.active() && !ui::placing && scenario::begin(pt, rc.right, rc.bottom))
        {
            v.drag = 0;
            SetCapture(h);
            return 0;
        }
        // Hit-test the frame the user pressed on. Commit only after ruling out a pan.
        recordingPress=-1;
        if(msg==WM_LBUTTONDOWN && live::tape.active() && !ui::placing){
            try{recordingPress=live::recordedHit(pt,rc.right,rc.bottom,true);}
            catch(const exception &e){ui::warn(e);return 0;}
        }
        SetCapture(h);
        v.zoom = 0;
        down = v.last = pt;
        startShortcut=msg==WM_RBUTTONDOWN && (key & startKeys)==startKeys;
        if (msg == WM_LBUTTONDOWN && !live::tape.active())
            live::follow = -1;
        v.drag = msg;
        // The placement selection survives navigation. A drag belongs to the current view.
        v.anchor = msg==WM_MBUTTONDOWN ? vehiclePivot() : optional<V>{};
        v.orbitVehicle=v.anchor.has_value();
        if(!v.anchor)v.anchor=v.pick(*world,x,y);
        return 0;
    case WM_KILLFOCUS:
        if (GetCapture() == h)
            ReleaseCapture();
        return 0;
    case WM_CAPTURECHANGED:
        startPreview.dragging=false;
        v.drag = 0;
        return 0;
    case WM_LBUTTONUP:
    case WM_MBUTTONUP:
    case WM_RBUTTONUP:
        if(msg==WM_LBUTTONUP && pickingStart){
            if(startPreview.dragging)aimStart(pt,x,y);
            startPreview.dragging=false;
            if(GetCapture()==h)ReleaseCapture();
            ui::refresh();
            return 0;
        }
        if(msg==WM_RBUTTONUP && v.drag==WM_RBUTTONDOWN && startShortcut && (key & startKeys)==startKeys && !ui::placing &&
           abs(pt.x-down.x)+abs(pt.y-down.y)<4){
            v.drag=0;
            ReleaseCapture();
            selectStart(pt,x,y);
            ui::refresh();
            return 0;
        }
        if (msg == WM_LBUTTONUP && v.drag == WM_LBUTTONDOWN && abs(pt.x - down.x) + abs(pt.y - down.y) < 4)
        {
            v.focus = v.anchor;
            if(ui::placing){
                v.drag=0;
                ReleaseCapture();
                try{ui::insert(v.ray(x,y));}catch(const exception &e){ui::warn(e);}
                ui::refresh();
                return 0;
            }
            if(live::tape.active()){
                v.drag=0;
                ReleaseCapture();
                if(recordingPress>=0)ui::inspectRecorded(recordingPress,false);
                else live::clearInspection();
                ui::refresh();
                return 0;
            }
            int hit = live::draftHit(pt, rc.right, rc.bottom);
            if (hit >= 0 && scenario::active() && hit < int(scenario::doc.root.children.size()))
            {
                scenario::doc.selected = hit;
                ui::revealSelection();
            }
            else if(hit<0 && ui::vehicleSelected()){
                ui::clearSelection();
                ui::refresh();
            }
        }
        v.drag = 0;
        ReleaseCapture();
        return 0;
    case WM_MOUSEMOVE: {
        if(pickingStart && startPreview.dragging){
            aimStart(pt,x,y);
            return 0;
        }
        if (!v.drag)
            return 0;
        double dx = (pt.x - v.last.x) * .005, dy = (pt.y - v.last.y) * .005;
        v.last = pt;
        if(v.drag==WM_LBUTTONDOWN && live::tape.active() && abs(pt.x-down.x)+abs(pt.y-down.y)>=4)
            live::follow=-1;
        if (v.drag == WM_LBUTTONDOWN && v.anchor)
            v.lock(*v.anchor, x, y);
        else if (v.drag == WM_MBUTTONDOWN && v.anchor)
        {
            if(v.map && v.orbitVehicle)
                v.mapPivot(*v.anchor,dx,1);
            else if (v.map)
            {
                v.c.yaw += dx;
                v.lock(*v.anchor, (2. * down.x - rc.right) / max(1L, rc.bottom),
                       1. - 2. * down.y / max(1L, rc.bottom));
            }
            else
                v.orbitDrag(*world, *v.anchor, dx, dy);
        }
        else if (v.drag == WM_RBUTTONDOWN)
        {
            if(startShortcut && abs(pt.x-down.x)+abs(pt.y-down.y)<4)return 0;
            if(startShortcut){dx=(pt.x-down.x)*.005;dy=(pt.y-down.y)*.005;startShortcut=false;}
            v.c.yaw += dx;
            if (!v.map)
                v.c.pitch = clamp(v.c.pitch - dy, -90 * rad, 90 * rad);
        }
        return 0;
    }
    }
    return DefWindowProc(h, msg, key, l);
}

// Exercise button dispatch, including a surface selection left over from KSLC.
void verifyTravelOrbit(HWND h)
{
    auto saved = v;
    RECT rc;
    GetClientRect(h, &rc);
    int cx = rc.right / 2, cy = rc.bottom / 2;
    auto mouse = [&](UINT msg, int x, int y) { SendMessage(h, msg, 0, MAKELPARAM(x, y)); };
    // Match the startup regression on the Brienzstrasse canal crossing.
    constexpr double bridgeLon=7.86514482586,bridgeLat=46.6901843174;
    if(scenery::RiverPatch::at(bridgeLon,bridgeLat) && roads::region(bridgeLon,bridgeLat)){
        v.c.lon=bridgeLon;v.c.lat=bridgeLat;v.c.pitch=-90*rad;
        auto surface=world->startSurface(bridgeLon,bridgeLat,true);
        for(bool mapView:{false,true}){
            v.map=mapView;
            v.c.alt=surface+60;
            auto hit=v.pick(*world,0,0);
            if(!hit || !pointStart(*hit).roadDeck || abs(hit->length()-v.radius()-surface)>.01)
                throw runtime_error("Bridge deck pick missed the mapped span");
        }
        v=saved;
    }
    v.c.pitch = -80 * rad;
    mouse(WM_LBUTTONDOWN, cx, cy);
    mouse(WM_LBUTTONUP, cx, cy);
    if (!v.focus)
        throw runtime_error("Airport selection missing");
    V airport = *v.focus;
    mouse(WM_RBUTTONDOWN,cx,cy);
    mouse(WM_RBUTTONUP,cx,cy);
    if(pickingStart)throw runtime_error("Plain right click picked a start");
    double yaw=v.c.yaw;
    mouse(WM_RBUTTONDOWN,cx,cy);
    mouse(WM_MOUSEMOVE,cx+1,cy);
    mouse(WM_RBUTTONUP,cx+1,cy);
    if(pickingStart || v.c.yaw==yaw)throw runtime_error("Fine right drag look");
    v.c.yaw=yaw;
    SendMessage(h,WM_RBUTTONDOWN,MK_CONTROL|MK_SHIFT|MK_RBUTTON,MAKELPARAM(cx,cy));
    SendMessage(h,WM_RBUTTONUP,MK_CONTROL|MK_SHIFT,MAKELPARAM(cx,cy));
    if(!pickingStart)throw runtime_error("Modified start shortcut");
    SendMessage(h,WM_KEYDOWN,VK_ESCAPE,0);
    ui::run(26);
    if(!pickingStart)throw runtime_error("Visual start mode unavailable");
    live::entryTargets={{v.c.homeIndex,{cx,cy},{cx+20,cy,cx+200,cy+20}}};
    if(live::entryHit({cx,cy})!=v.c.homeIndex || live::entryHit({cx+100,cy+10})!=v.c.homeIndex ||
       live::entryHit({cx-40,cy})!=-1)throw runtime_error("Entry marker or label hit test");
    live::entryTargets.clear();
    mouse(WM_LBUTTONDOWN,cx,cy);
    mouse(WM_MOUSEMOVE,cx+90,cy);
    mouse(WM_LBUTTONUP,cx+90,cy);
    if(!startPreview.point || !startPreview.aimed || startPreview.dragging ||
       abs(wrap(startPreview.point->heading-v.c.yaw/rad-90))>4)
        throw runtime_error("Start heading drag");
    auto first=*startPreview.point;
    auto across=first;across.lon=179.999;across.lat=0;
    auto bearing=startBearing(across,Chart(-179.999,0).up*v.radius());
    if(!bearing || abs(*bearing-90)>.01)throw runtime_error("Start bearing across date line");
    startPreview.tip=POINT{cx+70,cy};
    mouse(WM_LBUTTONDOWN,cx+70,cy);
    mouse(WM_LBUTTONUP,cx,cy-80);
    if(!startPreview.point || startPreview.point->lat!=first.lat || startPreview.point->lon!=first.lon ||
       abs(wrap(startPreview.point->heading-v.c.yaw/rad))>4)
        throw runtime_error("Re-aim changed the start point");
    SendMessage(h,WM_KEYDOWN,VK_ESCAPE,0);
    if(pickingStart || !v.focus)throw runtime_error("Visual start cancellation");
    {
        auto settings=environment;
        weatherBrush.begin(WeatherBrush::Storm,0);
        mouse(WM_LBUTTONDOWN,cx,cy);
        mouse(WM_MOUSEMOVE,cx+90,cy);
        mouse(WM_LBUTTONUP,cx+90,cy);
        auto &cell=environment.weather.dynamic;
        if(placingWeather() || !cell.enabled || cell.radius<=0 || cell.fade>cell.radius ||
           abs(cell.lat-first.lat)>.0001 || abs(cell.lon-first.lon)>.0001)
            throw runtime_error("Place precipitation area");
        environment.weather.thermal.mode=2;
        environment.weather.thermal.anomaly=-8;
        weatherBrush.begin(WeatherBrush::Anomaly,0);
        mouse(WM_LBUTTONDOWN,cx,cy);
        mouse(WM_MOUSEMOVE,cx+90,cy);
        mouse(WM_LBUTTONUP,cx+90,cy);
        auto &zone=environment.weather.thermal;
        if(placingWeather() || zone.radius<=0 || zone.fade>zone.radius ||
           abs(zone.lat-first.lat)>.0001 || abs(zone.lon-first.lon)>.0001)
            throw runtime_error("Place temperature area");
        temperatureMap=1;
        temperatureReadings.refresh(200,180);
        auto &point=temperatureReadings.points.front();
        if(temperatureReadings.count!=1 || !isfinite(point.temperature) ||
           abs(point.lon-first.lon)>.0001 || abs(point.lat-first.lat)>.0001)
            throw runtime_error("Temperature map sample");
        temperatureMap=0;
        weatherBrush.begin(WeatherBrush::Fog,1);
        mouse(WM_LBUTTONDOWN,cx,cy);
        SendMessage(h,WM_KEYDOWN,VK_ESCAPE,0);
        if(placingWeather() || GetCapture()==h ||
           environment.weather.regions[1].mode!=settings.weather.regions[1].mode)
            throw runtime_error("Cancel weather placement");
        updateEnvironment(settings,true);
    }
    auto picked=pointStart(airport);
    if(picked.clearance!=2 || picked.lat!=latitude(airport) || picked.lon!=longitude(airport))
        throw runtime_error("Temporary surface start");
    auto confirm=[](HWND win,UINT msg,WPARAM key,LPARAM arg)->INT_PTR{
        auto result=entryDialog(win,msg,key,arg);
        if(msg==WM_INITDIALOG)SendMessage(win,WM_COMMAND,IDOK,0);
        return result;
    };
    EntryDialog dialog{picked,-1,true};
    auto previous=entries::snapshot;
    if(DialogBoxParamA(GetModuleHandle(nullptr),MAKEINTRESOURCEA(206),h,confirm,LPARAM(&dialog))!=IDOK ||
       entries::snapshot!=previous || abs(dialog.row.lat-picked.lat)>1e-9 || abs(dialog.row.clearance-2)>1e-8)
        throw runtime_error("Temporary start dialog changed the catalog or coordinates");
    v.c.translate(6200, -36800);
    v.c.alt = world->ground(v.c.lon, v.c.lat) + 1200;
    for (int pass = 0; pass < 2; ++pass)
    {
        if (pass)
            v.toggle(*world);
        int px = cx + rc.bottom / 8, py = cy + rc.bottom / 10;
        double x = (2. * px - rc.right) / rc.bottom, y = 1. - 2. * py / rc.bottom;
        auto local = v.pick(*world, x, y);
        if (!local || (*local - airport).length() < 30000)
            throw runtime_error("Travel test did not reach distant terrain");
        mouse(WM_MBUTTONDOWN, px, py);
        if (!v.anchor || (*v.anchor - *local).length() > .01)
            throw runtime_error("Middle drag reused a distant selection");
        double yaw = v.c.yaw;
        for (int i = 1; i <= 25; ++i)
        {
            mouse(WM_MOUSEMOVE, px + 2 * i, py + i);
            auto r = v.ray(x, y);
            if ((*local - r.origin).cross(r.dir).length() > .01)
                throw runtime_error("Off-centre orbit drift after travel");
        }
        mouse(WM_MBUTTONUP, px + 50, py + 25);
        if (abs(v.c.yaw - yaw) < .1 || !v.focus || (*v.focus - airport).length() > .01)
            throw runtime_error("Orbit failed or changed placement selection");
    }
    v = saved;
}
void verify()
{
    auto &w = *world;
    v.c.pitch = -65 * rad;
    for (int i = 0; i < 2; i++)
    {
        auto p = v.pick(w, .1, .1);
        if (!p)
            throw runtime_error("No terrain hit");
        v.lock(*p, .24, -.17);
        auto error = [&]() {
            Ray r = v.ray(.24, -.17);
            if ((*p - r.origin).cross(r.dir).length() > .01)
                throw runtime_error("Cursor drift");
        };
        error();
        v.wheel(w, .24, -.17, .75);
        error();
        if (!v.map)
        {
            V start = v.eye();
            v.orbitDrag(w, *p, 0, 0);
            if ((v.eye() - start).length() > 1e-7)
                throw runtime_error("Orbit snap");
            double distance = (*p - start).length();
            for (int step = 0; step < 20; ++step)
            {
                v.orbitDrag(w, *p, .005, -.002);
                error();
            }
            if ((v.eye() - start).length() < 1 || abs((*p - v.eye()).length() - distance) > .001)
                throw runtime_error("Orbit distance drift");
        }
        v.toggle(w);
    }
}
void captureBridgeView(const char *name)
{
    char folder[MAX_PATH];
    auto length=GetEnvironmentVariableA("SIM2027_UI_CAPTURE",folder,MAX_PATH);
    if(!length || length>=MAX_PATH)return;
    constexpr UINT width=1280,height=720;
    auto target=gpu->make({D3D12_RESOURCE_DIMENSION_TEXTURE2D,0,width,height,1,1,gpu->format,{1,0},
        D3D12_TEXTURE_LAYOUT_UNKNOWN,D3D12_RESOURCE_FLAG_ALLOW_RENDER_TARGET},D3D12_RESOURCE_STATE_COMMON);
    v.c.hour=12;
    const auto deadline=Clock::now()+chrono::seconds(60);
    for(;;){
        streamViewport(false);
        if(!world->roadWork.valid() && !world->pavementWork.valid() && !world->job.valid() &&
           !world->patchWork.valid() && !world->detailWork.valid() && !world->tileWork.valid())break;
        if(Clock::now()>deadline)throw runtime_error("Bridge preview terrain failed to settle");
        Sleep(2);
    }
    auto frame=viewportFrame(float(width)/height);
    scenario::draw();
    gpu->render(target.Get(),frame);
    saveReview(target,width,height,filesystem::path(folder)/(string(name)+".rgba"));
}
// Repeatable offscreen reproduction of the eastern Ovda editor view.
void surfaceReview(bool mercury,bool grid=false)
{
    go(placeIndex(grid?"caloris":mercury?"slc":"orbitvenus"));
    auto &camera=v.c;
    if(!mercury){
    camera.lat=-15.2059172397097;camera.lon=102.799396084772;
    camera.yaw=94.4359900827126*rad;
    camera.pitch=-30.4123893063944*rad;
    camera.alt=21072.6770365811*.3048;
    previewFog=previewClouds=false;
    v.map=false;
    streamViewport(false);
    }
    constexpr UINT width=1280,height=768;
    auto target=gpu->make({D3D12_RESOURCE_DIMENSION_TEXTURE2D,0,width,height,1,1,gpu->format,{1,0},
        D3D12_TEXTURE_LAYOUT_UNKNOWN,D3D12_RESOURCE_FLAG_ALLOW_RENDER_TARGET},D3D12_RESOURCE_STATE_COMMON);
    string prefix=grid?"build/caloris-grid-":mercury?"build/mercury-review-":"build/venus-review-";
    ofstream timings(prefix+"gpu.csv");
    timings<<"view,frame,gpu_ms\n";
    auto capture=[&](const char* name){
        auto frame=viewportFrame(float(width)/height);
        bool benchmark=mercury || string_view(name).starts_with("polar-");
        for(int i=benchmark?-8:0;i<(benchmark?40:1);++i){
            gpu->beginObjects();
            double ms=gpu->render(target.Get(),frame);
            if(benchmark && i>=0)timings<<name<<','<<i<<','<<ms<<'\n';
        }
        saveReview(target,width,height,prefix+name+".rgba");
    };
    if(grid){
        camera.lat=32.6104001282876;camera.lon=162.619324542517;
        camera.alt=-1421.1024453019*.3048;
        camera.yaw=-154.86994234753*rad;camera.pitch=-34.6478897565412*rad;
        camera.hour=camera.startHour=7*24+12.6;
        world->native->seekDay=false;
        world->native->offsetDays=0;
        v.map=false;
        streamViewport(false);
        for(int layer:{0,1,3,4}){
            mercuryLayer=layer;
            capture(mercuryLayers[layer]);
        }
        mercuryLayer=0;
        camera.lat=31.0844978651808;camera.lon=163.293039184023;
        camera.alt=1238.94969007218*.3048;
        camera.yaw=-170.028219396989*rad;camera.pitch=-24.3346494441863*rad;
        streamViewport(false);
        capture("horizon");
        auto pivot=v.pick(*world,0,0);
        if(!pivot)throw runtime_error("Caloris orbit pivot unavailable");
        ofstream motion(prefix+"motion.csv");
        motion<<"frame,stream_ms,total_ms,gpu_ms,page_change,lon,lat\n";
        using Clock=chrono::steady_clock;
        auto ms=[](auto start){return chrono::duration<double,milli>(Clock::now()-start).count();};
        for(int j=0;j<240;++j){
            auto start=Clock::now();
            if(j<160)v.orbitDrag(*world,*pivot,.007,0.);
            else camera.lat-=.00055;
            auto prior=world->native->page.get();
            auto streamStart=Clock::now();
            streamViewport();
            double streaming=ms(streamStart);
            gpu->beginObjects();
            double cost=gpu->render(target.Get(),viewportFrame(float(width)/height));
            motion<<j<<','<<streaming<<','<<ms(start)<<','<<cost<<','
                  <<(prior!=world->native->page.get())<<','<<setprecision(12)<<camera.lon<<','<<camera.lat<<'\n';
        }
        return;
    }
    if(mercury){
        ComPtr<IDXGIAdapter3> adapter;
        DX(gpu->factory->EnumAdapterByLuid(gpu->dev->GetAdapterLuid(),IID_PPV_ARGS(&adapter)));
        ofstream memory(prefix+"memory.csv");
        memory<<"entry,local_bytes,atlas_bytes\n";
        auto measure=[&](const char* id){
            DXGI_QUERY_VIDEO_MEMORY_INFO info{};
            DX(adapter->QueryVideoMemoryInfo(0,DXGI_MEMORY_SEGMENT_GROUP_LOCAL,&info));
            UINT64 bytes=0;
            for(int i=23;i<=27;i++)if(gpu->textures[i]){
                auto desc=gpu->textures[i]->GetDesc();
                bytes+=gpu->dev->GetResourceAllocationInfo(0,1,&desc).SizeInBytes;
            }
            memory<<id<<','<<info.CurrentUsage<<','<<bytes<<endl;
        };
        measure("slc");
        for(auto id:{"caloris","huygens","caloris","prokofiev","discoveryrupes","slc","caloris"}){
            go(placeIndex(id));
            streamViewport(false);
            measure(id);
            if(camera.planet!=Body::Mercury)continue;
            world->native->seekDay=true;
            double ground=world->ground(camera.lon,camera.lat);
            for(int height:{2,185,3800,48000}){
                camera.alt=ground+(height==2?2.1:height);
                camera.pitch=(height==2?-6:height==185?-18:height==3800?-24:-61)*rad;
                streamViewport();
                capture((string(id)+"-"+to_string(height)).c_str());
                if(height==3800 && world->native->mercurySurvey){
                    for(int layer=1;layer<int(size(mercuryLayers));++layer){
                        mercuryLayer=layer;
                        capture((string(id)+"-layer"+to_string(layer)).c_str());
                    }
                    mercuryLayer=0;
                }
            }
        }
        return;
    }
    capture("reported");
    venusLayer=3;capture("normals");
    venusLayer=8;capture("radar");
    venusLayer=10;capture("support");
    venusLayer=0;camera.pitch=-75*rad;capture("down");
    camera.alt=44000;capture("high");
    for(auto id:{"maxwellridge","cleopatra","mead","maat","ovda","artemischasma","alpharegio","venera13"}){
        go(placeIndex(id));
        v.map=false;
        camera.pitch=-29*rad;
        camera.alt=world->ground(camera.lon,camera.lat)+12000;
        streamViewport(false);
        venusLayer=0;capture(id);
        venusLayer=11;capture((string(id)+"-coverage").c_str());
        if(string_view(id)=="maxwellridge" || string_view(id)=="cleopatra"){
            venusLayer=0;
            auto ground=world->ground(camera.lon,camera.lat);
            for(int metres:{12000,1800,120}){
                camera.alt=ground+metres;
                camera.pitch=(metres==12000?-29:metres==1800?-17:-12)*rad;
                streamViewport(false);
                capture(("polar-"+string(id)+"-"+to_string(metres)).c_str());
            }
        }
    }
    for(auto id:{"maxwelltrough","cleopatrawall","maxwellsummit","maxwellwest","maxwellnorth"}){
        go(placeIndex(id));
        v.map=false;
        venusLayer=0;
        streamViewport(false);
        capture(id);
        venusLayer=11;
        capture((string(id)+"-coverage").c_str());
        venusLayer=0;
    }
}
int run(HINSTANCE instance, bool test, bool check, bool profile, int review, bool recordingTest,filesystem::path take)
{
    if(!temperatureAtlas.load())cerr<<"Temperature atlas unavailable, using analytic seasonal fallback"<<endl;
    INITCOMMONCONTROLSEX controls{sizeof(controls),ICC_BAR_CLASSES};
    if(!InitCommonControlsEx(&controls))throw runtime_error("Cannot initialize dialog sliders");
    entries::installed=airfield::destinations(airfield::definitions());
    entries::publish(entries::readText());
    if (test)
    {
        auto text = entries::snapshot;
        entries::Record sample{"orbit_test_9701", "Orbit test", 1, 10, 20, 2, 0, -30, "UTC"};
        entries::publish(entries::encode({sample}));
        if (places.at(placeIndex(sample.id)).lat != 10)
            throw runtime_error("Entry round trip");
        auto groups=entriesByWorld();
        auto bar=menus();
        for(int id:{12,13,14,25,26,40,41,42,43,44,67,68,81,82})
            if(GetMenuState(bar,id,MF_BYCOMMAND)==UINT(-1))throw runtime_error("Missing editor command");
        Launch preview;
        preview.editor.active=true;
        auto args=editorLaunch::encode(preview,placeIndex(sample.id),-7.5,{});
        editorLaunch::decode(args,preview);
        if(preview.location!=placeIndex(sample.id) || abs(preview.epochHours()+7.5)>.00001)
            throw runtime_error("Custom entry launch handoff");
        int count=0;
        for(int body=0;body<worldCount;++body){
            if(groups[body].empty())throw runtime_error("Missing world entries");
            for(int index:groups[body]){
                if(int(places[index].body)!=body || entryLabel(index).empty() ||
                   GetMenuState(bar,100+index,MF_BYCOMMAND)!=UINT(-1))
                    throw runtime_error("Destinations belong in Explorer only");
                ++count;
            }
        }
        DestroyMenu(bar);
        if(count!=int(places.size()) || groups[sample.body].back()!=placeIndex(sample.id))
            throw runtime_error("Incomplete world entry catalogue");
        entries::publish(text);
    }
    WNDCLASS wc = {};
    wc.lpfnWndProc = events;
    wc.hInstance = instance;
    wc.lpszClassName = "Sim2027WorldEditor";
    wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
    RegisterClass(&wc);
    WNDCLASS frameClass = wc;
    frameClass.lpfnWndProc = ui::host;
    frameClass.lpszClassName = "Sim2027Workbench";
    RegisterClass(&frameClass);
    ui::frame = CreateWindow(frameClass.lpszClassName, "Sim2027 World Editor", WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN,
                             CW_USEDEFAULT, CW_USEDEFAULT, min(1520, GetSystemMetrics(SM_CXSCREEN)),
                             min(930, GetSystemMetrics(SM_CYSCREEN) - 50), nullptr, menus(), instance, nullptr);
    if (!ui::frame)
        throw runtime_error("Cannot create workbench");
    HWND h = CreateWindow(wc.lpszClassName, "World viewport", WS_CHILD | WS_VISIBLE | WS_CLIPSIBLINGS, 0, 0, 800, 500,
                          ui::frame, nullptr, instance, nullptr);
    if (!h)
        throw runtime_error("Cannot open editor");
    ui::init(instance, h);
    environment.loadDensity();
    environment.scenarioClouds();
    if (!test)
        live::channel.open(false);
    if (!test && !check)
    {
        int active = loadSession(ui::frame);
        if (active >= 0 && !history[active].id.empty())
            pending = active>=3?firstWorldEntry(active):placeIndex(active == 0 ? "slc" : active == 1 ? "tycho" : "olympus");
        ShowWindow(ui::frame, SW_SHOW);
        SetFocus(h);
    }
    gpu = make_unique<GPU>();
    gpu->init();
    gpu->freezeWaves=true;
    updateEnvironment(environment);
    readSimulatorDensity();
    gpu->density = {1, simulatorDensity, 1};
    gpu->surfaceDetail=environment.surfaceDetail;
    applyBuildingPreview();
    gpu->pipeline();
    if(review){surfaceReview(review>=2,review==3);return 0;}
    if(!take.empty()){
        auto &t=live::tape;
        t.open(take.c_str());
        if(t.frame.units.empty())throw runtime_error("Empty recording");
        live::playback=t.frame.display();
        live::lastSample=0;
        t.create(ui::frame,false,false);
        live::lastTick=Clock::now();
        live::update();
        ui::browseRecording();
        v.map=false;
        live::select(0);
        if(recordingTest){
            auto target=gpu->make({D3D12_RESOURCE_DIMENSION_TEXTURE2D,0,960,540,1,1,gpu->format,{1,0},
                D3D12_TEXTURE_LAYOUT_UNKNOWN,D3D12_RESOURCE_FLAG_ALLOW_RENDER_TARGET},D3D12_RESOURCE_STATE_COMMON);
            for(double at:{t.index.back().time,t.index.back().time*.5,0.}){
                t.seek(at);
                live::update();
                streamViewport();
                gpu->waterTime=t.frame.water;
                live::drawPlayback();
                if(!live::playback || live::frame.count!=t.frame.units.size() || live::lastSample!=t.current)
                    throw runtime_error("Recorded viewport failed to seek");
                gpu->render(target.Get(),viewportFrame(16.f/9));
            }
            t.finish();
            return 0;
        }
        ShowWindow(t.window,SW_SHOWNOACTIVATE);
    }
    if(recordingTest){
        auto path=filesystem::temp_directory_path()/("SimEditor-"+to_string(GetCurrentProcessId())+".simrec");
        struct Cleanup {
            filesystem::path path;
            ~Cleanup(){live::tape.finish();live::playback.reset();error_code ec;filesystem::remove(path,ec);}
        } cleanup{path};
        go(placeIndex("oahu"));
        pilot::Actor actor;actor.load("actors/Actor1.XML");
        Launch cfg;cfg.selectScenario("TrumanRecovery.xml");
        pilot::Scene source;source.init(cfg,*world,actor);
        Camera eye=source.driver()->origin;
        auto &t=live::tape;
        t.start(path.c_str());
        for(int i=0;i<=10;i++){
            if(i){world->waterTime+=.02;source.update({},.02,*world,eye,false,0,0);}
            t.frame.capture(source,i*.02,source.hours,world->waterTime);t.append();
        }
        t.open(path.c_str());t.create(ui::frame,false,false);
        live::playback=t.frame.display();live::lastTick=Clock::now();
        live::update();
        ui::browseRecording();
        SendMessage(ui::frame,WM_PAINT,0,0);
        if(!ui::expanded[ui::LiveVehicles] || ui::scroll[0]!=0)
            throw runtime_error("Recorded vehicles hidden in Explorer");
        v.map=false;
        int row=0;
        for(auto &hit:ui::hits)if(hit.r.left==13 && hit.r.bottom-hit.r.top==26 && hit.r.right-hit.r.left>80){
            if(++row==3){
                auto click=hit.fn;
                click();
                break;
            }
        }
        SendMessage(ui::frame,WM_PAINT,0,0);
        if(v.map || !live::inspecting() || t.first!=1 || ui::inspectorPage!=0)
            throw runtime_error("Recording selection did not open Inspector");
        live::clearInspection();
        RECT bounds;
        GetClientRect(h,&bounds);
        POINT p;
        if(!live::project(live::frame.vehicles[1],bounds.right,bounds.bottom,p))
            throw runtime_error("Recorded vehicle outside viewport");
        SendMessage(h,WM_LBUTTONDOWN,0,MAKELPARAM(p.x,p.y));
        t.seek(.2);live::update();
        SendMessage(h,WM_LBUTTONUP,0,MAKELPARAM(p.x,p.y));
        t.seek(0);live::update();
        if(live::inspected!=1 || live::follow!=-1)throw runtime_error("Recorded viewport selection");
        live::markers=false;
        bool meshHit=false;
        for(int dy=-12;dy<=12 && !meshHit;dy+=3)
            meshHit=live::recordedHit({p.x,p.y+dy},bounds.right,bounds.bottom,true)==1;
        live::markers=true;
        if(!meshHit)throw runtime_error("Recorded mesh selection without markers");
        live::toggleTracking();
        action(h,1);
        if(!v.map || live::follow!=1)throw runtime_error("Lost recording follow on satellite switch");
        action(h,1);
        if(v.map || live::follow!=1)throw runtime_error("Lost recording follow on perspective switch");
        auto offset=v.eye()-live::positionOf(live::frame.vehicles[1]);
        auto target=gpu->make({D3D12_RESOURCE_DIMENSION_TEXTURE2D,0,960,540,1,1,gpu->format,{1,0},
            D3D12_TEXTURE_LAYOUT_UNKNOWN,D3D12_RESOURCE_FLAG_ALLOW_RENDER_TARGET},D3D12_RESOURCE_STATE_COMMON);
        for(double time:{.2,.1,0.}){
            t.seek(time);live::update();streamViewport();
            if((v.eye()-live::positionOf(live::frame.vehicles[1])-offset).length()>.001)
                throw runtime_error("3D recording follow drift");
            gpu->freezeWaves=false;gpu->waterTime=t.frame.water;
            live::drawPlayback();
            if(!live::playback || live::frame.count!=2 || live::follow!=1 || gpu->meshCache.size()<2 ||
               live::playback->units[1].sim->origin.lon!=live::frame.vehicles[1].lon ||
               gpu->waveTime()!=t.frame.water)throw runtime_error("Offline recording viewport mismatch");
            gpu->render(target.Get(),viewportFrame(16.f/9));
        }
        return 0;
    }
    if(profile){
        ofstream log("build/truman-editor-timing.txt");
        scenario::open("scenarios/TrumanLaunch.xml");
        auto target=gpu->make({D3D12_RESOURCE_DIMENSION_TEXTURE2D,0,1920,1080,1,1,gpu->format,{1,0},
            D3D12_TEXTURE_LAYOUT_UNKNOWN,D3D12_RESOURCE_FLAG_ALLOW_RENDER_TARGET},D3D12_RESOURCE_STATE_COMMON);
        log<<"frame stream_ms scene_ms render_ms generation cache"<<endl;
        for(int i=0;i<25;++i){
            v.c.yaw+=.001;
            auto start=Clock::now();
            streamViewport();
            auto a=Clock::now();
            gpu->waterTime+=1./60;
            auto generation=gpu->generation;
            scenario::draw();
            auto b=Clock::now();
            if(gpu->generation!=generation+1 || gpu->meshCache.size()<2 || gpu->waveTime()!=0)
                throw runtime_error("Truman preview mesh cache or wave clock regression");
            gpu->render(target.Get(),viewportFrame(16.f/9));
            auto end=Clock::now();
            auto ms=[](auto d){return chrono::duration<double,milli>(d).count();};
            log<<i<<" "<<ms(a-start)<<" "<<ms(b-a)<<" "<<ms(end-b)<<" "<<gpu->generation<<" "<<gpu->meshCache.size()<<endl;
        }
        DestroyWindow(ui::frame);
        return 0;
    }
    ComPtr<IDXGISwapChain3> swap;
    UINT width = 0, height = 0;
    auto last = Clock::now();
    int count = 0;
    auto started = Clock::now();
    ULONGLONG first = 0;
    while (running)
    {
        MSG msg;
        while (PeekMessage(&msg, nullptr, 0, 0, PM_REMOVE))
        {
            TranslateMessage(&msg);
            DispatchMessage(&msg);
        }
        if (!running)
            break;
        if (test)
        {
            if (count == 9)
            {
                if (live::draft.size() != 4 || live::draftHit({LONG(width / 2), LONG(height / 2)}, width, height) < 0)
                    throw runtime_error("Draft vehicle marker selection failed");
                ui::checkUI();
                scenario::clear();
                ofstream results("build/editor-scenarios.log");
                for(auto name:{"MauiAirWing","Apron","CloudFlight","Copernicus","DeerCreek","Effects","ExpertPilot","F16Range","Jezero","LunarOrbit",
                               "SaltLake","Truman","TrumanElevator","TrumanLaunch","ValleyLights","Walk","Water"}){
                    auto path=filesystem::path("scenarios")/(string(name)+".xml");
                    if(!filesystem::exists(path))continue;
                    results<<name<<endl;
                    scenario::open(path);
                    auto generation=gpu->generation;
                    scenario::draw();
                    if(gpu->generation!=generation+1)
                        throw runtime_error("Expected one object pass per scenario frame");
                    auto target=gpu->make({D3D12_RESOURCE_DIMENSION_TEXTURE2D,0,640,400,1,1,gpu->format,{1,0},
                        D3D12_TEXTURE_LAYOUT_UNKNOWN,D3D12_RESOURCE_FLAG_ALLOW_RENDER_TARGET},D3D12_RESOURCE_STATE_COMMON);
                    gpu->render(target.Get(),viewportFrame(1.6f));
                    if(string_view(name)=="F16Range"){
                        auto saved=v;
                        for(bool mapMode:{true,false}){
                            scenario::focus();
                            v.map=mapMode;
                            v.c.translate(4,2);
                            auto target=vehiclePivot();
                            if(!target)throw runtime_error("Missing aircraft pivot");
                            auto mouse=[&](UINT msg,int x,int y){SendMessage(h,msg,0,MAKELPARAM(x,y));};
                            mouse(WM_MBUTTONDOWN,35,45);
                            if(!v.anchor || (*v.anchor-*target).length()>.001)
                                throw runtime_error("Selected aircraft ignored by middle drag");
                            auto delta=*target-v.eye();
                            Chart chart(v.c.lon,v.c.lat);
                            double scale=v.map?v.span:delta.dot(v.ray(0,0).dir)*.62;
                            double x=delta.dot(chart.east)/scale, y=delta.dot(chart.north)/scale;
                            double distance=v.map?v.span:delta.length();
                            mouse(WM_MOUSEMOVE,95,10);
                            mouse(WM_MBUTTONUP,95,10);
                            v.wheel(*world,-.6,.5,.7,vehiclePivot());
                            auto r=v.ray(x,y);
                            if((*target-r.origin).cross(r.dir).length()>.001 ||
                               abs((v.map?v.span:(*target-v.eye()).length())-.7*distance)>.001)
                                throw runtime_error("Aircraft orbit or zoom drifted");
                            int selected=scenario::doc.selected;
                            mouse(WM_LBUTTONDOWN,35,45);
                            mouse(WM_MOUSEMOVE,55,45);
                            mouse(WM_LBUTTONUP,55,45);
                            if(!vehiclePivot())throw runtime_error("Pan cleared aircraft selection");
                            mouse(WM_LBUTTONDOWN,35,45);
                            mouse(WM_LBUTTONUP,35,45);
                            if(vehiclePivot() || scenario::doc.selected!=-1)
                                throw runtime_error("Empty click did not release aircraft pivot");
                            mouse(WM_MBUTTONDOWN,35,45);
                            if(v.orbitVehicle)throw runtime_error("Terrain orbit not restored");
                            mouse(WM_MBUTTONUP,35,45);
                            scenario::doc.selected=selected;
                        }
                        v=saved;
                    }
                    scenario::testStartControls(h,name);
                    scenario::clear();
                }
                results<<"complete"<<endl;
                for(auto id:{"slc","jezero","huygens","orbittitan"}){
                    go(placeIndex(id));
                    gpu->beginObjects();
                    auto target=gpu->make({D3D12_RESOURCE_DIMENSION_TEXTURE2D,0,640,400,1,1,gpu->format,{1,0},
                        D3D12_TEXTURE_LAYOUT_UNKNOWN,D3D12_RESOURCE_FLAG_ALLOW_RENDER_TARGET},D3D12_RESOURCE_STATE_COMMON);
                    if(v.c.planet==Body::Earth){
                        auto saved=v;
                        v.map=false;
                        // Hawaii at dawn, with the solar disc and twilight limb in frame.
                        v.c.lat=20.58949;
                        v.c.lon=-163.71350;
                        v.c.alt=623237.36;
                        v.c.yaw=103.62488*rad;
                        v.c.pitch=-31.74061*rad;
                        v.c.hour=15.648989;
                        previewFog=previewClouds=true;
                        for(int tone:{Automatic,Locked,Manual,DemoTone,Unmapped}){
                            ui::run(90+tone);
                            for(int mode:{0,2,1}){
                                ui::run(85+mode);
                                auto f=viewportFrame(1.6f);
                                if(gpu->orbitalAirMode!=mode || gpu->editorClearAir ||
                                   gpu->autoExposure!=(tone==Automatic || tone==Locked) ||
                                   gpu->exposureLock!=(tone==Locked) ||
                                   (gpu->fixedTone==GPU::FixedTone::GlobeDemo)!=(tone==DemoTone) ||
                                   (gpu->fixedTone==GPU::FixedTone::Simulator)!=(tone==Manual))
                                    throw runtime_error("Orbital atmosphere preview state");
                                gpu->render(target.Get(),f);
                            }
                        }
                        // Check clear-weather Earth with the same meter, clouds and camera.
                        ui::run(90+Locked);
                        ui::run(81);
                        for(bool enabled:{false,true}){
                            ui::run(88);
                            auto f=viewportFrame(1.6f);
                            if(gpu->orbitalOzone!=enabled || !gpu->editorClearAir || gpu->orbitalAirMode!=1)
                                throw runtime_error("Clear-air Earth ozone preview");
                            gpu->render(target.Get(),f);
                        }
                        ui::run(90+Automatic);
                        v=saved;
                    }
                    for(int command:{83,81,82,81,83}){
                        ui::run(command);
                        auto f=viewportFrame(1.6f);
                        if(gpu->editorClearAir==previewFog||bool(gpu->clouds||gpu->editorCloudLayer)!=previewClouds)
                            throw runtime_error("Atmosphere preview state");
                        gpu->render(target.Get(),f);
                    }
                }
                // Compare synchronous and overview streaming across the same
                // Titan perspective pan, excluding the initial teleport.
                ofstream timing("build/titan-stream.log");
                for(bool overview:{false,true}){
                    go(placeIndex("huygens"));
                    v.map=false;
                    auto &cam=v.c;
                    cam.lat=-13.8215680367295;cam.lon=164.158191238734;
                    cam.alt=17394.6026265175*.3048;
                    cam.yaw=-139.618826085043*rad;cam.pitch=-32.3724534719447*rad;
                    streamViewport();
                    auto image=gpu->make({D3D12_RESOURCE_DIMENSION_TEXTURE2D,0,1440,900,1,1,gpu->format,{1,0},
                        D3D12_TEXTURE_LAYOUT_UNKNOWN,D3D12_RESOURCE_FLAG_ALLOW_RENDER_TARGET},D3D12_RESOURCE_STATE_COMMON);
                    gpu->beginObjects();
                    gpu->render(image.Get(),viewportFrame(1.6f));
                    double worst=0,total=0;
                    for(int j=0;j<32;++j){
                        cam.lon+=.006;cam.yaw+=.012;
                        auto start=Clock::now();
                        streamViewport(overview);
                        auto elapsed=chrono::duration<double,milli>(Clock::now()-start).count();
                        worst=max(worst,elapsed);
                        auto frame=viewportFrame(1.6f);
                        gpu->render(image.Get(),frame);
                        total+=chrono::duration<double,milli>(Clock::now()-start).count();
                    }
                    timing<<overview<<" max stream ms "<<worst<<" mean frame ms "<<total/32<<endl;
                    streamViewport(false);
                    auto [x,z]=world->siteXY(cam.lon,cam.lat);
                    if(max(abs(x),abs(z))>850)throw runtime_error("Titan fine terrain failed to catch up");
                }
                {
                    auto &cam=v.c;
                    cam.lat=-14.689926602012;cam.lon=172.226929047414;
                    cam.alt=1995213.99797849*.3048;
                    cam.yaw=-81.0703853237594*rad;cam.pitch=-55.2907652771776*rad;
                    auto image=gpu->make({D3D12_RESOURCE_DIMENSION_TEXTURE2D,0,1440,900,1,1,gpu->format,{1,0},
                        D3D12_TEXTURE_LAYOUT_UNKNOWN,D3D12_RESOURCE_FLAG_ALLOW_RENDER_TARGET},D3D12_RESOURCE_STATE_COMMON);
                    auto resident=world->native->page.get();
                    double worst=0,total=0;
                    for(int j=0;j<64;++j){
                        auto start=Clock::now();
                        streamViewport();
                        auto frame=viewportFrame(1.6f);
                        if(!frame.backdropOnly || resident!=world->native->page.get() ||
                           abs(frame.siteSphere.z-cam.lon*rad)>1e-5 || abs(frame.siteSphere.y-cam.lat*rad)>1e-5)
                            throw runtime_error("Orbital Titan camera or streaming regression");
                        gpu->render(image.Get(),frame);
                        double ms=chrono::duration<double,milli>(Clock::now()-start).count();
                        worst=max(worst,ms);total+=ms;
                        cam.lon=wrap(cam.lon+.55);cam.yaw+=.012;
                    }
                    timing<<"orbital max frame ms "<<worst<<" mean frame ms "<<total/64<<endl;
                    cam.alt=5300;
                    streamViewport();
                    if(viewportFrame(1.6f).backdropOnly || world->native->page.get()==resident)
                        throw runtime_error("Missing Titan terrain after orbital descent");
                }
                bool savedEntries=showEntries;
                showEntries=true;
                auto checkPins=[&](int index){
                    HDC dc=CreateCompatibleDC(nullptr);
                    auto bitmap=CreateBitmap(800,480,1,1,nullptr);
                    auto old=SelectObject(dc,bitmap);
                    vector<RECT> used;
                    live::drawVenusEntries(dc,800,480,used);
                    SelectObject(dc,old);
                    DeleteObject(bitmap);
                    DeleteDC(dc);
                    for(auto id:maxwellPeakEntries){
                        int i=placeIndex(id);
                        if(index>=0 && i!=index)continue;
                        auto it=live::venusLabels.find(i);
                        if(it==live::venusLabels.end())throw runtime_error(string("Missing Venus label ")+id);
                        auto r=it->second;
                        if(live::venusHit({(r.left+r.right)/2,(r.top+r.bottom)/2})!=i)
                            throw runtime_error("Venus entry label hit test");
                    }
                };
                go(placeIndex("orbitvenus"));
                checkPins(-1);
                for(auto id:maxwellPeakEntries){
                    auto index=placeIndex(id);
                    ui::run(100+index);
                    if(pending!=index || !isMaxwellPeak(places[index]))
                        throw runtime_error("Maxwell entry shortcut");
                    go(pending);
                    checkPins(index);
                    if(v.c.homeIndex!=index || abs(v.c.alt-world->ground(v.c.lon,v.c.lat)-1200)>.1)
                        throw runtime_error("Maxwell entry camera");
                }
                showEntries=savedEntries;
                go(placeIndex("orbitvenus"));
                const bool savedClouds=previewClouds,savedFog=previewFog;
                previewFog=previewClouds=false;
                auto venusTarget=gpu->make({D3D12_RESOURCE_DIMENSION_TEXTURE2D,0,640,400,1,1,gpu->format,{1,0},
                    D3D12_TEXTURE_LAYOUT_UNKNOWN,D3D12_RESOURCE_FLAG_ALLOW_RENDER_TARGET},D3D12_RESOURCE_STATE_COMMON);
                for(int pass=0;pass<2;++pass){
                    if(pass)home();
                    auto orbit=viewportFrame(1.6f);
                    if(!orbit.backdropOnly || !v.pick(*world,0,0))
                        throw runtime_error("Venus orbital camera is not aimed at terrain");
                    gpu->beginObjects();
                    gpu->render(venusTarget.Get(),orbit);
                    ui::run(82);
                    auto cloudy=viewportFrame(1.6f);
                    if(orbit.solar[11].x!=6 || cloudy.solar[11].x!=0 || cloudy.solar[10].y!=1)
                        throw runtime_error("Venus cloud preview toggle failed");
                    gpu->render(venusTarget.Get(),cloudy);
                    ui::run(81);
                    auto both=viewportFrame(1.6f);
                    if(both.solar[10].x!=0 || both.solar[10].y!=0)throw runtime_error("Venus combined preview");
                    gpu->render(venusTarget.Get(),both);
                    ui::run(82);
                    auto haze=viewportFrame(1.6f);
                    if(haze.solar[10].x!=1 || haze.solar[10].y!=0)throw runtime_error("Venus haze preview");
                    gpu->render(venusTarget.Get(),haze);
                    ui::run(81);
                    if(world->native->venusSurvey)for(int layer=1;layer<=int(size(venusLayers));++layer){
                        ui::run(98);
                        if(venusLayer!=layer%size(venusLayers))throw runtime_error("Venus diagnostics");
                        gpu->render(venusTarget.Get(),viewportFrame(1.6f));
                    }
                    for(int step=0;step<80;++step){
                        v.wheel(*world,pass ? .08 : 0,0,exp(-.24));
                        streamViewport();
                    }
                    double height=v.c.alt-world->ground(v.c.lon,v.c.lat);
                    auto frame=viewportFrame(1.6f);
                    if(!(height>0 && height<1) || frame.backdropOnly || frame.solar[17].w!=44)
                        throw runtime_error("Venus orbit-to-ground zoom failed");
                    gpu->render(venusTarget.Get(),frame);
                }
                previewClouds=savedClouds;
                previewFog=savedFog;
                for(auto id:{"caloris","prokofiev","discoveryrupes","huygens","titandunes","titanshore","vidflumina","ligeia","vidfork","vidmouth","ligeiacape","europaice","enceladusjets","orbitjupiter","tycho"}){
                    int index=placeIndex(id);
                    ui::run(100+index);
                    if(pending!=index)throw runtime_error("World entry command");
                    go(pending);
                    if(v.c.homeIndex!=index)throw runtime_error("World entry camera");
                    auto f=viewportFrame(1.6f);
                    gpu->beginObjects();
                    auto image=gpu->make({D3D12_RESOURCE_DIMENSION_TEXTURE2D,0,640,400,1,1,gpu->format,{1,0},
                        D3D12_TEXTURE_LAYOUT_UNKNOWN,D3D12_RESOURCE_FLAG_ALLOW_RENDER_TARGET},D3D12_RESOURCE_STATE_COMMON);
                    gpu->render(image.Get(),f);
                    if(outerWorld(v.c.planet)&&((f.solar[17].w==44)==orbitEntry(places[v.c.homeIndex])))
                        throw runtime_error("Outer world editor preview");
                }
                break;
            }
            if (count == 8)
                scenario::test(h);
            else if (count % 2 == 0)
            {
                go(placeIndex(count == 0 ? "slc" : count == 2 ? "tycho" : count == 4 ? "olympus" : "slc"));
                if (count == 0){
                    if(!gpu->textures[31] || !gpu->textures[54] || gpu->density[1]!=simulatorDensity)
                        throw runtime_error("Editor city resources or simulator default unavailable");
                    ui::run(75);ui::run(80);
                    if(gpu->density[1]!=1 || !gpu->showBuildingDetails())throw runtime_error("Light detail override");
                    ui::run(74);
                    if(gpu->showBuildingDetails())throw runtime_error("Details without buildings");
                    ui::run(77);ui::run(79);
                    if(gpu->density[1]!=3 || gpu->showBuildingDetails())throw runtime_error("Basic detail override");
                    ui::run(78);ui::run(73);
                    if(gpu->density[1]!=simulatorDensity || gpu->showBuildingDetails()!=(simulatorDensity>=2))
                        throw runtime_error("Simulator preview restore");
                    verifyTravelOrbit(h);
                }
                if (count == 2) verifyCopernicusFlight();
                if (count == 6)
                {
                    auto original = v;
                    auto normalPath = prefs;
                    prefs = "build/world-editor-smoke-session.txt";
                    v.c.alt = -3512.75;
                    v.c.hour = -235.25;
                    v.fly = true;
                    ui::run(77);ui::run(80);
                    ostringstream expectedWeather;
                    expectedWeather.precision(17);
                    saveWeather(expectedWeather);
                    saveSession(ui::frame);
                    previewFog=!previewFog;
                    previewClouds=!previewClouds;
                    previewOzone=!previewOzone;
                    environment.weather.ground.wet=1-environment.weather.ground.wet;
                    environment.weather.regions[3].valleys=!environment.weather.regions[3].valleys;
                    ui::run(73);ui::run(78);
                    for (auto &slot : history) slot = {};
                    int active = loadSession(nullptr);
                    ostringstream restoredWeather;
                    restoredWeather.precision(17);
                    saveWeather(restoredWeather);
                    if(restoredWeather.str()!=expectedWeather.str())throw runtime_error("Weather session round trip");
                    applyBuildingPreview();
                    if(gpu->density[1]!=3 || gpu->buildingDetail!=GPU::BuildingDetail::Full)
                        throw runtime_error("Building preview session round trip");
                    ui::run(73);ui::run(78);
                    DeleteFileA(prefs);
                    prefs = normalPath;
                    go(placeIndex("slc"), true);
                    if (active != 0 || !v.fly || v.c.alt != -3512.75 || v.c.hour != -235.25 ||
                        history[1].id != "tycho" || history[2].id != "olympus")
                        throw runtime_error("Per-world session round trip");
                    v = original;
                }
                verify();
                if (count == 6)
                    home();
            }
            else
                v.toggle(*world);
        }
        if (pending >= 0)
            go(pending, !world && !test && !check);
        RECT rc;
        GetClientRect(h, &rc);
        if (!rc.right || !rc.bottom || IsIconic(ui::frame))
        {
            Sleep(50);
            continue;
        }
        if (width != rc.right || height != rc.bottom)
        {
            width = rc.right;
            height = rc.bottom;
            if (swap)
                DX(swap->ResizeBuffers(2, width, height, gpu->format, 0));
            else
            {
                DXGI_SWAP_CHAIN_DESC1 desc = {width,
                                              height,
                                              gpu->format,
                                              FALSE,
                                              {1, 0},
                                              DXGI_USAGE_RENDER_TARGET_OUTPUT,
                                              2,
                                              DXGI_SCALING_STRETCH,
                                              DXGI_SWAP_EFFECT_FLIP_DISCARD};
                ComPtr<IDXGISwapChain1> s;
                DX(gpu->factory->CreateSwapChainForHwnd(gpu->queue.Get(), h, &desc, nullptr, nullptr, &s));
                DX(s.As(&swap));
            }
        }
        auto now = Clock::now();
        double dt = min(.1, chrono::duration<double>(now - last).count());
        last = now;
        ui::tick(dt);
        if (!test && !check && !scenario::gesture.mode) flyStep(h, dt);
        if (abs(v.zoom) > .0001)
        {
            double step = v.zoom * (1 - exp(-18 * dt));
            v.zoom -= step;
            v.wheel(*world, (2. * v.cursor.x - width) / height, 1. - 2. * v.cursor.y / height, exp(step), vehiclePivot());
        }
        auto &c = v.c;
        if (!test)
            live::update();
        if (check)
        {
            if (Clock::now() - started > chrono::seconds(45))
                throw runtime_error("Timed out waiting for LunarOrbit");
            if (live::connected() && live::frame.count == 2)
            {
                if (!first)
                {
                    first = live::frame.sequence;
                    live::select(0);
                    live::update();
                }
                else if (live::frame.sequence > first + 3)
                {
                    POINT p;
                    if (live::follow != 0 || c.planet != Body::Moon ||
                        string(live::frame.vehicles[1].id) != "Companion" ||
                        !live::project(live::frame.vehicles[0], width, height, p) || abs(p.x - int(width / 2)) > 1 ||
                        abs(p.y - int(height / 2)) > 1)
                        throw runtime_error("Live tracking projection failed");
                    live::populate();
                    live::draw(h);
                    if (!live::overlay || GetMenuItemCount(live::menu) != 7)
                        throw runtime_error("Vehicle overlay or menu unavailable");
                    live::frame.timestamp = GetTickCount64() - 3000;
                    live::draw(h);
                    if (live::connected() || IsWindowVisible(live::overlay))
                        throw runtime_error("Stale connection not cleared");
                    break;
                }
            }
        }
        if (v.map && live::follow < 0)
            c.alt = (scenario::activeLevel()?scenario::unitById(scenario::layoutHost)->origin.alt+35:world->ground(c.lon, c.lat)) + v.span / .62;
        streamViewport();
        gpu->freezeWaves=!live::tape.active();
        if(live::tape.active())gpu->waterTime=live::tape.frame.water;
        else gpu->waterTime+=dt;
        gpu->eyeSeconds=float(dt);
        // Resolve camera clearance before generating camera-relative meshes.
        float aspect = float(width) / height;
        Frame f = viewportFrame(aspect);
        if(live::tape.active()){
            live::draft.clear();
            live::drawPlayback();
        }else scenario::draw();
        if (c.planet != Body::Earth&&!outerWorld(c.planet))
            site->draw(*gpu, *world, c);
        gpu->ao = v.map ? 0 : 1;
        if (v.map)
        {
            float half = float(v.span);
            f.frustum = {2 * half * aspect, half * aspect, -half, half};
        }
        Resource back;
        DX(swap->GetBuffer(swap->GetCurrentBackBufferIndex(), IID_PPV_ARGS(&back)));
        gpu->render(back.Get(), f);
        DX(swap->Present(1, 0));
        if (!test && !check)
            live::draw(h);
        if (count++ % 8 == 0)
        {
            auto name = string(v.fly ? "[FLY]  " : "") + scenario::title() + places[c.homeIndex].name + (planet::earth::shared?"   |   Sim2027 World Editor [Shared Earth]":"   |   Sim2027 World Editor [Classic Earth]");
            static string lastTitle;
            if (lastTitle != name)
            {
                SetWindowText(ui::frame, name.c_str());
                lastTitle = name;
            }
        }
    }
    if (!test && !check && world) saveSession(ui::frame);
    DestroyWindow(ui::frame);
    return 0;
}
} // namespace editor
int WINAPI WinMain(HINSTANCE instance, HINSTANCE, LPSTR args, int)
try
{
    // The shared renderer opens build/ and data/ relative to the Sim2027 root.
    wchar_t exe[32768];
    DWORD length = GetModuleFileNameW(nullptr, exe, 32768);
    if (!length || length >= 32768)
        throw runtime_error("Cannot locate WorldEditor.exe");
    auto root = filesystem::path(exe).parent_path();
    for (int i = 0; i < 4; ++i, root = root.parent_path())
    {
        if (filesystem::is_directory(root / "data") && filesystem::is_directory(root / "build"))
        {
            filesystem::current_path(root);
            string options=args;
            if(options.starts_with("--earth-renderer ")){
                auto end=options.find(' ',17);
                planet::earth::select(options.substr(17,end-17));
                args+=end==string::npos?options.size():end+1;
            }
            int review=string(args)=="--caloris-grid"?3:string(args)=="--mercury-review"?2:string(args)=="--venus-review";
            string request=args;
            bool recordingTest=request=="--recording-test" || request.starts_with("--recording-test ");
            string take;
            if(request.starts_with("--playback ") || request.starts_with("--recording-test ")){
                take=request.substr(request.find(' ')+1);
                if(take.size()>=2 && take.front()=='"' && take.back()=='"')take=take.substr(1,take.size()-2);
                if(take.empty())throw runtime_error("Expected a recording path");
            }
            return editor::run(instance, recordingTest || review || string(args) == "--smoke" || string(args) == "--truman-profile", string(args) == "--live-check", string(args) == "--truman-profile", review, recordingTest,take);
        }
    }
    throw runtime_error("Cannot locate Sim2027 data and build folders beside or above WorldEditor.exe");
}
catch (const exception &e)
{
    if (string(args).starts_with("--recording-test") || string(args) == "--truman-profile" || string(args) == "--smoke" || string(args) == "--live-check" || string(args)=="--venus-review" || string(args)=="--mercury-review" || string(args)=="--caloris-grid")
        ofstream("build/world-editor-error.txt") << e.what();
    else
        MessageBox(nullptr, e.what(), "World Editor", MB_ICONERROR);
    return 1;
}
