#pragma once
namespace launcher
{
// Map the existing scenery read-only so an airport view touches only nearby pages.
struct Raster
{
    const BYTE *data = nullptr;
    size_t bytes = 0;
    Raster(const Raster &) = delete;
    explicit Raster(const wchar_t *path)
    {
        HANDLE file =
            CreateFileW(path, GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
        if (file == INVALID_HANDLE_VALUE)
            return;
        LARGE_INTEGER length{};
        if (GetFileSizeEx(file, &length))
            bytes = size_t(length.QuadPart);
        HANDLE mapping = CreateFileMappingW(file, nullptr, PAGE_READONLY, 0, 0, nullptr);
        CloseHandle(file);
        if (mapping)
        {
            data = (const BYTE *)MapViewOfFile(mapping, FILE_MAP_READ, 0, 0, 0);
            CloseHandle(mapping);
        }
    }
    ~Raster()
    {
        if (data)
            UnmapViewOfFile(data);
    }
    const BYTE *rgba(double u, double v, int w, int h) const
    {
        if (!data || u < 0 || v < 0 || u >= 1 || v >= 1 || bytes < size_t(w) * h * 4)
            return nullptr;
        return data + 4 * (int(v * h) * w + int(u * w));
    }
    // hawaii.py uses the ultrafast BC7 encoder (mode 6). Each slice stores its own mip chain.
    bool island(double u, double v, int slice, int size, int levels, BYTE *rgb, int height=0) const
    {
        if (!data || slice < 0 || u < 0 || u >= 1 || v < 0 || v >= 1)
            return false;
        if(!height)height=size;
        int x = int(u * size), y = int(v * height);
        size_t stride = 0;
        for (int i = 0; i < levels; i++)
            stride += size_t(size >> i) * (height >> i);
        size_t offset = stride * slice + 16 * ((y / 4) * (size / 4) + x / 4);
        if (offset + 16 > bytes)
            return false;
        uint64_t lo, hi;
        memcpy(&lo, data + offset, 8);
        memcpy(&hi, data + offset + 8, 8);
        if ((lo & 127) != 64)
            return false;
        int k = (y % 4) * 4 + x % 4;
        constexpr int weights[] = {0, 4, 9, 13, 17, 21, 26, 30, 34, 38, 43, 47, 51, 55, 60, 64};
        int weight = weights[k ? ((hi >> (4 * k)) & 15) : ((hi >> 1) & 7)];
        for (int c = 0; c < 3; c++)
        {
            int a = int((lo >> (7 + 14 * c)) & 127) * 2 + int(lo >> 63);
            int b = int((lo >> (14 + 14 * c)) & 127) * 2 + int(hi & 1);
            rgb[c] = BYTE((a * (64 - weight) + b * weight + 32) / 64);
        }
        return true;
    }
};
struct Atlas
{
    Raster earth{L"data/earth.rgba"}, west{L"data/west.rgba"}, basin{L"data/basin.rgba"}, valley{L"data/slc.rgba"},
        airport{L"data/aerial.rgba"}, provo{L"data/provo.bc7"}, islands{L"data/hawaii/satellite.bc7"}, fields{L"data/hawaii/airports.bc7"};
    const BYTE *sample(double u, double v, double zoom, BYTE *rgb) const
    {
        double x = u * 360 - 180, y = 90 - v * 180;
        if (x > -122 && x < -102 && y > 30 && y < 50)
        {
            if (zoom > 400)
                if (auto p = airport.rgba((x + 111.999) / .116, (40.811 - y) / .060, 16384, 11264))
                    return p;
            if (zoom > 400)
                if (provo.island((x + 111.746) / .116, (40.256 - y) / .060, 0, 16384, 9, rgb, 11264))
                    return rgb;
            if (zoom > 65)
                if (auto p = valley.rgba((x + 112.5) / 1.25, (41 - y) / .95, 12288, 10240))
                    return p;
            if (zoom > 24)
                if (auto p = basin.rgba((x + 113.25) / 2.25, (41.5 - y) / 1.75, 4096, 4096))
                    return p;
            if (auto p = west.rgba((x + 122) / 20, (50 - y) / 20, 4800, 4800))
                return p;
        }
        if (x < -154 && y > 18 && y <= 30 && zoom > 18)
        {
            constexpr double centers[][2] = {{-156.4305, 20.8986}, {-157.922, 21.316}, {-159.339, 21.976},
                                             {-156.046, 19.739},   {-155.049, 19.721}, {-157.096, 21.153},
                                             {-156.951, 20.785}};
            if (zoom > 400)
                for (int i = 0; i < 7; i++)
                    if (fields.island(.5 + (x - centers[i][0]) / (i == 1 ? .0625 : .044),
                                      .5 + (centers[i][1] - y) / .044, i, 8192, 10, rgb))
                        return rgb;
            int page = HawaiianIslands::page(x, y);
            double s = (x + 180) * 12, t = (30 - y) * 12;
            if (page && islands.island(((s - floor(s)) * 1000 + 12) / 1024, ((t - floor(t)) * 1000 + 12) / 1024,
                                       page - 1, 1024, 8, rgb))
                return rgb;
        }
        return earth.rgba(u, v, 10800, 5400);
    }
};
} // namespace launcher
