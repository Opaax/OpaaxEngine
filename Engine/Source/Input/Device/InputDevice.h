#pragma once

#include "Core/OpaaxTypes.h"
#include "Core/Reflection/OpaaxEnum.h"
#include "Input/Gamepad/GamepadTypes.h"
#include "Input/InputCodes.h"

namespace Opaax
{
    // =============================================================================
    // EInputDevice — what the player plays with. The keyboard and the mouse are one: they are used together.
    // =============================================================================
    enum class EInputDevice : Uint8
    {
        KeyboardMouse,
        Gamepad
    };

    /** Enum to string. */
    inline constexpr const char* ToString(const EInputDevice InDevice) noexcept
    {
        switch (InDevice)
        {
        case EInputDevice::KeyboardMouse: return "KeyboardMouse";
        case EInputDevice::Gamepad:       return "Gamepad";
        }
        return "KeyboardMouse";
    }

    /** The device InKey is on. */
    inline constexpr EInputDevice DeviceOf(const EKeyCode InKey) noexcept
    {
        return IsGamepadKey(InKey) ? EInputDevice::Gamepad : EInputDevice::KeyboardMouse;
    }

    // =============================================================================
    // Device events (the game's EventBus), published by InputDeviceSubsystem before the UI and the
    //   actions read the frame.
    // =============================================================================

    /** The player went to another device, or to a gamepad of another type: prompts and icons follow. */
    struct InputDeviceChanged
    {
        EInputDevice Device = EInputDevice::KeyboardMouse;

        /** The gamepad's type; the last one used while on the keyboard. */
        EGamepadType GamepadType = EGamepadType::Generic;
    };

    /** A gamepad was plugged in. One already there when the game starts sends it on the first frame. */
    struct GamepadConnected
    {
        Uint32       Pad  = 0;
        EGamepadType Type = EGamepadType::Generic;
    };

    /** A gamepad was unplugged: a game pauses, for example. */
    struct GamepadDisconnected
    {
        Uint32 Pad = 0;

        /** Whether the player was playing with a gamepad, and none is left. */
        bool bWasInUse = false;
    };
}

OPAAX_ENUM_VALUES(Opaax::EInputDevice, KeyboardMouse, Gamepad)
