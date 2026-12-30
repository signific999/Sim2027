#pragma once
#include "src/rendering/d3d12/gpu.h"

// The eye queue only writes a private texture. A busy DXGI back buffer can
// delay this queue's copy, but the next eye pair never waits for it.
class VRMirror
{
    ComPtr<ID3D12CommandQueue> queue;
    ComPtr<ID3D12CommandAllocator> allocator;
    ComPtr<ID3D12GraphicsCommandList> list;
    ComPtr<ID3D12Fence> fence;
    ComPtr<IDXGISwapChain3> swap;
    Resource crop;
    UINT64 pending = 0;
    HANDLE ready = nullptr;
    bool acquired = false;

    void transition(ID3D12Resource *resource, D3D12_RESOURCE_STATES from, D3D12_RESOURCE_STATES to)
    {
        D3D12_RESOURCE_BARRIER b{};
        b.Transition = {resource, D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES, from, to};
        list->ResourceBarrier(1, &b);
    }

public:
    VRMirror() = default;
    VRMirror(const VRMirror &) = delete;
    VRMirror &operator=(const VRMirror &) = delete;
    ~VRMirror()
    {
        if (pending && fence->GetCompletedValue() < pending)
            fence->SetEventOnCompletion(pending, nullptr);
        if (ready) CloseHandle(ready);
    }

    ID3D12Resource *prepare(GPU &gpu, HWND window, UINT eyeWidth, UINT eyeHeight)
    {
        RECT rc{};
        GetClientRect(window, &rc);
        if (!rc.right || !rc.bottom || IsIconic(window)) return nullptr;
        if (pending && fence->GetCompletedValue() < pending) return nullptr;

        double scale = min(double(eyeWidth) / rc.right, double(eyeHeight) / rc.bottom);
        UINT w = max(1u, UINT(round(rc.right * scale)));
        UINT h = max(1u, UINT(round(rc.bottom * scale)));
        // An sRGB eye already contains encoded bytes. Flip buffers use UNORM.
        auto fmt = gpu.format == DXGI_FORMAT_B8G8R8A8_UNORM ? gpu.format : DXGI_FORMAT_R8G8B8A8_UNORM;
        constexpr UINT flags = DXGI_SWAP_CHAIN_FLAG_FRAME_LATENCY_WAITABLE_OBJECT;
        if (!swap)
        {
            D3D12_COMMAND_QUEUE_DESC desc{};
            DX(gpu.dev->CreateCommandQueue(&desc, IID_PPV_ARGS(&queue)));
            DX(gpu.dev->CreateCommandAllocator(desc.Type, IID_PPV_ARGS(&allocator)));
            DX(gpu.dev->CreateCommandList(0, desc.Type, allocator.Get(), nullptr, IID_PPV_ARGS(&list)));
            DX(list->Close());
            DX(gpu.dev->CreateFence(0, D3D12_FENCE_FLAG_NONE, IID_PPV_ARGS(&fence)));
            DXGI_SWAP_CHAIN_DESC1 d{w, h, fmt, FALSE, {1, 0}, DXGI_USAGE_RENDER_TARGET_OUTPUT,
                                    2, DXGI_SCALING_STRETCH, DXGI_SWAP_EFFECT_FLIP_DISCARD,
                                    DXGI_ALPHA_MODE_UNSPECIFIED, flags};
            ComPtr<IDXGISwapChain1> chain;
            DX(gpu.factory->CreateSwapChainForHwnd(queue.Get(), window, &d, nullptr, nullptr, &chain));
            DX(chain.As(&swap));
            ready = swap->GetFrameLatencyWaitableObject();
        }
        if (!acquired && ready && WaitForSingleObject(ready, 0) != WAIT_OBJECT_0) return nullptr;
        acquired = true;
        if (crop && (crop->GetDesc().Width != w || crop->GetDesc().Height != h))
        {
            DX(swap->ResizeBuffers(2, w, h, fmt, flags));
            crop.Reset();
        }
        if (!crop)
            crop = gpu.make({D3D12_RESOURCE_DIMENSION_TEXTURE2D, 0, w, h, 1, 1, fmt,
                             {1, 0}, D3D12_TEXTURE_LAYOUT_UNKNOWN, D3D12_RESOURCE_FLAG_NONE},
                            D3D12_RESOURCE_STATE_COMMON);
        return crop.Get();
    }

    // GPU::render has completed its fence and xrEndFrame has submitted both eyes.
    void present()
    {
        Resource back;
        DX(swap->GetBuffer(swap->GetCurrentBackBufferIndex(), IID_PPV_ARGS(&back)));
        DX(allocator->Reset());
        DX(list->Reset(allocator.Get(), nullptr));
        transition(crop.Get(), D3D12_RESOURCE_STATE_COMMON, D3D12_RESOURCE_STATE_COPY_SOURCE);
        transition(back.Get(), D3D12_RESOURCE_STATE_PRESENT, D3D12_RESOURCE_STATE_COPY_DEST);
        list->CopyResource(back.Get(), crop.Get());
        transition(back.Get(), D3D12_RESOURCE_STATE_COPY_DEST, D3D12_RESOURCE_STATE_PRESENT);
        transition(crop.Get(), D3D12_RESOURCE_STATE_COPY_SOURCE, D3D12_RESOURCE_STATE_COMMON);
        DX(list->Close());
        ID3D12CommandList *commands[] = {list.Get()};
        queue->ExecuteCommandLists(1, commands);
        DX(queue->Signal(fence.Get(), pending + 1));
        ++pending;
        HRESULT result = swap->Present(0, DXGI_PRESENT_DO_NOT_WAIT);
        if (result == DXGI_ERROR_WAS_STILL_DRAWING) return;
        DX(result);
        acquired = false;
    }
};
