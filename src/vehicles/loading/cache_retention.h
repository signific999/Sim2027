#pragma once
#include <windows.h>
#include <algorithm>
#include <atomic>
#include <chrono>
#include <filesystem>
#include <memory>
#include <string_view>
#include <vector>

namespace fleet::cache
{
namespace fs = std::filesystem;

// Keep the directory open without FILE_SHARE_DELETE while a rig can still
// request textures or geometry. No marker file may enter a cooked resource.
inline std::shared_ptr<void> pin(const fs::path &path)
{
    HANDLE h = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE,
                           nullptr, OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS, nullptr);
    if (h == INVALID_HANDLE_VALUE) return {};
    return {h, CloseHandle};
}

inline bool digits(std::wstring_view s)
{
    return !s.empty() && s.find_first_not_of(L"0123456789") == s.npos;
}

inline bool generated(std::wstring_view name)
{
    if (name == L"index.txt" || name == L"geometry.bin") return true;
    if (name.starts_with(L"paint") && name.ends_with(L".rgba"))
        return digits(name.substr(5, name.size()-10));
    if (name.starts_with(L"normal") && name.ends_with(L".rg"))
        return digits(name.substr(6, name.size()-9));
    return false;
}

inline bool plain(const fs::path &p)
{
    auto attr = GetFileAttributesW(p.c_str());
    return attr != INVALID_FILE_ATTRIBUTES && !(attr & FILE_ATTRIBUTE_REPARSE_POINT);
}

// Only complete, flat, numeric caches are ours. Never recurse through an
// unknown directory, staging area, junction or diagnostic backup.
inline uintmax_t measure(const fs::path &dir)
{
    uintmax_t bytes = 0;
    bool index = false, geometry = false;
    for (const auto &f : fs::directory_iterator(dir))
    {
        const auto name = f.path().filename().wstring();
        if (!generated(name) || !plain(f.path()) || !f.is_regular_file()) return 0;
        index |= name == L"index.txt";
        geometry |= name == L"geometry.bin";
        bytes += f.file_size();
    }
    return index && geometry ? bytes : 0;
}

inline void trim(const fs::path &current, uintmax_t limit = 8ull << 30) noexcept
{
    try
    {
        const auto root = current.parent_path();
        if (!plain(root) || !plain(root.parent_path())) return;
        struct Entry { fs::path path; fs::file_time_type stamp; uintmax_t bytes; };
        std::vector<Entry> entries;
        uintmax_t total = 0;
        const auto cutoff = fs::file_time_type::clock::now() - std::chrono::minutes(2);
        for (const auto &d : fs::directory_iterator(root))
        {
            if (!digits(d.path().filename().wstring()) || !plain(d.path()) || !d.is_directory()) continue;
            auto bytes = measure(d.path());
            total += bytes;
            if (bytes && d.path() != current && d.last_write_time() < cutoff)
                entries.push_back({d.path(), d.last_write_time(), bytes});
        }
        if (total <= limit) return;
        std::sort(entries.begin(), entries.end(), [](const Entry &a, const Entry &b) {
            return a.stamp < b.stamp || (a.stamp == b.stamp && a.path < b.path);
        });
        for (const auto &e : entries)
        {
            if (total <= limit - limit/4) break;
            std::error_code ec;
            if (fs::last_write_time(e.path, ec) != e.stamp || ec) continue;
            auto retired = e.path;
            retired += L".retiring-" + std::to_wstring(GetCurrentProcessId());
            // A pinned directory cannot be renamed. Claim it before deleting any file.
            if (!MoveFileW(e.path.c_str(), retired.c_str())) continue;
            if (!plain(retired) || measure(retired) != e.bytes)
            {
                MoveFileW(retired.c_str(), e.path.c_str());
                continue;
            }
            for (const auto &f : fs::directory_iterator(retired))
                if (generated(f.path().filename().wstring())) DeleteFileW(f.path().c_str());
            if (RemoveDirectoryW(retired.c_str())) total -= e.bytes;
        }
    }
    catch (const std::exception &) {} // A maintenance failure must not abort a vehicle load.
}

inline void maintain(const fs::path &current, bool baked)
{
    // Revisit deferred eviction on a later warm load, without scanning on every hit.
    static std::atomic<ULONGLONG> nextCheck{0};
    auto now = GetTickCount64();
    if (!baked && now < nextCheck.load()) return;
    nextCheck.store(now + 120000);
    trim(current);
}
}
