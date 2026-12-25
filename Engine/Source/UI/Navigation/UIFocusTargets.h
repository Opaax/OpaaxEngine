#pragma once

#include "Core/Log/Logger.h"
#include "Core/String/OpaaxString.hpp"
#include "UI/Navigation/UINavigation.h"

namespace Opaax
{
    class UIWidget;

    inline constexpr LogCategory LogUINavigation{"UINavigation"};

    // =============================================================================
    // UIFocusTargets — which widget of a screen takes the focus: when it opens, in a direction, and under
    //   the pointer. Reads the widgets' Navigation and rects; changes nothing. InScreen is the screen's root.
    // =============================================================================
    namespace UIFocusTargets
    {
        /** Its DefaultFocus, else its first widget that takes the focus, else InScreen itself. */
        UIWidget& FindFirst(UIWidget& InScreen);

        /**
         * Where InDirection goes from InFrom: the neighbour InFrom names, past it the same way while it takes
         * no focus; without one, the nearest that way. Null to stay: none is that way, or InFrom names itself.
         */
        UIWidget* FindNeighbour(UIWidget& InScreen, UIWidget& InFrom, EUINavAction InDirection);

        /** InWidget, or the nearest above it that takes the focus, up to InScreen; null outside InScreen. */
        UIWidget* FindFrom(const UIWidget& InScreen, UIWidget* InWidget);

        /** The button Back clicks, when it shows and is enabled, else null. */
        UIWidget* FindBackButton(UIWidget& InScreen);
    }
}
