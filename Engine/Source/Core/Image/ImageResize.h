#pragma once

#include "Core/OpaaxTypes.h"

namespace Opaax
{
    /**
     * InRgba (InWidth x InHeight, RGBA8, rows in any order) resized to OutWidth x OutHeight, rows in the
     * same order. Filtered over premultiplied colour, so a transparent texel's colour never bleeds:
     * bilinear when growing, an average of the covered texels when shrinking.
     * @return OutWidth * OutHeight * 4 bytes; empty when a size is 0 or the pixels do not fill InWidth x InHeight
     */
    TDynArray<Uint8> ResizeRgba(const TDynArray<Uint8>& InRgba, Uint32 InWidth, Uint32 InHeight, Uint32 OutWidth,
                                Uint32 OutHeight);
}
