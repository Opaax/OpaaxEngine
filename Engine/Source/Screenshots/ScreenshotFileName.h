#pragma once

#include "Core/OpaaxTypes.h"
#include "Core/String/OpaaxString.hpp"
#include "Core/Time/DateTime.h"

namespace Opaax::ScreenshotFileName
{
    // =============================================================================
    // ScreenshotFileName — the name of a screenshot saved on disk: Screenshot_YYYY-MM-DD_HH-MM-SS.png,
    //   with _2, _3... for more shots in the same second. Sorted by name, the files are in the order
    //   they were taken.
    // =============================================================================

    /** The name for InTime; InIndex 0 or 1 has no suffix, 2 and up get _<index>. */
    OpaaxString Make(const DateTime& InTime, Uint32 InIndex = 0);

    /**
     * The first name for InTime that InExists says is free (InExists gets a file name).
     * @return Empty when 1000 names are taken
     */
    OpaaxString FirstFree(const DateTime& InTime, const TFunction<bool(const OpaaxString&)>& InExists);
}
