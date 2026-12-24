#pragma once

#include "Input/Device/InputDevice.h"

namespace Opaax
{
    class InputManager;
    struct InputDeviceSettings;

    // =============================================================================
    // InputDeviceTracker — which device the player uses, from what each frame's input did. Pure: told an
    //   InputManager, so it is tested without a game.
    //   A key, a mouse button, the wheel or a gamepad's button switches at once. A mouse switches after
    //   a real move, a stick or a trigger when it leaves rest: a bumped table, or a stick held while the
    //   mouse moves, does not make it go back and forth.
    // =============================================================================
    class InputDeviceTracker
    {
    public:
        /** Reads this frame of InInput. @return True when the device or the gamepad's type changed */
        bool Update(const InputManager& InInput, const InputDeviceSettings& InSettings, float InDeltaSeconds);

        EInputDevice GetDevice() const noexcept { return m_Device; }

        /** The type of the gamepad last used, else of the first one connected; Generic without any. */
        EGamepadType GetGamepadType() const noexcept { return m_GamepadType; }

    private:
        /** Whether the keyboard or the mouse was used this frame. */
        bool WasKeyboardMouseUsed(const InputManager& InInput, const InputDeviceSettings& InSettings, float InDeltaSeconds);

        /** Adds this frame to the mouse's travel. @return Whether it went InTravel pixels without stopping */
        bool WasMouseMovedFar(const InputManager& InInput, float InTravel, float InDeltaSeconds);

        /** Whether a gamepad was used this frame. */
        bool WasGamepadUsed(const InputManager& InInput, const InputDeviceSettings& InSettings);

        EInputDevice m_Device      = EInputDevice::KeyboardMouse;
        EGamepadType m_GamepadType = EGamepadType::Generic;

        // How far the mouse went since it last stood still, in pixels, and for how long it has.
        float m_MouseTravel = 0.f;
        float m_MouseStill  = 0.f;

        // A stick or a trigger away from rest: it counts when it leaves, once.
        bool m_bAnalogOut = false;

        bool m_bHadGamepad = false;
    };
}
