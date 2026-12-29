#pragma once
#include <array>
#include <cmath>
#include <random>
#include <vector>

// Four cutout silhouettes with baked branch shading and alpha-aware mips.
// Regenerated deterministically at startup. No external art dependency.
inline std::vector<unsigned char> foliageAtlas()
{
    constexpr int tile = 256;
    std::vector<unsigned char> pixels(4 * tile * tile * 4);
    std::mt19937 rng(2027);
    auto random = [&]() { return double(rng()) / 4294967296.; };
    for (int kind = 0; kind < 4; ++kind)
    {
        auto dab = [&](double x, double y, double r, double shade, bool wood = false) {
            for (int j = int(y - r); j <= y + r; j++)
                for (int i = int(x - r); i <= x + r; i++)
                {
                    if (i < 1 || i >= tile - 1 || j < 1 || j >= tile || (i - x) * (i - x) + (j - y) * (j - y) > r * r)
                        continue;
                    auto p = &pixels[4 * ((255 - j) * 1024 + kind * tile + i)];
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
    size_t previous = 0;
    for (int w = 512; w >= 4; w /= 2)
    {
        size_t offset = pixels.size();
        pixels.resize(offset + w * w);
        for (int y = 0; y < w / 4; y++)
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
