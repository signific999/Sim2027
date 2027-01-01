struct RegionDraft
{
    SkyWeather sky;
    int index, departure;
};
static INT_PTR CALLBACK regionDialog(HWND w, UINT msg, WPARAM wp, LPARAM lp)
try
{
    if (msg == WM_INITDIALOG)
        SetWindowLongPtr(w, DWLP_USER, lp);
    auto d = reinterpret_cast<RegionDraft *>(GetWindowLongPtr(w, DWLP_USER));
    if (!d)
        return FALSE;
    auto &a = d->sky;
    auto set = [&](int id, double x) {
        char v[48];
        sprintf_s(v, "%.9g", x);
        SetDlgItemTextA(w, id, v);
    };
    auto enable = [&]() {
        int mode = sel(w, 1901);
        for (int j = 1902; j <= 1911; j++)
            EnableWindow(GetDlgItem(w, j), mode != 0 && (j >= 1904 || mode != 1));
    };
    auto show = [&]() {
        auto &r = a.regions[d->index];
        choose(w, 1901, r.mode);
        int j = 1902;
        for (float x : {r.lat, r.lon, r.radiusKm, r.fadeKm, r.visibility, r.ceiling, r.depth, r.transition})
            set(j++, x);
        CheckDlgButton(w, 1910, r.valleys);
        enable();
    };
    if (msg == WM_INITDIALOG)
    {
        for (auto n : {"Region 1", "Region 2", "Region 3", "Region 4"})
            append(w, 1900, n);
        for (auto n : {"Disabled", "Departure area", "Fixed coordinates", "Connected basin"})
            append(w, 1901, n);
        choose(w, 1900, 0);
        show();
        return TRUE;
    }
    if (msg != WM_COMMAND)
        return FALSE;
    int id = LOWORD(wp);
    if (id == IDCANCEL)
    {
        EndDialog(w, 0);
        return TRUE;
    }
    if (id == 1901 && HIWORD(wp) == CBN_SELCHANGE)
    {
        enable();
        return TRUE;
    }
    if (id == 1911)
    {
        auto &p = places[d->departure];
        if (p.body != Body::Earth)
            throw runtime_error("Select an Earth departure first.");
        set(1902, p.lat);
        set(1903, p.lon);
        return TRUE;
    }
    if (id != IDOK && !(id == 1900 && HIWORD(wp) == CBN_SELCHANGE))
        return FALSE;
    auto r = a.regions[d->index];
    r.mode = sel(w, 1901);
    if (r.mode)
    {
        auto get = [&](int j) {
            char v[64];
            GetDlgItemTextA(w, j, v, 64);
            return SkyWeather::number(v, -10000, 10000);
        };
        if (r.mode != 1)
        {
            r.lat = get(1902);
            r.lon = get(1903);
        }
        r.radiusKm = get(1904);
        r.fadeKm = get(1905);
        r.visibility = get(1906);
        r.ceiling = get(1907);
        r.depth = get(1908);
        r.transition = get(1909);
        r.valleys = IsDlgButtonChecked(w, 1910) == BST_CHECKED;
        r.check();
    }
    a.regions[d->index] = r;
    if (id == 1900)
    {
        d->index = sel(w, 1900);
        show();
        return TRUE;
    }
    EndDialog(w, 1);
    return TRUE;
}
catch (const exception &e)
{
    auto d = reinterpret_cast<RegionDraft *>(GetWindowLongPtr(w, DWLP_USER));
    if (d)
        choose(w, 1900, d->index);
    MessageBoxA(w, e.what(), "Atmospheric regions", MB_ICONWARNING);
    return TRUE;
}
static constexpr const char *cloudNames[] = {"Partly cloudy", "Few clouds", "Broken", "Overcast",
                                             "Low ceiling",   "Clear",      "Custom"};
static constexpr const char *airNames[] = {"None",       "Winter inversion", "Valley mist",
                                           "Ground fog", "Summer haze",      "Custom layer"};
static constexpr const char *seaNames[] = {"Calm", "Moderate", "Choppy", "Rough", "Storm"};
static constexpr int quickCloud[] = {5, 1, 0, 2, 3, 5, 1, 0, 5, 4};
static constexpr int quickAir[] = {0, 0, 0, 0, 0, 3, 2, 1, 4, 0};

static void weatherPage(HWND w)
{
    int page = -1, active = TabCtrl_GetCurSel(GetDlgItem(w, 1740));
    // Resource order groups each page under its first label, including anonymous labels.
    for (HWND h = GetWindow(w, GW_CHILD); h; h = GetWindow(h, GW_HWNDNEXT))
    {
        int id = GetDlgCtrlID(h);
        if (id == 1777)
            break;
        if (id >= 1750 && id <= 1755)
            page = id - 1750;
        if (page >= 0)
            ShowWindow(h, page == active ? SW_SHOWNA : SW_HIDE);
    }
    RedrawWindow(w, nullptr, nullptr, RDW_INVALIDATE | RDW_ALLCHILDREN | RDW_ERASE);
}
struct WeatherDraft
{
    Launch config;
    double ground;
    // Keep full precision when a rounded measurement has not been edited.
    map<int, pair<string, string>> measurements;
};
static void weatherArt(HWND w, const DRAWITEMSTRUCT &d)
{
    HDC dc = d.hDC;
    int saved = SaveDC(dc), id = d.CtlID, W = d.rcItem.right, H = d.rcItem.bottom;
    SelectObject(dc, GetStockObject(DC_BRUSH));
    SelectObject(dc, GetStockObject(NULL_PEN));
    auto box = [&](int x, int y, int r, int b, COLORREF c) {
        SetDCBrushColor(dc, c);
        RECT rect{x, y, r, b};
        FillRect(dc, &rect, (HBRUSH)GetStockObject(DC_BRUSH));
    };
    auto oval = [&](int x, int y, int rx, int ry, COLORREF color) {
        SetDCBrushColor(dc, color);
        Ellipse(dc, x - rx, y - ry, x + rx, y + ry);
    };
    auto value = [&](int i) {
        char buf[64] = {};
        GetDlgItemTextA(w, i, buf, 64);
        double n = atof(buf);
        return isfinite(n) ? clamp(n, -100000., 100000.) : 0.;
    };
    const COLORREF ink = RGB(25, 50, 70), accent = RGB(0, 107, 160), white = RGB(255, 255, 255);
    if (id == 1773)
    {
        int x = W / 2, y = H / 2, r = min(x, y) - 2;
        box(0, 0, W, H, GetSysColor(COLOR_3DFACE));
        oval(x, y, r, r, ink);
        oval(x, y, r - 2, r - 2, RGB(239, 246, 249));
        for (int i = 0; i < 36; i++)
        {
            double t = i * 3.14159265 / 18;
            int dist = r * (i % 9 ? 91 : 80) / 100, X = x + int(dist * sin(t)), Y = y - int(dist * cos(t));
            if (i % 9)
                oval(X, Y, 2, 2, RGB(103, 142, 160));
            else
                textAt(dc, {X - r / 6, Y - r / 7, X + r / 6, Y + r / 7}, string(1, "NESW"[i / 9]), r / 6, 700, ink,
                       DT_CENTER);
        }
        if (IsDlgButtonChecked(w, 1731))
        {
            double t = value(1733) * 3.14159265 / 180;
            auto point = [&](double along, double side) {
                return POINT{x + LONG(r * (along * sin(t) + side * cos(t))),
                             y + LONG(r * (-along * cos(t) + side * sin(t)))};
            };
            POINT arrow[] = {point(.69, 0), point(-.16, .105), point(-.07, 0), point(-.16, -.105)};
            SetDCBrushColor(dc, accent);
            Polygon(dc, arrow, 4);
            oval(x, y, r / 20, r / 20, ink);
        }
        else
            textAt(dc, {0, 0, W, H}, "Auto", r / 5, 600, ink, DT_CENTER);
    }
    else if (id == 1771)
    {
        box(0, 0, W, H, RGB(199, 227, 243));
        auto &draft = *reinterpret_cast<WeatherDraft *>(GetWindowLongPtr(w, DWLP_USER));
        auto &site = places[draft.config.location];
        double terrain = draft.ground * displayUnits::length(),
               entry = terrain + site.clearance * displayUnits::length();
        double base = value(1707), top = value(1708);
        bool local = !orbitEntry(site) && entry >= 0 && entry < 30000 * displayUnits::length();
        double scale = H * .74 / max({1., top, local ? entry : 0.});
        int ground = H * 9 / 10;
        box(0, ground, W, H, RGB(57, 102, 93));
        if (sel(w, 1700) == 2 || !SendDlgItemMessage(w, 1704, TBM_GETPOS, 0, 0) || base < 0 || top <= base)
            textAt(dc, {0, 0, W, H},
                   sel(w, 1700) == 2         ? "Natural layers"
                   : top <= base || base < 0 ? "Check heights"
                                             : "Clear sky",
                   H / 11, 600, ink, DT_CENTER);
        else
        {
            int high = ground - int(top * scale), low = ground - int(base * scale);
            box(0, high, W, max(low, high + 2), white);
            box(0, high, W, high + 2, accent);
            box(0, low - 2, W, low, accent);
            auto alt = [](double v) { return to_string(int(round(v))) + " " + displayUnits::unit(); };
            int labelH = H / 8;
            int topY = max(0, high - labelH), baseY = clamp(low, topY + labelH, ground - labelH);
            textAt(dc, {W / 30, topY, W * 3 / 5, topY + labelH}, "Top " + alt(top), H / 13, 600, ink);
            textAt(dc, {W / 30, baseY, W * 3 / 5, baseY + labelH}, "Base " + alt(base), H / 13, 600, ink);
            if (low - high > H / 6)
                textAt(dc, {W / 30, high, W * 3 / 5, low}, alt(top - base) + " thick", H / 14, 500, ink);
            if (local)
            {
                int land = ground - int(max(0., terrain) * scale), start = ground - int(entry * scale);
                box(W * 3 / 5, land, W, ground, RGB(82, 131, 105));
                box(W * 3 / 5, start - 1, W, start + 2, RGB(173, 76, 11));
                textAt(dc, {W * 3 / 5, start - labelH, W, start}, "Entry", H / 13, 700, ink, DT_CENTER);
            }
            textAt(dc, {0, ground, W, H}, local ? "Ground " + alt(terrain) : "Sea level", H / 13, 500, white,
                   DT_CENTER);
        }
    }
    else if (id >= 1760 && id < 1770)
    {
        int i = id - 1760, h = H * 68 / 100;
        bool active = sel(w, 1700) != 2 && sel(w, 1703) == quickCloud[i] && sel(w, 1720) == quickAir[i];
        COLORREF sky = i == 8 ? RGB(228, 194, 142) : i == 4 || i == 9 ? RGB(138, 160, 179) : RGB(80, 157, 209);
        box(0, 0, W, H, active ? accent : white);
        box(2, 2, W - 2, h, sky);
        int clipped = SaveDC(dc);
        IntersectClipRect(dc, 2, 2, W - 2, h);
        if (i < 3 || i == 8)
            oval(W / 4, h / 3, h / 6, h / 6, RGB(255, 228, 143));
        int count[] = {0, 1, 3, 6, 9, 0, 1, 2, 0, 9};
        for (int j = 0; j < count[i]; ++j)
        {
            int x = W * ((68 + 37 * j) % 100) / 100, y = h * (i == 9 ? 46 : 23 + (j * 11) % 24) / 100;
            oval(x, y, W / 6, h / 8, j < 4 ? white : RGB(206, 218, 228));
            oval(x - W / 17, y - h / 12, W / 10, h / 6, j < 4 ? white : RGB(206, 218, 228));
        }
        POINT hills[] = {{2, h},    {2, h / 2}, {W / 4, h * 3 / 4}, {W * 2 / 3, h * 2 / 5}, {W - 2, h * 4 / 5},
                         {W - 2, h}};
        SetDCBrushColor(dc, i == 8 ? RGB(164, 144, 118) : RGB(55, 91, 111));
        Polygon(dc, hills, 6);
        if (i >= 5 && i <= 7)
            box(2, h * (i == 5 ? 53 : i == 6 ? 77 : 65) / 100, W - 2, h, RGB(220, 229, 233));
        if (i != 5)
            box(2, h * 91 / 100, W - 2, h, RGB(43, 88, 80));
        RestoreDC(dc, clipped);
        char name[64];
        GetWindowTextA(d.hwndItem, name, 64);
        textAt(dc, {0, h, W, H}, name, H / 6, 600, active ? white : ink, DT_CENTER);
        RECT border{0, 0, W, H};
        FrameRect(dc, &border, GetSysColorBrush(COLOR_3DSHADOW));
        if (d.itemState & ODS_FOCUS)
            DrawFocusRect(dc, &border);
    }
    RestoreDC(dc, saved);
}
static LRESULT CALLBACK compassProc(HWND compass, UINT msg, WPARAM wp, LPARAM lp, UINT_PTR, DWORD_PTR)
{
    if (msg == WM_LBUTTONDOWN || (msg == WM_MOUSEMOVE && (wp & MK_LBUTTON) && GetCapture() == compass))
    {
        if (msg == WM_LBUTTONDOWN)
            SetCapture(compass);
        RECT r;
        GetClientRect(compass, &r);
        int x = short(LOWORD(lp)) - r.right / 2, y = r.bottom / 2 - short(HIWORD(lp));
        if (x || y)
        {
            HWND w = GetParent(compass);
            CheckDlgButton(w, 1731, TRUE);
            SetDlgItemInt(w, 1733, (int(round(atan2(double(x), double(y)) * 180 / 3.14159265)) + 360) % 360, FALSE);
            SendMessage(w, WM_COMMAND, 1731, (LPARAM)GetDlgItem(w, 1731));
        }
        return 0;
    }
    if (msg == WM_LBUTTONUP && GetCapture() == compass)
        ReleaseCapture();
    return DefSubclassProc(compass, msg, wp, lp);
}
static INT_PTR CALLBACK weatherDialog(HWND w, UINT msg, WPARAM wp, LPARAM lp)
try
{
    if (msg == WM_INITDIALOG)
        SetWindowLongPtr(w, DWLP_USER, lp);
    auto draft = reinterpret_cast<WeatherDraft *>(GetWindowLongPtr(w, DWLP_USER));
    if (!draft)
        return FALSE;
    auto cfg = &draft->config;
    auto &weather = cfg->weather;
    if (msg == WM_DRAWITEM)
    {
        weatherArt(w, *reinterpret_cast<DRAWITEMSTRUCT *>(lp));
        return TRUE;
    }
    if (msg == WM_NOTIFY && reinterpret_cast<NMHDR *>(lp)->code == TCN_SELCHANGE)
    {
        weatherPage(w);
        return TRUE;
    }
    auto invalidate = [&](int id) { InvalidateRect(GetDlgItem(w, id), nullptr, FALSE); };
    auto syncVisibility = [&]() {
        char buf[64] = {};
        GetDlgItemTextA(w, 1721, buf, 64);
        double km = atof(buf) / displayUnits::distanceKm();
        if (isfinite(km))
            SendDlgItemMessage(w, 1775, TBM_SETPOS, TRUE, int(clamp(km, .1, 250.) * 10 + .5));
    };
    auto factor = [](int id) {
        if (id == 1707 || id == 1708 || (id >= 1722 && id <= 1724))
            return displayUnits::length();
        if (id == 1709 || id == 1710)
            return displayUnits::speed();
        if (id == 1711 || id == 1712 || id == 1721)
            return displayUnits::distanceKm();
        return 1.;
    };
    auto number = [&](int id, float x) {
        char display[48], exact[48];
        sprintf_s(display, "%.5g", x * factor(id));
        sprintf_s(exact, "%.9g", x);
        draft->measurements[id] = {display, exact};
        SetDlgItemTextA(w, id, display);
    };
    auto read = [&](int id) {
        char value[128] = {};
        GetDlgItemTextA(w, id, value, 128);
        auto it = draft->measurements.find(id);
        if (it != draft->measurements.end() && it->second.first == value)
            return it->second.second;
        return displayUnits::scaled(value, 1 / factor(id));
    };
    auto showAir = [&](const SkyWeather &a) {
        number(1721, a.visibilityKm);
        number(1722, a.ceilingM);
        number(1723, a.depthM);
        number(1724, a.featherM);
        CheckDlgButton(w, 1725, a.confined);
        CheckDlgButton(w, 1776, a.ceilingM == 0);
        syncVisibility();
    };
    auto coverage = [&]() { return int(SendDlgItemMessage(w, 1704, TBM_GETPOS, 0, 0)); };
    auto label = [&]() { SetDlgItemTextA(w, 1705, (to_string(coverage()) + "%").c_str()); };
    auto fill = [&](const Launch &c) {
        SendDlgItemMessage(w, 1704, TBM_SETPOS, TRUE, int(c.cloudCover * 100 + .5f));
        label();
        number(1706, c.cloudDensity);
        number(1707, c.cloudBase);
        number(1708, c.cloudTop);
        number(1709, c.cloudEast);
        number(1710, c.cloudNorth);
    };
    auto state = [&]() {
        bool wind = IsDlgButtonChecked(w, 1731) == BST_CHECKED;
        for (int i : {1732, 1733})
            EnableWindow(GetDlgItem(w, i), wind);
        int mode = sel(w, 1700);
        bool manual = mode != 2, custom = sel(w, 1720) == 5;
        for (int i : {1721, 1722, 1723, 1724, 1725, 1775, 1776})
            EnableWindow(GetDlgItem(w, i), custom && (i != 1722 || !IsDlgButtonChecked(w, 1776)));
        EnableWindow(GetDlgItem(w, 1206), !wind);
        SetDlgItemTextA(
            w, 1774,
            wind ? "Waves and cloud drift follow the manual wind. Sea conditions are saved for automatic wind."
                 : "Uses the selected sea conditions unless the scenario supplies wind or water rules.");
        SetDlgItemTextA(
            w, 1702,
            mode == 0 ? "One cloud layer everywhere. Choose a preset below or tune it in Clouds."
            : mode == 1
                ? "Custom clouds around your departure blend into natural weather. Adjust the radius in Advanced."
                : "Generated clouds vary by location and season. Picking a preset switches to local clouds.");
        SetDlgItemTextA(
            w, 1772,
            manual ? (displayUnits::imperial
                          ? "Allow at least 329 ft between base and top. Set density and drift in Advanced."
                          : "Allow at least 100 m between base and top. Set density and drift in Advanced.")
                   : "Natural weather generates the cloud layers. Choose a custom pattern in Overview to edit them.");
        for (int i = 1703; i <= 1710; i++)
            EnableWindow(GetDlgItem(w, i), manual && (i < 1709 || !wind));
        for (int i : {1711, 1712})
            EnableWindow(GetDlgItem(w, i), mode == 1);
        for (int i : {1713, 1714, 1715, 1717, 1718})
            EnableWindow(GetDlgItem(w, i), mode != 0);
        string summary = manual ? cloudNames[max(0, sel(w, 1703))] : "Natural clouds";
        summary += "   /   " + string(sel(w, 1720) > 0 ? airNames[sel(w, 1720)] : "No fog layer");
        if (!cfg->clouds)
            summary += "   /   Clouds hidden in Graphics";
        SetDlgItemTextA(w, 1770, summary.c_str());
        for (int i = 1760; i < 1770; i++)
            invalidate(i);
        invalidate(1771);
        invalidate(1773);
    };
    if (msg == WM_INITDIALOG)
    {
        SetWindowSubclass(GetDlgItem(w, 1773), compassProc, 1, 0);
        HWND tabs = GetDlgItem(w, 1740);
        RECT area;
        GetClientRect(tabs, &area);
        TabCtrl_SetItemSize(tabs, (area.right - 20) / 6, area.bottom - 5);
        int index = 0;
        for (auto name : {"Overview", "Clouds", "Wind && Water", "Visibility", "Advanced", "Ground"})
        {
            TCITEMA tab{};
            tab.mask = TCIF_TEXT;
            tab.pszText = const_cast<char *>(name);
            SendMessageA(tabs, TCM_INSERTITEMA, index++, (LPARAM)&tab);
        }
        SendDlgItemMessage(w, 1775, TBM_SETRANGE, TRUE, MAKELPARAM(1, 2500));
        for (auto n : airNames)
            append(w, 1720, n);
        for (auto n : seaNames)
            append(w, 1206, n);
        for (auto n : SkyWeather::clarityNames)
            append(w, 1730, n);
        for (auto n : SkyWeather::windModes)
            append(w, 1734, n);
        for (auto n : {"Off", "Calendar snowline", "Fixed snowline"})
            append(w, 1850, n);
        for (auto n : {"Custom everywhere", "Custom near departure", "Natural weather"})
            append(w, 1700, n);
        for (auto n : cloudNames)
            append(w, 1703, n);
        SendDlgItemMessage(w, 1704, TBM_SETRANGE, TRUE, MAKELPARAM(0, 100));
    }
    if (msg == WM_INITDIALOG || (msg == WM_COMMAND && LOWORD(wp) == 1777))
    {
        if (msg != WM_INITDIALOG)
        {
            auto saved = weather;
            weather = SkyWeather{};
            weather.lightingQuality = saved.lightingQuality;
            weather.beams = saved.beams;
            weather.cityGlow = saved.cityGlow;
            weather.terrainShafts = saved.terrainShafts;
            weather.cloudShafts = saved.cloudShafts;
            cfg->cloudPreset = 0;
            cfg->seaState = 1;
            cfg->ignoreScenarioWeather = false;
        }
        const auto &g = weather.ground;
        choose(w, 1850, g.mode);
        number(1851,g.line); number(1852,g.snow); number(1853,g.wet); number(1854,g.cleared);
        number(1855,g.lat); number(1856,g.lon); number(1857,g.radius); number(1858,g.fade);
        number(1859,g.rise); number(1860,g.meltHours);
        number(1861,g.width);
        choose(w, 1206, cfg->seaState);
        choose(w, 1720, weather.airPreset);
        choose(w, 1730, weather.clarity);
        choose(w, 1734, weather.windMode);
        CheckDlgButton(w, 1731, weather.windKts >= 0);
        number(1732, weather.windKts >= 0 ? weather.windKts : 15);
        number(1733, weather.windFrom);
        showAir(weather);
        if (displayUnits::imperial)
        {
            int id = 1821;
            for (auto n : {"Visibility (mi)", "Ceiling (ft MSL)", "Depth (ft)", "Transition (ft)"})
                SetDlgItemTextA(w, id++, n);
            int labelId = 1807;
            for (auto text : {"Base (ft MSL)", "Top (ft MSL)", "East drift (mph)", "North drift (mph)",
                              "Local radius (mi)", "Transition (mi)"})
                SetDlgItemTextA(w, labelId++, text);
        }
        choose(w, 1700, weather.mode);
        Launch values = *cfg;
        if (!weather.custom)
            values.preset(cfg->cloudPreset);
        fill(values);
        choose(w, 1703, weather.custom ? (cfg->cloudCover == 0 ? 5 : 6) : cfg->cloudPreset);
        number(1711, weather.region);
        number(1712, weather.fade);
        SetDlgItemInt(w, 1713, weather.seed, FALSE);
        number(1714, weather.rate);
        CheckDlgButton(w, 1715, weather.seasonal);
        CheckDlgButton(w, 1716, weather.motion);
        CheckDlgButton(w, 1717, weather.layers);
        CheckDlgButton(w, 1719, cfg->ignoreScenarioWeather);
        EnableWindow(GetDlgItem(w, 1719), !cfg->scenario.empty());
        TabCtrl_SetCurSel(GetDlgItem(w, 1740), 0);
        weatherPage(w);
        state();
        return TRUE;
    }
    if (msg == WM_HSCROLL)
    {
        if (HWND(lp) == GetDlgItem(w, 1775))
            number(1721, SendDlgItemMessage(w, 1775, TBM_GETPOS, 0, 0) / 10.f);
        else
        {
            label();
            choose(w, 1703, 6);
            state();
        }
        return TRUE;
    }
    if (msg != WM_COMMAND)
        return FALSE;
    int id = LOWORD(wp);
    if (id == IDCANCEL)
    {
        EndDialog(w, 0);
        return TRUE;
    }
    if (id == 1733 && HIWORD(wp) == EN_CHANGE)
    {
        invalidate(1773);
        return TRUE;
    }
    if (id == 1721 && HIWORD(wp) == EN_CHANGE)
    {
        syncVisibility();
        return TRUE;
    }
    if (id == 1776)
    {
        if (!IsDlgButtonChecked(w, 1776) && read(1722) == "0")
            number(1722, float(clamp(draft->ground + 650., 1., 10000.)));
        state();
        return TRUE;
    }
    auto cloudPreset = [&](int preset) {
        if (preset < 6)
        {
            Launch values = *cfg;
            values.preset(preset == 5 ? 0 : preset);
            if (preset == 5)
                values.cloudCover = 0;
            fill(values);
            choose(w, 1703, preset);
        }
    };
    if (id >= 1760 && id < 1770)
    {
        int i = id - 1760;
        if (sel(w, 1700) == 2)
            choose(w, 1700, 1);
        cloudPreset(quickCloud[i]);
        auto preview = weather;
        preview.presetAir(quickAir[i]);
        choose(w, 1720, quickAir[i]);
        showAir(preview);
        choose(w, 1730, 3);
        if (!cfg->scenario.empty())
            CheckDlgButton(w, 1719, TRUE);
        state();
        return TRUE;
    }
    if (id == 1726)
    {
        RegionDraft draft{weather, 0, cfg->location};
        auto result = DialogBoxParamA(GetModuleHandle(nullptr), MAKEINTRESOURCEA(105), w, regionDialog, (LPARAM)&draft);
        if (result == -1)
            throw runtime_error("Cannot open atmospheric regions");
        if (result == 1)
            weather = draft.sky;
        return TRUE;
    }
    if (id == 1720 && HIWORD(wp) == CBN_SELCHANGE)
    {
        int index = sel(w, id);
        if (index != 5)
        {
            auto preview = weather;
            preview.presetAir(index);
            showAir(preview);
        }
        state();
        return TRUE;
    }
    if (id == 1731 || (id == 1700 && HIWORD(wp) == CBN_SELCHANGE))
    {
        state();
        return TRUE;
    }
    if (id == 1703 && HIWORD(wp) == CBN_SELCHANGE)
    {
        cloudPreset(sel(w, id));
        state();
        return TRUE;
    }
    if (id >= 1706 && id <= 1710 && HIWORD(wp) == EN_CHANGE)
    {
        choose(w, 1703, 6);
        state();
        return TRUE;
    }
    if (id == 1718)
    {
        LARGE_INTEGER ticks;
        QueryPerformanceCounter(&ticks);
        SetDlgItemInt(w, 1713, UINT(ticks.QuadPart % 100000000), FALSE);
        return TRUE;
    }
    if (id != IDOK)
        return FALSE;
    auto field = [&](int page, int control, float low, float high, const char *name) {
        try
        {
            return SkyWeather::number(read(control), low, high);
        }
        catch (const exception &)
        {
            TabCtrl_SetCurSel(GetDlgItem(w, 1740), page);
            weatherPage(w);
            SetFocus(GetDlgItem(w, control));
            SendDlgItemMessage(w, control, EM_SETSEL, 0, -1);
            char message[192];
            sprintf_s(message, "Enter %s between %.6g and %.6g.", name, low * factor(control), high * factor(control));
            throw runtime_error(message);
        }
    };
    Launch next = *cfg;
    auto &a = next.weather;
    auto &g = a.ground;
    g.mode = sel(w,1850);
    if (g.mode) {
        g.line = field(5,1851,-1000,10000,"snowline in metres");
        g.snow = field(5,1852,0,1,"snow");
        g.wet = field(5,1853,0,1,"wetness");
        g.cleared = field(5,1854,0,1,"plowing");
        g.lat = field(5,1855,-90,90,"latitude");
        g.lon = field(5,1856,-180,180,"longitude");
        g.radius = field(5,1857,0,10000,"radius in km");
        g.rise = field(5,1859,0,3000,"snowline rise in metres");
        g.meltHours = field(5,1860,.1f,168,"melt time in hours");
        g.width = field(5,1861,1,10000,"snow transition width in metres");
        g.fade = field(5,1858,.1f,g.radius ? g.radius : 10000.f,"edge fade in km");
    }
    a.clarity = sel(w, 1730);
    a.windMode = sel(w, 1734);
    a.windKts = -1;
    if (IsDlgButtonChecked(w, 1731) == BST_CHECKED)
    {
        a.windKts = field(2, 1732, 0, 200, "wind speed in knots");
        a.windFrom = field(2, 1733, 0, 360, "wind direction in degrees");
    }
    a.presetAir(sel(w, 1720));
    if (a.airPreset == 5)
    {
        a.visibilityKm = field(3, 1721, .1f, 250, "visibility");
        a.ceilingM = IsDlgButtonChecked(w, 1776) ? 0 : field(3, 1722, 0, 10000, "ceiling");
        a.depthM = field(3, 1723, 10, 4000, "layer depth");
        a.featherM = field(3, 1724, 2, min(2000.f, a.depthM), "transition thickness");
        a.confined = IsDlgButtonChecked(w, 1725) == BST_CHECKED;
        a.validateAir();
    }
    a.mode = sel(w, 1700);
    next.seaState = sel(w, 1206);
    if (a.mode != 2)
    {
        next.cloudBase = field(1, 1707, 0, 16000, "cloud base");
        next.cloudTop = field(1, 1708, next.cloudBase + 100, 20000, "cloud top");
        next.cloudCover = coverage() / 100.f;
        next.cloudDensity = field(4, 1706, .05f, 5, "cloud density");
        if (a.windKts < 0)
        {
            next.cloudEast = field(4, 1709, -150, 150, "eastward drift");
            next.cloudNorth = field(4, 1710, -150, 150, "northward drift");
        }
        int preset = sel(w, 1703);
        a.custom = preset >= 5;
        if (!a.custom)
            next.cloudPreset = preset;
    }
    if (a.mode == 1)
    {
        a.region = field(4, 1711, 1, 10000, "local radius");
        a.fade = field(4, 1712, 1, 10000, "transition distance");
    }
    if (a.mode != 0)
    {
        auto seed = read(1713);
        if (seed.empty() || seed.size() > 8)
        {
            TabCtrl_SetCurSel(GetDlgItem(w, 1740), 4);
            weatherPage(w);
            SetFocus(GetDlgItem(w, 1713));
            throw runtime_error("Enter a weather seed of one to eight digits.");
        }
        a.seed = SkyWeather::integer(seed, 99999999);
        a.rate = field(4, 1714, 0, 20, "evolution rate");
    }
    a.seasonal = IsDlgButtonChecked(w, 1715) == BST_CHECKED;
    a.motion = IsDlgButtonChecked(w, 1716) == BST_CHECKED;
    a.layers = IsDlgButtonChecked(w, 1717) == BST_CHECKED;
    next.ignoreScenarioWeather = IsDlgButtonChecked(w, 1719) == BST_CHECKED;
    a.validate();
    if(!next.editor.active)next.saveDensity();
    else if(a.airPreset!=cfg->weather.airPreset || a.clarity!=cfg->weather.clarity)
        next.editor.fog=true;
    *cfg = move(next);
    EndDialog(w, 1);
    return TRUE;
}
catch (const exception &e)
{
    MessageBoxA(w, e.what(), "Weather settings", MB_ICONWARNING);
    return TRUE;
}
