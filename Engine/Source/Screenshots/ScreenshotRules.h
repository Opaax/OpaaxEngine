#pragma once

#include "Core/OpaaxTypes.h"
#include "Core/String/OpaaxString.hpp"
#include "Screenshots/ScreenshotTypes.h"

// =============================================================================
// ScreenshotRules — the screenshot subsystem's decisions, as pure functions: the tags a shot gets,
//   whether its own key is on, when a PNG is written.
// =============================================================================
namespace Opaax::ScreenshotRules
{
    /** The level's name from a world's name or a level path: "Levels/Cave.opaaxlevel" gives "Cave". */
    inline OpaaxString LevelName(const OpaaxString& InWorldName)
    {
        const char* lData  = InWorldName.CStr();
        Uint32      lStart = 0;
        Uint32      lEnd   = InWorldName.GetLength();
        for (Uint32 lIndex = 0; lIndex < InWorldName.GetLength(); ++lIndex)
        {
            if (lData[lIndex] == '/' || lData[lIndex] == '\\')
            {
                lStart = lIndex + 1;
                lEnd   = InWorldName.GetLength();
            }
            else if (lData[lIndex] == '.')
            {
                lEnd = lIndex;
            }
        }
        return (lEnd > lStart) ? OpaaxString(lData + lStart, lEnd - lStart) : OpaaxString();
    }

    /** InOutInfo with InOver's tags in place of its own: a non-empty location, non-empty players. */
    inline void Override(ScreenshotInfo& InOutInfo, const ScreenshotInfo& InOver)
    {
        if (!InOver.Location.IsEmpty())
        {
            InOutInfo.Location = InOver.Location;
        }
        if (!InOver.Players.empty())
        {
            InOutInfo.Players = InOver.Players;
        }
    }

    /** The engine's own key takes shots: a key is set, and the store has none of its own to clash with. */
    constexpr bool IsOwnKeyOn(const bool bInKeySet, const bool bInStoreHasKey) noexcept
    {
        return bInKeySet && !bInStoreHasKey;
    }

    /** A PNG is written as the shot is read: always, or when no library will keep it. */
    constexpr bool WritesFileAtOnce(const ELocalScreenshotCopy InCopy, const bool bInLibrary) noexcept
    {
        return InCopy == ELocalScreenshotCopy::Always || (InCopy == ELocalScreenshotCopy::WithoutLibrary && !bInLibrary);
    }

    /** A PNG is written once the library answered: it failed and the shot would be lost. */
    constexpr bool WritesFileAfter(const ELocalScreenshotCopy InCopy, const EOnlineResult InLibrary) noexcept
    {
        return InCopy == ELocalScreenshotCopy::WithoutLibrary && InLibrary != EOnlineResult::Ok;
    }
}
