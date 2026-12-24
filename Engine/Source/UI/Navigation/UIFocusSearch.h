#pragma once

#include "Core/Maths/Bounds2D.h"
#include "Core/OpaaxTypes.h"
#include "UI/Navigation/UINavigation.h"

namespace Opaax
{
    // =============================================================================
    // UIFocusSearch — which rect a direction goes to. Pure: rects in, an index out.
    //   A rect in line with the start (they overlap across the direction) wins over any that is not;
    //   then the nearest one, then the best centred.
    // =============================================================================
    namespace UIFocusSearch
    {
        /** The index in InCandidates of the one InDirection goes to from InFrom; empty when none is that way. */
        TOptional<Uint64> FindNearest(const Bounds2D& InFrom, const TDynArray<Bounds2D>& InCandidates,
                                      EUINavAction InDirection);
    }
}
