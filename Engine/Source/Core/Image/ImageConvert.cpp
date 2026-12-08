#include "Core/Image/ImageConvert.h"

namespace Opaax::ImageConvert
{
    TDynArray<Uint8> RgbaToRgb(const TDynArray<Uint8>& InRGBA, const Uint32 InWidth, const Uint32 InHeight)
    {
        const Uint64 lPixels = static_cast<Uint64>(InWidth) * InHeight;
        if (lPixels == 0 || InRGBA.size() < lPixels * 4)
        {
            return {};
        }

        TDynArray<Uint8> lRGB(lPixels * 3);
        const Uint8* lFrom = InRGBA.data();
        Uint8*       lTo   = lRGB.data();
        for (Uint64 lPixel = 0; lPixel < lPixels; ++lPixel, lFrom += 4, lTo += 3)
        {
            lTo[0] = lFrom[0];
            lTo[1] = lFrom[1];
            lTo[2] = lFrom[2];
        }
        return lRGB;
    }
}
