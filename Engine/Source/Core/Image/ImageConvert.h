#pragma once

#include "Core/OpaaxTypes.h"

namespace Opaax::ImageConvert
{
    // =============================================================================
    // ImageConvert — 8-bit pixels from one channel layout to another.
    // =============================================================================

    /**
     * InRGBA's pixels without their alpha: 3 bytes a pixel, in the same row order.
     * @param InRGBA InWidth * InHeight * 4 bytes
     * @return Empty for a zero size or too few bytes
     */
    TDynArray<Uint8> RgbaToRgb(const TDynArray<Uint8>& InRGBA, Uint32 InWidth, Uint32 InHeight);
}
