namespace live
{
telemetry::Channel channel;
telemetry::Snapshot frame{};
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
int follow = -1;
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
    string s = "Live  " + to_string(frame.count);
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
        if(Body(u.body)==Body::Titan)
            index=placeIndex(u.lat>50?"titanshore":u.lat>0?"titandunes":"huygens");
        if(!world||world->body!=Body(u.body)||!world->native||!world->native->surface||
           world->native->site!=siteNumber(Body(u.body),u.lat))go(index);
    }else if (int(v.c.planet) != u.body || !world)
        go(placeIndex(u.body == 0 ? "slc" : u.body == 1 ? "tycho" : "olympus"));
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
void update()
{
    DWORD prev = frame.pid;
    channel.read(frame);
    if (!connected() || frame.pid != prev || unsigned(follow) >= frame.count)
        follow = -1;
    if (clockSync && connected() && abs(frame.hour) < 1e8)
        v.c.hour = frame.hour;
    if (follow >= 0)
    {
        auto &u = frame.vehicles[follow];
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
constexpr COLORREF keyColor = RGB(255, 0, 255);
LRESULT CALLBACK paint(HWND h, UINT msg, WPARAM wp, LPARAM lp)
{
    if (msg == WM_ERASEBKGND)
        return 1;
    if (msg != WM_PAINT)
        return DefWindowProc(h, msg, wp, lp);
    draftLabels.clear();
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
    if(layoutOverlay)layoutOverlay(dc,rc.right,rc.bottom);
    vector<RECT> used;
    unsigned liveCount = markers && connected() ? frame.count : 0;
    size_t firstEntry = liveCount + draft.size();
    for (unsigned i = 0; i < firstEntry + (showEntries && world ? places.size() : 0); i++)
    {
        auto *entry = i >= firstEntry ? &places[i-firstEntry] : nullptr;
        bool editing = !entry && i >= liveCount;
        telemetry::Vehicle marker{};
        if (entry)
        {
            if (entry->body != v.c.planet) continue;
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
        COLORREF color = entry ? RGB(255,159,222) : editing ? (selected ? RGB(255, 255, 255) : RGB(108, 246, 155))
                                 : (int(i) == frame.player ? RGB(255, 205, 70) : RGB(92, 236, 255));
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
        if(editing && (labels || selected))draftLabels[draft[i-liveCount].index]=label;
        used.push_back(label);
        auto pen = CreatePen(PS_SOLID, 2, color);
        auto prev = SelectObject(dc, pen);
        SelectObject(dc, GetStockObject(HOLLOW_BRUSH));
        // Outline the full-strength terrain core, excluding its feather.
        if(entry && entry->body==Body::Titan && !orbitEntry(*entry)){
            auto spec=findSite(Body::Titan,siteNumber(Body::Titan,entry->lat));
            if(abs(spec->latitude-entry->lat)<.01 && abs(spec->longitude-entry->lon)<.01){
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
    BitBlt(screen, 0, 0, rc.right, rc.bottom, dc, 0, 0, SRCCOPY);
    SelectObject(dc, old);
    DeleteObject(image);
    DeleteDC(dc);
    EndPaint(h, &ps);
    return 0;
}
void draw(HWND parent)
{
    if (((!markers || !connected() || !frame.count) && draft.empty() && !layoutOverlay && !showEntries) || IsIconic(GetAncestor(parent, GA_ROOT)))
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
