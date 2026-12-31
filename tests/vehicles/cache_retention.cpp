#include "../../src/vehicles/loading/cache_retention.h"
#include <fstream>
#include <iostream>

int main()
{
    namespace fs = std::filesystem;
    using namespace fleet::cache;
    const auto root = fs::current_path() / ("retention-test-" + std::to_string(GetCurrentProcessId()));
    if (!fs::create_directory(root)) return 1;
    auto entry = [&](const char *name, int age) {
        auto path = root / name;
        fs::create_directory(path);
        std::ofstream(path / "index.txt") << "1234";
        std::ofstream(path / "geometry.bin") << "123456";
        fs::last_write_time(path, fs::file_time_type::clock::now() - std::chrono::minutes(age));
        return path;
    };
    auto current = entry("100", 80), locked = entry("200", 70);
    auto old = entry("300", 60), next = entry("400", 50), recent = entry("500", 0);
    auto warm = entry("250", 40);
    auto staged = entry("600-22-33", 90), unknown = entry("700", 90);
    std::ofstream(unknown / "original.txt") << "preserve";
    fs::last_write_time(unknown, fs::last_write_time(old));
    auto lease = pin(locked);
    trim(current, 60);
    bool ok = lease && fs::exists(old);
    trim(current, 55);
    ok = ok && !fs::exists(old) && !fs::exists(next) && fs::exists(locked) &&
         fs::exists(warm) && fs::exists(current) && fs::exists(recent) && fs::exists(staged) &&
         fs::exists(unknown / "original.txt");
    lease.reset();
    trim(current, 20);
    ok = ok && !fs::exists(locked) && fs::exists(current) && fs::exists(recent);
    fs::remove_all(root);
    if (!ok) std::cerr << "Vehicle cache retention failed\n";
    return ok ? 0 : 1;
}
