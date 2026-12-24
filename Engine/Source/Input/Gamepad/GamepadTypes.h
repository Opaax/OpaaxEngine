#pragma once

#include "Core/OpaaxTypes.h"
#include "Core/Reflection/OpaaxEnum.h"
#include "Core/String/OpaaxString.hpp"
#include "Input/InputCodes.h"

namespace Opaax
{
    /** The most gamepads there is room for; GamepadSettings::MaxGamepads says how many are read. */
    inline constexpr Uint32 MAX_GAMEPADS = 4;

    // =============================================================================
    // EGamepadType — whose buttons a gamepad shows: what names and pictures its buttons.
    // =============================================================================
    enum class EGamepadType : Uint8
    {
        /** Not known: named as an Xbox gamepad's, which most copy. */
        Generic,
        Xbox,
        PlayStation,
        Switch
    };

    /** Enum to string. */
    inline constexpr const char* ToString(const EGamepadType InType) noexcept
    {
        switch (InType)
        {
        case EGamepadType::Generic:     return "Generic";
        case EGamepadType::Xbox:        return "Xbox";
        case EGamepadType::PlayStation: return "PlayStation";
        case EGamepadType::Switch:      return "Switch";
        }
        return "Generic";
    }

    /**
     * The type of a gamepad, from its SDL GUID (the maker's id is in it), else from its name. A pad seen
     * through Steam Input or an XInput adapter says it is an Xbox one.
     */
    EGamepadType GamepadTypeOf(const OpaaxString& InGuid, const OpaaxString& InName);

    // =============================================================================
    // GamepadSnapshot — what a gamepad reads at one poll, in the engine's codes and conventions: a
    //   stick up or right is positive (-1 to 1), a trigger goes from 0 (free) to 1. No dead zone yet.
    // =============================================================================
    struct GamepadSnapshot
    {
        bool bConnected = false;

        /** By code, from Gamepad_FaceButton_Bottom to Gamepad_DPad_Left. */
        TFixedArray<bool, GAMEPAD_BUTTON_COUNT> Buttons{};

        /** By code, from Gamepad_LeftTriggerAxis to Gamepad_RightY. */
        TFixedArray<float, GAMEPAD_AXIS_COUNT> Axes{};
    };

    class Event;

    /**
     * Sends what changed on gamepad InPad between two polls: its buttons, then its axes. An axis away
     * from rest is sent at every poll, and once when it comes back: a reader reset in between has it
     * again. Nothing is sent for a gamepad that is not connected.
     */
    void SendGamepadChanges(Uint32 InPad, const GamepadSnapshot& InBefore, const GamepadSnapshot& InNow,
                            const TFunction<void(Event&)>& InSend);
}

OPAAX_ENUM_VALUES(Opaax::EGamepadType, Generic, Xbox, PlayStation, Switch)
