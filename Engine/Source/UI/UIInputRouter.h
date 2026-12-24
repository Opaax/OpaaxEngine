#pragma once

#include "Core/EngineAPI.h"
#include "Input/Mapping/InputActionEvaluator.h"   // InputKeyMask
#include "UI/UIInputMode.h"

namespace Opaax
{
    class InputManager;
    class UICanvas;
    class UINavigator;

    // =============================================================================
    // UIInputRouter — routes one frame of raw input to the UI canvas and reports which keys
    //   the UI used, so input mapping skips them. Testable without a game or GL.
    // =============================================================================
    namespace UIInputRouter
    {
        /** How the pointer is routed, apart from the input mode. */
        struct RouteOptions
        {
            // Off: the UI hears no pointer (no hover, press, click or scroll; what was hovered or pressed
            // is let go) and takes no mouse button or wheel from the game. Its keys still reach it.
            bool bPointerEnabled = true;

            // On: a pointer Move only when the mouse moved, a button changed or the wheel turned, so a
            // widget sliding under a still pointer is not hovered until it moves (one sliding away is
            // left at once). Off: a Move every frame.
            bool bMoveOnMotion = false;

            // A Move this frame whatever the mouse did (a script put the pointer on a widget).
            bool bForceMove = false;

            // Turns the keys and the gamepad into directions, Accept and Back for the screen that has the
            // focus; null moves in no menu. DeltaTime is the frame's, for a held direction's repeat.
            UINavigator* Navigator = nullptr;
            double       DeltaTime = 0.0;
        };

        /**
         * Routes this frame according to the mode:
         *  - GameOnly:  nothing routed; consumed are only the keys a menu used and that are still held.
         *  - GameAndUI: pointer, wheel and keys routed; what a widget handled is marked in OutConsumed
         *               (a scroll it handled: every wheel code), and the keys that move in the menus
         *               while a screen has the focus (UICanvas::FocusScreen).
         *  - UIOnly:    routed, and every key is marked in OutConsumed (but the mouse's while the
         *               pointer is off).
         * @param OutConsumed Pass it to InputMappingSubsystem::ConsumeThisFrame
         */
        void Route(const InputManager& InInput, UICanvas& InCanvas, EUIInputMode InMode,
                   InputKeyMask& OutConsumed, const RouteOptions& InOptions = RouteOptions{});
    }
}
