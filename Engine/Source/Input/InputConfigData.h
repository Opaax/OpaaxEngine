#pragma once

#include <nlohmann/json.hpp>

#include "Core/Reflection/OpaaxProperty.h"
#include "Input/Assets/InputMappingContextAsset.h"   // complete: the config visits its context reference
#include "Input/Gamepad/GamepadTypes.h"              // MAX_GAMEPADS
#include "Input/Prompts/InputIconSet.h"               // and its icon sets
#include "Resources/Asset/AssetRef.h"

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
    // InputNavigationSettings — moving in the menus with the arrows or a gamepad (Docs/UI.md).
    // =============================================================================
    struct InputNavigationSettings
    {
        /** The engine's keys: a game copies the asset and names its own here. */
        static constexpr const char* DEFAULT_CONTEXT = "/Engine/Input/UINavigation.opaaxasset";

        /** Drives the UI.Up, UI.Down, UI.Left, UI.Right, UI.Accept and UI.Back actions. */
        TAssetRef<InputMappingContextAsset> Context{ OpaaxString(DEFAULT_CONTEXT) };

        float RepeatDelay    = 0.4f;
        float RepeatInterval = 0.1f;

        // Nintendo's place: Accept on the right button, Back on the bottom one.
        bool bSwapOnSwitch = true;

        NLOHMANN_DEFINE_TYPE_INTRUSIVE_WITH_DEFAULT(InputNavigationSettings, Context, RepeatDelay, RepeatInterval,
                                                    bSwapOnSwitch)

        OPAAX_PROPERTIES(InputNavigationSettings,
                         OPAAX_PROP(Context).SetTooltip("The keys and gamepad buttons that move in the menus, accept and go "
                                                        "back (the UI.Up, UI.Down, UI.Left, UI.Right, UI.Accept and UI.Back "
                                                        "actions)."),
                         OPAAX_PROP(RepeatDelay).SetRange(0.f, 5.f).SetDragStep(0.01f)
                             .SetTooltip("Seconds a direction is held before it repeats."),
                         OPAAX_PROP(RepeatInterval).SetRange(0.f, 5.f).SetDragStep(0.01f)
                             .SetTooltip("Seconds between two repeats. 0: a held direction does not repeat."),
                         OPAAX_PROP(bSwapOnSwitch).SetTooltip("With a Switch gamepad, what the context gives the bottom and the "
                                                              "right buttons is swapped: Accept is on the right."))
    };

    // =============================================================================
    // InputConfigData — how the input devices are read, and the menus played with them (Input.config).
    // =============================================================================
    struct InputConfigData
    {
        GamepadSettings         Gamepad;
        InputDeviceSettings     Device;
        InputNavigationSettings Navigation;

        /** The pictures of the keys a prompt shows (UIActionIcon), a set each device. */
        InputIconSets Icons;

        NLOHMANN_DEFINE_TYPE_INTRUSIVE_WITH_DEFAULT(InputConfigData, Gamepad, Device, Navigation, Icons)

        OPAAX_PROPERTIES(InputConfigData,
                         OPAAX_PROP(Gamepad),
                         OPAAX_PROP(Device),
                         OPAAX_PROP(Navigation),
                         OPAAX_PROP(Icons).SetTooltip("The pictures a UIActionIcon shows, a set each device."))
    };
}
