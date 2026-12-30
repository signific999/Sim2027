#pragma once
#include "src/rendering/d3d12/gpu.h"

// A spare flip buffer keeps the compositor from holding up the render fence.
// Limit queued presents separately so input is sampled close to rendering.
class DesktopPacing
{
    HANDLE ready = nullptr;
    bool acquired = false;
    bool requested = false;
    UINT flags = 0;

public:
    DesktopPacing() = default;
    DesktopPacing(const DesktopPacing &) = delete;
    DesktopPacing &operator=(const DesktopPacing &) = delete;
    ~DesktopPacing() { reset(); }

    void reset()
    {
        if (ready) CloseHandle(ready);
        ready = nullptr;
        acquired = false;
        requested = false;
        flags = 0;
    }
    bool matches(bool paced) const { return requested == paced; }
    UINT resizeFlags() const { return flags; }

    void create(GPU &gpu, HWND window, UINT w, UINT h, bool paced, ComPtr<IDXGISwapChain3> &swap)
    {
        reset();
        // Remember the requested mode even if this display needs the fallback.
        // Retry only when changing modes or recreating the desktop window.
        requested = paced;
        DXGI_SWAP_CHAIN_DESC1 d = {w, h, gpu.format, FALSE, {1, 0}, DXGI_USAGE_RENDER_TARGET_OUTPUT,
                                   2, DXGI_SCALING_STRETCH, DXGI_SWAP_EFFECT_FLIP_DISCARD};
        ComPtr<IDXGISwapChain1> chain;
        if (paced)
        {
            auto waitable = d;
            waitable.BufferCount = 3;
            waitable.Flags = DXGI_SWAP_CHAIN_FLAG_FRAME_LATENCY_WAITABLE_OBJECT;
            if (SUCCEEDED(gpu.factory->CreateSwapChainForHwnd(gpu.queue.Get(), window, &waitable, nullptr, nullptr, &chain)))
                flags = waitable.Flags;
        }
        if (!chain)
            DX(gpu.factory->CreateSwapChainForHwnd(gpu.queue.Get(), window, &d, nullptr, nullptr, &chain));
        DX(chain.As(&swap));
        if (flags && SUCCEEDED(swap->SetMaximumFrameLatency(1)))
            ready = swap->GetFrameLatencyWaitableObject();
    }
    double wait()
    {
        if (!ready || acquired) return 0;
        auto start = simperf::Clock::now();
        // Bound waits during occlusion or a display change. If the window
        // gets minimized after the wait, keep the slot until we present.
        DWORD result = WaitForSingleObject(ready, 50);
        if (result == WAIT_FAILED)
        {
            CloseHandle(ready);
            ready = nullptr;
        }
        acquired = result == WAIT_OBJECT_0;
        return simperf::ms(start, simperf::Clock::now());
    }
    void presented() { acquired = false; }
};
