#pragma once

#include <nlohmann/json.hpp>

#include "Core/Reflection/OpaaxProperty.h"

namespace Opaax
{
    // =============================================================================
    // GamepadSettings — how the sticks and the triggers are read.
    // =============================================================================
    struct GamepadSettings
    {
        // A stick's dead zone is round: below the first it reads 0, above the second 1.
        float StickDeadZone   = 0.2f;
        float StickFullAt     = 0.95f;
        float TriggerDeadZone = 0.05f;

        // A trigger, or a direction of a stick, as a button. Two values, so it does not flicker between them.
        float PressAt   = 0.5f;
        float ReleaseAt = 0.4f;

        // _WITH_DEFAULT: a missing key keeps its default.
        NLOHMANN_DEFINE_TYPE_INTRUSIVE_WITH_DEFAULT(GamepadSettings, StickDeadZone, StickFullAt, TriggerDeadZone, PressAt,
                                                    ReleaseAt)

        OPAAX_PROPERTIES(GamepadSettings,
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
    // InputConfigData — how the input devices are read (Input.config).
    // =============================================================================
    struct InputConfigData
    {
        GamepadSettings Gamepad;

        NLOHMANN_DEFINE_TYPE_INTRUSIVE_WITH_DEFAULT(InputConfigData, Gamepad)

        OPAAX_PROPERTIES(InputConfigData,
                         OPAAX_PROP(Gamepad))
    };
}
