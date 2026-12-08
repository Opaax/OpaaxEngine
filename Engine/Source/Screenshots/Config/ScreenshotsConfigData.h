#pragma once

#include <nlohmann/json.hpp>

#include "Core/OpaaxTypes.h"
#include "Core/Reflection/OpaaxEnumJson.h"
#include "Core/Reflection/OpaaxProperty.h"
#include "Core/String/OpaaxString.hpp"
#include "Core/String/OpaaxStringJson.h"
#include "Input/InputCodes.h"
#include "Input/InputKeyNames.h"
#include "Screenshots/ScreenshotTypes.h"

namespace Opaax
{
    // =============================================================================
    // ScreenshotsConfigData — <ProjectRoot>/Configs/Screenshots.config: the player's screenshot key,
    //   whether the store's own key is taken over, and when a PNG is kept. Read when a game starts.
    // =============================================================================
    struct ScreenshotsConfigData
    {
        /** The game's key. Off while the store has a key of its own (Steam's F12). None: no key. */
        EKeyCode Key = EKeyCode::F12;

        /** The store's key asks the game, so its shots are the game's (no dev console, a photo mode's content). */
        bool bHookStoreKey = true;

        ELocalScreenshotCopy LocalCopy = ELocalScreenshotCopy::WithoutLibrary;

        /** The PNGs' folder, under the player's folder unless absolute. */
        OpaaxString Folder = "Screenshots";

        NLOHMANN_DEFINE_TYPE_INTRUSIVE_WITH_DEFAULT(ScreenshotsConfigData, Key, bHookStoreKey, LocalCopy, Folder)

        OPAAX_PROPERTIES(ScreenshotsConfigData,
                         OPAAX_PROP(Key).SetTooltip("The key that takes a screenshot. Off while the store has its own "
                                                    "(Steam's F12), so one press takes one shot. None: no key."),
                         OPAAX_PROP(bHookStoreKey).SetFlags(EPropertyFlags::NeedRestart)
                             .SetTooltip("The store's screenshot key asks the game: the shot has no dev console and "
                                         "follows a photo mode. Off: the store takes its own, with its overlay."),
                         OPAAX_PROP(LocalCopy).SetTooltip("WithoutLibrary: a PNG when no store library keeps the "
                                                          "shot. Always: every shot. Never: none."),
                         OPAAX_PROP(Folder).SetTooltip("Where the PNGs go, under the player's folder unless "
                                                       "absolute."))
    };
}
