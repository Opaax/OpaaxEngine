#include "UI/Cursor/CursorPolicy.h"

#include "UI/Cursor/CursorConfigData.h"

namespace Opaax::CursorPolicy
{
    bool IsVisible(const CursorConfigData& InConfig, const EUIInputMode InMode, const bool bInMoved,
                   const bool bInKeyPressed, const float InIdleSeconds, const bool bInShownByMove,
                   const bool bInGamepad)
    {
        // Pointed with a stick, not the mouse: a cursor left on a button would hover it.
        if (InConfig.bHideOnGamepad && bInGamepad)
        {
            return false;
        }

        // The UI takes the pointer: the player needs to see it.
        if (InMode != EUIInputMode::GameOnly || !InConfig.bHideInGame)
        {
            return true;
        }

        if (InConfig.bShowOnMove && bInMoved)
        {
            return true;
        }

        if (!bInShownByMove)
        {
            return false;
        }

        if (InConfig.bHideOnKey && bInKeyPressed)
        {
            return false;
        }

        return InConfig.HideAfterIdle <= 0.f || InIdleSeconds < InConfig.HideAfterIdle;
    }

    bool IsConfined(const CursorConfigData& InConfig, const EWindowMode InWindowMode, const bool bInFocused)
    {
        return InConfig.bConfineInFullscreen && InWindowMode != EWindowMode::Windowed && bInFocused;
    }
}