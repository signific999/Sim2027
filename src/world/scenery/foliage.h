#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <fstream>
#include <random>
#include <vector>

// Five optional 256-square RGBA8 sRGB tiles, packed from slot 3 to 7.
// Keep the original procedural slots as a fallback for older installations.
inline bool loadUndergrowth(std::vector<unsigned char>& pixels, const char* path)
{
    constexpr size_t side = 256, row = side * 4, bytes = side * row;
    std::ifstream in(path, std::ios::binary | std::ios::ate);
    if (!in || in.tellg() != std::streamoff(5 * bytes) || pixels.size() != 8 * bytes)
        return false;
    std::vector<unsigned char> src(5 * bytes);
    in.seekg(0);
    if (!in.read(reinterpret_cast<char*>(src.data()), src.size()))
        return false;
    for (size_t k = 0; k < 5; ++k)
    {
        size_t opaque = 0;
        for (size_t p = k * bytes + 3; p < (k + 1) * bytes; p += 4)
            opaque += src[p] > 64;
        if (opaque < 256 || opaque > side * side * 9 / 10)
            return false;
    }
    for (size_t k = 0; k < 5; ++k)
        for (size_t y = 0; y < side; ++y)
            std::copy_n(src.data() + k * bytes + y * row, row,
                        pixels.data() + (4 * y + (k == 0 ? 3 : 4 * side + k - 1)) * row);
    return true;
}

// Four columns by two rows with alpha-aware mipmaps.
inline std::vector<unsigned char> foliageAtlas()
{
    constexpr int tile = 256;
    std::vector<unsigned char> pixels(4 * tile * tile * 4);
    std::mt19937 rng(2027);
    auto random = [&]() { return double(rng()) / 4294967296.; };
    // Build the three original companion tiles in the same RNG sequence.
    // The final pass repurposes slot zero (whole conifers use the photo atlas).
    for (int pass = 0; pass <= 4; ++pass)
    {
        int kind=pass%4;
        auto dab = [&](double x, double y, double r, double shade, bool wood = false) {
            for (int j = int(y - r); j <= y + r; j++)
                for (int i = int(x - r); i <= x + r; i++)
                {
                    if (i < 1 || i >= tile - 1 || j < 1 || j >= tile || (i - x) * (i - x) + (j - y) * (j - y) > r * r)
                        continue;
                    auto p = &pixels[4 * ((255 - j) * 1024 + kind * tile + i)];
                    // The bough shader also tints the wood. Keep exposed
                    // twigs muted so the red channel cannot glow in shade.
                    if (pass == 4 && wood)
                        shade *= .54;
                    p[0] = static_cast<unsigned char>(shade * (wood ? 118 : kind == 2 ? 139 : kind == 1 ? 86 : 53));
                    p[1] = static_cast<unsigned char>(shade * (wood ? 87 : kind == 2 ? 146 : kind == 1 ? 117 : 86));
                    p[2] = static_cast<unsigned char>(shade * (wood ? 64 : kind == 2 ? 107 : kind == 1 ? 48 : 59));
                    p[3] = 255;
                }
        };
        auto twig = [&](double x, double y, double a, double b, double r) {
            int n = int(hypot(a - x, b - y)) + 1;
            for (int j = 0; j <= n; j++)
            {
                double t = double(j) / n;
                dab(x + (a - x) * t, y + (b - y) * t, r * (1 - .6 * t), .74 + .22 * random(), true);
            }
        };
        if (pass == 4)
        {
            // A bough attached at (128,0). Alternate longer and shorter
            // secondary shoots, then grow lit fans along both sides of each.
            // Intensity is modulated by the parent tree's photographic tint.
            for(int j=0;j<tile;j++)
                std::fill_n(&pixels[4*1024*j],tile*4,0);
            // Keep the stem sparse near its socket. Branchlets get shorter
            // toward the terminal bud, with irregular gaps for the sky.
            twig(128,0,128,247,2.9);
            for (int j=0;j<24;++j)
            {
                const double side=j%2?-1.:1., y=26+j*8.9+random()*8;
                const double spread=(.46+.54*random())*pow(1-y/256,.56);
                const double dx=side*111*spread, dy=13+random()*63*spread;
                twig(128,y,128+dx,y+dy,1.1);
                const double light=.54+.62*random()+.15*y/256;
                const int buds=int(hypot(dx,dy)/4);
                for (int k=0;k<=buds;++k)
                {
                    const double t=(k+random()*.6)/(buds+.6), x=128+dx*t, h=y+dy*t;
                    const double a=(k%2?-.61:1.26)+1.06*(random()-.5);
                    const double len=(.24+.76*random())*std::min(28.*spread+15,249.-h);
                    const double tx=side*len*sin(a), ty=len*cos(a);
                    const double tone=light*(.69+.68*random());
                    for (int n=0;n<int(len*1.65);++n)
                    {
                        const double f=n/(len*1.65), w=(n%2?1.:-1.)*(1.5+random()*4.1)*(1-f*.56);
                        const double l=tone*(.53+.94*f+.48*random());
                        const double ex=x+tx*f, ey=h+ty*f;
                        for (int b=0;b<6;++b)
                            dab(ex+w*b*.2,ey+b*.76,.78,std::min(2.9,l*(.68+.09*b)));
                    }
                }
            }
            for(int j=0;j<12;++j)
                dab(128+random()*5-2.5,244+random()*8,1.35,.91+random());
            continue;
        }
        if (kind == 3)
        {
            // A single spray of needles for the near evergreen branches.
            twig(128, 0, 128, 247, 4);
            for (int j = 0; j < 110; j++)
            {
                double y = 15 + j * 1.85, side = j % 2 ? -1. : 1.;
                double length = (1 - y / 260) * 115 * (.55 + .45 * random());
                double reach = 20 + random() * 26;
                twig(128, y, 128 + side * length, y + reach, 1.8);
                for (int k = 0; k < 115; k++)
                {
                    double t = random();
                    dab(128 + side * (t * length + random() * 9), y + t * reach + random() * 19, 1 + random() * 2.7,
                        .57 + random() * .64);
                }
            }
            continue;
        }
        if (kind != 2)
            twig(128, 0, 128, 249, kind == 1 ? 6 : 4);
        for (int j = 0; j < 540; j++)
        {
            double t = random(), angle = random() * 6.2831853;
            double x, y;
            if (kind == 1 || kind == 2)
            {
                x = 128 + cos(angle) * sqrt(t) * 107;
                y = (kind == 1 ? 157 : 119) + sin(angle) * sqrt(t) * (kind == 1 ? 81 : 103);
                if (j < 90)
                    twig(128, kind == 1 ? 53 : 0, x, y, kind == 1 ? 1.7 : .92);
            }
            else
            {
                y = 55 + 185 * t;
                double side = random() > .5 ? 1 : -1;
                x = 128 + side * (6 + 103 * (1 - t)) * sqrt(random());
                y += sin(t * 59) * 9 - abs(x - 128) * .16;
                if (j < 100)
                    twig(128, y + 9, x, y, 1);
            }
            double shade = .42 + .33 * random() + .32 * y / 255;
            for (int k = 0; k < 28; k++)
            {
                double a = random() * 6.2831853, d = random() * (kind == 2 ? 19 : 13);
                dab(x + d * cos(a), y + d * sin(a), .8 + random() * (kind == 2 ? 1.85 : 3.0),
                    shade * (.72 + .43 * random()));
            }
        }
    }
    pixels.resize(8 * tile * tile * 4);
    std::ifstream tree("scenarios/broadleaf.rgba", std::ios::binary | std::ios::ate);
    constexpr int tileBytes = tile * tile * 4;
    if (tree && tree.tellg() == std::streamoff(tileBytes))
    {
        std::vector<unsigned char> photo(tileBytes);
        tree.seekg(0);
        if (tree.read(reinterpret_cast<char*>(photo.data()), tileBytes))
        {
            int opaque = 0;
            for (int i = 3; i < tileBytes; i += 4)
                opaque += photo[i] > 64;
            if (opaque > 256 && opaque < tile * tile * 9 / 10)
                for (int y = 0; y < tile; ++y)
                    std::copy_n(photo.data() + y * tile * 4, tile * 4, pixels.data() + (4 * y + 1) * tile * 4);
        }
    }
    if (!loadUndergrowth(pixels, "scenarios/undergrowth.rgba"))
    {
        // Brush for fallen litter and ground clumps, sprays for leafy fronds.
        for (int y = 0; y < tile; ++y)
            for (int x = 0; x < 4; ++x)
                std::copy_n(pixels.data() + (4 * y + (x < 2 ? 2 : 3)) * tile * 4, tile * 4,
                            pixels.data() + (4 * (tile + y) + x) * tile * 4);
    }
    size_t previous = 0;
    for (int w = 512; w >= 4; w /= 2)
    {
        size_t offset = pixels.size();
        pixels.resize(offset + 2 * w * w);
        for (int y = 0; y < w / 2; y++)
            for (int x = 0; x < w; x++)
            {
                unsigned sums[4]{};
                for (int j = 0; j < 2; j++)
                    for (int i = 0; i < 2; i++)
                    {
                        auto p = &pixels[previous + 4 * ((2 * y + j) * 2 * w + 2 * x + i)];
                        for (int k = 0; k < 3; k++)
                            sums[k] += p[k] * p[3];
                        sums[3] += p[3];
                    }
                auto p = &pixels[offset + 4 * (w * y + x)];
                if (sums[3])
                    for (int k = 0; k < 3; k++)
                        p[k] = static_cast<unsigned char>(sums[k] / sums[3]);
                p[3] = static_cast<unsigned char>(sums[3] / 4);
            }
        previous = offset;
    }
    return pixels;
}
