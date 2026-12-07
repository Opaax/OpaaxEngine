#include "Renderer/Textures/ImageDecode.h"

// The implementation is in Texture2D.cpp.
#include <stb/stb_image.h>

namespace Opaax
{
    bool DecodeImageRgba(const TDynArray<Uint8>& InBytes, DecodedImage& OutImage)
    {
        OutImage = DecodedImage{};
        if (InBytes.empty())
        {
            return false;
        }

        // The flip is per thread and Texture2D turns it on: rows stay in the file's order here.
        stbi_set_flip_vertically_on_load_thread(0);

        int      lWidth    = 0;
        int      lHeight   = 0;
        int      lChannels = 0;
        stbi_uc* lPixels   = stbi_load_from_memory(InBytes.data(), static_cast<int>(InBytes.size()), &lWidth,
                                                   &lHeight, &lChannels, 4);
        if (lPixels == nullptr)
        {
            return false;
        }

        OutImage.Width  = static_cast<Uint32>(lWidth);
        OutImage.Height = static_cast<Uint32>(lHeight);
        OutImage.Rgba.assign(lPixels, lPixels + static_cast<size_t>(lWidth) * static_cast<size_t>(lHeight) * 4u);
        stbi_image_free(lPixels);
        return true;
    }
}
