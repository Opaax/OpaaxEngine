#pragma once

#include "Core/OpaaxTypes.h"
#include "Input/Mapping/InputActionEvaluator.h"   // InputKeyMask

namespace Opaax
{
    class InputManager;

    // =============================================================================
    // PointerWake — the mouse buttons that only bring a hidden cursor back: pressed while it was hidden,
    //   they reach neither the UI nor the game until released. Pure.
    // =============================================================================
    class PointerWake
    {
    public:
        /** @param bInHidden whether the cursor was hidden when this frame's input came */
        void Update(const InputManager& InInput, bool bInHidden);

        /** Whether a button is held back this frame, its release included. */
        bool IsHolding() const noexcept { return m_bHolding; }

        /** The buttons held back, for InputMappingSubsystem::ConsumeThisFrame. */
        const InputKeyMask& GetHeld() const noexcept { return m_Held; }

    private:
        InputKeyMask m_Held{};
        bool         m_bHolding = false;
    };
}
