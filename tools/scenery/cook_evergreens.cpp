// Optional offline texture import for Sim2027. Input is six keyed RGBA tree cards.
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <vector>
#include <wincodec.h>
#include <windows.h>
#include <wrl/client.h>
using Microsoft::WRL::ComPtr;
using namespace std;
void check(HRESULT result)
{
    if (FAILED(result))
        throw runtime_error("WIC import failed " + to_string(result));
}
struct Pixel
{
    unsigned char r, g, b, a;
};
// Filter premultiplied colors in linear space to keep transparent edges clean.
vector<Pixel> reduce(const vector<Pixel> &src, int w, int h)
{
    vector<Pixel> dst(w * h / 4);
    float linear[256];
    for (int i = 0; i < 256; i++)
        linear[i] = pow(i / 255.f, 2.2f);
    for (int y = 0; y < h; y += 2)
        for (int x = 0; x < w; x += 2)
        {
            float r = 0, g = 0, b = 0, a = 0;
            for (int j : {0, 1})
                for (int i : {0, 1})
                {
                    auto p = src[(y + j) * w + x + i];
                    r += linear[p.r] * p.a;
                    g += linear[p.g] * p.a;
                    b += linear[p.b] * p.a;
                    a += p.a;
                }
            auto encode = [&](float c) {
                return static_cast<unsigned char>(a ? roundf(255 * pow(c / a, 1.f / 2.2f)) : 0);
            };
            dst[y / 2 * (w / 2) + x / 2] = {encode(r), encode(g), encode(b), static_cast<unsigned char>((a + 2) / 4)};
        }
    return dst;
}
int wmain(int argc, wchar_t **argv)
try
{
    if (argc != 3)
        throw runtime_error("Expected source directory and destination file");
    check(CoInitializeEx(nullptr, COINIT_MULTITHREADED));
    ComPtr<IWICImagingFactory> factory;
    check(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&factory)));
    int width = 768, height = 1024;
    vector<Pixel> atlas(width * height);
    for (int n = 0; n < 6; n++)
    {
        auto src = filesystem::path(argv[1]) / (wstring(L"evergreen_") + wchar_t('f' + n) + L"_1024x2048.png");
        ComPtr<IWICBitmapDecoder> decoder;
        check(factory->CreateDecoderFromFilename(src.c_str(), nullptr, GENERIC_READ, WICDecodeMetadataCacheOnLoad,
                                                 &decoder));
        ComPtr<IWICBitmapFrameDecode> frame;
        check(decoder->GetFrame(0, &frame));
        UINT w, h;
        check(frame->GetSize(&w, &h));
        if (w != 1024 || h != 2048)
            throw runtime_error("Unexpected evergreen dimensions");
        ComPtr<IWICBitmapSource> rgba;
        check(WICConvertBitmapSource(GUID_WICPixelFormat32bppRGBA, frame.Get(), &rgba));
        vector<Pixel> pixels(w * h);
        check(rgba->CopyPixels(nullptr, w * 4, w * h * 4, reinterpret_cast<BYTE *>(pixels.data())));
        auto tile = reduce(reduce(pixels, w, h), w / 2, h / 2);
        for (int y = 0; y < 512; y++)
            copy_n(tile.data() + y * 256, 256, atlas.data() + (y + n / 3 * 512) * width + n % 3 * 256);
    }
    ofstream out(filesystem::path(argv[2]), ios::binary);
    for (int i = 0; i < 8; i++)
    {
        out.write(reinterpret_cast<const char *>(atlas.data()), atlas.size() * sizeof(Pixel));
        atlas = reduce(atlas, width, height);
        width /= 2;
        height /= 2;
    }
    out.close();
    if (!out)
        throw runtime_error("Cannot write atlas");
    factory.Reset();
    CoUninitialize();
    return 0;
}
catch (const exception &e)
{
    cerr << e.what() << endl;
    return 1;
}
