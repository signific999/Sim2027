namespace live
{
telemetry::Channel channel;
int follow = -1;
recording::Panel tape;
unique_ptr<pilot::Scene> playback;
size_t lastSample=0;
int inspected=-1;
map<int,RECT> recordedLabels;
bool inspecting(){
    return tape.active() && unsigned(inspected)<tape.frame.units.size();
}
void clearInspection(){
    inspected=follow=-1;
    recordedLabels.clear();
}
struct TrailPoint {double time,lon,lat,alt;};
vector<deque<TrailPoint>> trails;
double trailTime=-1;
void updateTrails(){
    auto &f=tape.frame;
    if(abs(f.time-trailTime)>1 || trails.size()!=f.units.size()){
        trails.clear();trails.resize(f.units.size());
    }
    if(abs(f.time-trailTime)<.1)return;
    trailTime=f.time;
    // Cap both the total point count and the history per participant.
    size_t cap=min<size_t>(300,60000/max<size_t>(1,f.units.size()));
    for(size_t i=0;i<f.units.size();i++){
        auto &q=trails[i];auto &x=f.units[i];
        while(!q.empty() && q.back().time>=f.time)q.pop_back();
        q.push_back({f.time,x.lon,x.lat,x.alt});
        while(q.size()>cap || (!q.empty() && f.time-q.front().time>30))q.pop_front();
    }
}
void drawPlayback(){
    if(!playback || !tape.active() || playback->units.empty() || playback->units.front().sim->origin.planet!=v.c.planet){
        gpu->beginObjects();gpu->lights.clear();return;
    }
    try{
        if(lastSample!=tape.current){tape.frame.apply(*playback);lastSample=tape.current;}
        auto c=v.c;
        playback->walker=c;playback->hours=c.hour;
        playback->draw(c,*gpu,*world,false);
    }catch(const exception &e){
        playback.reset();MessageBoxA(nullptr,e.what(),"Recording - markers only",MB_ICONWARNING);
    }
}
struct MarkerFrame {
    DWORD pid=0;
    ULONGLONG timestamp=0,sequence=0;
    unsigned count=0,total=0;
    int player=-1;
    double hour=0;
    vector<telemetry::Vehicle> vehicles;
} frame;
Clock::time_point lastTick;
void toggleTape(HWND h){
    frame={};playback.reset();clearInspection();trails.clear();trailTime=-1;
    if(tape.window){tape.finish();return;}
    try{
        if(!tape.choose(h,false))return;
        try{playback=tape.frame.display();lastSample=0;}
        catch(const exception &e){MessageBoxA(h,e.what(),"Recording - markers only",MB_ICONWARNING);}
        lastTick=Clock::now();
    }
    catch(const exception &e){tape.finish();MessageBoxA(h,e.what(),"Recording",MB_ICONWARNING);}
}
HMENU menu;
struct DraftMarker
{
    telemetry::Vehicle u;
    int index;
    bool selected;
    bool rotate = true;
    bool altitude=false, fixed=false;

};
vector<DraftMarker> draft;
void (*layoutOverlay)(HDC,int,int)=nullptr;
map<int,RECT> draftLabels;
int draftHit(POINT click, int width, int height);
HWND overlay;

bool labels = true;
bool markers = true, clockSync = false;
ULONGLONG paintTime = 0;
bool connected()
{
    return frame.timestamp && GetTickCount64() - frame.timestamp < 2500;
}
string status()
{
    if (!connected())
        return "Offline";
    string s = (tape.active()?"Playback  ":"Live  ") + to_string(frame.count);
    if (frame.total > frame.count)
        s += " of " + to_string(frame.total);
    s += " vehicles";
    if (follow >= 0 && unsigned(follow) < frame.count)
        s += "  /  " + string(frame.vehicles[follow].id);
    return s;
}
void populate()
{
    while (GetMenuItemCount(menu) > 0)
        DeleteMenu(menu, 0, MF_BYPOSITION);
    AppendMenu(menu, MF_GRAYED, 0, status().c_str());
    AppendMenu(menu, MF_STRING, 390, tape.active()?"Close recording":"Open recording...");
    AppendMenu(menu, MF_STRING | (markers ? MF_CHECKED : 0), 30, "Show markers");
    AppendMenu(menu, MF_STRING | (clockSync ? MF_CHECKED : 0), 31, "Use simulator UTC");
    AppendMenu(menu, follow < 0 ? MF_GRAYED : MF_STRING, 32, "Stop following");
    if (!connected())
        return;
    AppendMenu(menu, MF_SEPARATOR, 0, nullptr);
    for (unsigned i = 0; i < frame.count; i++)
    {
        auto &u = frame.vehicles[i];
        char name[512];
        sprintf_s(name, "Follow %s%s  /  %s  /  %s  /  %.5f, %.5f  /  %.0f %s  /  %.1f %s", u.id,
                  int(i) == frame.player ? " (pilot)" : "", u.type, bodyNames[u.body], u.lat, u.lon, u.alt * displayUnits::length(), displayUnits::unit(),
                  u.speed * displayUnits::speed(), displayUnits::speedUnit());
        AppendMenu(menu, MF_STRING | (follow == int(i) ? MF_CHECKED : 0), 40000 + i, name);
    }
}
V positionOf(const telemetry::Vehicle &u){
    return Chart(u.lon,u.lat).up*(v.radius()+u.alt);
}
void inspectRecording(int index){
    if(!tape.active() || unsigned(index)>=tape.frame.units.size())return;
    if(follow!=index)follow=-1;
    inspected=tape.first=index;
    if(tape.second==index)tape.second=(index+1)%int(tape.frame.units.size());
}
void select(int index)
{
    follow = -1;
    if (index < 0 || !connected() || unsigned(index) >= frame.count)
        return;
    auto &u = frame.vehicles[index];
    if(u.body>=3){
        int index=firstWorldEntry(u.body);
        if(Body(u.body)==Body::Mercury)
            index=placeIndex(u.lat>65?"prokofiev":u.lat<0?"discoveryrupes":"caloris");
        if(Body(u.body)==Body::Titan){
            constexpr const char* entries[]={"huygens","titandunes","titanshore","vidflumina","ligeia"};
            int slot=siteNumber(Body::Titan,u.lat);
            index=placeIndex(slot<5?entries[slot]:titanLookouts[slot-5].id);
        }
        if(!world||world->body!=Body(u.body)||!world->native||!world->native->surface||
           world->native->site!=siteNumber(Body(u.body),u.lat))go(index);
    }else if (int(v.c.planet) != u.body || !world)
        go(placeIndex(u.body == 0 ? "slc" : u.body == 1 ? "tycho" : "olympus"));
    if(tape.active()){
        inspectRecording(index);
        v.fly=false;
        v.focus.reset();
        v.zoom=0;
        double radius=playback?playback->units.at(index).sim->model.spec.bodyRadius:15.;
        v.span=clamp(radius*2.5,15.,1500.);
        if(v.map){
            v.c.lon=u.lon;v.c.lat=u.lat;
            v.c.alt=max(u.alt,world->ground(u.lon,u.lat))+v.span/.62;
        }else{
            v.c.yaw=u.heading+.45;
            v.c.pitch=-.32;
            v.orbit(positionOf(u),v.span/.62);
            v.c.alt=max(v.c.alt,world->surfaceAt(v.c.lon,v.c.lat,v.c.alt)+v.c.clearance);
        }
        follow=index;
        return;
    }
    v.oldPitch = -65 * rad;
    v.oldYaw = 0;
    v.map = true;
    v.span = 300;
    v.c.pitch = -90 * rad;
    v.c.yaw = 0;
    v.focus.reset();
    v.zoom = 0;
    follow = index;
}
void frameRecording(){
    if(!inspecting())return;
    bool tracking=follow==inspected;
    select(inspected);
    if(!tracking)follow=-1;
}
void toggleTracking(){
    if(!inspecting())return;
    if(follow==inspected)follow=-1;
    else select(inspected);
}
void update()
{
    DWORD prev = frame.pid;
    // Translate the eye by the sampled displacement, including reverse seeks.
    // This keeps a manually chosen orbit angle and range during playback.
    optional<V> before;
    if(tape.active() && unsigned(follow)<frame.count && frame.vehicles[follow].body==int(v.c.planet))
        before=positionOf(frame.vehicles[follow]);
    if(tape.stop){tape.finish();playback.reset();frame={};clearInspection();}
    if(tape.active())try{
        auto now=Clock::now();
        tape.update(chrono::duration<double>(now-lastTick).count());lastTick=now;
        updateTrails();
        auto &f=tape.frame;
        frame.timestamp=GetTickCount64();frame.pid=0;frame.hour=f.hour;frame.player=f.player;
        frame.count=frame.total=unsigned(f.units.size());frame.vehicles.resize(frame.count);
        for(unsigned i=0;i<frame.count;++i){
            auto &x=f.units[i];auto &u=frame.vehicles[i];
            strncpy_s(u.id,x.id.c_str(),_TRUNCATE);strncpy_s(u.type,x.type.c_str(),_TRUNCATE);
            u.body=x.body;u.lon=x.lon;u.lat=x.lat;u.alt=x.alt;u.heading=x.heading;u.speed=x.speed;
        }
    }catch(const exception &e){
        tape.finish();playback.reset();frame={};clearInspection();MessageBoxA(nullptr,e.what(),"Recording",MB_ICONWARNING);
    }else{
        telemetry::Snapshot snap{};
        if(channel.read(snap)){
            frame.pid=snap.pid;frame.timestamp=snap.timestamp;frame.sequence=snap.sequence;
            frame.hour=snap.hour;frame.player=snap.player;frame.count=snap.count;frame.total=snap.total;
            frame.vehicles.assign(snap.vehicles,snap.vehicles+snap.count);
        }
    }
    if (!connected() || frame.pid != prev || unsigned(follow) >= frame.count)
        follow = -1;
    if (clockSync && connected() && abs(frame.hour) < 1e8)
        v.c.hour = frame.hour;
    if (follow >= 0)
    {
        auto &u = frame.vehicles[follow];
        if(tape.active() && before && int(v.c.planet)==u.body){
            v.position(v.eye()+(positionOf(u)-*before));
            return;
        }
        if (!v.map || int(v.c.planet) != u.body)
        {
            follow = -1;
            return;
        }
        v.c.lon = u.lon;
        v.c.lat = u.lat;
        v.c.alt = max(u.alt, world->ground(u.lon, u.lat)) + v.span / .62;
    }
}
bool project(const telemetry::Vehicle &u, int w, int h, POINT &pt)
{
    if (u.body != int(v.c.planet))
        return false;
    Chart b(v.c.lon, v.c.lat);
    V right = b.east * cos(v.c.yaw) - b.north * sin(v.c.yaw);
    V ahead = b.east * sin(v.c.yaw) + b.north * cos(v.c.yaw);
    V up = v.map ? ahead : b.up * cos(v.c.pitch) - ahead * sin(v.c.pitch);
    V p = Chart(u.lon, u.lat).up * (v.radius() + u.alt);
    V delta = p - v.eye();
    double depth = delta.dot(v.ray(0, 0).dir);
    if (depth <= 0)
        return false;
    double scale = v.map ? v.span : depth * .62;
    double x = delta.dot(right) / scale, y = delta.dot(up) / scale;
    if (!(abs(x) <= double(w) / h && abs(y) <= 1))
        return false;
    // Hide markers beyond the planetary limb.
    V origin = v.map ? p + b.up * depth : v.eye();
    V line = p - origin;
    double t = clamp(-origin.dot(line) / max(1e-9, line.dot(line)), 0., 1.);
    if ((origin + line * t).length() < min({origin.length(), p.length(), v.radius()}) - 5)
        return false;
    pt = {LONG((w + h * x) * .5), LONG(h * (1 - y) * .5)};
    return true;
}
int recordedHit(POINT click,int width,int height,bool geometry=false){
    if(!tape.active() || height<=0 || !connected())return -1;
    if(markers){
        for(auto &[index,rect]:recordedLabels)
            if(unsigned(index)<frame.count && PtInRect(&rect,click))return index;
        double distance=15;
        int best=-1;
        for(unsigned i=0;i<frame.count;i++){
            POINT pt;
            if(!project(frame.vehicles[i],width,height,pt))continue;
            double d=hypot(click.x-pt.x,click.y-pt.y);
            if(d<distance){best=int(i);distance=d;}
        }
        if(best>=0)return best;
    }
    if(!geometry || !playback || lastSample!=tape.current)return -1;
    auto ray=v.ray((2.*click.x-width)/height,1.-2.*click.y/height);
    int best=-1;
    double nearest=8*v.radius();
    for(unsigned i=0;i<frame.count;i++){
        auto &u=frame.vehicles[i];
        auto &sim=*playback->units[i].sim;
        if(u.body!=int(v.c.planet) || !sim.rig)continue;
        V offset=ray.origin-positionOf(u);
        double extent=max(10.,double(sim.model.spec.bodyRadius)*2);
        if(offset.cross(ray.dir).length()>extent || offset.dot(ray.dir)>extent)continue;
        auto &mesh=sim.damage;
        mesh.bindExterior(*sim.rig);
        if(mesh.components.empty())continue;
        mesh.enableMesh(*sim.rig);
        mesh.animate(*sim.rig);
        Chart basis(u.lon,u.lat);
        auto local=[&](V d){
            return sim.vehicle.body.attitude.inverse().rotate({d.dot(basis.east),d.dot(basis.north),d.dot(basis.up)});
        };
        fleet::VehicleDamage::Mark mark{};
        double fraction=1;
        if(mesh.intersect(local(offset),local(ray.dir)*nearest,fraction,mark)){
            nearest*=fraction;
            best=int(i);
        }
    }
    return best;
}
int draftHit(POINT click, int width, int height)
{
    int best = -1;
    double dist = 15;
    for (auto &m : draft)
    {
        POINT p;
        if (!project(m.u, width, height, p))
            continue;
        if(draftLabels.contains(m.index) && PtInRect(&draftLabels.at(m.index),click))return m.index;
        double d = hypot(double(click.x - p.x), double(click.y - p.y));
        if (d < dist)
        {
            best = m.index;
            dist = d;
        }
    }
    return best;
}
// Selected draft controls use screen-space hit distances at every zoom.
constexpr int ring = 43;
int handleAt(POINT mouse, POINT centre, bool rotate)
{
    double d = hypot(mouse.x - centre.x, mouse.y - centre.y);
    return d <= 10 ? 1 : rotate && abs(d - ring) <= 6 ? 2 : 0;
}
void handles(HDC dc, POINT p, const DraftMarker &m)
{
    auto old = SelectObject(dc, GetStockObject(HOLLOW_BRUSH));
    auto pen = CreatePen(PS_SOLID, 2, RGB(39, 222, 213));
    auto prev = SelectObject(dc, pen);
    auto line = [&](int a, int b, int x, int y) {
        MoveToEx(dc, p.x + a, p.y + b, nullptr);
        LineTo(dc, p.x + x, p.y + y);
    };
    if(m.fixed){
        Rectangle(dc,p.x-8,p.y-8,p.x+9,p.y+9);
        line(-4,0,5,0);
    }else{
    Ellipse(dc, p.x - 10, p.y - 10, p.x + 11, p.y + 11);
    line(-8, 0, 9, 0);
    line(0, -8, 0, 9);
    if (m.rotate)
    {
        Ellipse(dc, p.x - ring, p.y - ring, p.x + ring + 1, p.y + ring + 1);
        double a = m.u.heading - v.c.yaw;
        int x = p.x + int(round(ring * sin(a))), y = p.y - int(round(ring * cos(a)));
        SelectObject(dc, GetStockObject(WHITE_BRUSH));
        Ellipse(dc, x - 5, y - 5, x + 6, y + 6);
    }
    if(m.altitude){
        line(65,-25,65,26);
        for(int d:{-1,1}){
            line(65,d*25,59,d*18);
            line(65,d*25,71,d*18);
        }
        Rectangle(dc,p.x+60,p.y-5,p.x+71,p.y+6);
    }
    }
    SelectObject(dc, prev);
    SelectObject(dc, old);
    DeleteObject(pen);
}
// Surface destinations are map pins. The saved camera can be kilometres
// above the ground and coincides with the eye immediately after a jump.
map<int,RECT> venusLabels;
struct EntryTarget { int index; POINT pin; RECT label; };
vector<EntryTarget> entryTargets;
int entryHit(POINT mouse){
    if(!showEntries && !pickingStart)return -1;
    // Hit test the last painted rectangles, including labels shifted to
    // make room for overlapping entries, in viewport coordinates.
    for(auto it=entryTargets.rbegin();it!=entryTargets.rend();++it){
        if(unsigned(it->index)>=places.size() || places[it->index].body!=v.c.planet)continue;
        if(PtInRect(&it->label,mouse) ||
           hypot(double(mouse.x-it->pin.x),double(mouse.y-it->pin.y))<=9)return it->index;
    }
    return -1;
}
int venusHit(POINT mouse)
{
    if(showEntries && v.c.planet==Body::Venus)
        for(auto &[index,box]:venusLabels)
            if(PtInRect(&box,mouse))return index;
    return -1;
}
void drawVenusEntries(HDC dc,int width,int height,vector<RECT> &used)
{
    venusLabels.clear();
    if(!(showEntries||(pickingStart&&!startPreview.selected())) || !world || v.c.planet!=Body::Venus || width<100 || height<32)return;
    struct Pin { int index; POINT point; bool below; string text; };
    vector<Pin> pins;
    for(int i=0;i<int(places.size());++i){
        auto &p=places[i];
        if(p.body!=Body::Venus || orbitEntry(p))continue;
        telemetry::Vehicle marker{};
        marker.body=int(p.body);
        marker.lon=p.lon;marker.lat=p.lat;
        marker.alt=world->ground(p.lon,p.lat);
        POINT point;
        bool below=!project(marker,width,height,point);
        if(below){
            if(i!=v.c.homeIndex || abs(p.lon-v.c.lon)>1e-7 || abs(p.lat-v.c.lat)>1e-7)continue;
            point={width/2,height-9};
        }
        pins.push_back({i,point,below});
    }
    // Reserve space for the three close summit labels before nearby sites.
    stable_sort(pins.begin(),pins.end(),[](const Pin &a,const Pin &b){
        return isMaxwellPeak(places[a.index]) && !isMaxwellPeak(places[b.index]);
    });
    int state=SaveDC(dc);
    SelectObject(dc,GetStockObject(DEFAULT_GUI_FONT));
    SelectObject(dc,GetStockObject(DC_PEN));
    SelectObject(dc,GetStockObject(DC_BRUSH));
    SetBkMode(dc,OPAQUE);
    SetBkColor(dc,RGB(15,30,46));
    for(auto &pin:pins){
        auto &entry=places[pin.index];
        POINT p=pin.point;
        string name=entry.name;
        if(name.starts_with("Venus - "))name.erase(0,8);
        string text=pin.below?" Below camera / "+name+" ":" "+name+" ";
        if(!pin.below && (v.map?v.span:v.c.alt)<300000)
            text+=" HDG "+to_string(int(round(entry.heading)))+" ";
        pin.text=text;
        SIZE sz;
        GetTextExtentPoint32A(dc,text.c_str(),int(text.size()),&sz);
        int w=min(width-6,int(sz.cx)),h=sz.cy;
        RECT label{};
        bool placed=false;
        for(int step=0;step<=height/(h+4)+1 && !placed;++step){
            for(int side:{1,-1}){
                int x=clamp(int(p.x)+(side>0?16:-16-w),3,width-3-w);
                for(int dir:{1,-1}){
                    int y=clamp(int(p.y)-h/2+dir*step*(h+4),3,height-3-h);
                    RECT padded{x-2,y-2,x+w+2,y+h+2};
                    if(any_of(used.begin(),used.end(),[&](const RECT &other){
                        RECT hit;return IntersectRect(&hit,&padded,&other)!=0;
                    }))continue;
                    label={x,y,x+w,y+h};placed=true;break;
                }
                if(placed)break;
            }
        }
        if(!placed)continue;
        used.push_back(label);
        venusLabels[pin.index]=label;
        entryTargets.push_back({pin.index,p,label});
        COLORREF color=isMaxwellPeak(entry)?RGB(255,215,99):RGB(255,159,222);
        SetDCPenColor(dc,color);
        SetDCBrushColor(dc,RGB(15,30,46));
        MoveToEx(dc,p.x,p.y,nullptr);
        LineTo(dc,clamp(p.x,label.left,label.right),label.top+h/2);
        if(!pin.below){
            double angle=entry.heading*rad-v.c.yaw;
            MoveToEx(dc,p.x,p.y,nullptr);
            LineTo(dc,p.x+int(12*sin(angle)),p.y-int(12*cos(angle)));
            Ellipse(dc,p.x-4,p.y-4,p.x+5,p.y+5);
        }
    }
    // Paint labels last so leaders never cross the text.
    for(auto &pin:pins){
        auto it=venusLabels.find(pin.index);
        if(it==venusLabels.end())continue;
        auto &entry=places[pin.index];
        SetTextColor(dc,isMaxwellPeak(entry)?RGB(255,215,99):RGB(255,159,222));
        auto &text=pin.text;
        ExtTextOutA(dc,it->second.left,it->second.top,ETO_CLIPPED|ETO_OPAQUE,&it->second,
                    text.c_str(),UINT(text.size()),nullptr);
    }
    RestoreDC(dc,state);
}
constexpr COLORREF keyColor = RGB(255, 0, 255);
LRESULT CALLBACK paint(HWND h, UINT msg, WPARAM wp, LPARAM lp)
{
    if (msg == WM_ERASEBKGND)
        return 1;
    if (msg != WM_PAINT)
        return DefWindowProc(h, msg, wp, lp);
    draftLabels.clear();
    recordedLabels.clear();
    entryTargets.clear();
    PAINTSTRUCT ps;
    HDC screen = BeginPaint(h, &ps);
    RECT rc;
    GetClientRect(h, &rc);
    HDC dc = CreateCompatibleDC(screen);
    auto image = CreateCompatibleBitmap(screen, rc.right, rc.bottom);
    auto old = SelectObject(dc, image);
    auto brush = CreateSolidBrush(keyColor);
    FillRect(dc, &rc, brush);
    DeleteObject(brush);
    SelectObject(dc, GetStockObject(DEFAULT_GUI_FONT));
    SetBkColor(dc, RGB(15, 30, 46));
    if(showTemperatureMap())drawTemperatureMap(dc,rc.right,rc.bottom);
    if(layoutOverlay)layoutOverlay(dc,rc.right,rc.bottom);
    vector<RECT> used;
    unsigned liveCount = markers && connected() ? frame.count : 0;
    size_t firstEntry = liveCount + draft.size();
    for (unsigned i = 0; i < firstEntry + ((showEntries||(pickingStart&&!startPreview.selected())) && world ? places.size() : 0); i++)
    {
        auto *entry = i >= firstEntry ? &places[i-firstEntry] : nullptr;
        bool editing = !entry && i >= liveCount;
        telemetry::Vehicle marker{};
        if (entry)
        {
            if (entry->body != v.c.planet || (entry->body==Body::Venus && !orbitEntry(*entry))) continue;
            marker.body = int(entry->body);
            marker.lon = entry->lon;
            marker.lat = entry->lat;
            marker.alt = world->ground(marker.lon, marker.lat) + entry->clearance;
            marker.heading = entry->heading * rad;
        }
        auto &u = entry ? marker : editing ? draft[i - liveCount].u : frame.vehicles[i];
        POINT p;
        if (!project(u, rc.right, rc.bottom, p))
            continue;
        bool selected = editing && draft[i - liveCount].selected;
        bool reviewing = i<liveCount && inspecting() && int(i)==inspected;
        COLORREF color = entry ? RGB(255,159,222) : editing ? (selected ? RGB(255, 255, 255) : RGB(108, 246, 155))
                                 : (int(i) == frame.player ? RGB(255, 205, 70) : RGB(92, 236, 255));
        if(reviewing)color=RGB(255,255,255);
        if(tape.active() && i<liveCount && i<trails.size()){
            auto pen=CreatePen(PS_SOLID,1,color);
            auto oldPen=SelectObject(dc,pen);
            bool linked=false;
            for(auto &sample:trails[i]){
                auto pos=u;pos.lon=sample.lon;pos.lat=sample.lat;pos.alt=sample.alt;
                POINT t;
                if(!project(pos,rc.right,rc.bottom,t)){linked=false;continue;}
                if(linked)LineTo(dc,t.x,t.y);
                else MoveToEx(dc,t.x,t.y,nullptr);
                linked=true;
            }
            if(linked)LineTo(dc,p.x,p.y);
            SelectObject(dc,oldPen);DeleteObject(pen);
        }
        SetTextColor(dc, color);
        char text[256];
        if (entry)
            sprintf_s(text, " %s   HDG %.1f   %.1f %s AGL   pitch %.1f ", entry->name,
                      entry->heading, entry->clearance * displayUnits::length(), displayUnits::unit(), entry->pitch);
        else if(selected){
            auto &marker=draft[i-liveCount];
            if(marker.fixed)sprintf_s(text," %s   At station   /   Edit station ",u.id);
            else if(marker.altitude)sprintf_s(text," %s  %.1f deg   %.1f %s MSL ",u.id,u.heading/rad,u.alt*displayUnits::length(),displayUnits::unit());
            else sprintf_s(text," %s  /  %s   %.1f deg ",u.id,u.type,u.heading/rad);
        }
        else if (editing)
            sprintf_s(text, " %s %s / %s ", selected ? ">" : "Draft", u.id, u.type);
        else
            sprintf_s(text, " %s   %.0f %s   %.1f %s ", u.id, u.alt * displayUnits::length(), displayUnits::unit(),
                  u.speed * displayUnits::speed(), displayUnits::speedUnit());
        SIZE size;
        GetTextExtentPoint32A(dc, text, int(strlen(text)), &size);
        int left = p.x + 14 + size.cx < rc.right ? p.x + 14 : p.x - 14 - size.cx;
        if (selected)
            left = clamp(int(p.x - size.cx / 2), 0, max(0, int(rc.right - size.cx)));
        int top = selected ? (p.y > 70 ? p.y - 68 : p.y + 52) : p.y - 8;
        RECT label{left, top, left + size.cx, top + size.cy};
        for (auto &prev : used)
        {
            RECT hit;
            if (IntersectRect(&hit, &prev, &label))
                OffsetRect(&label, 0, prev.bottom - label.top + 3);
        }
        if(i<liveCount && tape.active())recordedLabels[int(i)]=label;
        if(entry)entryTargets.push_back({int(i-firstEntry),p,label});
        if(editing && (labels || selected))draftLabels[draft[i-liveCount].index]=label;
        used.push_back(label);
        auto pen = CreatePen(PS_SOLID, 2, color);
        auto prev = SelectObject(dc, pen);
        SelectObject(dc, GetStockObject(HOLLOW_BRUSH));
        // Outline the full-strength terrain core, excluding its feather.
        if(entry && entry->body==Body::Titan && !orbitEntry(*entry)){
            auto spec=findSite(Body::Titan,siteNumber(Body::Titan,entry->lat));
            if(spec->slot<3 && abs(spec->latitude-entry->lat)<.01 && abs(spec->longitude-entry->lon)<.01){
                roaming::Chart chart{spec->longitude,spec->latitude,v.radius()};
                bool visible=false;
                for(int j=0;j<=64;++j){
                    int side=(j/16)%4;
                    double offset=1100*(2.*(j%16)/16-1);
                    auto [lon,lat]=chart.ll(side==0?offset:side==1?1100:side==2?-offset:-1100,
                                            side==0?-1100:side==1?offset:side==2?1100:-offset);
                    auto corner=marker;
                    corner.lon=lon;corner.lat=lat;corner.alt=world->ground(lon,lat);
                    POINT screenPt;
                    if(!project(corner,rc.right,rc.bottom,screenPt)){visible=false;continue;}
                    if(visible)LineTo(dc,screenPt.x,screenPt.y);
                    else MoveToEx(dc,screenPt.x,screenPt.y,nullptr);
                    visible=true;
                }
            }
        }
        if(reviewing)Ellipse(dc,p.x-11,p.y-11,p.x+12,p.y+12);
        Ellipse(dc, p.x - 5, p.y - 5, p.x + 6, p.y + 6);
        double a = u.heading - v.c.yaw;
        MoveToEx(dc, p.x, p.y, nullptr);
        LineTo(dc, p.x + int(13 * sin(a)), p.y - int(13 * cos(a)));
        SelectObject(dc, prev);
        DeleteObject(pen);
        if (!editing || labels || selected)
            TextOutA(dc, label.left, label.top, text, int(strlen(text)));
    }
    for (auto &m : draft)
        if (m.selected)
        {
            POINT p;
            if (project(m.u, rc.right, rc.bottom, p))
                handles(dc, p, m);
        }
    drawVenusEntries(dc,rc.right,rc.bottom,used);
    if(pickingStart)drawStartPreview(dc,rc.right,rc.bottom);
    if(placingWeather())drawWeatherBrush(dc,rc.right,rc.bottom);
    BitBlt(screen, 0, 0, rc.right, rc.bottom, dc, 0, 0, SRCCOPY);
    SelectObject(dc, old);
    DeleteObject(image);
    DeleteDC(dc);
    EndPaint(h, &ps);
    return 0;
}
void draw(HWND parent)
{
    if (((!markers || !connected() || !frame.count) && draft.empty() && !layoutOverlay && !showEntries && !pickingStart && !placingWeather() && !showTemperatureMap()) || IsIconic(GetAncestor(parent, GA_ROOT)))
    {
        if (overlay && IsWindowVisible(overlay))
            ShowWindow(overlay, SW_HIDE);
        return;
    }
    if (GetTickCount64() - paintTime < 30)
        return;
    paintTime = GetTickCount64();
    if (!overlay)
    {
        WNDCLASS wc{};
        wc.lpfnWndProc = paint;
        wc.hInstance = GetModuleHandle(nullptr);
        wc.lpszClassName = "Sim2027VehicleOverlay";
        RegisterClass(&wc);
        overlay = CreateWindowEx(WS_EX_LAYERED | WS_EX_TRANSPARENT | WS_EX_NOACTIVATE | WS_EX_TOOLWINDOW,
                                 wc.lpszClassName, "", WS_POPUP, 0, 0, 1, 1, parent, nullptr, wc.hInstance, nullptr);
        if (!overlay)
            return;
        SetLayeredWindowAttributes(overlay, keyColor, 255, LWA_COLORKEY);
    }
    RECT r;
    GetClientRect(parent, &r);
    POINT p{};
    ClientToScreen(parent, &p);
    SetWindowPos(overlay, nullptr, p.x, p.y, r.right, r.bottom, SWP_NOACTIVATE | SWP_NOZORDER | SWP_SHOWWINDOW);
    InvalidateRect(overlay, nullptr, FALSE);
    UpdateWindow(overlay);
}
} // namespace live
