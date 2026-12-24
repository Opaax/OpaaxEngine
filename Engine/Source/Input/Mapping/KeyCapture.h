#pragma once

#include "Input/InputCodes.h"
#include "Input/Mapping/InputActionEvaluator.h"   // InputKeyMask

namespace Opaax
{
    class InputManager;

    // =============================================================================
    // KeyCapture — waits for the next key pressed: a controls menu's "press a key", the editor's Listen.
    //   Pure: told an InputManager each frame.
    //   A key held when it starts counts once released and pressed again, so the click or the Enter that
    //   started it is not taken. Escape, and a gamepad's Gamepad_Special_Left (View, Share, -), cancel.
    // =============================================================================
    class KeyCapture
    {
    public:
        /** How far a stick, a trigger or the wheel goes to be the key taken. */
        static constexpr float TAKEN_AT = 0.5f;

        /**
         * Waits from now on.
         * @param InLike takes only what can replace this key: on its device and of its kind (a stick for a
         *        stick). Empty: any button, of any device
         */
        void Begin(const InputManager& InInput, TOptional<EKeyCode> InLike = {});

        /** Stops waiting; the key taken last is still held back until released. */
        void Cancel() noexcept { m_bWaiting = false; }

        /**
         * Reads this frame of InInput.
         * @return The key taken this frame, or EKeyCode::None when it was cancelled; empty while it waits
         */
        TOptional<EKeyCode> Update(const InputManager& InInput);

        bool IsWaiting() const noexcept { return m_bWaiting; }

        /** The key taken, or the one that cancelled, while it is still held; else EKeyCode::None. */
        EKeyCode GetHeld() const noexcept { return m_Held; }

    private:
        /** Whether InKey is one it waits for. */
        bool Takes(EKeyCode InKey) const noexcept;

        /** Whether InKey was pressed since it waits. */
        bool IsNewPress(const InputManager& InInput, EKeyCode InKey) const;

        bool                m_bWaiting = false;
        TOptional<EKeyCode> m_Like;
        InputKeyMask        m_Ignored{};   // held when it began
        EKeyCode            m_Held = EKeyCode::None;
    };
}
