#pragma once

#include "RHI/IRHIDevice.h"
#include "RHI/RHIDeviceLifetime.h"
#include "RHI/OpenGL/OpenGLCommandBuffer.h"

namespace Opaax
{
    // =============================================================================
    // OpenGLRHIDevice — IRHIDevice for OpenGL. Owns the frame's command buffer; Present swaps
    //   the surface.
    // =============================================================================
    class OpenGLRHIDevice final : public IRHIDevice
    {
        // =============================================================================
        // CTORS - DTORS
        // =============================================================================
    public:
        OpenGLRHIDevice() = default;

        /**
         * Reports the textures and targets it made that still live (a leak, logged as an error), ends its
         * lifetime so they free nothing, then releases the timer queries (the GL context is still current here).
         */
        ~OpenGLRHIDevice() override;

        // =============================================================================
        // Functions
        // =============================================================================
    private:
        /**
         * Reads the finished timer results, oldest first. Never blocks: stops at the first result
         * not ready. A slot still pending when reused loses its sample.
         */
        void HarvestGpuTimings();

        /** Asks the driver its names and limits. Needs the context current. */
        void ReadCapabilities();

        // =============================================================================
        // Override
        // =============================================================================
        //~Begin IRHIDevice interface
    public:
        TUniquePtr<IVertexArray>   CreateVertexArray()                                           override;
        TUniquePtr<IVertexBuffer>  CreateVertexBuffer(Uint32 InSizeBytes)                        override;
        TUniquePtr<IIndexBuffer>   CreateIndexBuffer(const Uint32* InIndices, Uint32 InCount)    override;
        TUniquePtr<IUniformBuffer> CreateUniformBuffer(Uint32 InSizeBytes, Uint32 InBinding)     override;
        TUniquePtr<ITexture2D>     CreateTexture(Uint32 InWidth, Uint32 InHeight)                override;
        TUniquePtr<ITexture2D>     CreateTexture(const TextureDesc& InDesc, const void* InPixels) override;
        Uint32                     GetWritableTextureCount() const                               override { return m_Lifetime.GetWritableCount(); }
        TUniquePtr<IShader>        CreateShader(const ShaderDesc& InDesc)                        override;
        TUniquePtr<IPipeline>      CreatePipeline(const PipelineDesc& InDesc)                    override;
        TUniquePtr<IBindGroup>     CreateBindGroup(const BindGroupLayout& InLayout)              override;
        TUniquePtr<IFramebuffer>   CreateFramebuffer(const FramebufferSpec& InSpec)              override;
        TUniquePtr<IFramebuffer>   CreateTextureTarget(ITexture2D& InTexture)                    override;

        void            Init(IGraphicsContext& InSurface)                               override;
        const RHICapabilities& GetCapabilities() const                                  override { return m_Capabilities; }
        void            BeginFrame()                                                    override;
        ICommandBuffer& GetCommandBuffer()                                              override;
        void            EndFrame()                                                      override;
        void            Present()                                                       override;
        void            SetViewport(Uint32 X, Uint32 Y, Uint32 Width, Uint32 Height)    override;
        void            Resize(Uint32 InWidth, Uint32 InHeight)                         override;
        void            WaitIdle()                                                      override;
        double          GetLastGpuFrameTimeMs() const                                   override { return m_LastGpuMs; }
        void            SetTextureFilter(ETextureFilter InFilter)                       override;
        ETextureFilter  GetTextureFilter() const                                        override { return m_TextureFilter; }
        Uint64          GetFramebufferAllocations() const                               override { return m_FramebufferAllocations; }
        bool            ReadBackbufferPixels(Uint32 InWidth, Uint32 InHeight, TDynArray<Uint8>& OutRGBA) override;
        //~End IRHIDevice interface

        // =============================================================================
        // Members
        // =============================================================================
    private:
        IGraphicsContext*   m_Surface = nullptr;

        // The framebuffer the window's frames are drawn into: 0, or the surface's own (a DXGI swapchain's).
        // What every target binds when drawing into it ends, and what BeginFrame binds.
        Uint32 m_WindowFramebuffer = 0;
        OpenGLCommandBuffer m_CommandBuffer;

        // GPU timing: a ring of three GL_TIME_ELAPSED queries (the GPU trails the CPU by about a frame).
        // Uint32 instead of GLuint keeps glad out of this header.
        static constexpr Uint32 GPU_TIMER_COUNT = 3;

        Uint32 m_TimerQueries[GPU_TIMER_COUNT] = {};
        bool   m_TimerPending[GPU_TIMER_COUNT] = {};
        Uint32 m_TimerWrite   = 0;      // next slot to issue, and the oldest pending
        bool   m_bTimerOpen   = false;  // a query is running
        bool   m_bTimersReady = false;  // false disables timing

        double m_LastGpuMs = -1.0;      // -1 = nothing measured yet

        // Its Present follows the surface's present path after each frame.
        // Its ErrorChecks says how wrong GL calls reach the log (OpenGLDebug): per call or per frame
        // in a dev build, not at all in a ship build.
        RHICapabilities m_Capabilities;

        // The sampler object every colour texture is read through: changing the project's filter
        // changes it, and no texture.
        Uint32         m_ProjectSampler = 0;
        ETextureFilter m_TextureFilter  = ETextureFilter::Pixel;

        // Raised by each framebuffer this device made, when it gets new storage.
        Uint64 m_FramebufferAllocations = 0;

        // What its textures and paint targets hold of it: counted while they live, and told when it ends.
        RHIDeviceLifetime m_Lifetime;
    };
}
