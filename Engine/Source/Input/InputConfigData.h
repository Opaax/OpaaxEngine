#pragma once

#include <nlohmann/json.hpp>

#include "Core/Reflection/OpaaxProperty.h"
#include "Input/Gamepad/GamepadTypes.h"   // MAX_GAMEPADS

namespace Opaax
{
    // =============================================================================
    // GamepadSettings — how many gamepads are read, and how their sticks and triggers are.
    // =============================================================================
    struct GamepadSettings
    {
        // One player: one gamepad. They all drive the same player; 0 or less reads none.
        Int32 MaxGamepads = 1;

        // A stick's dead zone is round: below the first it reads 0, above the second 1.
        float StickDeadZone   = 0.2f;
        float StickFullAt     = 0.95f;
        float TriggerDeadZone = 0.05f;

        // A trigger, or a direction of a stick, as a button. Two values, so it does not flicker between them.
        float PressAt   = 0.5f;
        float ReleaseAt = 0.4f;

        // _WITH_DEFAULT: a missing key keeps its default.
        NLOHMANN_DEFINE_TYPE_INTRUSIVE_WITH_DEFAULT(GamepadSettings, MaxGamepads, StickDeadZone, StickFullAt, TriggerDeadZone,
                                                    PressAt, ReleaseAt)

        /** How many gamepads are read, 0 to MAX_GAMEPADS. */
        constexpr Uint32 GetReadCount() const noexcept
        {
            if (MaxGamepads <= 0) { return 0; }
            return static_cast<Uint32>(MaxGamepads) < MAX_GAMEPADS ? static_cast<Uint32>(MaxGamepads) : MAX_GAMEPADS;
        }

        OPAAX_PROPERTIES(GamepadSettings,
                         OPAAX_PROP(MaxGamepads).SetRange(-1.f, static_cast<float>(MAX_GAMEPADS))
                             .SetTooltip("How many gamepads are read at once; they all drive the same player. 0 or less: "
                                         "gamepads are not read."),
                         OPAAX_PROP(StickDeadZone).SetRange(0.f, 0.9f).SetDragStep(0.01f)
                             .SetTooltip("A stick moved less than this reads 0 (a worn stick does not rest at 0)."),
                         OPAAX_PROP(StickFullAt).SetRange(0.1f, 1.f).SetDragStep(0.01f)
                             .SetTooltip("A stick moved this far reads 1: many do not reach their edge."),
                         OPAAX_PROP(TriggerDeadZone).SetRange(0.f, 0.9f).SetDragStep(0.01f)
                             .SetTooltip("A trigger pulled less than this reads 0."),
                         OPAAX_PROP(PressAt).SetRange(0.05f, 1.f).SetDragStep(0.01f)
                             .SetTooltip("Gamepad_LeftTrigger, Gamepad_LeftStick_Up...: pressed from here."),
                         OPAAX_PROP(ReleaseAt).SetRange(0.f, 1.f).SetDragStep(0.01f)
                             .SetTooltip("Released below here. A little under PressAt, so it does not flicker."))
    };

    // =============================================================================
    // InputDeviceSettings — what counts as going to another device (InputDeviceTracker).
    // =============================================================================
    struct InputDeviceSettings
    {
        float MouseTravel = 10.f;
        float StickTravel = 0.25f;

        NLOHMANN_DEFINE_TYPE_INTRUSIVE_WITH_DEFAULT(InputDeviceSettings, MouseTravel, StickTravel)

        OPAAX_PROPERTIES(InputDeviceSettings,
                         OPAAX_PROP(MouseTravel).SetRange(0.f, 200.f).SetDragStep(1.f)
                             .SetTooltip("Pixels the mouse goes, without stopping, before the player is seen as using it."),
                         OPAAX_PROP(StickTravel).SetRange(0.f, 1.f).SetDragStep(0.01f)
                             .SetTooltip("How far a stick or a trigger goes, past its dead zone, before the player is "
                                         "seen as using the gamepad."))
    };

    // =============================================================================
    // InputConfigData — how the input devices are read (Input.config).
    // =============================================================================
    struct InputConfigData
    {
        GamepadSettings     Gamepad;
        InputDeviceSettings Device;

        NLOHMANN_DEFINE_TYPE_INTRUSIVE_WITH_DEFAULT(InputConfigData, Gamepad, Device)

        OPAAX_PROPERTIES(InputConfigData,
                         OPAAX_PROP(Gamepad),
                         OPAAX_PROP(Device))
    };
}
