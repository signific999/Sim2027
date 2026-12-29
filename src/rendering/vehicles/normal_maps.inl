// Included in Baker. Store the two signed tangent axes as linear UNORM.
// BC5 consists of two independent BC4 endpoint/index blocks per 4x4 texels.
static void writeNormals(ostream &out, const vector<BYTE> &pixels, UINT w, UINT h, bool bc5, bool invertGreen)
{
    vector<BYTE> data(bc5 ? ((w+3)/4)*((h+3)/4)*16 : w*h*2);
    BYTE *dst = data.data();
    auto sample = [&](UINT x, UINT y, int axis) {
        int value = pixels[4*(min(y,h-1)*w+min(x,w-1))+axis];
        return axis && invertGreen ? 255-value : value;
    };
    if (!bc5)
    {
        for (UINT y=0; y<h; ++y)
            for (UINT x=0; x<w; ++x)
                for (int axis : {0,1})
                    *dst++ = BYTE(sample(x,y,axis));
    }
    else
        for (UINT y=0; y<h; y+=4)
            for (UINT x=0; x<w; x+=4)
                for (int axis : {0,1})
                {
                    int block[16], lo=255, hi=0;
                    for (int i=0; i<16; ++i)
                    {
                        int v = block[i] = sample(x+i%4,y+i/4,axis);
                        lo=min(lo,v);
                        hi=max(hi,v);
                    }
                    *dst++=BYTE(hi);
                    *dst++=BYTE(lo);
                    uint64_t bits=0;
                    if (hi!=lo)
                        for (int i=0; i<16; ++i)
                        {
                            int step=((hi-block[i])*7+(hi-lo)/2)/(hi-lo);
                            int code=step==0 ? 0 : step==7 ? 1 : step+1;
                            bits |= uint64_t(code) << (3*i);
                        }
                    memcpy(dst,&bits,6);
                    dst+=6;
                }
    out.write(reinterpret_cast<const char *>(data.data()),data.size());
}
static wstring lowerStem(const fs::path &path)
{
    auto name=path.stem().wstring();
    for (auto &c:name) c=towlower(c);
    return name;
}
static fs::path companion(const fs::path &color)
{
    auto stem=lowerStem(color);
    for (wstring suffix : {L"_basecolor",L"_diffuse",L"_col",L"_d"})
        if (stem.ends_with(suffix))
        {
            stem.resize(stem.size()-suffix.size());
            break;
        }
    if (stem.empty()) return {};
    for (auto suffix : {L"_nrm",L"_normal",L"_n",L"_normalgl",L"_normaldx",L"_normal_gl",L"_normal_dx"})
        for (auto ext : {color.extension(),fs::path(".png"),fs::path(".jpg"),fs::path(".bmp")})
        {
            auto path=color.parent_path()/(stem+suffix+ext.wstring());
            if (fs::is_regular_file(path)) return path;
        }
    return {};
}
static fs::path localTexture(ufbx_texture *t, const fs::path &file)
{
    if (!t) return {};
    auto image=fs::u8path(t->relative_filename.length ? t->relative_filename.data : t->filename.data).filename();
    if (image.empty() || image.has_root_path() || image.wstring().find(L':')!=wstring::npos) return {};
    auto dir=file.parent_path();
    for (auto d : {dir/(file.stem().wstring()+L".fbm"),dir,dir/"textures",dir/"textures"/"Interior"})
        for (auto ext : {image.extension(),fs::path(".png"),fs::path("._jpg")})
        {
            auto path=d/image;
            path.replace_extension(ext);
            if (fs::is_regular_file(path)) return path;
        }
    cerr << "Missing local texture " << image << " in " << file << endl;
    return {};
}
