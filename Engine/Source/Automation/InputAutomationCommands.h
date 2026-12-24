#pragma once

#include <nlohmann/json.hpp>

#include "Automation/AutomationRunner.h"

namespace Opaax
{
    class IEngine;
    class InputDeviceSubsystem;
    class InputManager;
    class InputMappingSubsystem;

    // =============================================================================
    // InputAutomation — the commands on the player's keys, for tests and agents: list them as a
    //   controls menu does, rebind one, give the assets' keys back and wait for a key (input.keys,
    //   input.rebind, input.resetKeys, input.capture), and type text (input.text). The keys are the
    //   running game's. A gamepad that is not there: plug one in, move a stick or a
    //   trigger (input.gamepad, input.stick, input.trigger), and read which device the game thinks the
    //   player uses (input.device). The answers are pure functions of its input mapping, input manager or
    //   device, tested without an app.
    // =============================================================================
    namespace InputAutomation
    {
        /** Registers input.keys, input.rebind, input.resetKeys, input.capture, input.text and the gamepad's. */
        void Register(ICommandRegistry& InCommands, IEngine& InEngine);

        /**
         * input.keys {context, device}: {capturing, captured (the key the last capture took, "None" when it was
         * cancelled, null before any), contexts}, each context known as {context, rebindable, added, keys:
         * [{action, default (the asset's key), key (the player's), device, rebound}]}; only the context
         * named and the keys on {device} (KeyboardMouse, Gamepad) when given.
         */
        AutomationResult Keys(const InputMappingSubsystem& InMapping, const nlohmann::json& InParams);

        /**
         * input.rebind {action, context, default, key, policy}: gives the mapping the key ("None" clears
         * it) as a controls menu does. {action} alone names a mapping only one known context has;
         * {context} and {default}, the key the asset gives it, tell several apart. {policy} "Refuse" (the
         * default), "Swap" or "Replace" settles a conflict within the context. Answers {result, context,
         * action, default, key, others (the mappings a swap or replace changed)}; a refused rebind fails,
         * its message starting with the result ("Conflict: ...").
         */
        AutomationResult Rebind(InputMappingSubsystem& InMapping, const nlohmann::json& InParams);

        /**
         * input.resetKeys: every mapping gets its asset's key again; {context} only that context's;
         * {action} (with {context} and {default} as input.rebind takes them) only that mapping. Answers as
         * input.keys.
         */
        AutomationResult ResetKeys(InputMappingSubsystem& InMapping, const nlohmann::json& InParams);

        /**
         * input.capture: waits for the next key the player presses, as a menu's "press a key" does
         * (input.key presses one; input.keys then says what it took). {action}, with {context} and
         * {default} as input.rebind takes them, waits for a key that mapping can have: on its device, of
         * its kind. {cancel: true} ends the one under way. Answers {capturing, captured}.
         */
        AutomationResult Capture(InputMappingSubsystem& InMapping, const nlohmann::json& InParams);

        /**
         * input.text {text}: types the text in one frame, as the OS would (InputManager::GetTypedText),
         * for the game's text fields; the keys are not pressed. Control characters are dropped, as the
         * OS sends none (Enter, Backspace: input.key). Holds the queue that frame. Answers {typed}, the
         * characters given.
         */
        AutomationResult TypeText(InputManager& InInput, const nlohmann::json& InParams);

        /**
         * input.gamepad {type, pad, connected}: plugs a gamepad in, or out ({connected: false}); without
         * {type} nor {connected} it only answers. Answers {gamepads: [{pad, type, name}]}, those
         * connected. input.key presses its buttons.
         */
        AutomationResult Gamepad(InputManager& InInput, const nlohmann::json& InParams);

        /**
         * input.stick {stick, x, y, pad}: holds a stick there until it is moved again, before its dead
         * zone, up and right positive; without {x} and {y} it goes back to rest. Answers {x, y}, what the
         * game reads.
         */
        AutomationResult MoveStick(InputManager& InInput, const nlohmann::json& InParams);

        /** input.trigger {trigger, value, pad}: holds a trigger there, 0 (free) to 1. Answers {value}, what the game reads. */
        AutomationResult PullTrigger(InputManager& InInput, const nlohmann::json& InParams);

        /** input.device: {device (KeyboardMouse or Gamepad), gamepadType}, as the prompts and the cursor follow it. */
        AutomationResult Device(const InputDeviceSubsystem& InDevice);
    }
}
