#include "Input/Device/InputDeviceTracker.h"

#include "Core/Maths/Maths.h"
#include "Input/InputConfigData.h"
#include "Input/InputManager.h"

namespace Opaax
{
    namespace
    {
        /** A mouse still for this long starts its travel over. */
        constexpr float MOUSE_STILL_SECONDS = 0.25f;

        /** How far the stick or the trigger moved the most is, dead zones applied. */
        float FurthestAnalog(const InputManager& InInput)
        {
            const float lSticks   = Maths::Max(InInput.GetKeyValue(EKeyCode::Gamepad_Left2D),
                                               InInput.GetKeyValue(EKeyCode::Gamepad_Right2D));
            const float lTriggers = Maths::Max(InInput.GetKeyValue(EKeyCode::Gamepad_LeftTriggerAxis),
                                               InInput.GetKeyValue(EKeyCode::Gamepad_RightTriggerAxis));
            return Maths::Max(lSticks, lTriggers);
        }

        bool WasMouseButtonPressed(const InputManager& InInput)
        {
            for (Uint16 lIndex = KeyIndex(EKeyCode::Mouse_Left); lIndex <= KeyIndex(EKeyCode::Mouse_Button8); ++lIndex)
            {
                if (InInput.WasPressedThisFrame(KeyFromIndex(lIndex))) { return true; }
            }
            return false;
        }

        bool WasWheelTurned(const InputManager& InInput)
        {
            const Vector2F lScroll = InInput.GetScrollDelta();
            return lScroll.x != 0.f || lScroll.y != 0.f;
        }

        bool IsAnyGamepadConnected(const InputManager& InInput)
        {
            for (Uint32 lPad = 0; lPad < MAX_GAMEPADS; ++lPad)
            {
                if (InInput.IsGamepadConnected(lPad)) { return true; }
            }
            return false;
        }

        EGamepadType TypeInUse(const InputManager& InInput)
        {
            if (InInput.IsGamepadConnected(InInput.GetLastGamepad()))
            {
                return InInput.GetGamepadType(InInput.GetLastGamepad());
            }
            for (Uint32 lPad = 0; lPad < MAX_GAMEPADS; ++lPad)
            {
                if (InInput.IsGamepadConnected(lPad)) { return InInput.GetGamepadType(lPad); }
            }
            return EGamepadType::Generic;
        }
    }

    bool InputDeviceTracker::WasMouseMovedFar(const InputManager& InInput, const float InTravel, const float InDeltaSeconds)
    {
        if (InInput.WasMouseMovedThisFrame())
        {
            const Vector2F lDelta = InInput.GetMouseDelta();
            m_MouseTravel += Maths::Sqrt(lDelta.x * lDelta.x + lDelta.y * lDelta.y);
            m_MouseStill   = 0.f;
        }
        else
        {
            m_MouseStill += InDeltaSeconds;
            if (m_MouseStill >= MOUSE_STILL_SECONDS) { m_MouseTravel = 0.f; }
        }

        return m_MouseTravel > 0.f && m_MouseTravel >= InTravel;
    }

    bool InputDeviceTracker::WasKeyboardMouseUsed(const InputManager& InInput, const InputDeviceSettings& InSettings,
                                                  const float InDeltaSeconds)
    {
        // Every frame, whatever else was used: it adds up the travel.
        const bool bMovedFar = WasMouseMovedFar(InInput, InSettings.MouseTravel, InDeltaSeconds);

        return bMovedFar || InInput.WasKeyboardPressedThisFrame() || WasMouseButtonPressed(InInput) || WasWheelTurned(InInput);
    }

    bool InputDeviceTracker::WasGamepadUsed(const InputManager& InInput, const InputDeviceSettings& InSettings)
    {
        const float lAnalog     = FurthestAnalog(InInput);
        const bool  bLeavesRest = !m_bAnalogOut && lAnalog > 0.f && lAnalog >= InSettings.StickTravel;
        m_bAnalogOut            = bLeavesRest || (m_bAnalogOut && lAnalog > 0.f);

        return bLeavesRest || InInput.WasGamepadPressedThisFrame();
    }

    bool InputDeviceTracker::Update(const InputManager& InInput, const InputDeviceSettings& InSettings,
                                    const float InDeltaSeconds)
    {
        const EInputDevice lDeviceBefore = m_Device;
        const EGamepadType lTypeBefore   = m_GamepadType;

        // Both read every frame: each remembers what it saw.
        const bool bGamepad  = WasGamepadUsed(InInput, InSettings);
        const bool bKeyboard = WasKeyboardMouseUsed(InInput, InSettings, InDeltaSeconds);

        if (bKeyboard)     { m_Device = EInputDevice::KeyboardMouse; }
        else if (bGamepad) { m_Device = EInputDevice::Gamepad; }

        // The last one unplugged: only the keyboard is left to play with.
        const bool bHasGamepad = IsAnyGamepadConnected(InInput);
        if (m_bHadGamepad && !bHasGamepad) { m_Device = EInputDevice::KeyboardMouse; }
        m_bHadGamepad = bHasGamepad;

        // Kept while none is connected: the prompts of a gamepad that comes back do not change twice.
        if (bHasGamepad) { m_GamepadType = TypeInUse(InInput); }

        // The travel starts over once it has switched, so the next one asks for a real move too.
        if (m_Device != EInputDevice::Gamepad) { m_MouseTravel = 0.f; }

        const bool bTypeShows = m_Device == EInputDevice::Gamepad && m_GamepadType != lTypeBefore;
        return m_Device != lDeviceBefore || bTypeShows;
    }
}
