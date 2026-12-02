#include "Renderer/Textures/SliceGeometry.h"

#include "Core/Maths/Maths.h"

namespace Opaax
{
    namespace
    {
        /** Keeps a pair of opposite edges inside InExtent, scaled to keep their ratio. */
        void FitPair(float& InOutLow, float& InOutHigh, const float InExtent) noexcept
        {
            InOutLow  = Maths::Max(0.f, InOutLow);
            InOutHigh = Maths::Max(0.f, InOutHigh);

            const float lSum = InOutLow + InOutHigh;
            if (lSum > InExtent && lSum > 0.f)
            {
                const float lScale = InExtent / lSum;
                InOutLow  *= lScale;
                InOutHigh *= lScale;
            }
        }

        /** One column or row of the grid: where it is and which part of the image it shows. */
        struct SliceSpan
        {
            float From   = 0.f;
            float To     = 0.f;
            float UVFrom = 0.f;
            float UVTo   = 1.f;
        };

        /** One axis of a slice: the borders' ends, the middle's UVs and its tile length. */
        struct SliceAxis
        {
            float Min = 0.f, Low = 0.f, High = 0.f, Max = 0.f;
            float UVLow = 0.f, UVHigh = 1.f;
            float Tile = 0.f;   // a middle tile's length; 0: stretched
            bool  bFit = false; // a whole number of tiles, stretched to fit
        };

        /** One axis: the UVs keep the authored border, the geometry is fitted into the rect. */
        SliceAxis MakeAxis(const float InMin, const float InMax, const float InLowPx, const float InHighPx,
                           const float InScale, const float InSourcePx) noexcept
        {
            float lUvLow = InLowPx, lUvHigh = InHighPx;
            FitPair(lUvLow, lUvHigh, InSourcePx);

            // A border pixel takes InScale units.
            float lLow = InLowPx * InScale, lHigh = InHighPx * InScale;
            FitPair(lLow, lHigh, InMax - InMin);

            SliceAxis lAxis;
            lAxis.Min    = InMin;
            lAxis.Low    = InMin + lLow;
            lAxis.High   = InMax - lHigh;
            lAxis.Max    = InMax;
            lAxis.UVLow  = lUvLow / InSourcePx;
            lAxis.UVHigh = 1.f - lUvHigh / InSourcePx;
            return lAxis;
        }

        /** How many spans the middle takes: 1 stretched, else as many tiles as cover it (InMaxQuads + 1 past the cap). */
        Uint64 MiddleCount(const SliceAxis& InAxis, const Uint64 InMaxQuads) noexcept
        {
            const float lLength = InAxis.High - InAxis.Low;
            if (InAxis.Tile <= 0.f || lLength <= 0.f)
            {
                return 1;
            }

            // Fitted: the nearest whole number of tiles. Cut: a last tile thinner than a thousandth of
            // one is rounding, the one before it is stretched by that much.
            const float lCount = InAxis.bFit ? Maths::Max(1.f, Maths::Floor(lLength / InAxis.Tile + 0.5f))
                                             : Maths::Ceil(lLength / InAxis.Tile - 0.001f);
            if (lCount > static_cast<float>(InMaxQuads))
            {
                return InMaxQuads + 1;
            }

            return lCount < 1.f ? 1 : static_cast<Uint64>(lCount);
        }

        /** The axis's spans, low to high; empty ones are left out. */
        void MakeSpans(const SliceAxis& InAxis, const Uint64 InMaxQuads, TDynArray<SliceSpan>& OutSpans)
        {
            auto lAdd = [&OutSpans](const float InFrom, const float InTo, const float InUVFrom, const float InUVTo)
            {
                if (InTo > InFrom)
                {
                    OutSpans.push_back({ InFrom, InTo, InUVFrom, InUVTo });
                }
            };

            lAdd(InAxis.Min, InAxis.Low, 0.f, InAxis.UVLow);

            if (InAxis.Tile <= 0.f)
            {
                lAdd(InAxis.Low, InAxis.High, InAxis.UVLow, InAxis.UVHigh);
            }
            else
            {
                const Uint64 lCount = MiddleCount(InAxis, InMaxQuads);
                const float  lStep  = InAxis.bFit ? (InAxis.High - InAxis.Low) / static_cast<float>(lCount) : InAxis.Tile;
                for (Uint64 lIndex = 0; lIndex < lCount; ++lIndex)
                {
                    // Both ends from Low + Step * i: neighbouring tiles share their edge exactly.
                    const float lFrom = InAxis.Low + lStep * static_cast<float>(lIndex);
                    const float lTo   = lIndex + 1 == lCount ? InAxis.High
                                                             : InAxis.Low + lStep * static_cast<float>(lIndex + 1);
                    // Below 1 for a cut tile; a fitted one shows its whole source.
                    const float lPart = InAxis.bFit ? 1.f : Maths::Min(1.f, (lTo - lFrom) / InAxis.Tile);
                    lAdd(lFrom, lTo, InAxis.UVLow, InAxis.UVLow + (InAxis.UVHigh - InAxis.UVLow) * lPart);
                }
            }

            lAdd(InAxis.High, InAxis.Max, InAxis.UVHigh, 1.f);
        }
    }

    float SanitizeBorderScale(const float InBorderScale) noexcept
    {
        return InBorderScale > 0.f ? InBorderScale : 1.f;   // a NaN fails the test too
    }

    bool BuildSliceQuads(const Bounds2D& InRect, const Margin& InBorderPixels, const float InBorderScale,
                         const Vector2F& InSourcePixels, const ESliceMode InMode, const Uint64 InMaxQuads,
                         TDynArray<SliceQuad>& OutQuads)
    {
        if (InSourcePixels.x <= 0.f || InSourcePixels.y <= 0.f)
        {
            SliceQuad& lWhole = OutQuads.emplace_back();
            lWhole.Min = InRect.Min();
            lWhole.Max = InRect.Max();
            return true;
        }

        const bool     bTile  = IsTiled(InMode);
        const float    lScale = SanitizeBorderScale(InBorderScale);
        const Vector2F lMin   = InRect.Min();
        const Vector2F lMax   = InRect.Max();

        SliceAxis lX = MakeAxis(lMin.x, lMax.x, InBorderPixels.Left, InBorderPixels.Right, lScale, InSourcePixels.x);
        SliceAxis lY = MakeAxis(lMin.y, lMax.y, InBorderPixels.Bottom, InBorderPixels.Top, lScale, InSourcePixels.y);

        if (bTile)
        {
            lX.Tile = (lX.UVHigh - lX.UVLow) * InSourcePixels.x * lScale;
            lY.Tile = (lY.UVHigh - lY.UVLow) * InSourcePixels.y * lScale;
            lX.bFit = lY.bFit = InMode == ESliceMode::TileFit;

            // Counted before anything is made: a tiny scale would ask for millions.
            if (MiddleCount(lX, InMaxQuads) > InMaxQuads || MiddleCount(lY, InMaxQuads) > InMaxQuads)
            {
                return false;
            }
        }

        TDynArray<SliceSpan> lColumns, lRows;
        MakeSpans(lX, InMaxQuads, lColumns);
        MakeSpans(lY, InMaxQuads, lRows);

        if (bTile && lColumns.size() * lRows.size() > InMaxQuads)
        {
            return false;
        }

        OutQuads.reserve(OutQuads.size() + lColumns.size() * lRows.size());

        for (const SliceSpan& lRow : lRows)
        {
            for (const SliceSpan& lColumn : lColumns)
            {
                SliceQuad& lQuad = OutQuads.emplace_back();
                lQuad.Min        = { lColumn.From, lRow.From };
                lQuad.Max        = { lColumn.To, lRow.To };
                lQuad.UVMin      = { lColumn.UVFrom, lRow.UVFrom };
                lQuad.UVMax      = { lColumn.UVTo, lRow.UVTo };
            }
        }

        return true;
    }

    void MapSliceUVsInto(TDynArray<SliceQuad>& InOutQuads, const Vector2F& InUVMin, const Vector2F& InUVMax) noexcept
    {
        const Vector2F lSpan = InUVMax - InUVMin;

        for (SliceQuad& lQuad : InOutQuads)
        {
            lQuad.UVMin = InUVMin + lQuad.UVMin * lSpan;
            lQuad.UVMax = InUVMin + lQuad.UVMax * lSpan;
        }
    }
}
