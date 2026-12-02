#pragma once

#include "Core/EngineAPI.h"
#include "Core/OpaaxTypes.h"
#include "RHI/Texture.h"

namespace Opaax
{
    // =============================================================================
    // FramebufferSpec
    // =============================================================================
    /** The format of a framebuffer's colour attachment. */
    enum class ETextureFormat : Uint8
    {
        RGBA8,     // colour, 8 bits per channel
        RGBA16F,   // HDR colour (values above 1)
        R8,        // one 8-bit channel (a mask)
        R16F       // one float channel (distances)
    };

    /** The format's name, for logs and renderer.info. */
    inline const char* ToString(const ETextureFormat InFormat) noexcept
    {
        switch (InFormat)
        {
        case ETextureFormat::RGBA8:   return "RGBA8";
        case ETextureFormat::RGBA16F: return "RGBA16F";
        case ETextureFormat::R8:      return "R8";
        case ETextureFormat::R16F:    return "R16F";
        }
        return "RGBA8";
    }

    /**
     * An offscreen render target: one colour attachment and an optional depth/stencil. With
     * Samples above 1 it is drawn multisampled and resolved into its colour texture when its pass
     * ends: sampling it always reads one sample per pixel.
     * The 2D renderer orders what it draws itself and tests neither depth nor stencil: ask for
     * DepthStencil only for a pass that does.
     */
    struct FramebufferSpec
    {
        Uint32         Width         = 1;
        Uint32         Height        = 1;
        bool           DepthStencil  = false;
        ETextureFormat ColorFormat   = ETextureFormat::RGBA8;

        /** How the colour is filtered when sampled as a texture (off: nearest texel). */
        bool           bLinearFilter = true;

        /** Samples per pixel while drawn. 1: none. Capped by the device's most (RHICapabilities::MaxSamples). */
        Uint32         Samples       = 1;
    };

    // =============================================================================
    // IFramebuffer
    // =============================================================================
    /**
     * Offscreen render target (an editor viewport, the scene and its post-process passes).
     * Created by IRHIDevice::CreateFramebuffer (editor code: RenderResources::CreateFramebuffer).
     */
    class IFramebuffer
    {
        // =============================================================================
        // DTOR
        // =============================================================================
    public:
        virtual ~IFramebuffer() = default;

        // =============================================================================
        // Functions
        // =============================================================================
    public:
        // Makes it the draw target (also sets the viewport to its size).
        virtual void Bind()   = 0;
        // Restores the default (window) framebuffer. A multisampled one is resolved first.
        virtual void Unbind() = 0;

        // Reallocates the attachments at a new size. Ignores a zero dimension.
        virtual void Resize(Uint32 InWidth, Uint32 InHeight) = 0;

        //------------------------------------------------------------------------------
        // Get

        /**
         * Binds the colour attachment to texture unit InSlot. For the backend's bind groups: a pass
         * gives the framebuffer to its group (IBindGroup::SetTexture) instead of calling this.
         */
        virtual void BindColorTexture(Uint32 InSlot) const = 0;

        // Raw colour attachment handle, for editor display (ImGui::Image) only.
        virtual Uint32 GetColorAttachmentID() const noexcept = 0;
        virtual Uint32 GetWidth()             const noexcept = 0;
        virtual Uint32 GetHeight()            const noexcept = 0;

        /** Samples per pixel while drawn, as the device gave them. */
        virtual Uint32 GetSamples()           const noexcept { return 1; }

        /**
         * Reads what was last drawn into it (for a check or a capture, not every frame: it waits for the
         * GPU). An RGBA8 framebuffer only.
         * @param OutRGBA Receives Width * Height RGBA pixels, rows from top to bottom
         * @return False when it cannot be read (another format, nothing allocated)
         */
        virtual bool ReadPixels(TDynArray<Uint8>& OutRGBA) const = 0;
    };

    // =============================================================================
    // FramebufferTexture — a framebuffer's colour attachment seen as a texture, so a draw can
    //   sample it like any other (a shadow map in a sprite batch). Does not own the framebuffer
    //   and follows its resizes.
    // =============================================================================
    class FramebufferTexture final : public ITexture2D
    {
    public:
        explicit FramebufferTexture(const IFramebuffer& InFramebuffer) noexcept : m_Framebuffer(&InFramebuffer) {}

        //~Begin ITexture2D interface
    public:
        void Bind(Uint32 InSlot = 0) const override { m_Framebuffer->BindColorTexture(InSlot); }

        // Nothing to undo: the next texture bound to the unit replaces it.
        void Unbind() const override {}

        Uint32 GetWidth()      const noexcept override { return m_Framebuffer->GetWidth(); }
        Uint32 GetHeight()     const noexcept override { return m_Framebuffer->GetHeight(); }
        Uint32 GetRendererID() const noexcept override { return m_Framebuffer->GetColorAttachmentID(); }
        bool   IsLoaded()      const noexcept override { return m_Framebuffer->GetColorAttachmentID() != 0; }
        //~End ITexture2D interface

    private:
        const IFramebuffer* m_Framebuffer = nullptr;
    };
}
