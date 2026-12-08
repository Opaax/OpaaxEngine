#pragma once

#include "Core/EngineAPI.h"
#include "Core/OpaaxTypes.h"
#include "Core/String/OpaaxString.hpp"
#include "RHI/IGLSurface.h"

namespace Opaax
{
    /** Why DxgiGLPresenter::Create made no presenter. */
    struct DxgiPresenterRefusal
    {
        /** In a few words, for the log. */
        OpaaxString Why;

        /**
         * Nothing is lost: the window already has a DXGI swapchain, the GL driver's own (NVIDIA's
         * "Vulkan/OpenGL present method" set to "Prefer layered on DXGI Swapchain"), or the driver cannot
         * share frames with Direct3D (no WGL_NV_DX_interop2), and its present is not NVIDIA's legacy one.
         */
        bool bExpected = false;
    };

    // =============================================================================
    // DxgiGLPresenter — shows an OpenGL window's frames through a DXGI flip-model swapchain, as a
    //   Direct3D game does, instead of the context's own SwapBuffers. On NVIDIA, a GL window that
    //   covers the screen is otherwise sent straight to the display past the compositor: screen
    //   captures then see an old frame, and an overlay (OBS) loses the cursor.
    //
    //   The engine draws into a GL framebuffer of the presenter's (GetFramebuffer), never into the
    //   context's own. Present copies it, upside down (GL's rows go up, Direct3D's down), into a
    //   D3D11 texture shared with GL through WGL_NV_DX_interop2, then copies that into the
    //   swapchain's back buffer and presents. The only D3D, DXGI and WGL code of the engine.
    //   Windows only: elsewhere Create answers null.
    // =============================================================================
    class DxgiGLPresenter
    {
        // =============================================================================
        // Statics
        // =============================================================================
    public:
        /**
         * The presenter of the window InNativeWindow (an HWND), whose GL context is current.
         * @param InLoader  Finds GL and WGL functions in that context
         * @param OutRefusal Why there is none, when it answers null (no D3D11, no interop extension...)
         */
        static TUniquePtr<DxgiGLPresenter> Create(void* InNativeWindow, GLProcLoader InLoader, Uint32 InWidth,
                                                  Uint32 InHeight, DxgiPresenterRefusal& OutRefusal);

        // =============================================================================
        // CTOR - DTOR
        // =============================================================================
    public:
        DxgiGLPresenter();

        /** Releases the swapchain and the GL objects: the context must be current. */
        ~DxgiGLPresenter();

        DxgiGLPresenter(const DxgiGLPresenter&)            = delete;
        DxgiGLPresenter& operator=(const DxgiGLPresenter&) = delete;

        // =============================================================================
        // Functions
        // =============================================================================
    public:
        /** The GL framebuffer the window's frames are drawn into. The same for the presenter's life. */
        Uint32 GetFramebuffer() const noexcept;

        /** Gives the swapchain and the framebuffer the window's new size. A zero size (minimized) keeps the old one. */
        void Resize(Uint32 InWidth, Uint32 InHeight);

        /**
         * Shows the frame drawn into GetFramebuffer, held InRefreshes refreshes (0: at once, tearing
         * when the screen allows it).
         * A failure (a lost device) builds the Direct3D side again, a few times at most: that frame is
         * not shown.
         * @return False once DXGI gave up: the frame was copied into the context's own framebuffer, which
         *         the caller swaps (a window that had a DXGI swapchain may no longer show it; logged).
         */
        bool Present(Uint32 InRefreshes);

        /** True while frames go through DXGI; false once it gave up, when they go through SwapBuffers. */
        bool IsPresentingThroughDxgi() const noexcept;

        // =============================================================================
        // Members
        // =============================================================================
    private:
        // The Windows objects, kept out of this header.
        struct Impl;
        TUniquePtr<Impl> m_Impl;
    };
}
