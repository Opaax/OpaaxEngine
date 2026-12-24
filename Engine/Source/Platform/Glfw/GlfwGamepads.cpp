#include "Platform/Glfw/GlfwGamepads.h"

#include <GLFW/glfw3.h>

#include "Input/InputEvents.h"

namespace Opaax
{
    namespace
    {
        /** GLFW's button for each of the engine's, from Gamepad_FaceButton_Bottom. */
        constexpr TFixedArray<int, GAMEPAD_BUTTON_COUNT> GLFW_BUTTONS = {
            GLFW_GAMEPAD_BUTTON_A,            // FaceButton_Bottom
            GLFW_GAMEPAD_BUTTON_B,            // FaceButton_Right
            GLFW_GAMEPAD_BUTTON_X,            // FaceButton_Left
            GLFW_GAMEPAD_BUTTON_Y,            // FaceButton_Top
            GLFW_GAMEPAD_BUTTON_BACK,         // Special_Left
            GLFW_GAMEPAD_BUTTON_START,        // Special_Right
            GLFW_GAMEPAD_BUTTON_LEFT_THUMB,   // LeftStick
            GLFW_GAMEPAD_BUTTON_RIGHT_THUMB,  // RightStick
            GLFW_GAMEPAD_BUTTON_LEFT_BUMPER,  // LeftShoulder
            GLFW_GAMEPAD_BUTTON_RIGHT_BUMPER, // RightShoulder
            GLFW_GAMEPAD_BUTTON_DPAD_UP,
            GLFW_GAMEPAD_BUTTON_DPAD_DOWN,
            GLFW_GAMEPAD_BUTTON_DPAD_RIGHT,
            GLFW_GAMEPAD_BUTTON_DPAD_LEFT
        };

        Uint16 AxisPlace(const EKeyCode InAxis) noexcept
        {
            return static_cast<Uint16>(static_cast<Uint16>(InAxis) - static_cast<Uint16>(EKeyCode::Gamepad_LeftTriggerAxis));
        }

        OpaaxString TextOf(const char* InText)
        {
            return OpaaxString(InText != nullptr ? InText : "");
        }
    }

    void GlfwGamepads::Poll(const bool bInFocused, const TFunction<void(Event&)>& InSend)
    {
        UpdateConnections(InSend);

        for (Uint32 lIndex = 0; lIndex < MAX_GAMEPADS; ++lIndex)
        {
            Pad& lPad = m_Pads[lIndex];
            if (lPad.Joystick == NO_JOYSTICK)
            {
                continue;
            }

            const GamepadSnapshot lNow = Read(lPad);
            if (bInFocused)
            {
                SendGamepadChanges(lIndex, lPad.Last, lNow, InSend);
            }
            lPad.Last = lNow;
        }
    }

    void GlfwGamepads::UpdateConnections(const TFunction<void(Event&)>& InSend)
    {
        for (Uint32 lIndex = 0; lIndex < MAX_GAMEPADS; ++lIndex)
        {
            Pad& lPad = m_Pads[lIndex];
            if (lPad.Joystick != NO_JOYSTICK && glfwJoystickIsGamepad(lPad.Joystick) != GLFW_TRUE)
            {
                lPad = Pad{};
                GamepadDisconnectedEvent lEvent(lIndex);
                InSend(lEvent);
            }
        }

        for (Int32 lJoystick = GLFW_JOYSTICK_1; lJoystick <= GLFW_JOYSTICK_LAST; ++lJoystick)
        {
            Uint32 lFree  = MAX_GAMEPADS;
            bool   bKnown = false;
            for (Uint32 lIndex = 0; lIndex < MAX_GAMEPADS; ++lIndex)
            {
                bKnown = bKnown || m_Pads[lIndex].Joystick == lJoystick;
                if (lFree == MAX_GAMEPADS && m_Pads[lIndex].Joystick == NO_JOYSTICK) { lFree = lIndex; }
            }
            if (bKnown || lFree == MAX_GAMEPADS || glfwJoystickIsGamepad(lJoystick) != GLFW_TRUE)
            {
                continue;
            }

            Pad& lPad     = m_Pads[lFree];
            lPad.Joystick = lJoystick;
            lPad.Last     = Read(lPad);   // a button that is down already is not a press

            // The maker's name says more than the mapping's ("DualSense Wireless Controller").
            OpaaxString lName = TextOf(glfwGetJoystickName(lJoystick));
            if (lName.IsEmpty()) { lName = TextOf(glfwGetGamepadName(lJoystick)); }

            GamepadConnectedEvent lEvent(lFree, GamepadTypeOf(TextOf(glfwGetJoystickGUID(lJoystick)), lName), lName);
            InSend(lEvent);
        }
    }

    GamepadSnapshot GlfwGamepads::Read(Pad& InOutPad)
    {
        GamepadSnapshot  lSnapshot;
        GLFWgamepadstate lState;
        if (glfwGetGamepadState(InOutPad.Joystick, &lState) != GLFW_TRUE)
        {
            return lSnapshot;
        }

        lSnapshot.bConnected = true;
        for (Uint16 lIndex = 0; lIndex < GAMEPAD_BUTTON_COUNT; ++lIndex)
        {
            lSnapshot.Buttons[lIndex] = lState.buttons[GLFW_BUTTONS[lIndex]] == GLFW_PRESS;
        }

        // GLFW gives a trigger from -1 (free) to 1, and a stick's up as negative.
        const auto lTrigger = [&lState](const int InAxis, bool& bInOutHas)
        {
            const float lRaw = lState.axes[InAxis];
            bInOutHas = bInOutHas || lRaw != 0.f;
            return bInOutHas ? (lRaw + 1.f) * 0.5f : 0.f;
        };
        lSnapshot.Axes[AxisPlace(EKeyCode::Gamepad_LeftTriggerAxis)]  = lTrigger(GLFW_GAMEPAD_AXIS_LEFT_TRIGGER, InOutPad.bHasLeftTrigger);
        lSnapshot.Axes[AxisPlace(EKeyCode::Gamepad_RightTriggerAxis)] = lTrigger(GLFW_GAMEPAD_AXIS_RIGHT_TRIGGER, InOutPad.bHasRightTrigger);
        lSnapshot.Axes[AxisPlace(EKeyCode::Gamepad_LeftX)]  =  lState.axes[GLFW_GAMEPAD_AXIS_LEFT_X];
        lSnapshot.Axes[AxisPlace(EKeyCode::Gamepad_LeftY)]  = -lState.axes[GLFW_GAMEPAD_AXIS_LEFT_Y];
        lSnapshot.Axes[AxisPlace(EKeyCode::Gamepad_RightX)] =  lState.axes[GLFW_GAMEPAD_AXIS_RIGHT_X];
        lSnapshot.Axes[AxisPlace(EKeyCode::Gamepad_RightY)] = -lState.axes[GLFW_GAMEPAD_AXIS_RIGHT_Y];
        return lSnapshot;
    }
}
