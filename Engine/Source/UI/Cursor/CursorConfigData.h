#pragma once

#include <nlohmann/json.hpp>

#include "Core/Reflection/OpaaxProperty.h"
#include "UI/Cursor/UICursor.h"

namespace Opaax
{
    // =============================================================================
    // CursorConfigData — the game's mouse cursor (Cursor.config): which one it shows when nothing else
    //   asks for another, when it shows, and whether it stays in the window.
    // =============================================================================
    struct CursorConfigData
    {
        CursorChoice Default;

        // When it shows (CursorPolicy): hidden while the game alone takes the input.
        bool  bHideInGame   = true;
        bool  bShowOnMove   = true;
        float HideAfterIdle = 2.f;
        bool  bHideOnKey    = true;

        // Hidden while the player plays with a gamepad, menus included.
        bool  bHideOnGamepad = true;

        // Kept in the window: borderless and fullscreen, never a plain window.
        bool  bConfineInFullscreen = true;

        // _WITH_DEFAULT: a missing key keeps its default.
        NLOHMANN_DEFINE_TYPE_INTRUSIVE_WITH_DEFAULT(CursorConfigData, Default, bHideInGame, bShowOnMove, HideAfterIdle,
                                                    bHideOnKey, bHideOnGamepad, bConfineInFullscreen)

        OPAAX_PROPERTIES(CursorConfigData,
                         OPAAX_PROP(Default).SetTooltip("The game's cursor when no widget and no call sets one. "
                                                        "Unset: the OS's arrow."),
                         OPAAX_PROP(bHideInGame).SetTooltip("Hidden while the UI's input mode is GameOnly: "
                                                            "no UI takes the pointer."),
                         OPAAX_PROP(bShowOnMove).SetTooltip("A mouse move shows it again while hidden."),
                         OPAAX_PROP(HideAfterIdle).SetRange(0.f, 60.f).SetDragStep(0.1f)
                                                  .SetTooltip("Seconds still before it hides again. 0: never."),
                         OPAAX_PROP(bHideOnKey).SetTooltip("A keyboard key press hides it again."),
                         OPAAX_PROP(bHideOnGamepad).SetTooltip("Hidden while the player uses a gamepad, menus included. "
                                                               "The mouse or the keyboard gives it back."),
                         OPAAX_PROP(bConfineInFullscreen).SetTooltip("Kept inside the window in Borderless and Fullscreen "
                                                                     "(never in a plain window), freed while it lost the focus."))
    };
}
