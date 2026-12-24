#include "Input/Gamepad/GamepadTypes.h"

#include "Input/InputEvents.h"

namespace Opaax
{
    EGamepadType GamepadTypeOf(const OpaaxString& InGuid, const OpaaxString& InName)
    {
        const OpaaxString lGuid = InGuid.ToLower();

        // GLFW's GUID of an XInput gamepad: "xinput" in hexadecimal.
        if (lGuid.StartsWith("78696e707574"))
        {
            return EGamepadType::Xbox;
        }

        // SDL's GUID: the bus on 8 digits, then the maker's USB id, its low byte first.
        if (lGuid.GetLength() >= 12)
        {
            const OpaaxStringView lMaker = lGuid.View().SubString(8, 4);
            if (lMaker == "5e04") { return EGamepadType::Xbox; }
            if (lMaker == "4c05") { return EGamepadType::PlayStation; }
            if (lMaker == "7e05") { return EGamepadType::Switch; }
        }

        const OpaaxString lName = InName.ToLower();
        if (lName.Contains("xbox") || lName.Contains("x-box") || lName.Contains("xinput"))
        {
            return EGamepadType::Xbox;
        }
        if (lName.Contains("playstation") || lName.Contains("dualsense") || lName.Contains("dualshock")
            || lName.Contains("ps3") || lName.Contains("ps4") || lName.Contains("ps5"))
        {
            return EGamepadType::PlayStation;
        }
        if (lName.Contains("nintendo") || lName.Contains("switch") || lName.Contains("joy-con"))
        {
            return EGamepadType::Switch;
        }
        return EGamepadType::Generic;
    }

    void SendGamepadChanges(const Uint32 InPad, const GamepadSnapshot& InBefore, const GamepadSnapshot& InNow,
                            const TFunction<void(Event&)>& InSend)
    {
        if (!InNow.bConnected)
        {
            return;
        }

        for (Uint16 lIndex = 0; lIndex < GAMEPAD_BUTTON_COUNT; ++lIndex)
        {
            if (InNow.Buttons[lIndex] == InBefore.Buttons[lIndex])
            {
                continue;
            }

            const EKeyCode lButton = static_cast<EKeyCode>(static_cast<Uint16>(EKeyCode::Gamepad_FaceButton_Bottom) + lIndex);
            if (InNow.Buttons[lIndex])
            {
                GamepadButtonPressedEvent lEvent(InPad, lButton);
                InSend(lEvent);
            }
            else
            {
                GamepadButtonReleasedEvent lEvent(InPad, lButton);
                InSend(lEvent);
            }
        }

        for (Uint16 lIndex = 0; lIndex < GAMEPAD_AXIS_COUNT; ++lIndex)
        {
            if (InNow.Axes[lIndex] != 0.f || InBefore.Axes[lIndex] != 0.f)
            {
                const EKeyCode lAxis = static_cast<EKeyCode>(static_cast<Uint16>(EKeyCode::Gamepad_LeftTriggerAxis) + lIndex);
                GamepadAxisMovedEvent lEvent(InPad, lAxis, InNow.Axes[lIndex]);
                InSend(lEvent);
            }
        }
    }
}
