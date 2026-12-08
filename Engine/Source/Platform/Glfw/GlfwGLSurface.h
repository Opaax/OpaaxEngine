#pragma once

#include "RHI/IGLSurface.h"

struct GLFWwindow;

namespace Opaax
{
    class DxgiGLPresenter;

    // =============================================================================
    // GlfwGLSurface — a GLFW window's OpenGL context, as the RHI uses it (IGLSurface): GLFW stays in
    //   Platform/, the RHI only knows the surface. On Windows its frames are shown through a DXGI
    //   swapchain (DxgiGLPresenter) when the driver allows it, else with the context's SwapBuffers.
    // =============================================================================
    class GlfwGLSurface final : public IGLSurface
    {
        // =============================================================================
        // Statics
        // =============================================================================
    public:
        /** Sets GLFW's hints for the next window made, from what the context asks. */
        static void ApplyHints(const GLSurfaceDesc& InDesc);

        // =============================================================================
        // CTOR - DTOR
        // =============================================================================
    public:
        /**
         * The context of InWindow, which outlives the surface.
         * @param bInDxgiPresent Try to show the frames through DXGI (Windows; Renderer.config bDxgiPresent)
         */
        GlfwGLSurface(GLFWwindow* InWindow, bool bInDxgiPresent);

        /** Releases the DXGI presenter, with the window's context made current for it. */
        ~GlfwGLSurface() override;

        GlfwGLSurface(const GlfwGLSurface&)            = delete;
        GlfwGLSurface& operator=(const GlfwGLSurface&) = delete;

        // =============================================================================
        // Functions
        // =============================================================================
    public:
        /** The window's framebuffer changed size: the swapchain's buffers follow. */
        void OnFramebufferResized();

        // =============================================================================
        // Overrides
        // =============================================================================

        //~Begin IGLSurface interface
    public:
        /** The first call also starts the DXGI presenter, which needs the context current. */
        void         MakeCurrent() override;
        GLProcLoader GetProcLoader() const override;
        void         SwapBuffers() override;
        void         SetSwapInterval(Uint32 InRefreshes) override;
        Uint32       GetFramebuffer() const override;
        const char*  GetPresentPath() const override;
        //~End IGLSurface interface

        // =============================================================================
        // Functions
        // =============================================================================
    private:
        /** Makes the DXGI presenter, or logs why frames go through SwapBuffers. */
        void StartPresenter();

        // =============================================================================
        // Members
        // =============================================================================
    private:
        GLFWwindow* m_Window = nullptr;

        // Null: the context's own SwapBuffers shows the frames.
        TUniquePtr<DxgiGLPresenter> m_Presenter;

        Uint32 m_SwapInterval     = 1;
        bool   m_bDxgiPresent     = false;
        bool   m_bPresenterTried  = false;
        bool   m_bSwapIntervalSet = false;   // given to the context's own swap, after DXGI gave up
    };
}
