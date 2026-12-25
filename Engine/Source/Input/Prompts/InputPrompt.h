#pragma once

#include "Core/OpaaxTypes.h"
#include "Core/String/OpaaxString.hpp"
#include "Input/Device/InputDevice.h"
#include "Input/Mapping/InputTypes.h"
#include "Input/Prompts/InputKeyLabel.h"

namespace Opaax
{
    /** What a prompt is written for: the device in the player's hands. */
    struct InputPromptDevice
    {
        EInputDevice Device      = EInputDevice::KeyboardMouse;
        EGamepadType GamepadType = EGamepadType::Generic;

        bool operator==(const InputPromptDevice&) const noexcept = default;
    };

    // =============================================================================
    // InputPrompt — how the player plays an action on one device: "Space", "Cross", "WASD".
    // =============================================================================
    struct InputPrompt
    {
        /** The keys, one a direction for an axis (up, left, down, right). None when the action has none here. */
        TDynArray<InputKeyLabel> Keys;

        /** Their labels as one text, empty without keys. */
        OpaaxString Text;
    };

    /**
     * The keys of InBindings that say how InAction is played on InDevice, in the order they are shown. A
     * button is played with its first key. An axis is played with a whole stick when it has one, else with
     * the first key of each way it goes: W, A, S and D, not the arrows that do the same after them.
     */
    TDynArray<EKeyCode> FindPromptKeys(const InputAction& InAction, const TDynArray<InputKeyBinding>& InBindings,
                                       EInputDevice InDevice);

    /** InAction's prompt on InDevice, from its mappings among InBindings, the one to show first. */
    InputPrompt MakeInputPrompt(const InputAction& InAction, const TDynArray<InputKeyBinding>& InBindings,
                                const InputPromptDevice& InDevice, const FKeyLayoutName& InLayout);
}
