#pragma once

#include "Core/OpaaxTypes.h"
#include "Core/Reflection/OpaaxEnum.h"
#include "Renderer/Textures/SliceMode.h"

namespace Opaax
{
    /** How a world sprite fills its Size with its image. */
    enum class ESpriteDrawMode : Uint8
    {
        Simple,   // the whole image stretched over the sprite
        Sliced,   // corners kept, edges and centre stretched
        Tiled,    // corners kept, edges and centre repeated, the last tile cut
        TileFit   // corners kept, edges and centre repeated a whole number of times, stretched to fit
    };

    /** Enum to string. */
    inline const char* ToString(const ESpriteDrawMode InMode) noexcept
    {
        switch (InMode)
        {
        case ESpriteDrawMode::Simple:  return "Simple";
        case ESpriteDrawMode::Sliced:  return "Sliced";
        case ESpriteDrawMode::Tiled:   return "Tiled";
        case ESpriteDrawMode::TileFit: return "TileFit";
        }

        return "Simple";
    }

    /** The slice fill a draw mode uses (Simple has none: it reads as Stretch). */
    inline ESliceMode ToSliceMode(const ESpriteDrawMode InMode) noexcept
    {
        switch (InMode)
        {
        case ESpriteDrawMode::Tiled:   return ESliceMode::Tile;
        case ESpriteDrawMode::TileFit: return ESliceMode::TileFit;
        default:                       return ESliceMode::Stretch;
        }
    }
}

OPAAX_ENUM_VALUES(Opaax::ESpriteDrawMode, Simple, Sliced, Tiled, TileFit)
