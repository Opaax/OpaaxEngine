#pragma once

#include "Core/OpaaxTypes.h"
#include "Core/Maths/Bounds2D.h"
#include "Core/Maths/Margin.h"
#include "Core/Maths/MathTypes.h"
#include "Renderer/Textures/SliceMode.h"

namespace Opaax
{
    // =============================================================================
    // Slice geometry — a rect cut into pieces that keep an image's border (nine-slice) and stretch
    //   or repeat its edges and centre. Shared by UI images and world sprites. Pure functions.
    // =============================================================================

    /**
     * One piece of a sliced rect: where it is and which part of the image (0..1) it shows. Kept as
     * corners so neighbouring pieces share their edge values exactly.
     */
    struct SliceQuad
    {
        Vector2F Min   = { 0.f, 0.f };
        Vector2F Max   = { 0.f, 0.f };
        Vector2F UVMin = { 0.f, 0.f };
        Vector2F UVMax = { 1.f, 1.f };

        Bounds2D Bounds() const noexcept { return Bounds2D::FromMinMax(Min, Max); }
    };

    /**
     * The pieces covering InRect with InBorderPixels kept, appended to OutQuads.
     *   - a border pixel takes InBorderScale units (zero or less reads as 1);
     *   - zero-width rows and columns are skipped (a left/right-only border gives 3 pieces);
     *   - a rect smaller than its borders shrinks them proportionally (UVs keep the border);
     *   - an image without size gives one piece;
     *   - Tile repeats the edges and centre at their source size times InBorderScale from the left and
     *     bottom, the last tile cut with its UVs; a zero border repeats the whole image;
     *   - TileFit repeats them max(1, round(length / tile)) times, each tile stretched a little to fit
     *     and showing its whole source, the last one ending on the edge.
     * @param InMaxQuads The most pieces a tiled rect may take; Stretch ignores it
     * @return False, appending nothing, when tiling would take more than InMaxQuads pieces
     */
    bool BuildSliceQuads(const Bounds2D& InRect, const Margin& InBorderPixels, float InBorderScale,
                         const Vector2F& InSourcePixels, ESliceMode InMode, Uint64 InMaxQuads,
                         TDynArray<SliceQuad>& OutQuads);

    /** InBorderScale as a slice uses it: zero or less (or not a number) is 1. */
    float SanitizeBorderScale(float InBorderScale) noexcept;

    /** Maps the pieces' 0..1 UVs into InUVMin..InUVMax (a sheet frame). */
    void MapSliceUVsInto(TDynArray<SliceQuad>& InOutQuads, const Vector2F& InUVMin, const Vector2F& InUVMax) noexcept;
}
