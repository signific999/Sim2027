#pragma once
#include <windows.h>
#include <shlobj.h>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <sstream>

namespace displayUnits
{
inline std::filesystem::path preference()
{
    wchar_t dir[MAX_PATH]{};
    if (FAILED(SHGetFolderPathW(nullptr, CSIDL_LOCAL_APPDATA, nullptr, SHGFP_TYPE_CURRENT, dir)))
        return {};
    return std::filesystem::path(dir) / L"Sim2027" / L"units.txt";
}
inline bool imperial = [] {
    std::string value;
    std::ifstream(preference()) >> value;
    return value == "imperial";
}();

inline void select(HWND owner, bool useFeet)
{
    auto file = preference();
    std::error_code error;
    std::filesystem::create_directories(file.parent_path(), error);
    std::ofstream out(file);
    out << (useFeet ? "imperial" : "metric");
    out.close();
    if (!out)
        MessageBoxW(owner, L"Units will only change for this session. Could not save units.txt.", L"Sim2027", MB_ICONWARNING);
    imperial = useFeet;
}

// Multipliers from stored values to editable display values.
inline double length() { return imperial ? 1 / .3048 : 1; }
inline double speed() { return imperial ? 1 / .44704 : 1; }
inline double distanceKm() { return imperial ? 1 / 1.609344 : 1; }
inline const char *unit() { return imperial ? "ft" : "m"; }
inline const char *speedUnit() { return imperial ? "mph" : "m/s"; }

// Convert a scalar or space-separated dimensions, rejecting invalid input.
inline std::string scaled(const std::string &text, double factor)
{
    if (factor == 1)
        return text;
    std::istringstream in(text);
    std::ostringstream out;
    out << std::setprecision(15);
    double x;
    bool first = true;
    while (!(in >> std::ws).eof())
    {
        if (!(in >> x))
            throw std::runtime_error("Expected numeric measurements separated by spaces.");
        if (!first)
            out << ' ';
        out << x * factor;
        first = false;
    }
    return out.str();
}
}
