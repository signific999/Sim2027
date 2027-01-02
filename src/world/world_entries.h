#pragma once
// Destination views borrow strings from the current catalogue until the next publish.

namespace entries
{
struct Record
{
    string id, name;
    int body = 0;
    double lat = 0, lon = 0, clearance = 2, heading = 0, pitch = -20;
    string zone = "UTC";
    bool roadDeck=false; // Temporary editor picks only, never a saved catalogue field.
};
inline vector<Record> saved, installed;
inline bool isUserEntry(int index){
    return index>=int(size(defaultPlaces)) && index<int(size(defaultPlaces)+saved.size());
}
inline string snapshot;
inline constexpr char path[] = "WorldEntries.txt";
inline void validate(const Record &r, const vector<Record> &others)
{
    if (r.id.empty() || r.id.size() > 64 ||
        r.id.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_-") != string::npos)
        throw runtime_error("Use 1-64 letters, digits, underscores or hyphens for the ID.");
    if (r.name.find_first_not_of(" ") == string::npos || r.name.size() > 120 ||
        r.name.find_first_of("\r\n\t") != string::npos)
        throw runtime_error("Enter a name of up to 120 characters.");
    if (r.body < 0 || r.body >= worldCount || (r.body>=3 && !localWorld(Body(r.body))) ||
        !(abs(r.lat) <= 90 && abs(r.lon) <= 180 && r.clearance >= 0 && r.clearance <= 50000000 &&
          abs(r.heading) <= 360 && abs(r.pitch) <= 90))
        throw runtime_error(
            "Check coordinates, clearance (0 to 50 million metres), heading (+/-360) and pitch (+/-90).");
    if(r.body>=3){
        if(r.id.starts_with("orbit"))throw runtime_error("Reserve orbit IDs for orbital views.");
    }
    for (auto &p : defaultPlaces)
        if (!_stricmp(r.id.c_str(), p.id))
            throw runtime_error("ID already used by a built-in entry.");
    for (auto &p : others)
        if (!_stricmp(r.id.c_str(), p.id.c_str()))
            throw runtime_error("Duplicate entry ID.");
    static auto zones = timeZones();
    for (auto &z : zones)
        if (z.name == r.zone)
            return;
    throw runtime_error("Unknown time zone. Use UTC or a Windows time zone name.");
}
inline string readText()
{
    if (!filesystem::exists(path))
        return {};
    ifstream in(path, ios::binary);
    if (!in)
        throw runtime_error("Cannot read WorldEntries.txt");
    return string(istreambuf_iterator<char>(in), {});
}
inline vector<Record> parse(const string &text)
{
    vector<Record> result;
    istringstream in(text);
    string line;
    while (getline(in, line))
    {
        if (line.empty())
            continue;
        istringstream row(line);
        Record r;
        string extra;
        if (!(row >> quoted(r.id) >> quoted(r.name) >> r.body >> r.lat >> r.lon >> r.clearance >> r.heading >>
              r.pitch >> quoted(r.zone)) ||
            row >> extra)
            throw runtime_error("Malformed record in WorldEntries.txt");
        validate(r, result);
        result.push_back(r);
    }
    return result;
}
inline string encode(const vector<Record> &data)
{
    ostringstream out;
    out << setprecision(17);
    for (auto &r : data)
        out << quoted(r.id) << ' ' << quoted(r.name) << ' ' << r.body << ' ' << r.lat << ' ' << r.lon << ' '
            << r.clearance << ' ' << r.heading << ' ' << r.pitch << ' ' << quoted(r.zone) << '\n';
    return out.str();
}
inline void publish(string text)
{
    auto rows = parse(text);
    saved = move(rows);
    snapshot = move(text);
    places.assign(begin(defaultPlaces), end(defaultPlaces));
    // Keep existing user indices and prefer their IDs on an install conflict.
    for (auto *group : {&saved,&installed}) for (auto &r : *group){
        if(group==&installed && any_of(saved.begin(),saved.end(),[&](auto &s){
            return !_stricmp(s.id.c_str(),r.id.c_str());
        })){
            cerr<<"Skipping installed entry shadowed by user entry: "<<r.id<<endl;
            continue;
        }
        places.push_back({r.id.c_str(), r.name.c_str(), Body(r.body), r.lat, r.lon, r.clearance, r.heading, r.pitch,
                          r.zone.c_str()});
    }
}
inline string writeRecords(const vector<Record> &rows,const string &expected)
{
    auto text = encode(rows);
    parse(text);
    if (readText() != expected)
        throw runtime_error("Entry catalogue changed elsewhere. Reload before saving.");
    string temp = string(path) + "." + to_string(GetCurrentProcessId()) + ".tmp";
    ofstream out(temp, ios::binary);
    out << text;
    out.close();
    if (!out || !MoveFileExA(temp.c_str(), path, MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH))
        throw runtime_error("Could not save WorldEntries.txt");
    return text;
}
inline void save(const vector<Record> &rows)
{
    publish(writeRecords(rows,snapshot));
}
} // namespace entries
