#pragma once

#include "Core/OpaaxTypes.h"
#include "Input/Gamepad/GamepadTypes.h"

namespace Opaax
{
    class Event;

    // =============================================================================
    // GlfwGamepads — reads the gamepads with GLFW and sends what changed as events. GLFW has no event
    //   for a gamepad and reads it whichever program has the focus.
    // =============================================================================
    class GlfwGamepads
    {
        // =============================================================================
        // Functions
        // =============================================================================
    public:
        /**
         * Reads the gamepads, once a frame after glfwPollEvents.
         * @param bInFocused The window has the focus. Without it only a connection is sent; a button held
         *        when it comes back is not a press.
         * @param InMaxGamepads How many are read, up to MAX_GAMEPADS. One more plugged in waits for a place;
         *        0 does not touch GLFW's joysticks at all
         * @param InSend Told of each event, within the call
         */
        void Poll(bool bInFocused, Uint32 InMaxGamepads, const TFunction<void(Event&)>& InSend);

    private:
        /** Joysticks come and go: each gamepad read has a place in m_Pads while it is connected. */
        void UpdateConnections(Uint32 InMaxGamepads, const TFunction<void(Event&)>& InSend);

        /** Frees the places of the gamepads unplugged, and those past InMaxGamepads. @return Whether one was */
        bool DropGamepads(Uint32 InMaxGamepads, const TFunction<void(Event&)>& InSend);

        /** Gives the free places to the gamepads that have none. */
        void AddGamepads(Uint32 InMaxGamepads, const TFunction<void(Event&)>& InSend);

        void Connect(Uint32 InPad, Int32 InJoystick, const TFunction<void(Event&)>& InSend);

        /** Whether a gamepad in m_Pads is GLFW's InJoystick. */
        bool IsRead(Int32 InJoystick) const noexcept;

        // =============================================================================
        // Members
        // =============================================================================
    private:
        static constexpr Int32 NO_JOYSTICK = -1;

        struct Pad
        {
            Int32           Joystick = NO_JOYSTICK;   // GLFW's id
            GamepadSnapshot Last;

            // A trigger the gamepad does not have reads 0 for ever, which GLFW gives a half-pulled one.
            bool bHasLeftTrigger  = false;
            bool bHasRightTrigger = false;
        };

        static GamepadSnapshot Read(Pad& InOutPad);

        TFixedArray<Pad, MAX_GAMEPADS> m_Pads{};
    };
}
