#pragma once

#include "Core/OpaaxTypes.h"
#include "Core/String/OpaaxStringView.hpp"

namespace Opaax
{
    // =============================================================================
    // DxgiPresentRules — the choices DxgiGLPresenter makes, as pure functions: no Windows header, so
    //   they are tested on every platform.
    // =============================================================================

    /** What one DXGI Present is given. */
    struct DxgiPresentSync
    {
        /** Refreshes the frame stays on screen: 0 shows it at once, 1 is vsync, up to 4. */
        Uint32 SyncInterval = 1;

        /** DXGI_PRESENT_ALLOW_TEARING: with vsync off, the frame replaces the one on screen mid-refresh. */
        bool bAllowTearing = false;
    };

    /** The most refreshes DXGI holds a frame for. */
    inline constexpr Uint32 DXGI_MAX_SYNC_INTERVAL = 4;

    /**
     * The Present of a swap interval (IGLSurface::SetSwapInterval): the same refreshes, at most four.
     * Vsync off tears when the swapchain allows it; without that, DXGI waits for the next refresh's
     * start at most, never a whole refresh.
     */
    constexpr DxgiPresentSync MakeDxgiPresentSync(const Uint32 InRefreshes, const bool bInTearingSupported) noexcept
    {
        DxgiPresentSync lSync;
        lSync.SyncInterval  = InRefreshes < DXGI_MAX_SYNC_INTERVAL ? InRefreshes : DXGI_MAX_SYNC_INTERVAL;
        lSync.bAllowTearing = InRefreshes == 0 && bInTearingSupported;
        return lSync;
    }

    /** True when InList, names split by spaces (a WGL extension string), holds InName whole. */
    constexpr bool HasExtensionName(const OpaaxStringView InList, const OpaaxStringView InName) noexcept
    {
        if (InName.GetLength() == 0)
        {
            return false;
        }

        Uint32 lFrom = 0;
        while (lFrom < InList.GetLength())
        {
            const Int32 lAt = InList.Find(InName, lFrom);
            if (lAt < 0)
            {
                return false;
            }

            const Uint32 lStart = static_cast<Uint32>(lAt);
            const Uint32 lEnd   = lStart + InName.GetLength();
            const bool   bStart = lStart == 0 || InList[lStart - 1] == ' ';
            const bool   bEnd   = lEnd == InList.GetLength() || InList[lEnd] == ' ';
            if (bStart && bEnd)
            {
                return true;
            }
            lFrom = lStart + 1;
        }
        return false;
    }

    /** PCI vendor ids of the GPU makers whose GL drivers may share frames with Direct3D. */
    inline constexpr Uint32 GPU_VENDOR_NVIDIA = 0x10DE;
    inline constexpr Uint32 GPU_VENDOR_AMD    = 0x1002;
    inline constexpr Uint32 GPU_VENDOR_INTEL  = 0x8086;

    /**
     * The PCI vendor id of a GL driver, from its GL_VENDOR text ("NVIDIA Corporation", "ATI Technologies
     * Inc.", "Intel"): the Direct3D device is made on that vendor's adapter, the GPU GL draws on. 0 when unknown.
     */
    constexpr Uint32 GpuVendorFromGLVendor(const OpaaxStringView InVendor) noexcept
    {
        if (InVendor.Contains("NVIDIA"))                          { return GPU_VENDOR_NVIDIA; }
        if (InVendor.Contains("ATI") || InVendor.Contains("AMD")) { return GPU_VENDOR_AMD; }
        if (InVendor.Contains("Intel"))                           { return GPU_VENDOR_INTEL; }
        return 0;
    }

    /** True when the swapchain's buffers must change size: a new size that is not zero (a minimized window keeps its buffers). */
    constexpr bool ShouldResizeSwapchain(const Uint32 InWidth, const Uint32 InHeight, const Uint32 InNewWidth,
                                         const Uint32 InNewHeight) noexcept
    {
        if (InNewWidth == 0 || InNewHeight == 0)
        {
            return false;
        }
        return InNewWidth != InWidth || InNewHeight != InHeight;
    }
}
