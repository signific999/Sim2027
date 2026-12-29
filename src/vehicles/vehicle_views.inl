// Render small rear-facing views with the current world, light and shadow buffers.
// Only fixed screens reuse the first eye in VR. Exclude the driver mesh to avoid feedback.
if (eyeFeeds.enabled)
{
    for (int i = 0; i < 6; i++)
    {
        auto &camera = eyeFeeds.views[i];
        if (!camera.width || (reuseStereoShadows && !camera.mirrorVR))
            continue;
        auto view = color, depthView = z;
        view.ptr += (1 + i) * dev->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_RTV);
        depthView.ptr += (4 + i) * dev->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_DSV);
        auto &image = feedImages[i];
        if (!image || image->GetDesc().Width != camera.width || image->GetDesc().Height != camera.height)
        {
            D3D12_RESOURCE_DESC desc = {D3D12_RESOURCE_DIMENSION_TEXTURE2D,
                                        0,
                                        camera.width,
                                        camera.height,
                                        1,
                                        1,
                                        sceneFormat,
                                        {1, 0},
                                        D3D12_TEXTURE_LAYOUT_UNKNOWN,
                                        D3D12_RESOURCE_FLAG_ALLOW_RENDER_TARGET};
            image = make(desc, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE);
            dev->CreateRenderTargetView(image.Get(), nullptr, view);
            auto handle = srv->GetCPUDescriptorHandleForHeapStart();
            handle.ptr += (79 + i) * dev->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV);
            dev->CreateShaderResourceView(image.Get(), nullptr, handle);
            desc.Format = DXGI_FORMAT_D32_FLOAT;
            desc.Flags = D3D12_RESOURCE_FLAG_ALLOW_DEPTH_STENCIL;
            feedDepth[i] = make(desc, D3D12_RESOURCE_STATE_DEPTH_WRITE);
            dev->CreateDepthStencilView(feedDepth[i].Get(), nullptr, depthView);
        }
        barrier(image.Get(), D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE, D3D12_RESOURCE_STATE_RENDER_TARGET);
        list->OMSetRenderTargets(1, &view, false, &depthView);
        list->ClearDepthStencilView(depthView, D3D12_CLEAR_FLAG_DEPTH, 0, 0, 0, nullptr);
        D3D12_VIEWPORT area{0, 0, float(camera.width), float(camera.height), 0, 1};
        D3D12_RECT clip{0, 0, LONG(camera.width), LONG(camera.height)};
        list->RSSetViewports(1, &area);
        list->RSSetScissorRects(1, &clip);
        Frame rear = frame;
        rear.right = camera.right;
        rear.forward = camera.forward;
        rear.up = camera.up;
        rear.frustum = camera.frustum;
        list->SetGraphicsRoot32BitConstants(0, frameWords, &rear, 0);
        drawWorld(true,rear,float(camera.width),float(camera.height));
        barrier(image.Get(), D3D12_RESOURCE_STATE_RENDER_TARGET, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE);
    }
    list->OMSetRenderTargets(1, &color, false, &z);
    list->RSSetViewports(1, &vp);
    list->RSSetScissorRects(1, &rect);
    list->SetGraphicsRoot32BitConstants(0, frameWords, &frame, 0);
}
