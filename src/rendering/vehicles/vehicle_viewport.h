#pragma once
namespace fleet
{
struct VehicleViewport
{
    GPU gpu;
    Resource target, readback;
    D3D12_PLACED_SUBRESOURCE_FOOTPRINT fp{};
    int width = 0, height = 0;
    double lens = 1;
    double yaw = -.77, elevation = .34, distance = 10, radius = 3, focal = 1, sunYaw = -.6, sunAlt = .88;
    V center, eye, right, up, forward;
    bool shadows = true;
    vector<unsigned char> pixels;
    void reset(double size)
    {
        radius = size;
        center = {};
        yaw = -.77;
        elevation = .34;
        distance = radius * 2.55;
    }
    void basis()
    {
        V outward{cos(yaw) * cos(elevation), sin(yaw) * cos(elevation), sin(elevation)};
        eye = center + outward * distance;
        forward = outward * (-1);
        right = {-sin(yaw), cos(yaw), 0};
        up = right.cross(forward);
        focal = height * 1.17 * lens;
    }
    template <class Draw> void renderFrame(Draw draw, int w, int h)
    {
        if (!gpu.dev)
        {
            gpu.init();
            gpu.density.fill(0);
            gpu.studio = true;
            gpu.pipeline();
            // pipeline() selects RGBA. GDI consumes BGRA pixels.
            gpu.selectOutput(DXGI_FORMAT_B8G8R8A8_UNORM, false);
        }
        if (width != w || height != h || !target)
        {
            width = w;
            height = h;
            D3D12_RESOURCE_DESC desc = {D3D12_RESOURCE_DIMENSION_TEXTURE2D,
                                        0,
                                        UINT64(w),
                                        UINT(h),
                                        1,
                                        1,
                                        gpu.format,
                                        {1, 0},
                                        D3D12_TEXTURE_LAYOUT_UNKNOWN,
                                        D3D12_RESOURCE_FLAG_ALLOW_RENDER_TARGET};
            target = gpu.make(desc, D3D12_RESOURCE_STATE_COMMON);
            UINT64 bytes;
            gpu.dev->GetCopyableFootprints(&desc, 0, 1, 0, &fp, nullptr, nullptr, &bytes);
            readback = gpu.buffer(bytes, true);
            pixels.resize(size_t(w) * h * 4);
        }
        basis();
        auto pack = [](V a) { return XMFLOAT4(float(a.x), float(a.z), float(a.y), 0); };
        Frame f{};
        f.right = pack(right);
        f.up = pack(up);
        f.forward = pack(forward);
        float x = float(w / (2 * focal)), y = float(h / (2 * focal));
        f.frustum = {-x, x, -y, y};
        f.sun = pack({cos(sunYaw) * cos(sunAlt), sin(sunYaw) * cos(sunAlt), sin(sunAlt)});
        f.patch.z = 1.f;
        gpu.shadowsEnabled = shadows;
        gpu.beginObjects();
        draw();
        auto bounds = pack(eye * (-1));
        bounds.w = float(radius * 1.05);
        gpu.focusVehicle(bounds, 0, 0, false);
        gpu.render(target.Get(), f);
        D3D12_TEXTURE_COPY_LOCATION to = {readback.Get(), D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT};
        to.PlacedFootprint = fp;
        D3D12_TEXTURE_COPY_LOCATION from = {target.Get(), D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX};
        gpu.begin();
        gpu.barrier(target.Get(), D3D12_RESOURCE_STATE_COMMON, D3D12_RESOURCE_STATE_COPY_SOURCE);
        gpu.list->CopyTextureRegion(&to, 0, 0, 0, &from, nullptr);
        gpu.barrier(target.Get(), D3D12_RESOURCE_STATE_COPY_SOURCE, D3D12_RESOURCE_STATE_COMMON);
        gpu.finish();
        BYTE *src;
        DX(readback->Map(0, nullptr, (void **)&src));
        for (int j = 0; j < h; j++)
            memcpy(pixels.data() + size_t(j) * w * 4, src + size_t(j) * fp.Footprint.RowPitch, w * 4);
        readback->Unmap(0, nullptr);
    }
};
} // namespace fleet
