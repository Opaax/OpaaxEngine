#pragma once

#include "Core/OpaaxTypes.h"
#include "Core/Maths/MathTypes.h"

namespace Opaax
{
    class RendererManager;
    class IFramebuffer;
    class ITexture2D;
    class RuntimeTexture;
    struct FramebufferSpec;
    struct TextureDesc;
    struct PaintStamp;
    struct TextureRegion;
    enum class EPaintMode : Uint8;
}

namespace Opaax::RenderResources
{
    // =============================================================================
    // RenderResources — GPU resources made, and textures painted, through a renderer. Each call takes
    //   the renderer (IEngine::GetRenderer), null without a render device: then nothing is made and
    //   nothing is painted (a headless run keeps images as CPU pixels). Release what is made while the
    //   renderer is alive.
    // =============================================================================

    /**
     * An offscreen framebuffer.
     * @return Null without a renderer or a device
     */
    TUniquePtr<IFramebuffer> CreateFramebuffer(RendererManager* InRenderer, const FramebufferSpec& InSpec);

    /**
     * A GPU texture from decoded pixels, read and written as InDesc says (TextureDesc).
     * @param InPixels Tightly packed, Width * Height * Channels bytes, bottom row first. Copied.
     * @return Null without a renderer or a device
     */
    TUniquePtr<ITexture2D> CreateTexture(RendererManager* InRenderer, const TextureDesc& InDesc, const void* InPixels);

    /**
     * A framebuffer that draws into InTexture, a paintable texture (TextureDesc::bPaintable).
     * @return Release it before InTexture. Null without a renderer or a device, or for a texture that is
     *   not paintable.
     */
    TUniquePtr<IFramebuffer> CreateTextureTarget(RendererManager* InRenderer, ITexture2D& InTexture);

    /**
     * Queues InStamps to be painted into InTarget, a paintable texture, before the next frame's views
     * (RuntimeTexture::Paint checks it is paintable).
     * @return How many stamps were dropped because they draw nothing; 0 without a renderer
     */
    Uint32 Paint(RendererManager* InRenderer, const RuntimeTexture& InTarget, const TDynArray<PaintStamp>& InStamps,
                 EPaintMode InMode);

    /** Queues a clear of InRegion (inside InTarget) to InPremultipliedColor, in order with its paint. */
    void Clear(RendererManager* InRenderer, const RuntimeTexture& InTarget, const TextureRegion& InRegion,
               const Vector4F& InPremultipliedColor);
}
