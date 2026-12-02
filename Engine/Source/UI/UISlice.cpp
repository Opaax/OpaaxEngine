#include "UI/UISlice.h"

#include "Core/Maths/Maths.h"

namespace Opaax
{
    namespace
    {
        /** The slice as UI quads; false, with nothing appended, past the tile cap. */
        bool BuildInto(const Bounds2D& InRect, const UIMargin& InBorderPixels, const float InBorderScale,
                       const Vector2F& InTextureSize, const ESliceMode InMode, TDynArray<UIQuad>& OutQuads)
        {
            TDynArray<SliceQuad> lPieces;
            if (!BuildSliceQuads(InRect, InBorderPixels, InBorderScale, InTextureSize, InMode, UI_MAX_TILED_QUADS, lPieces))
            {
                return false;
            }

            OutQuads.reserve(OutQuads.size() + lPieces.size());
            for (const SliceQuad& lPiece : lPieces)
            {
                UIQuad& lQuad = OutQuads.emplace_back();
                lQuad.Bounds  = lPiece.Bounds();
                lQuad.UVMin   = lPiece.UVMin;
                lQuad.UVMax   = lPiece.UVMax;
            }

            return true;
        }
    }

    void BuildSlicedQuads(const Bounds2D& InRect, const UIMargin& InBorderPixels,
                          const Vector2F& InTextureSize, TDynArray<UIQuad>& OutQuads)
    {
        BuildSlicedQuads(InRect, InBorderPixels, 1.f, InTextureSize, OutQuads);
    }

    void BuildSlicedQuads(const Bounds2D& InRect, const UIMargin& InBorderPixels, const float InBorderScale,
                          const Vector2F& InTextureSize, TDynArray<UIQuad>& OutQuads)
    {
        BuildInto(InRect, InBorderPixels, InBorderScale, InTextureSize, ESliceMode::Stretch, OutQuads);
    }

    bool BuildTiledQuads(const Bounds2D& InRect, const UIMargin& InBorderPixels, const float InBorderScale,
                         const Vector2F& InTextureSize, TDynArray<UIQuad>& OutQuads, const ESliceMode InMode)
    {
        return BuildInto(InRect, InBorderPixels, InBorderScale, InTextureSize,
                         InMode == ESliceMode::TileFit ? ESliceMode::TileFit : ESliceMode::Tile, OutQuads);
    }

    void ClipQuadsTo(TDynArray<UIQuad>& InOutQuads, const Bounds2D& InClip)
    {
        const Vector2F lClipMin = InClip.Min();
        const Vector2F lClipMax = InClip.Max();

        Uint64 lKept = 0;

        for (UIQuad& lQuad : InOutQuads)
        {
            const Vector2F lQuadMin = lQuad.Bounds.Min();
            const Vector2F lQuadMax = lQuad.Bounds.Max();

            const Vector2F lNewMin{ Maths::Max(lQuadMin.x, lClipMin.x), Maths::Max(lQuadMin.y, lClipMin.y) };
            const Vector2F lNewMax{ Maths::Min(lQuadMax.x, lClipMax.x), Maths::Min(lQuadMax.y, lClipMax.y) };

            if (lNewMax.x <= lNewMin.x || lNewMax.y <= lNewMin.y)
            {
                continue;
            }

            const Vector2F lQuadSize = lQuadMax - lQuadMin;
            const Vector2F lUVSize   = lQuad.UVMax - lQuad.UVMin;

            if (lQuadSize.x > 0.f)
            {
                lQuad.UVMin.x = lQuad.UVMin.x + lUVSize.x * ((lNewMin.x - lQuadMin.x) / lQuadSize.x);
                lQuad.UVMax.x = lQuad.UVMin.x + lUVSize.x * ((lNewMax.x - lNewMin.x) / lQuadSize.x);
            }

            if (lQuadSize.y > 0.f)
            {
                lQuad.UVMin.y = lQuad.UVMin.y + lUVSize.y * ((lNewMin.y - lQuadMin.y) / lQuadSize.y);
                lQuad.UVMax.y = lQuad.UVMin.y + lUVSize.y * ((lNewMax.y - lNewMin.y) / lQuadSize.y);
            }

            lQuad.Bounds = Bounds2D::FromMinMax(lNewMin, lNewMax);

            // Compacted in place.
            InOutQuads[lKept] = lQuad;
            ++lKept;
        }

        InOutQuads.resize(lKept);
    }

    void MapQuadUVsInto(TDynArray<UIQuad>& InOutQuads, const Vector2F& InUVMin, const Vector2F& InUVMax) noexcept
    {
        const Vector2F lSpan = InUVMax - InUVMin;

        for (UIQuad& lQuad : InOutQuads)
        {
            lQuad.UVMin = InUVMin + lQuad.UVMin * lSpan;
            lQuad.UVMax = InUVMin + lQuad.UVMax * lSpan;
            lQuad.UVFrame = MakeUVBounds(InUVMin, InUVMax);
        }
    }
}
