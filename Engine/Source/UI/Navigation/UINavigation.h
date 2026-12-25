#pragma once

#include "Core/Maths/MathTypes.h"
#include "Core/OpaaxTypes.h"
#include "Core/Reflection/OpaaxProperty.h"
#include "Core/String/OpaaxString.hpp"
#include "Core/String/OpaaxStringJson.h"

namespace Opaax
{
    /** What the player asks a menu, whatever the key or the button that says it. */
    enum class EUINavAction : Uint8
    {
        Up,
        Down,
        Left,
        Right,
        Accept,
        Back
    };

    inline constexpr Uint8 UI_NAV_ACTION_COUNT = 6;

    constexpr const char* ToString(const EUINavAction InAction) noexcept
    {
        switch (InAction)
        {
            case EUINavAction::Up:     return "Up";
            case EUINavAction::Down:   return "Down";
            case EUINavAction::Left:   return "Left";
            case EUINavAction::Right:  return "Right";
            case EUINavAction::Accept: return "Accept";
            case EUINavAction::Back:   return "Back";
        }
        return "Up";
    }

    constexpr bool IsNavDirection(const EUINavAction InAction) noexcept
    {
        return InAction != EUINavAction::Accept && InAction != EUINavAction::Back;
    }

    /** The way a direction goes on the canvas (Y up); zero for Accept and Back. */
    constexpr Vector2F NavVector(const EUINavAction InAction) noexcept
    {
        switch (InAction)
        {
            case EUINavAction::Up:    return {  0.f,  1.f };
            case EUINavAction::Down:  return {  0.f, -1.f };
            case EUINavAction::Left:  return { -1.f,  0.f };
            case EUINavAction::Right: return {  1.f,  0.f };
            default:                  return {  0.f,  0.f };
        }
    }

    enum class EUINavPhase : Uint8
    {
        Pressed,
        Repeated,    // a direction held
        Released,    // Accept and Back only
        Cancelled    // Accept and Back only: the press ended without a click (the focus moved, the menu closed)
    };

    /** Bubbles from the focused widget (UIWidget::OnNavEvent). */
    struct UINavEvent
    {
        EUINavAction Action = EUINavAction::Up;
        EUINavPhase  Phase  = EUINavPhase::Pressed;
    };

    // =============================================================================
    // UINavigation — how the directions, Accept and Back use a widget (Docs/UI.md).
    // =============================================================================
    struct UINavigation
    {
        /** The directions can bring the focus here. On for buttons. */
        bool bFocusable = false;

        // The widget each direction goes to, by name. Empty: the nearest one that way. Its own name: it stays.
        OpaaxString Up;
        OpaaxString Down;
        OpaaxString Left;
        OpaaxString Right;

        // For the root of a screen (UICanvas::FocusScreen).
        OpaaxString DefaultFocus;
        OpaaxString BackButton;

        /** The widget InDirection names, empty when it names none. */
        const OpaaxString& GetNeighbour(const EUINavAction InDirection) const noexcept
        {
            switch (InDirection)
            {
                case EUINavAction::Up:   return Up;
                case EUINavAction::Down: return Down;
                case EUINavAction::Left: return Left;
                default:                 return Right;
            }
        }

        OPAAX_PROPERTIES(UINavigation,
                         OPAAX_PROP(bFocusable).SetTooltip("The arrows and the gamepad can bring the focus here."),
                         OPAAX_PROP(Up).SetTooltip("The widget Up goes to, by name. Empty: the nearest one above."),
                         OPAAX_PROP(Down).SetTooltip("The widget Down goes to, by name. Empty: the nearest one below."),
                         OPAAX_PROP(Left).SetTooltip("The widget Left goes to, by name. Empty: the nearest one on the left."),
                         OPAAX_PROP(Right).SetTooltip("The widget Right goes to, by name. Empty: the nearest one on the right."),
                         OPAAX_PROP(DefaultFocus).SetTooltip("On a screen's root: the widget focused when the screen opens,\n"
                                                             "by name. Empty: its first button."),
                         OPAAX_PROP(BackButton).SetTooltip("On a screen's root: the button Back clicks (Escape, or the\n"
                                                           "gamepad's), by name. Empty: Back does nothing."))
    };
}
