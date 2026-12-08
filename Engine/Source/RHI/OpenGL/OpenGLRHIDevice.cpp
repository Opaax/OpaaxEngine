#include "RHI/OpenGL/OpenGLRHIDevice.h"

#include "Core/Memory/Memory.h"

#include "Core/Build/BuildInfo.h"
#include "Core/Log/Logger.h"

#include "RHI/RHIDevice.h"
#include "RHI/IGraphicsContext.h"

#include "RHI/OpenGL/OpenGLVertexArray.h"
#include "RHI/OpenGL/OpenGLBuffer.h"
#include "RHI/OpenGL/OpenGLUniformBuffer.h"
#include "RHI/OpenGL/OpenGLTexture2D.h"
#include "RHI/OpenGL/OpenGLShader.h"
#include "RHI/OpenGL/OpenGLPipeline.h"
#include "RHI/OpenGL/OpenGLBindGroup.h"
#include "RHI/OpenGL/OpenGLFramebuffer.h"
#include "RHI/OpenGL/OpenGLTextureTarget.h"
#include "RHI/OpenGL/OpenGLDebug.h"

#include <glad/glad.h>

namespace Opaax
{
    OPAAX_LOG_CATEGORY(OpenGLRHIDevice);

    // =========================================================================
    // Lifecycle
    // =========================================================================
    void OpenGLRHIDevice::Init(IGraphicsContext& InSurface)
    {
        m_Surface = &InSurface;
        // The surface's context is already current.
        m_WindowFramebuffer    = InSurface.GetWindowFramebuffer();
        m_Capabilities.Present = InSurface.GetPresentPath();

        glGenQueries(static_cast<GLsizei>(GPU_TIMER_COUNT), m_TimerQueries);

        // No timer support: timing stays off (GetLastGpuFrameTimeMs returns -1).
        m_bTimersReady = m_TimerQueries[0] != 0;

        ReadCapabilities();

        glGenSamplers(1, &m_ProjectSampler);
        SetTextureFilter(m_TextureFilter);

        if (Build::IsDevBuild())
        {
            m_Capabilities.ErrorChecks = OpenGLDebug::Install() ? ERHIErrorChecks::PerCall : ERHIErrorChecks::PerFrame;
        }

        OPAAX_LOG(LogOpenGLRHIDevice, Info,
                  "OpenGL RHI device initialized (GPU timing {}, errors checked: {}, up to {} samples, window "
                  "framebuffer {})", m_bTimersReady ? "on" : "UNAVAILABLE", ToString(m_Capabilities.ErrorChecks),
                  m_Capabilities.MaxSamples, m_WindowFramebuffer == 0 ? "the context's" : "the surface's");
    }

    void OpenGLRHIDevice::ReadCapabilities()
    {
        auto lText = [](const GLenum InName) -> OpaaxString
        {
            const GLubyte* lValue = glGetString(InName);
            return OpaaxString(lValue ? reinterpret_cast<const char*>(lValue) : "unknown");
        };

        auto lNumber = [](const GLenum InName) -> Uint32
        {
            GLint lValue = 0;
            glGetIntegerv(InName, &lValue);
            return lValue > 0 ? static_cast<Uint32>(lValue) : 0;
        };

        m_Capabilities.Backend         = "OpenGL";
        m_Capabilities.Vendor          = lText(GL_VENDOR);
        m_Capabilities.Renderer        = lText(GL_RENDERER);
        m_Capabilities.Version         = lText(GL_VERSION);
        m_Capabilities.ShadingLanguage = lText(GL_SHADING_LANGUAGE_VERSION);
        m_Capabilities.MaxTextureSize  = lNumber(GL_MAX_TEXTURE_SIZE);
        m_Capabilities.MaxTextureUnits = lNumber(GL_MAX_TEXTURE_IMAGE_UNITS);

        // A framebuffer takes the least of what colour and depth allow.
        const Uint32 lColor = lNumber(GL_MAX_COLOR_TEXTURE_SAMPLES);
        const Uint32 lDepth = lNumber(GL_MAX_DEPTH_TEXTURE_SAMPLES);
        const Uint32 lAny   = lNumber(GL_MAX_SAMPLES);
        Uint32 lSamples     = lAny;
        if (lColor < lSamples) { lSamples = lColor; }
        if (lDepth < lSamples) { lSamples = lDepth; }
        m_Capabilities.MaxSamples = lSamples > 0 ? lSamples : 1;
    }

    void OpenGLRHIDevice::SetTextureFilter(const ETextureFilter InFilter)
    {
        m_TextureFilter = InFilter;

        const SamplerDesc lDesc = MakeSamplerDesc(InFilter);

        GLint lReduce = lDesc.Reduce == ESampleFilter::Linear ? GL_LINEAR : GL_NEAREST;
        if (lDesc.bMipmaps)
        {
            lReduce = lDesc.Reduce == ESampleFilter::Linear ? GL_LINEAR_MIPMAP_LINEAR : GL_NEAREST_MIPMAP_NEAREST;
        }

        const GLint lEnlarge = lDesc.Enlarge == ESampleFilter::Linear ? GL_LINEAR : GL_NEAREST;
        const GLint lWrap    = lDesc.Wrap == ETextureWrap::Repeat ? GL_REPEAT : GL_CLAMP_TO_EDGE;

        glSamplerParameteri(m_ProjectSampler, GL_TEXTURE_MIN_FILTER, lReduce);
        glSamplerParameteri(m_ProjectSampler, GL_TEXTURE_MAG_FILTER, lEnlarge);
        glSamplerParameteri(m_ProjectSampler, GL_TEXTURE_WRAP_S,     lWrap);
        glSamplerParameteri(m_ProjectSampler, GL_TEXTURE_WRAP_T,     lWrap);
    }

    OpenGLRHIDevice::~OpenGLRHIDevice()
    {
        // What still lives was not released before the renderer shut down: it frees nothing from now on.
        if (m_Lifetime.GetLiveCount() > 0)
        {
            OPAAX_LOG(LogOpenGLRHIDevice, Error,
                      "Leak at device end: {} texture(s) or target(s) ({} writable) still alive when the render device "
                      "is destroyed: what holds them must let go before the renderer shuts down; their GL objects "
                      "are left to the context", m_Lifetime.GetLiveCount(), m_Lifetime.GetWritableCount());
        }
        m_Lifetime.End();

        glDeleteSamplers(1, &m_ProjectSampler);

        if (m_bTimersReady)
        {
            glDeleteQueries(static_cast<GLsizei>(GPU_TIMER_COUNT), m_TimerQueries);
        }
    }

    // =========================================================================
    // Resource creation
    // =========================================================================
    TUniquePtr<IVertexArray>   OpenGLRHIDevice::CreateVertexArray()                        { return MakeUnique<OpenGLVertexArray>(); }
    TUniquePtr<IVertexBuffer>  OpenGLRHIDevice::CreateVertexBuffer(Uint32 InSizeBytes)     { return MakeUnique<OpenGLVertexBuffer>(InSizeBytes); }
    TUniquePtr<IIndexBuffer>   OpenGLRHIDevice::CreateIndexBuffer(const Uint32* InIndices, Uint32 InCount) { return MakeUnique<OpenGLIndexBuffer>(InIndices, InCount); }
    TUniquePtr<IUniformBuffer> OpenGLRHIDevice::CreateUniformBuffer(Uint32 InSizeBytes, Uint32 InBinding)  { return MakeUnique<OpenGLUniformBuffer>(InSizeBytes, InBinding); }
    TUniquePtr<ITexture2D>     OpenGLRHIDevice::CreateTexture(Uint32 InWidth, Uint32 InHeight)
    {
        return MakeUnique<OpenGLTexture2D>(InWidth, InHeight, m_Lifetime.MakeLink());
    }

    TUniquePtr<ITexture2D>     OpenGLRHIDevice::CreateTexture(const TextureDesc& InDesc, const void* InPixels)
    {
        return MakeUnique<OpenGLTexture2D>(InDesc, static_cast<const unsigned char*>(InPixels), m_ProjectSampler,
                                           m_Lifetime.MakeLink());
    }

    TUniquePtr<IFramebuffer> OpenGLRHIDevice::CreateTextureTarget(ITexture2D& InTexture)
    {
        if (!InTexture.IsPaintable() || !InTexture.IsLoaded())
        {
            OPAAX_LOG(LogOpenGLFramebuffer, Error, "Only a paintable texture can be drawn into: none made");
            return nullptr;
        }

        return MakeUnique<OpenGLTextureTarget>(InTexture, m_WindowFramebuffer, m_Lifetime.MakeLink());
    }

    TUniquePtr<IShader>        OpenGLRHIDevice::CreateShader(const ShaderDesc& InDesc)      { return MakeUnique<OpenGLShader>(InDesc); }
    TUniquePtr<IPipeline>      OpenGLRHIDevice::CreatePipeline(const PipelineDesc& InDesc)  { return MakeUnique<OpenGLPipeline>(InDesc); }
    TUniquePtr<IBindGroup>     OpenGLRHIDevice::CreateBindGroup(const BindGroupLayout& InLayout) { return MakeUnique<OpenGLBindGroup>(InLayout); }
    TUniquePtr<IFramebuffer>   OpenGLRHIDevice::CreateFramebuffer(const FramebufferSpec& InSpec) { return MakeUnique<OpenGLFramebuffer>(InSpec, m_WindowFramebuffer, &m_FramebufferAllocations); }

    // =========================================================================
    // Frame
    // =========================================================================
    // GL runs immediately: only the GPU timer and the window's framebuffer need a begin.
    void OpenGLRHIDevice::BeginFrame()
    {
        // What draws into the window (DefaultRenderTarget binds nothing) draws into the surface's framebuffer.
        glBindFramebuffer(GL_FRAMEBUFFER, m_WindowFramebuffer);

        // Read results before issuing, so the reused slot got its chance.
        HarvestGpuTimings();

        if (m_bTimersReady)
        {
            glBeginQuery(GL_TIME_ELAPSED, m_TimerQueries[m_TimerWrite]);
            m_bTimerOpen = true;
        }
    }

    ICommandBuffer& OpenGLRHIDevice::GetCommandBuffer() { return m_CommandBuffer; }

    void OpenGLRHIDevice::EndFrame()
    {
        if (m_Capabilities.ErrorChecks == ERHIErrorChecks::PerFrame)
        {
            OpenGLDebug::CheckErrors();
        }

        if (!m_bTimerOpen)
        {
            return;
        }

        glEndQuery(GL_TIME_ELAPSED);

        m_TimerPending[m_TimerWrite] = true;
        m_TimerWrite                 = (m_TimerWrite + 1) % GPU_TIMER_COUNT;
        m_bTimerOpen                 = false;
    }

    void OpenGLRHIDevice::HarvestGpuTimings()
    {
        if (!m_bTimersReady)
        {
            return;
        }

        // Oldest first. Queries complete in order, so stop at the first one not ready.
        for (Uint32 i = 0; i < GPU_TIMER_COUNT; ++i)
        {
            const Uint32 lSlot = (m_TimerWrite + i) % GPU_TIMER_COUNT;

            if (!m_TimerPending[lSlot])
            {
                continue;
            }

            GLint lAvailable = 0;
            glGetQueryObjectiv(m_TimerQueries[lSlot], GL_QUERY_RESULT_AVAILABLE, &lAvailable);

            if (lAvailable == GL_FALSE)
            {
                break;   // do not wait (that would stall)
            }

            GLuint64 lNanoseconds = 0;
            glGetQueryObjectui64v(m_TimerQueries[lSlot], GL_QUERY_RESULT, &lNanoseconds);

            m_LastGpuMs           = static_cast<double>(lNanoseconds) / 1.0e6;
            m_TimerPending[lSlot] = false;
        }
    }

    void OpenGLRHIDevice::Present()
    {
        if (m_Surface)
        {
            m_Surface->SwapBuffers();

            // DXGI may have given up during this present (logged).
            m_Capabilities.Present = m_Surface->GetPresentPath();
        }
    }

    void OpenGLRHIDevice::SetViewport(Uint32 X, Uint32 Y, Uint32 Width, Uint32 Height)
    {
        glViewport(static_cast<GLint>(X), static_cast<GLint>(Y),
                   static_cast<GLsizei>(Width), static_cast<GLsizei>(Height));
    }

    void OpenGLRHIDevice::Resize(Uint32 InWidth, Uint32 InHeight)
    {
        glViewport(0, 0, static_cast<GLsizei>(InWidth), static_cast<GLsizei>(InHeight));
    }

    void OpenGLRHIDevice::WaitIdle() { glFinish(); }

    bool OpenGLRHIDevice::ReadBackbufferPixels(const Uint32 InWidth, const Uint32 InHeight, TDynArray<Uint8>& OutRGBA)
    {
        if (InWidth == 0 || InHeight == 0)
        {
            return false;
        }

        // Errors from earlier calls must not be taken for this one's.
        while (glGetError() != GL_NO_ERROR) {}

        const size_t lRowBytes = static_cast<size_t>(InWidth) * 4;
        TDynArray<Uint8> lBottomUp(lRowBytes * InHeight);

        // The surface's framebuffer reads its one attachment; the context's own, its back buffer.
        GLint lPreviousRead = 0;
        glGetIntegerv(GL_READ_FRAMEBUFFER_BINDING, &lPreviousRead);
        glBindFramebuffer(GL_READ_FRAMEBUFFER, m_WindowFramebuffer);
        glReadBuffer(m_WindowFramebuffer == 0 ? GL_BACK : GL_COLOR_ATTACHMENT0);
        glPixelStorei(GL_PACK_ALIGNMENT, 1);
        glReadPixels(0, 0, static_cast<GLsizei>(InWidth), static_cast<GLsizei>(InHeight), GL_RGBA, GL_UNSIGNED_BYTE,
                     lBottomUp.data());
        glPixelStorei(GL_PACK_ALIGNMENT, 4);
        glBindFramebuffer(GL_READ_FRAMEBUFFER, static_cast<GLuint>(lPreviousRead));

        if (glGetError() != GL_NO_ERROR)
        {
            OPAAX_LOG(LogOpenGLRHIDevice, Error, "The backbuffer could not be read ({}x{})", InWidth, InHeight);
            return false;
        }

        // GL reads from the bottom row up. What the window shows is opaque, whatever the alpha.
        OutRGBA.resize(lBottomUp.size());
        for (Uint32 lRow = 0; lRow < InHeight; ++lRow)
        {
            const Uint8* lSource = lBottomUp.data() + (InHeight - 1 - lRow) * lRowBytes;
            Uint8*       lTarget = OutRGBA.data() + lRow * lRowBytes;
            Memory::Copy(lTarget, lSource, lRowBytes);

            for (size_t lAlpha = 3; lAlpha < lRowBytes; lAlpha += 4)
            {
                lTarget[lAlpha] = 255;
            }
        }

        return true;
    }

    // =========================================================================
    // Factory: OpenGL is the only backend.
    // =========================================================================
    TUniquePtr<IRHIDevice> RHIDevice::Create(EBackend InBackend, IGraphicsContext& InSurface)
    {
        switch (InBackend)
        {
            case EBackend::OpenGL:
            {
                TUniquePtr<IRHIDevice> lDevice = MakeUnique<OpenGLRHIDevice>();
                lDevice->Init(InSurface);
                return lDevice;
            }
            default: break;
        }

        OPAAX_LOG(LogOpenGLRHIDevice, Error, "RHIDevice::Create: the engine has no such backend, so no device is created. OpenGL is the one it has.");
        return nullptr;
    }
}
