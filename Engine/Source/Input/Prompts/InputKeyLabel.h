#pragma once

#include "Core/OpaaxTypes.h"
#include "Core/String/OpaaxString.hpp"
#include "Input/Gamepad/GamepadTypes.h"
#include "Input/InputCodes.h"

namespace Opaax
{
    /** What the player's keyboard prints on a key ("z" on EKeyCode::W of an AZERTY one), empty when it does not say. */
    using FKeyLayoutName = TFunction<OpaaxString(EKeyCode)>;

    // =============================================================================
    // InputKeyLabel — a key as the player reads it on the device in their hands.
    // =============================================================================
    struct InputKeyLabel
    {
        /** "Space", "Left Click", "LB", "Cross". */
        OpaaxString Text;

        /**
         * The key whose picture shows it: EKeyCode::Z for the W code of an AZERTY keyboard, else the key
         * itself. None when no key's picture would (an "é").
         */
        EKeyCode Picture = EKeyCode::None;
    };

    /**
     * InKey's label. A gamepad's button is named as InGamepad prints it. A letter or a sign of the keyboard is
     * what InLayout says is printed there; without a layout, or for a sign out of the Latin alphabet, the
     * US one. A digit's key is its digit on every layout.
     */
    InputKeyLabel LabelOf(EKeyCode InKey, EGamepadType InGamepad, const FKeyLayoutName& InLayout);

    /** Whether what is printed on InKey depends on the keyboard's layout: the letters and the signs. */
    constexpr bool IsLayoutKey(const EKeyCode InKey) noexcept
    {
        const bool bPrinted = InKey >= EKeyCode::Apostrophe && InKey <= EKeyCode::GraveAccent;
        const bool bDigit   = InKey >= EKeyCode::Zero && InKey <= EKeyCode::Nine;
        return bPrinted && !bDigit;
    }
}
