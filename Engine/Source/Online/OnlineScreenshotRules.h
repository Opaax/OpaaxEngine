#pragma once

#include "Core/OpaaxTypes.h"
#include "Core/String/OpaaxString.hpp"
#include "Online/OnlineTypes.h"

// =============================================================================
// OnlineScreenshotRules — a screenshot's tags kept within what a store takes: the location cut to its
//   byte limit on a UTF-8 boundary, the players cut to its count. The services and the screenshot
//   subsystem both apply them, so the game sees a cut when the shot is taken.
// =============================================================================
namespace Opaax::OnlineScreenshotRules
{
    /** The longest start of InText that fits InMaxBytes without splitting a UTF-8 character. */
    inline OpaaxString CutUtf8(const OpaaxString& InText, const Uint64 InMaxBytes)
    {
        if (InText.GetLength() <= InMaxBytes)
        {
            return InText;
        }

        // Back off the continuation bytes (10xxxxxx) so the cut falls before a character's first byte.
        const char* lData = InText.CStr();
        Uint64      lEnd  = InMaxBytes;
        while (lEnd > 0 && (static_cast<Uint8>(lData[lEnd]) & 0xC0u) == 0x80u)
        {
            --lEnd;
        }
        return OpaaxString(lData, static_cast<Uint32>(lEnd));
    }

    /** What Limit cut, for the warning. */
    struct LimitReport
    {
        bool   bLocationCut   = false;
        Uint64 PlayersDropped = 0;

        bool HasCut() const noexcept { return bLocationCut || PlayersDropped > 0; }
    };

    /**
     * Keeps InOutInfo within InCapabilities' screenshot limits. A limit of 0 keeps none: a store that
     * tags no players drops them all.
     */
    inline LimitReport Limit(ScreenshotInfo& InOutInfo, const OnlineCapabilities& InCapabilities)
    {
        LimitReport lReport;

        if (InOutInfo.Location.GetLength() > InCapabilities.MaxScreenshotLocationBytes)
        {
            InOutInfo.Location   = CutUtf8(InOutInfo.Location, InCapabilities.MaxScreenshotLocationBytes);
            lReport.bLocationCut = true;
        }

        if (InOutInfo.Players.size() > InCapabilities.MaxScreenshotPlayers)
        {
            lReport.PlayersDropped = InOutInfo.Players.size() - InCapabilities.MaxScreenshotPlayers;
            InOutInfo.Players.resize(InCapabilities.MaxScreenshotPlayers);
        }
        return lReport;
    }
}
