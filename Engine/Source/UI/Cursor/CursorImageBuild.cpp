#include "UI/Cursor/CursorImageBuild.h"

#include "Core/Image/ImageResize.h"
#include "Core/Maths/Maths.h"

namespace Opaax
{
    Int32 CursorPixelHeight(const float InSize, const Uint32 InWindowHeight, const float InReferenceHeight)
    {
        const float lScale = (InWindowHeight > 0u && InReferenceHeight > 0.f)
                           ? static_cast<float>(InWindowHeight) / InReferenceHeight
                           : 1.f;
        return Maths::Clamp(Maths::RoundToInt32(InSize * lScale), 1, MAX_CURSOR_PIXELS);
    }

    CursorImage BuildCursorImage(const DecodedImage& InPixels, const Vector2F InHotSpot, const float InSize,
                                 const Uint32 InWindowHeight, const float InReferenceHeight, const Uint64 InId)
    {
        CursorImage lImage;
        if (InPixels.IsEmpty())
        {
            return lImage;
        }

        const Int32 lHeight = CursorPixelHeight(InSize, InWindowHeight, InReferenceHeight);
        const float lScale  = static_cast<float>(lHeight) / static_cast<float>(InPixels.Height);
        const Int32 lWidth  = Maths::Clamp(Maths::RoundToInt32(static_cast<float>(InPixels.Width) * lScale), 1,
                                           MAX_CURSOR_PIXELS);

        lImage.Width  = lWidth;
        lImage.Height = lHeight;
        // The hot spot is a fraction of the picture: the same point at any built size.
        lImage.HotX   = Maths::Clamp(Maths::RoundToInt32(InHotSpot.x * static_cast<float>(lWidth)), 0, lWidth - 1);
        lImage.HotY   = Maths::Clamp(Maths::RoundToInt32(InHotSpot.y * static_cast<float>(lHeight)), 0, lHeight - 1);
        lImage.Rgba   = ResizeRgba(InPixels.Rgba, InPixels.Width, InPixels.Height, static_cast<Uint32>(lWidth),
                                   static_cast<Uint32>(lHeight));

        // One OS cursor per picture and size.
        lImage.Key = (InId * 1099511628211ull) ^ (static_cast<Uint64>(lWidth) << 16u) ^ static_cast<Uint64>(lHeight);
        return lImage;
    }
}
