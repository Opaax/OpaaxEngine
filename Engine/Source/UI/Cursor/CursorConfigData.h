#pragma once

#include <nlohmann/json.hpp>

#include "Core/Reflection/OpaaxProperty.h"
#include "UI/Cursor/UICursor.h"

namespace Opaax
{
    // =============================================================================
    // CursorConfigData — the game's mouse cursor (Cursor.config): which one it shows when nothing else
    //   asks for another.
    // =============================================================================
    struct CursorConfigData
    {
        CursorChoice Default;

        // _WITH_DEFAULT: a missing key keeps its default.
        NLOHMANN_DEFINE_TYPE_INTRUSIVE_WITH_DEFAULT(CursorConfigData, Default)

        OPAAX_PROPERTIES(CursorConfigData,
                         OPAAX_PROP(Default).SetTooltip("The game's cursor when no widget and no call sets one. "
                                                        "Unset: the OS's arrow."))
    };
}
