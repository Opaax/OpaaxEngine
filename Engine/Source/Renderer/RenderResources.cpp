#include "Renderer/RenderResources.h"

#include "Renderer/RendererManager.h"
#include "RHI/Framebuffer.h"
#include "RHI/Texture.h"

namespace Opaax::RenderResources
{
    TUniquePtr<IFramebuffer> CreateFramebuffer(RendererManager* InRenderer, const FramebufferSpec& InSpec)
    {
        return InRenderer != nullptr ? InRenderer->CreateFramebuffer(InSpec) : nullptr;
    }

    TUniquePtr<ITexture2D> CreateTexture(RendererManager* InRenderer, const TextureDesc& InDesc, const void* InPixels)
    {
        return InRenderer != nullptr ? InRenderer->CreateTexture(InDesc, InPixels) : nullptr;
    }

    TUniquePtr<IFramebuffer> CreateTextureTarget(RendererManager* InRenderer, ITexture2D& InTexture)
    {
        return InRenderer != nullptr ? InRenderer->CreateTextureTarget(InTexture) : nullptr;
    }

    Uint32 Paint(RendererManager* InRenderer, const RuntimeTexture& InTarget, const TDynArray<PaintStamp>& InStamps,
                 const EPaintMode InMode)
    {
        return InRenderer != nullptr ? InRenderer->QueuePaint(InTarget, InStamps, InMode) : 0u;
    }

    void Clear(RendererManager* InRenderer, const RuntimeTexture& InTarget, const TextureRegion& InRegion,
               const Vector4F& InPremultipliedColor)
    {
        if (InRenderer != nullptr)
        {
            InRenderer->QueueClear(InTarget, InRegion, InPremultipliedColor);
        }
    }
}
