#pragma once
#include <windows.h>
#include <filesystem>
#include <shellapi.h>
inline void openFlightLab(HWND owner, const std::filesystem::path &vehicle)
{
    wchar_t path[32768]{};
    GetModuleFileNameW(nullptr, path, 32768);
    auto exe = std::filesystem::path(path).parent_path() / L"FlightLab.exe";
    std::wstring args = L"--open \"" + vehicle.wstring() + L"\"";
    if (INT_PTR(ShellExecuteW(owner, L"open", exe.c_str(), args.c_str(), nullptr, SW_SHOWNORMAL)) <= 32)
        MessageBoxW(owner, L"Build the FlightLab target in this configuration first.", L"FlightLab", MB_ICONWARNING);
}
