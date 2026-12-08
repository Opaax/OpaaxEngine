// Suite: the choices of the DXGI presenter (Platform/Windows/DxgiPresentRules.h) — what a Present is
// given for a swap interval, finding the interop extension in WGL's list, when the swapchain's
// buffers change size. Pure functions: no window, no Direct3D.
#include <doctest.h>

#include "Platform/Windows/DxgiPresentRules.h"

using namespace Opaax;

TEST_CASE("DxgiPresent: vsync keeps its refreshes, at most four; vsync off tears only where the screen allows it")
{
    const DxgiPresentSync lVSync = MakeDxgiPresentSync(1, true);
    CHECK(lVSync.SyncInterval == 1u);
    CHECK_FALSE(lVSync.bAllowTearing);

    // A frame cap that divides the screen's rate (240 Hz held two refreshes: 120 frames a second).
    CHECK(MakeDxgiPresentSync(2, true).SyncInterval == 2u);
    CHECK(MakeDxgiPresentSync(9, false).SyncInterval == 4u);

    const DxgiPresentSync lOff = MakeDxgiPresentSync(0, true);
    CHECK(lOff.SyncInterval == 0u);
    CHECK(lOff.bAllowTearing);

    const DxgiPresentSync lOffNoTearing = MakeDxgiPresentSync(0, false);
    CHECK(lOffNoTearing.SyncInterval == 0u);
    CHECK_FALSE(lOffNoTearing.bAllowTearing);
}

TEST_CASE("DxgiPresent: an extension is found only as a whole name of the list")
{
    const OpaaxStringView lList = "WGL_ARB_pixel_format WGL_NV_DX_interop WGL_NV_DX_interop2 WGL_EXT_swap_control";
    CHECK(HasExtensionName(lList, "WGL_NV_DX_interop2"));
    CHECK(HasExtensionName(lList, "WGL_NV_DX_interop"));
    CHECK(HasExtensionName(lList, "WGL_ARB_pixel_format"));
    CHECK(HasExtensionName(lList, "WGL_EXT_swap_control"));

    // The first version alone does not give the second; a part of a name is no name.
    CHECK_FALSE(HasExtensionName("WGL_ARB_pixel_format WGL_NV_DX_interop", "WGL_NV_DX_interop2"));
    CHECK_FALSE(HasExtensionName(lList, "WGL_NV_DX"));
    CHECK_FALSE(HasExtensionName(lList, ""));
    CHECK_FALSE(HasExtensionName("", "WGL_NV_DX_interop2"));
}

TEST_CASE("DxgiPresent: the Direct3D adapter is the GL driver's vendor, read from GL_VENDOR")
{
    CHECK(GpuVendorFromGLVendor("NVIDIA Corporation") == GPU_VENDOR_NVIDIA);
    CHECK(GpuVendorFromGLVendor("ATI Technologies Inc.") == GPU_VENDOR_AMD);
    CHECK(GpuVendorFromGLVendor("AMD") == GPU_VENDOR_AMD);
    CHECK(GpuVendorFromGLVendor("Intel") == GPU_VENDOR_INTEL);

    // Mesa or Microsoft's software renderer: no vendor, the default adapter.
    CHECK(GpuVendorFromGLVendor("Mesa") == 0u);
    CHECK(GpuVendorFromGLVendor("Microsoft Corporation") == 0u);
    CHECK(GpuVendorFromGLVendor("") == 0u);
}

TEST_CASE("DxgiPresent: the buffers change size with the window, and a minimized window keeps them")
{
    CHECK(ShouldResizeSwapchain(1280, 720, 2560, 1440));
    CHECK(ShouldResizeSwapchain(1280, 720, 1280, 721));
    CHECK_FALSE(ShouldResizeSwapchain(1280, 720, 1280, 720));
    CHECK_FALSE(ShouldResizeSwapchain(1280, 720, 0, 0));
    CHECK_FALSE(ShouldResizeSwapchain(1280, 720, 1280, 0));
}
