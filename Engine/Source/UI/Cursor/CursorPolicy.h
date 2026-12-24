#pragma once

#include "Platform/Window/Window.h"   // EWindowMode
#include "UI/UIInputMode.h"

namespace Opaax
{
    struct CursorConfigData;

    // =============================================================================
    // CursorPolicy — when the game's cursor shows and when it is kept in the window, from Cursor.config.
    //   Pure, so each rule is tested without a window.
    // =============================================================================
    namespace CursorPolicy
    {
        /**
         * Whether the cursor shows this frame. Shown while the UI takes the pointer (any mode but
         * GameOnly). In GameOnly, hidden (bHideInGame); a move shows it (bShowOnMove), until it stays
         * still HideAfterIdle seconds (0: never) or a key is pressed (bHideOnKey). Hidden in every mode
         * while the player uses a gamepad (bHideOnGamepad).
         * @param bInMoved        the mouse moved this frame
         * @param bInKeyPressed   a keyboard key went down this frame
         * @param InIdleSeconds   time since the mouse last moved
         * @param bInShownByMove  the cursor shows in GameOnly because of an earlier move
         * @param bInGamepad      the player uses a gamepad (InputDeviceSubsystem)
         */
        bool IsVisible(const CursorConfigData& InConfig, EUIInputMode InMode, bool bInMoved, bool bInKeyPressed,
                       float InIdleSeconds, bool bInShownByMove, bool bInGamepad);

        /**
         * Whether the cursor is kept inside the window: in Borderless and Fullscreen when
         * bConfineInFullscreen, never in a plain window, and never while the window has lost the focus.
         */
        bool IsConfined(const CursorConfigData& InConfig, EWindowMode InWindowMode, bool bInFocused);
    }
}
