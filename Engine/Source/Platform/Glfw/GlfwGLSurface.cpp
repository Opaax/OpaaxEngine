#include "Platform/Glfw/GlfwGLSurface.h"

#include "Core/Log/Logger.h"
#include "Platform/Windows/DxgiGLPresenter.h"

#include <GLFW/glfw3.h>
#ifdef OPAAX_PLATFORM_WINDOWS
#define GLFW_EXPOSE_NATIVE_WIN32
#include <GLFW/glfw3native.h>
#endif

namespace Opaax
{
    OPAAX_LOG_CATEGORY(GLSurface);

    namespace
    {
        /** glfwGetProcAddress in the loader's shape: GLFW answers a function pointer, the loader a void*. */
        void* LoadGLProc(const char* InName)
        {
            return reinterpret_cast<void*>(glfwGetProcAddress(InName));
        }

        /** Makes InWindow's context current for a scope, then gives back the one that was. */
        class ScopedCurrentContext
        {
        public:
            explicit ScopedCurrentContext(GLFWwindow* InWindow)
                : m_Previous(glfwGetCurrentContext())
            {
                if (m_Previous != InWindow)
                {
                    glfwMakeContextCurrent(InWindow);
                }
            }

            ~ScopedCurrentContext()
            {
                if (glfwGetCurrentContext() != m_Previous)
                {
                    glfwMakeContextCurrent(m_Previous);
                }
            }

            ScopedCurrentContext(const ScopedCurrentContext&)            = delete;
            ScopedCurrentContext& operator=(const ScopedCurrentContext&) = delete;

        private:
            GLFWwindow* m_Previous = nullptr;
        };
    }

    // =============================================================================
    // Statics
    // =============================================================================
    void GlfwGLSurface::ApplyHints(const GLSurfaceDesc& InDesc)
    {
        glfwWindowHint(GLFW_CLIENT_API, GLFW_OPENGL_API);
        glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, static_cast<int>(InDesc.MajorVersion));
        glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, static_cast<int>(InDesc.MinorVersion));
        glfwWindowHint(GLFW_OPENGL_PROFILE, InDesc.bCoreProfile ? GLFW_OPENGL_CORE_PROFILE : GLFW_OPENGL_ANY_PROFILE);
        glfwWindowHint(GLFW_OPENGL_FORWARD_COMPAT, InDesc.bForwardCompatible ? GLFW_TRUE : GLFW_FALSE);
        glfwWindowHint(GLFW_OPENGL_DEBUG_CONTEXT, InDesc.bDebugContext ? GLFW_TRUE : GLFW_FALSE);
    }

    // =============================================================================
    // CTOR - DTOR
    // =============================================================================
    GlfwGLSurface::GlfwGLSurface(GLFWwindow* InWindow, const bool bInDxgiPresent)
        : m_Window(InWindow)
        , m_bDxgiPresent(bInDxgiPresent)
    {
        OPAAX_CORE_ASSERT(m_Window)
    }

    GlfwGLSurface::~GlfwGLSurface()
    {
        if (m_Presenter)
        {
            const ScopedCurrentContext lCurrent(m_Window);
            m_Presenter.reset();
        }
    }

    // =============================================================================
    // Functions
    // =============================================================================
    void GlfwGLSurface::StartPresenter()
    {
        m_bPresenterTried = true;

        if (!m_bDxgiPresent)
        {
            OPAAX_LOG(LogGLSurface, Info, "OpenGL frames shown with SwapBuffers: Renderer.config bDxgiPresent is off");
            return;
        }

#ifdef OPAAX_PLATFORM_WINDOWS
        int lWidth  = 0;
        int lHeight = 0;
        glfwGetFramebufferSize(m_Window, &lWidth, &lHeight);

        DxgiPresenterRefusal lRefusal;
        m_Presenter = DxgiGLPresenter::Create(glfwGetWin32Window(m_Window), &LoadGLProc, static_cast<Uint32>(lWidth),
                                              static_cast<Uint32>(lHeight), lRefusal);
        if (m_Presenter)
        {
            return;
        }

        if (lRefusal.bExpected)
        {
            // NVIDIA's "Prefer layered on DXGI Swapchain" (the compositor sees every frame already), or a
            // driver without the interop, whose present is not the one that skips the compositor.
            OPAAX_LOG(LogGLSurface, Info, "OpenGL frames shown with SwapBuffers: {}", lRefusal.Why);
        }
        else
        {
            OPAAX_LOG(LogGLSurface, Warn,
                      "OpenGL frames shown with SwapBuffers, not DXGI: {}. A full-screen window on NVIDIA may then "
                      "skip the compositor (old frames in screen captures, no cursor under OBS)", lRefusal.Why);
        }
#else
        OPAAX_LOG(LogGLSurface, Info, "OpenGL frames shown with SwapBuffers");
#endif
    }

    void GlfwGLSurface::OnFramebufferResized()
    {
        if (!m_Presenter)
        {
            return;
        }

        int lWidth  = 0;
        int lHeight = 0;
        glfwGetFramebufferSize(m_Window, &lWidth, &lHeight);

        const ScopedCurrentContext lCurrent(m_Window);
        m_Presenter->Resize(static_cast<Uint32>(lWidth), static_cast<Uint32>(lHeight));
    }

    // =============================================================================
    // IGLSurface
    // =============================================================================
    void GlfwGLSurface::MakeCurrent()
    {
        glfwMakeContextCurrent(m_Window);

        if (!m_bPresenterTried)
        {
            StartPresenter();
        }
    }

    GLProcLoader GlfwGLSurface::GetProcLoader() const
    {
        return &LoadGLProc;
    }

    void GlfwGLSurface::SwapBuffers()
    {
        if (m_Presenter && m_Presenter->Present(m_SwapInterval))
        {
            return;
        }

        // DXGI gave up (logged): the frame was copied into the context's own framebuffer.
        if (m_Presenter && !m_bSwapIntervalSet)
        {
            glfwSwapInterval(static_cast<int>(m_SwapInterval));
            m_bSwapIntervalSet = true;
        }
        glfwSwapBuffers(m_Window);
    }

    void GlfwGLSurface::SetSwapInterval(const Uint32 InRefreshes)
    {
        m_SwapInterval = InRefreshes;

        // DXGI takes the interval at each Present.
        if (m_Presenter && m_Presenter->IsPresentingThroughDxgi())
        {
            return;
        }
        glfwSwapInterval(static_cast<int>(InRefreshes));
        m_bSwapIntervalSet = true;
    }

    Uint32 GlfwGLSurface::GetFramebuffer() const
    {
        return m_Presenter ? m_Presenter->GetFramebuffer() : 0;
    }

    const char* GlfwGLSurface::GetPresentPath() const
    {
        return m_Presenter && m_Presenter->IsPresentingThroughDxgi() ? "DXGI" : "SwapBuffers";
    }
}
