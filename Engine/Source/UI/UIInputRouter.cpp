#include "UI/UIInputRouter.h"

#include "Input/InputCodes.h"
#include "Input/InputManager.h"
#include "UI/Navigation/UINavigator.h"
#include "UI/UICanvas.h"
#include "UI/UIEvents.h"

namespace Opaax::UIInputRouter
{
    namespace
    {
        /** The UI button for a raw code, or None if not a mouse button. */
        EUIPointerButton ToPointerButton(const EKeyCode InKey) noexcept
        {
            switch (InKey)
            {
                case EKeyCode::Mouse_Left:   return EUIPointerButton::Primary;
                case EKeyCode::Mouse_Right:  return EUIPointerButton::Secondary;
                case EKeyCode::Mouse_Middle: return EUIPointerButton::Middle;
                default:                     return EUIPointerButton::None;
            }
        }

        /** The pointer's buttons and its wheel: never sent to the focused widget as keys. */
        bool IsPointerCode(const EKeyCode InKey) noexcept
        {
            return IsMouseButton(InKey) || IsMouseWheel(InKey);
        }

        void Consume(InputKeyMask& OutConsumed, const EKeyCode InKey) noexcept
        {
            ConsumeKey(OutConsumed, InKey);
        }

        /** The pointer's Move, buttons and wheel to the canvas; what a widget handled is consumed. */
        void RoutePointer(const InputManager& InInput, UICanvas& InCanvas, const RouteOptions& InOptions,
                          InputKeyMask& OutConsumed)
        {
            const Vector2F lPoint  = InCanvas.ScreenToCanvas(InInput.GetMousePosition());
            const Vector2F lScroll = InInput.GetScrollDelta();

            bool bButtonChanged = false;
            for (const EKeyCode lButton : { EKeyCode::Mouse_Left, EKeyCode::Mouse_Right, EKeyCode::Mouse_Middle })
            {
                bButtonChanged = bButtonChanged || InInput.WasPressedThisFrame(lButton)
                              || InInput.WasReleasedThisFrame(lButton);
            }

            const bool bMove = !InOptions.bMoveOnMotion || InOptions.bForceMove || InInput.WasMouseMovedThisFrame()
                            || bButtonChanged || lScroll.x != 0.f || lScroll.y != 0.f;

            if (bMove)
            {
                // Move first, so hover is up to date before a press or a scroll.
                InCanvas.RoutePointer({ EUIPointerEventType::Move, lPoint, EUIPointerButton::None });
            }
            else
            {
                // A still pointer hovers nothing new, but lets go of what slid away from it.
                InCanvas.DropStaleHover(lPoint);
            }

            // The three mouse buttons the UI understands.
            for (const EKeyCode lButton : { EKeyCode::Mouse_Left, EKeyCode::Mouse_Right, EKeyCode::Mouse_Middle })
            {
                const EUIPointerButton lUIButton = ToPointerButton(lButton);

                if (InInput.WasPressedThisFrame(lButton))
                {
                    if (InCanvas.RoutePointer({ EUIPointerEventType::Down, lPoint, lUIButton }) == EUIReply::Handled)
                    {
                        Consume(OutConsumed, lButton);
                    }
                }
                else if (InInput.WasReleasedThisFrame(lButton))
                {
                    if (InCanvas.RoutePointer({ EUIPointerEventType::Up, lPoint, lUIButton }) == EUIReply::Handled)
                    {
                        Consume(OutConsumed, lButton);
                    }
                }
                else if (InInput.IsKeyDown(lButton) && InCanvas.GetPressed() != nullptr)
                {
                    // Keep consuming a button held after a captured press, so a drag does not reach the world.
                    Consume(OutConsumed, lButton);
                }
            }

            // The wheel to the widget under the pointer; what a widget scrolled, the game does not get.
            if (lScroll.x != 0.f || lScroll.y != 0.f)
            {
                const UIPointerEvent lEvent{ EUIPointerEventType::Scroll, lPoint, EUIPointerButton::None, lScroll };
                if (InCanvas.RoutePointer(lEvent) == EUIReply::Handled)
                {
                    Consume(OutConsumed, EKeyCode::Mouse_WheelUp);
                    Consume(OutConsumed, EKeyCode::Mouse_WheelDown);
                    Consume(OutConsumed, EKeyCode::Mouse_WheelAxis);
                }
            }
        }
    }

    namespace
    {
        /** Keyboard and gamepad buttons to the focused widget; what it handled is consumed. */
        void RouteKeys(const InputManager& InInput, UICanvas& InCanvas, InputKeyMask& OutConsumed)
        {
            for (Uint16 lIndex = 1; lIndex < InputManager::KEY_STATE_COUNT; ++lIndex)
            {
                const EKeyCode lKey = KeyFromIndex(lIndex);
                if (IsPointerCode(lKey)) { continue; }

                const bool lPressed  = InInput.WasPressedThisFrame(lKey);
                const bool lReleased = InInput.WasReleasedThisFrame(lKey);
                if (!lPressed && !lReleased) { continue; }

                if (InCanvas.RouteKey({ lKey, lPressed }) == EUIReply::Handled)
                {
                    Consume(OutConsumed, lKey);
                }
            }
        }

        /** The directions, Accept and Back; then a key or a gamepad's button shows where the focus is. */
        void RouteNavigation(const InputManager& InInput, UICanvas& InCanvas, const bool bInActive,
                             const RouteOptions& InOptions, InputKeyMask& InOutConsumed)
        {
            if (InOptions.Navigator != nullptr)
            {
                InOptions.Navigator->Route(InInput, InCanvas, bInActive, InOptions.DeltaTime, InOutConsumed);
            }
            if (InInput.WasKeyboardPressedThisFrame() || InInput.WasGamepadPressedThisFrame())
            {
                InCanvas.SetFocusShown(true);
            }
        }
    }

    void Route(const InputManager& InInput, UICanvas& InCanvas, const EUIInputMode InMode, InputKeyMask& OutConsumed,
               const RouteOptions& InOptions)
    {
        OutConsumed = InputKeyMask{};

        if (InMode == EUIInputMode::GameOnly)
        {
            InCanvas.ClearPointer();
            RouteNavigation(InInput, InCanvas, false, InOptions, OutConsumed);
            return;
        }

        if (InOptions.bPointerEnabled)
        {
            RoutePointer(InInput, InCanvas, InOptions, OutConsumed);
        }
        else
        {
            // Nothing hovered or pressed stays behind: on again, the next move hovers afresh.
            InCanvas.ClearPointer();
        }

        // The focused widget's keys first: a text field keeps the arrows it handles.
        RouteKeys(InInput, InCanvas, OutConsumed);
        RouteNavigation(InInput, InCanvas, true, InOptions, OutConsumed);

        if (InMode == EUIInputMode::UIOnly)
        {
            // The game gets nothing this frame.
            // With the pointer off, the mouse still reaches the game's input mapping.
            for (Uint16 lIndex = 0; lIndex < InputManager::KEY_STATE_COUNT; ++lIndex)
            {
                if (!InOptions.bPointerEnabled && IsPointerCode(KeyFromIndex(lIndex)))
                {
                    continue;
                }
                OutConsumed[lIndex] = true;
            }
        }
    }
}
