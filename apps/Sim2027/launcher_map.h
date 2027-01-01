#pragma once
#include "src/planetary/earth_tiles.h"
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
// Prepare only layers touching the orthographic viewport. ET01 stores
// north-first 512-pixel interiors with a four-pixel gutter at full size.
class RegionalPreview
{
    struct Layer {
        const planet::earth::TileLayer *tile;
        double xScale, yScale, opacity, lod;
        int last = -1;
        const BYTE *page = nullptr;
    };
    vector<Layer> visible;
    static double fade(double x)
    {
        x = clamp(x, 0., 1.);
        return x*x*(3-2*x);
    }
    static void filter(const BYTE *page, int level, double x, double y, double weight, double *sum)
    {
        constexpr int offsets[] = {0, 520*520*4, (520*520+260*260)*4};
        int width = planet::earth::tileWidth >> level;
        double u = (4+x)/(1<<level)-.5, v = (4+y)/(1<<level)-.5;
        auto p = page + offsets[level] + 4*(int(v)*width+int(u));
        u -= int(u);
        v -= int(v);
        // Weight colour by coverage before interpolation to avoid nodata fringes.
        auto tap = [&](const BYTE *q, double w) {
            double a = w*weight*q[3]/255.;
            for(int c=0;c<3;++c)sum[c] += a*q[c];
            sum[3] += a;
        };
        tap(p,(1-u)*(1-v)); tap(p+4,u*(1-v));
        tap(p+4*width,(1-u)*v); tap(p+4*width+4,u*v);
    }
public:
    void prepare(const planet::earth::TileCatalog &catalog, double lon, double lat, double scale, int side)
    {
        visible.clear();
        constexpr double degrees = 180./3.141592653589793;
        double radius = asin(min(1.,side*.707107/scale))*degrees;
        double longitudeRadius = abs(lat)+radius>=90 ? 180 :
            asin(min(1.,sin(radius/degrees)/cos(lat/degrees)))*degrees;
        for(auto it=catalog.layers.rbegin();it!=catalog.layers.rend();++it){
            auto &a=*it;
            if(lat-radius>a.north || lat+radius<a.north-a.spanY ||
               abs(remainder(lon-a.west-a.spanX*.5,360.))>longitudeRadius+a.spanX*.5)continue;
            double sx=a.columns*512./a.spanX, sy=a.rows*512./a.spanY;
            double footprint=max(sy,sx/max(.001,cos(lat/degrees)))*degrees/scale;
            // Fade in before the coarsest mip covers one screen pixel.
            double opacity=fade((24.-footprint)/18.);
            if(opacity>0)visible.push_back({&a,sx,sy,opacity,clamp(log2(footprint),0.,2.)});
        }
    }
    bool sample(double lon,double lat,double *sum)
    {
        for(auto &l:visible){
            auto &a=*l.tile;
            double x=(lon-a.west)*l.xScale, y=(a.north-lat)*l.yScale;
            if(!(x>=0 && y>=0 && x<512*a.columns && y<512*a.rows))continue;
            double edge=min({x,y,512*a.columns-x,512*a.rows-y});
            double w=(1-sum[3])*l.opacity*fade(edge/32.);
            if(w<=0)continue;
            int col=int(x)/512,row=int(y)/512,key=row*a.columns+col;
            // Cache one mapped page pointer per visible layer, no pixel copies.
            if(l.last!=key){
                l.last=key;
                l.page=reinterpret_cast<const BYTE*>(a.asset->data()+52+key*planet::earth::tileBytes);
            }
            int level=int(l.lod);
            double t=l.lod-level;
            x-=col*512; y-=row*512;
            filter(l.page,level,x,y,w*(1-t),sum);
            if(t>0)filter(l.page,level+1,x,y,w*t,sum);
            if(sum[3]>=.999999)break;
        }
        return sum[3]>0;
    }
};

struct Atlas
{
    Raster earth{L"data/earth.rgba"}, west{L"data/west.rgba"}, basin{L"data/basin.rgba"}, valley{L"data/slc.rgba"},
        airport{L"data/aerial.rgba"}, provo{L"data/provo.bc7"}, islands{L"data/hawaii/satellite.bc7"}, fields{L"data/hawaii/airports.bc7"};
    RegionalPreview regional;
    const BYTE *sample(double u, double v, double zoom, BYTE *rgb)
    {
        double sum[4]{};
        if(!regional.sample(u*360-180,90-v*180,sum))return base(u,v,zoom,rgb);
        auto background=sum[3]<.999999 ? base(u,v,zoom,rgb) : nullptr;
        for(int c=0;c<3;++c)
            rgb[c]=BYTE(clamp(sum[c]+(background?(1-sum[3])*background[c]:0.)+.5,0.,255.));
        return rgb;
    }
    const BYTE *base(double u, double v, double zoom, BYTE *rgb) const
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
