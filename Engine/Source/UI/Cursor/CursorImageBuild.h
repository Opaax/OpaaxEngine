#pragma once

#include "Core/Maths/MathTypes.h"
#include "Core/OpaaxTypes.h"
#include "Platform/Window/CursorTypes.h"
#include "Renderer/Textures/ImageDecode.h"

namespace Opaax
{
    // =============================================================================
    // Cursor pictures for the window: a UICursor's pixels at the size it has on screen. Pure, so the
    //   sizes are tested without a window.
    // =============================================================================

    /** The largest cursor side, in pixels: OSes refuse or crop bigger ones. */
    inline constexpr Int32 MAX_CURSOR_PIXELS = 256;

    /**
     * How many window pixels tall a cursor of InSize UI reference pixels is: InSize scaled by the window's
     * height over the UI's reference height, rounded, 1 to MAX_CURSOR_PIXELS. A window of no height (or
     * no reference height) gives InSize itself.
     */
    Int32 CursorPixelHeight(float InSize, Uint32 InWindowHeight, float InReferenceHeight);

    /**
     * InPixels at CursorPixelHeight (the width keeps the picture's aspect). InHotSpot is a 0-1 fraction of
     * the picture from its top-left, turned into a texel kept inside the picture. Key: InId with the size, so each size is its own OS cursor.
     * @return an empty picture when InPixels is empty
     */
    CursorImage BuildCursorImage(const DecodedImage& InPixels, Vector2F InHotSpot, float InSize, Uint32 InWindowHeight,
                                 float InReferenceHeight, Uint64 InId);
}
