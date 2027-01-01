E sceneryItem(bool light, V p)
{
    E e;
    e.tag = "area";
    place(e, p);
    e.attrs["id"] = string(light ? "Light" : "Box") + to_string(doc.root.children.size());
    E part;
    part.tag = light ? "light" : "box";
    part.attrs["offset"] = light ? "0 0 4" : "0 0 2";
    part.attrs["rgb"] = light ? "50 44 35" : "0.52 0.56 0.62";
    if (light)
    {
        part.attrs["type"] = "point";
        part.attrs["range"] = "35";
    }
    else
        part.attrs["size"] = "10 8 4";
    e.children.push_back(part);
    return e;
}
struct SceneryForm
{
    E item;
    bool adding;
};
INT_PTR CALLBACK sceneryDialog(HWND h, UINT msg, WPARAM key, LPARAM arg)
{
    try
    {
        if(dialogSliders(h,msg,key,arg))return TRUE;
        if (msg == WM_INITDIALOG)
        {
            SetWindowLongPtr(h, DWLP_USER, arg);
            auto &e = reinterpret_cast<SceneryForm *>(arg)->item;
            auto &part = e.children[0];
            bool solid = box(e);
            auto set = [&](int id, string value) { SetDlgItemText(h, id, value.c_str()); };
            SetWindowText(h, solid ? "Scenery box" : "Point light");
            auto c = location(e);
            fleet::Attributes a{part.attrs};
            set(401, e.attr("id"));
            set(402, number(c.lat));
            set(403, number(c.lon));
            set(404, displayUnits::scaled(solid ? part.attr("size") : part.attr("range", "100"), displayUnits::length()));
            set(405, number(displayUnits::length() * (a.vec("offset", "0 0 0").z - (solid ? a.vec("size").z / 2 : 0))));
            if (displayUnits::imperial)
            {
                set(504, "Size W D H (ft)");
                set(505, "Base above ground (ft)");
            }
            set(406, part.attr("heading", "0"));
            set(407, part.attr("rgb"));
            set(408, part.attr("emission", "0"));
            if (!solid)
            {
                set(504, displayUnits::imperial ? "Light range (ft)" : "Light range (m)");
                set(505, displayUnits::imperial ? "Height above ground (ft)" : "Height above ground (m)");
                set(507, "RGB intensity");
                for (int i : {406,408,506,508,1406,510,511,512,1410,1411,1412})
                    ShowWindow(GetDlgItem(h, i), SW_HIDE);
            }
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
        if (LOWORD(key) != IDOK)
            return FALSE;
        auto &f = *reinterpret_cast<SceneryForm *>(GetWindowLongPtr(h, DWLP_USER));
        auto next = doc;
        auto e = f.item;
        auto &part = e.children[0];
        bool solid = box(e);
        auto read = [&](int id, double lo, double hi, int n = 1) {
            istringstream in(displayUnits::scaled(field(h, id), id == 404 || id == 405 ? 1 / displayUnits::length() : 1));
            double value = 0;
            string extra;
            for (int i = 0; i < n; i++)
                if (!(in >> value) || !(value >= lo && value <= hi))
                    throw runtime_error("Invalid " + field(h, id + 100) + ". Use spaces between values.");
            if (in >> extra)
                throw runtime_error("Too many values in " + field(h, id + 100));
            return value;
        };
        auto name = field(h, 401);
        requireID(name);
        e.attrs["id"] = name;
        e.attrs.erase("east");
        e.attrs.erase("north");
        e.attrs["lat"] = number(read(402, -90, 90));
        e.attrs["lon"] = number(read(403, -180, 180));
        double height = read(405, -10000, 100000);
        if (solid)
        {
            height += read(404, .001, 100000, 3) / 2;
            part.attrs["size"] = displayUnits::scaled(field(h, 404), 1 / displayUnits::length());
            part.attrs["heading"] = number(read(406, -360, 360));
            part.attrs["emission"] = number(read(408, 0, 100000));
        }
        else
            part.attrs["range"] = number(read(404, .01, 100000));
        read(407, 0, solid ? 1 : 1000000, 3);
        part.attrs["rgb"] = field(h, 407);
        part.attrs["offset"] = "0 0 " + number(height);
        if (f.adding)
        {
            next.selected = int(next.root.children.size());
            next.root.children.push_back(e);
        }
        else
            next.root.children[next.selected] = e;
        apply(move(next));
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
        MessageBox(h, e.what(), "Scenery", MB_ICONWARNING);
        if(dialogSliders(h,msg,key,arg))return TRUE;
        if (msg == WM_INITDIALOG)
            EndDialog(h, IDCANCEL);
    }
    return TRUE;
}
bool sceneryForm(HWND h, E e, bool adding)
{
    SceneryForm f{move(e), adding};
    auto rc = DialogBoxParam(GetModuleHandle(nullptr), MAKEINTRESOURCE(204), h, sceneryDialog, LPARAM(&f));
    if (rc == -1)
        throw runtime_error("Unable to open scenery dialog");
    return rc == IDOK;
}
