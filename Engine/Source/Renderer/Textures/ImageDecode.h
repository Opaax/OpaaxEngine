#pragma once

#include "Core/OpaaxTypes.h"

namespace Opaax
{
    /** An image's pixels on the CPU: RGBA8, top row first. */
    struct DecodedImage
    {
        Uint32           Width  = 0;
        Uint32           Height = 0;
        TDynArray<Uint8> Rgba;

        bool IsEmpty() const noexcept { return Width == 0u || Height == 0u || Rgba.empty(); }
    };

    /**
     * Decodes an image file's bytes (PNG, JPG, TGA, BMP...) to RGBA8, top row first, whatever its
     * channels. For pictures kept on the CPU (a cursor); textures decode in Texture2D::LoadSource.
     * @return false when the bytes are no image stb can read (OutImage is then empty)
     */
    bool DecodeImageRgba(const TDynArray<Uint8>& InBytes, DecodedImage& OutImage);
}
