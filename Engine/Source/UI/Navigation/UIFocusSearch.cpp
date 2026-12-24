#include "UI/Navigation/UIFocusSearch.h"

#include "Core/Maths/Maths.h"

namespace Opaax::UIFocusSearch
{
    namespace
    {
        /** Canvas units under which two rects count as level or touching. */
        constexpr float TOLERANCE = 1.f;

        /** What an offset across the direction costs, for a distance along it. */
        constexpr float IN_LINE_SIDE_COST     = 0.25f;
        constexpr float OUT_OF_LINE_SIDE_COST = 2.f;

        struct Rating
        {
            bool  bInLine = false;
            float Cost    = 0.f;

            bool IsBetterThan(const Rating& InOther) const noexcept
            {
                return bInLine != InOther.bInLine ? bInLine : Cost < InOther.Cost;
            }
        };

        constexpr float Along(const Vector2F& InVector, const Vector2F& InDirection) noexcept
        {
            return InVector.x * InDirection.x + InVector.y * InDirection.y;
        }

        /** Directions are along one axis, so the other one is across. */
        constexpr Vector2F AcrossOf(const Vector2F& InDirection) noexcept
        {
            return { InDirection.y, InDirection.x };
        }

        /** Empty when InTo is not that way from InFrom. */
        TOptional<Rating> Rate(const Bounds2D& InFrom, const Bounds2D& InTo, const Vector2F& InDirection) noexcept
        {
            const Vector2F lStep    = { InTo.Center.x - InFrom.Center.x, InTo.Center.y - InFrom.Center.y };
            const Vector2F lExtents = { InTo.HalfExtent.x + InFrom.HalfExtent.x, InTo.HalfExtent.y + InFrom.HalfExtent.y };
            const Vector2F lAcross  = AcrossOf(InDirection);

            const float lForward = Along(lStep, InDirection);
            if (lForward <= TOLERANCE)
            {
                return NullOpt;
            }

            const float lGap     = lForward - Maths::Abs(Along(lExtents, InDirection));
            const float lSide    = Maths::Abs(Along(lStep, lAcross));
            const float lSideGap = lSide - Maths::Abs(Along(lExtents, lAcross));

            if (lSideGap < -TOLERANCE)
            {
                return Rating{ true, Maths::Max(lGap, 0.f) + lSide * IN_LINE_SIDE_COST };
            }

            // Beside rather than beyond: two buttons of a row that are not quite level.
            if (lGap < -TOLERANCE)
            {
                return NullOpt;
            }
            return Rating{ false, Maths::Max(lGap, 0.f) + Maths::Max(lSideGap, 0.f) * OUT_OF_LINE_SIDE_COST };
        }
    }

    TOptional<Uint64> FindNearest(const Bounds2D& InFrom, const TDynArray<Bounds2D>& InCandidates,
                                  const EUINavAction InDirection)
    {
        const Vector2F lDirection = NavVector(InDirection);

        TOptional<Uint64> lBest;
        Rating            lBestRating;
        for (Uint64 lIndex = 0; lIndex < InCandidates.size(); ++lIndex)
        {
            const TOptional<Rating> lRating = Rate(InFrom, InCandidates[lIndex], lDirection);
            if (lRating.has_value() && (!lBest.has_value() || lRating->IsBetterThan(lBestRating)))
            {
                lBest       = lIndex;
                lBestRating = *lRating;
            }
        }
        return lBest;
    }
}
