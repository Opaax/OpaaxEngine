#include "Renderer/SpriteSlicing.h"

#include "Core/Maths/Maths.h"
#include "Renderer/Components/SpriteComponent.h"

namespace Opaax
{
    SpritePiecesInfo BuildSpritePieces(const SpriteComponent& InSprite, const Vector2F& InImagePixels,
                                       const Margin& InFrameBorder, TDynArray<SliceQuad>& OutPieces)
    {
        SpritePiecesInfo lInfo;
        lInfo.ImagePixels = InImagePixels;

        const Vector2F lHalf = InSprite.Size * 0.5f;
        const Bounds2D lRect = Bounds2D::FromMinMax(-lHalf, lHalf);

        if (!InSprite.Border.IsZero())
        {
            lInfo.Border       = InSprite.Border;
            lInfo.BorderSource = ESpriteBorderSource::Sprite;
        }
        else if (!InFrameBorder.IsZero())
        {
            lInfo.Border       = InFrameBorder;
            lInfo.BorderSource = ESpriteBorderSource::Frame;
        }

        const auto lAddWhole = [&OutPieces, &lHalf]()
        {
            SliceQuad& lWhole = OutPieces.emplace_back();
            lWhole.Min = -lHalf;
            lWhole.Max = lHalf;
        };

        // Simple, or a slice with nothing to keep: the whole image over the sprite.
        const bool bNoBorder = lInfo.BorderSource == ESpriteBorderSource::None;
        if (InSprite.DrawMode == ESpriteDrawMode::Simple || (InSprite.DrawMode == ESpriteDrawMode::Sliced && bNoBorder))
        {
            lAddWhole();
            return lInfo;
        }

        const Uint64 lBefore = OutPieces.size();
        if (!BuildSliceQuads(lRect, lInfo.Border, InSprite.BorderScale, InImagePixels, ToSliceMode(InSprite.DrawMode),
                             WORLD_MAX_TILED_QUADS, OutPieces))
        {
            lAddWhole();
            lInfo.bStretched = true;
            return lInfo;
        }

        lInfo.Mode   = InSprite.DrawMode;
        lInfo.Pieces = OutPieces.size() - lBefore;
        return lInfo;
    }

    OpaaxString DescribeSpritePieces(const SpritePiecesInfo& InInfo, const ESpriteDrawMode InAsked, const Int32 InFrame)
    {
        const char* lAsked = ToString(InAsked);

        if (InAsked == ESpriteDrawMode::Simple)
        {
            return "Simple: drawn whole";
        }
        if (InInfo.bStretched)
        {
            return OpaaxString::Format("{}: past {} tiles, drawn stretched", lAsked, WORLD_MAX_TILED_QUADS);
        }

        const Margin& lB = InInfo.Border;
        switch (InInfo.BorderSource)
        {
        case ESpriteBorderSource::Sprite:
            return OpaaxString::Format("{}: own border L{} R{} B{} T{}, {} pieces", lAsked,
                                       lB.Left, lB.Right, lB.Bottom, lB.Top, InInfo.Pieces);
        case ESpriteBorderSource::Frame:
            return OpaaxString::Format("{}: frame {}'s border L{} R{} B{} T{}, {} pieces", lAsked, InFrame,
                                       lB.Left, lB.Right, lB.Bottom, lB.Top, InInfo.Pieces);
        default:
            break;
        }

        return InInfo.Mode == ESpriteDrawMode::Simple
                   ? OpaaxString::Format("{}: no border, drawn whole", lAsked)
                   : OpaaxString::Format("{}: no border, the whole image repeated, {} pieces", lAsked, InInfo.Pieces);
    }

    SpritePlacement SpritePlacement::Make(const Vector2F& InPosition, const float InRotationRad, const Vector2F& InScale) noexcept
    {
        SpritePlacement lPlacement;
        lPlacement.Position = InPosition;
        lPlacement.Scale    = InScale;

        if (InRotationRad != 0.f)
        {
            lPlacement.Cos = Maths::Cos(InRotationRad);
            lPlacement.Sin = Maths::Sin(InRotationRad);
        }

        return lPlacement;
    }

    Vector2F PlaceSpritePoint(const Vector2F& InLocal, const SpritePlacement& InPlacement) noexcept
    {
        const float lX = InLocal.x * InPlacement.Scale.x;
        const float lY = InLocal.y * InPlacement.Scale.y;

        return { InPlacement.Position.x + (InPlacement.Cos * lX - InPlacement.Sin * lY),
                 InPlacement.Position.y + (InPlacement.Sin * lX + InPlacement.Cos * lY) };
    }

    QuadCorners PlaceSpritePiece(const SliceQuad& InPiece, const SpritePlacement& InPlacement) noexcept
    {
        QuadCorners lCorners;
        lCorners.BL = PlaceSpritePoint({ InPiece.Min.x, InPiece.Min.y }, InPlacement);
        lCorners.BR = PlaceSpritePoint({ InPiece.Max.x, InPiece.Min.y }, InPlacement);
        lCorners.TR = PlaceSpritePoint({ InPiece.Max.x, InPiece.Max.y }, InPlacement);
        lCorners.TL = PlaceSpritePoint({ InPiece.Min.x, InPiece.Max.y }, InPlacement);
        return lCorners;
    }
}
