#pragma once
#include <cmath>
#include <cstdint>
#include <windows.h>

namespace telemetry
{
constexpr unsigned capacity = 256;
struct Vehicle
{
    char id[96], type[96];
    int body;
    double lon, lat, alt, heading, speed;
};
struct Snapshot
{
    DWORD pid;
    ULONGLONG timestamp, sequence;
    unsigned count, total;
    int player;
    double hour;
    Vehicle vehicles[capacity];
};
// Only fixed-size values cross the process boundary. A busy reader costs the
// producer one skipped sample, never a wait in the simulation loop.
struct Channel
{
    HANDLE guard = nullptr, mapping = nullptr, owner = nullptr;
    Snapshot *view = nullptr;
    Channel() = default;
    Channel(const Channel &) = delete;
    ~Channel()
    {
        if (view)
            UnmapViewOfFile(view);
        if (mapping)
            CloseHandle(mapping);
        if (guard)
            CloseHandle(guard);
        if (owner)
            CloseHandle(owner);
    }
    void open(bool writer)
    {
        if (writer)
        {
            owner = CreateMutexA(nullptr, FALSE, "Local\\Sim2027.Live.Owner.1");
            if (!owner || GetLastError() == ERROR_ALREADY_EXISTS)
            {
                if (owner)
                    CloseHandle(owner);
                owner = nullptr;
                return;
            }
        }
        guard = CreateMutexA(nullptr, FALSE, "Local\\Sim2027.Live.Guard.1");
        mapping = CreateFileMappingA(INVALID_HANDLE_VALUE, nullptr, PAGE_READWRITE, 0, sizeof(Snapshot),
                                     "Local\\Sim2027.Live.Frame.1");
        if (mapping && guard)
            view = static_cast<Snapshot *>(
                MapViewOfFile(mapping, writer ? FILE_MAP_WRITE : FILE_MAP_READ, 0, 0, sizeof(Snapshot)));
    }
    bool acquire()
    {
        if (!view)
            return false;
        DWORD result = WaitForSingleObject(guard, 0);
        return result == WAIT_OBJECT_0 || result == WAIT_ABANDONED;
    }
    bool read(Snapshot &out)
    {
        if (!acquire())
            return false;
        bool fresh = view->timestamp && GetTickCount64() - view->timestamp < 2500 &&
                     (view->sequence != out.sequence || view->pid != out.pid) && view->count <= capacity;
        if (fresh)
            out = *view;
        ReleaseMutex(guard);
        if (!fresh)
            return false;
        for (unsigned i = 0; i < out.count; i++)
        {
            auto &u = out.vehicles[i];
            u.id[95] = u.type[95] = 0;
            if (u.body < 0 || u.body > 18 ||
                !(std::abs(u.lon) <= 360 && std::abs(u.lat) <= 90 && std::abs(u.alt) < 1e13 &&
                  std::isfinite(u.heading) && std::isfinite(u.speed)))
            {
                out = {};
                return false;
            }
        }
        return true;
    }
    ULONGLONG last = 0;
    template <class Scene> void publish(const Scene &scene, double hour)
    {
        auto now = GetTickCount64();
        if (!view || now - last < 16 || !acquire())
            return;
        last = now;
        auto &out = *view;
        out.pid = GetCurrentProcessId();
        out.timestamp = now;
        ++out.sequence;
        out.total = unsigned(scene.units.size());
        out.count = out.total < capacity ? out.total : capacity;
        out.player = scene.occupied;
        out.hour = hour;
        for (unsigned i = 0; i < out.count; i++)
        {
            auto &unit = scene.units[i];
            auto &s = *unit.sim;
            auto &u = out.vehicles[i];
            strncpy_s(u.id, unit.id.c_str(), _TRUNCATE);
            strncpy_s(u.type, s.type.c_str(), _TRUNCATE);
            auto &p = s.origin;
            auto &body = s.vehicle.body;
            auto f = body.attitude.rotate({1, 0, 0});
            u.body = int(p.planet);
            u.lon = p.lon;
            u.lat = p.lat;
            u.alt = p.alt;
            u.speed = body.velocity.length();
            u.heading = std::atan2(f.x, f.y);
        }
        ReleaseMutex(guard);
    }
};
} // namespace telemetry
