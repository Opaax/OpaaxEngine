#include "Platform/Glfw/GlfwGamepads.h"

#include <GLFW/glfw3.h>

#include "Core/Maths/Maths.h"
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

        /** GLFW gives a trigger from -1 (free) to 1. One that never left 0 is not there. */
        float TriggerValue(const float InRaw, bool& bInOutHas) noexcept
        {
            bInOutHas = bInOutHas || InRaw != 0.f;
            return bInOutHas ? (InRaw + 1.f) * 0.5f : 0.f;
        }

        void ReadButtons(const GLFWgamepadstate& InState, GamepadSnapshot& OutSnapshot) noexcept
        {
            for (Uint16 lIndex = 0; lIndex < GAMEPAD_BUTTON_COUNT; ++lIndex)
            {
                OutSnapshot.Buttons[lIndex] = InState.buttons[GLFW_BUTTONS[lIndex]] == GLFW_PRESS;
            }
        }

        /** GLFW gives a stick's up as negative. */
        void ReadSticks(const GLFWgamepadstate& InState, GamepadSnapshot& OutSnapshot) noexcept
        {
            OutSnapshot.Axes[GamepadAxisIndex(EKeyCode::Gamepad_LeftX)]  =  InState.axes[GLFW_GAMEPAD_AXIS_LEFT_X];
            OutSnapshot.Axes[GamepadAxisIndex(EKeyCode::Gamepad_LeftY)]  = -InState.axes[GLFW_GAMEPAD_AXIS_LEFT_Y];
            OutSnapshot.Axes[GamepadAxisIndex(EKeyCode::Gamepad_RightX)] =  InState.axes[GLFW_GAMEPAD_AXIS_RIGHT_X];
            OutSnapshot.Axes[GamepadAxisIndex(EKeyCode::Gamepad_RightY)] = -InState.axes[GLFW_GAMEPAD_AXIS_RIGHT_Y];
        }

        OpaaxString TextOf(const char* InText)
        {
            return OpaaxString(InText != nullptr ? InText : "");
        }

        /** The maker's name, which says more ("DualSense Wireless Controller"), else the mapping's. */
        OpaaxString NameOf(const Int32 InJoystick)
        {
            const OpaaxString lName = TextOf(glfwGetJoystickName(InJoystick));
            return lName.IsEmpty() ? TextOf(glfwGetGamepadName(InJoystick)) : lName;
        }
    }

    void GlfwGamepads::Poll(const bool bInFocused, const Uint32 InMaxGamepads, const TFunction<void(Event&)>& InSend)
    {
        UpdateConnections(Maths::Min(InMaxGamepads, MAX_GAMEPADS), InSend);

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

    void GlfwGamepads::UpdateConnections(const Uint32 InMaxGamepads, const TFunction<void(Event&)>& InSend)
    {
        // One that waited takes the place at the next poll, so the game sees a frame without the first.
        if (!DropGamepads(InMaxGamepads, InSend))
        {
            AddGamepads(InMaxGamepads, InSend);
        }
    }

    bool GlfwGamepads::DropGamepads(const Uint32 InMaxGamepads, const TFunction<void(Event&)>& InSend)
    {
        bool bDropped = false;
        for (Uint32 lIndex = 0; lIndex < MAX_GAMEPADS; ++lIndex)
        {
            Pad& lPad = m_Pads[lIndex];
            if (lPad.Joystick == NO_JOYSTICK
                || (lIndex < InMaxGamepads && glfwJoystickIsGamepad(lPad.Joystick) == GLFW_TRUE))
            {
                continue;
            }

            lPad     = Pad{};
            bDropped = true;
            GamepadDisconnectedEvent lEvent(lIndex);
            InSend(lEvent);
        }
        return bDropped;
    }

    void GlfwGamepads::AddGamepads(const Uint32 InMaxGamepads, const TFunction<void(Event&)>& InSend)
    {
        Int32 lJoystick = GLFW_JOYSTICK_1;
        for (Uint32 lIndex = 0; lIndex < InMaxGamepads; ++lIndex)
        {
            if (m_Pads[lIndex].Joystick != NO_JOYSTICK)
            {
                continue;
            }

            // The next one not read yet, for this place.
            while (lJoystick <= GLFW_JOYSTICK_LAST && (IsRead(lJoystick) || glfwJoystickIsGamepad(lJoystick) != GLFW_TRUE))
            {
                ++lJoystick;
            }
            if (lJoystick > GLFW_JOYSTICK_LAST)
            {
                return;
            }
            Connect(lIndex, lJoystick, InSend);
        }
    }

    void GlfwGamepads::Connect(const Uint32 InPad, const Int32 InJoystick, const TFunction<void(Event&)>& InSend)
    {
        Pad& lPad     = m_Pads[InPad];
        lPad.Joystick = InJoystick;
        lPad.Last     = Read(lPad);   // a button that is down already is not a press

        const OpaaxString     lName = NameOf(InJoystick);
        GamepadConnectedEvent lEvent(InPad, GamepadTypeOf(TextOf(glfwGetJoystickGUID(InJoystick)), lName), lName);
        InSend(lEvent);
    }

    bool GlfwGamepads::IsRead(const Int32 InJoystick) const noexcept
    {
        for (const Pad& lPad : m_Pads)
        {
            if (lPad.Joystick == InJoystick) { return true; }
        }
        return false;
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
        ReadButtons(lState, lSnapshot);
        ReadSticks(lState, lSnapshot);
        lSnapshot.Axes[GamepadAxisIndex(EKeyCode::Gamepad_LeftTriggerAxis)] =
            TriggerValue(lState.axes[GLFW_GAMEPAD_AXIS_LEFT_TRIGGER], InOutPad.bHasLeftTrigger);
        lSnapshot.Axes[GamepadAxisIndex(EKeyCode::Gamepad_RightTriggerAxis)] =
            TriggerValue(lState.axes[GLFW_GAMEPAD_AXIS_RIGHT_TRIGGER], InOutPad.bHasRightTrigger);
        return lSnapshot;
    }
}
