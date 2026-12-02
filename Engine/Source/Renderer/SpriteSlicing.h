#pragma once

#include "Core/OpaaxTypes.h"
#include "Core/String/OpaaxString.hpp"
#include "Core/Maths/Margin.h"
#include "Core/Maths/MathTypes.h"
#include "Renderer/Components/SpriteDrawMode.h"
#include "Renderer/QuadCorners.h"
#include "Renderer/Textures/SliceGeometry.h"

namespace Opaax
{
    struct SpriteComponent;

    // =============================================================================
    // Sprite slicing — a world sprite cut into pieces in its own space (centred on 0, Size wide),
    //   then each corner placed in the world by the entity's pose. Pure functions.
    // =============================================================================

    /** The most pieces a tiled world sprite may take; past it the sprite is drawn stretched. */
    inline constexpr Uint64 WORLD_MAX_TILED_QUADS = 256;

    /** Where a sprite's slice border comes from. */
    enum class ESpriteBorderSource : Uint8
    {
        None,     // no border: drawn whole (or the whole image tiled)
        Sprite,   // the sprite's own Border
        Frame     // the sheet frame's Border
    };

    /** Enum to string. */
    inline const char* ToString(const ESpriteBorderSource InSource) noexcept
    {
        switch (InSource)
        {
        case ESpriteBorderSource::None:   return "none";
        case ESpriteBorderSource::Sprite: return "sprite";
        case ESpriteBorderSource::Frame:  return "frame";
        }

        return "none";
    }

    /** What a sprite draws: the mode in effect, its border and how many pieces. */
    struct SpritePiecesInfo
    {
        /** The mode drawn: Simple when the sprite asks for it, or slices without a border, or is stretched. */
        ESpriteDrawMode     Mode         = ESpriteDrawMode::Simple;
        ESpriteBorderSource BorderSource = ESpriteBorderSource::None;
        /** The image's size in texture pixels (the frame's, or the texture's). */
        Vector2F            ImagePixels  = { 0.f, 0.f };
        /** The border used, in texture pixels. */
        Margin              Border;
        Uint64              Pieces       = 1;
        /** True when tiling would take more than WORLD_MAX_TILED_QUADS pieces: drawn whole instead. */
        bool                bStretched   = false;
    };

    /**
     * A sprite's pieces in its own space, appended to OutPieces: centred on 0, Size wide, UVs 0..1
     * across the image (map them into a sheet frame after). Simple, or Sliced without a border, is
     * one piece. The sprite's own Border wins over InFrameBorder when not all zero.
     * @param InImagePixels The image's size in texture pixels (the frame's, or the texture's)
     */
    SpritePiecesInfo BuildSpritePieces(const SpriteComponent& InSprite, const Vector2F& InImagePixels,
                                       const Margin& InFrameBorder, TDynArray<SliceQuad>& OutPieces);

    /**
     * What a sprite draws, for a person: "Sliced: frame 3's border L16 R16 B16 T16, 9 pieces",
     * "Sliced: no border, drawn whole", "Tiled: past 256 tiles, drawn stretched".
     */
    OpaaxString DescribeSpritePieces(const SpritePiecesInfo& InInfo, ESpriteDrawMode InAsked, Int32 InFrame);

    /** The entity's pose as applied to a sprite's points: scale, then rotate, then move. */
    struct SpritePlacement
    {
        Vector2F Position = { 0.f, 0.f };
        Vector2F Scale    = { 1.f, 1.f };
        float    Cos      = 1.f;
        float    Sin      = 0.f;

        /** The placement for a pose; a zero rotation keeps Cos 1 and Sin 0 exactly. */
        static SpritePlacement Make(const Vector2F& InPosition, float InRotationRad, const Vector2F& InScale) noexcept;
    };

    /** A point of the sprite's space in the world: Position + R(rotation) * (Scale * point). */
    Vector2F PlaceSpritePoint(const Vector2F& InLocal, const SpritePlacement& InPlacement) noexcept;

    /** A piece's corners in the world. Pieces that share an edge in local space share it exactly here. */
    QuadCorners PlaceSpritePiece(const SliceQuad& InPiece, const SpritePlacement& InPlacement) noexcept;
}
