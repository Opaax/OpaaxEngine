#pragma once

#include "Core/EngineAPI.h"
#include "Core/OpaaxTypes.h"
#include "Core/Maths/MathTypes.h"
#include "Core/String/OpaaxString.hpp"
#include "Core/Log/Logger.h"
#include "Engine/Subsystems/EngineSubsystem.h"
#include "Input/Gamepad/GamepadTypes.h"
#include "Input/InputCodes.h"
#include "Input/InputConfigData.h"

// =============================================================================
// InputManager
// =============================================================================
namespace Opaax
{
    inline constexpr LogCategory LogInputManager{"InputManager"};

    // =============================================================================
    // InputManager — which keys are held, and what changed this frame.
    //   Fed by the application as OS events arrive; everything else only reads it.
    //   Physical keys only; named actions are in InputMappingSubsystem.
    //   Gamepads: every one connected drives the same player. A button is held while any of them holds
    //   it, a stick or a trigger reads the one moved the most. Their dead zones and thresholds are
    //   GamepadSettings.
    //   The wheel is never held: a notch presses and releases Mouse_WheelUp or Mouse_WheelDown in its
    //   frame, and Mouse_WheelAxis reads the notches of the frame.
    //   Text entry is apart from the keys: the characters typed this frame (GetTypedText), and the
    //   OS repeat of a held key (WasRepeatedThisFrame) for a held Backspace or arrow.
    // =============================================================================
    class InputManager final : public EngineSubsystem
    {
        OPAAX_OBJECT(InputManager, EngineSubsystem)

        /** One state a key, by KeyIndex (KeyFromIndex gives the key back). */
        static constexpr Uint16 KEY_STATE_COUNT = INPUT_KEY_COUNT;

        // =============================================================================
        // CTORS - DTORS
        // =============================================================================
    public:
        InputManager()           = default;
        ~InputManager() override = default;

        // =============================================================================
        // Query — held state
        // =============================================================================
    public:
        /** @return True while InKey is held */
        bool IsKeyDown(EKeyCode InKey) const noexcept;

        /**
         * @return True only on the frame InKey went down (not on key repeat).
         *   Also true for a tap that started and ended within the frame.
         */
        bool WasPressedThisFrame(EKeyCode InKey) const noexcept;

        /** @return True only on the frame InKey went up. Not after ResetState. */
        bool WasReleasedThisFrame(EKeyCode InKey) const noexcept;

        /**
         * @return True on a frame the OS repeated InKey while held (text entry: a held Backspace
         *   deletes again). Not on the press itself: a line edit reads press or repeat.
         */
        bool WasRepeatedThisFrame(EKeyCode InKey) const noexcept;

        /**
         * What InKey drives an action with this frame: 1 while held or tapped, else 0; for
         * Mouse_WheelAxis, the notches turned (up positive, a fraction from a touchpad); for a
         * gamepad's axis, where it is (up and right positive); for a whole stick, how far it is moved.
         */
        float GetKeyValue(EKeyCode InKey) const noexcept;

        /** GetKeyValue in x, but for a whole stick (Gamepad_Left2D): both its axes. */
        Vector2F GetKeyValue2D(EKeyCode InKey) const noexcept;

        /**
         * Left or right modifier key.
         */
        bool IsShiftDown() const noexcept;
        bool IsCtrlDown()  const noexcept;
        bool IsAltDown()   const noexcept;

        /** Every held key, in code order (editor Input panel). */
        TDynArray<EKeyCode> GetKeysDown() const;

        // =============================================================================
        // Query — mouse
        // =============================================================================
    public:
        /** Cursor position in window pixels. */
        Vector2F GetMousePosition() const noexcept { return m_MousePosition; }

        /** Movement since the previous frame, in window pixels. */
        Vector2F GetMouseDelta() const noexcept;

        /** Wheel movement this frame, in notches: y up positive, x from a tilting wheel or a touchpad. */
        Vector2F GetScrollDelta() const noexcept { return m_ScrollDelta; }

        /** Whether the mouse moved this frame: a new position, or the first one known. */
        bool WasMouseMovedThisFrame() const noexcept { return m_bMouseMovedThisFrame; }

        /** Whether a keyboard key went down this frame (not a repeat, not a mouse button or the wheel). */
        bool WasKeyboardPressedThisFrame() const noexcept { return m_bKeyboardPressedThisFrame; }

        // =============================================================================
        // Query — gamepads
        // =============================================================================
    public:
        /** Whether a gamepad's button, trigger or stick direction went down this frame. */
        bool WasGamepadPressedThisFrame() const noexcept { return m_bGamepadPressedThisFrame; }

        bool               IsGamepadConnected(Uint32 InPad) const noexcept;
        EGamepadType       GetGamepadType(Uint32 InPad) const noexcept;
        const OpaaxString& GetGamepadName(Uint32 InPad) const noexcept;

        /**
         * The gamepad the player holds: the one that pressed something last (a trigger or a stick's
         * direction counts), else the first one connected. Empty when none is connected.
         */
        TOptional<Uint32> FindGamepadInUse() const noexcept;

        /** How the sticks and the triggers are read. */
        const GamepadSettings& GetGamepadSettings() const noexcept { return m_GamepadSettings; }
        void                   SetGamepadSettings(const GamepadSettings& InSettings) { m_GamepadSettings = InSettings; }

        // =============================================================================
        // Query — text
        // =============================================================================
    public:
        /**
         * The characters typed this frame, as Unicode codepoints in order: what the OS made of the
         * keys (layout, Shift, dead keys). Control characters are not in it (Enter, Backspace and
         * Tab are keys). Cleared by EndFrame.
         */
        const TDynArray<Uint32>& GetTypedText() const noexcept { return m_TypedText; }

        /** GetTypedText as UTF-8. */
        OpaaxString GetTypedTextUtf8() const;

        // =============================================================================
        // Feed — called by the application as OS events arrive
        // =============================================================================
    public:
        /**
         * @param InRepeat OS key repeat: no state change, no press.
         * The wheel codes are ignored: only OnMouseScrolled turns the wheel. A gamepad's button is
         * the first gamepad's; its axes are ignored (OnGamepadAxis).
         */
        void OnKeyPressed(EKeyCode InKey, bool InRepeat);
        void OnKeyReleased(EKeyCode InKey);

        void OnMouseButtonPressed(EKeyCode InButton);
        void OnMouseButtonReleased(EKeyCode InButton);

        void OnMouseMoved(float InX, float InY);

        /** Adds to this frame's scroll; a notch up or down also taps Mouse_WheelUp or Mouse_WheelDown. */
        void OnMouseScrolled(float InXOffset, float InYOffset);

        /** InPad is below MAX_GAMEPADS; another is ignored, by every gamepad call. */
        void OnGamepadConnected(Uint32 InPad, EGamepadType InType, const OpaaxString& InName);

        /** What the gamepad held is released. */
        void OnGamepadDisconnected(Uint32 InPad);

        void OnGamepadButtonPressed(Uint32 InPad, EKeyCode InButton);
        void OnGamepadButtonReleased(Uint32 InPad, EKeyCode InButton);

        /**
         * Where an axis of InPad is, before any dead zone: -1 to 1 for a stick (up and right positive), 0
         * to 1 for a trigger. Presses and releases the trigger's or the stick's directions too.
         */
        void OnGamepadAxis(Uint32 InPad, EKeyCode InAxis, float InValue);

        /** A gamepad's button or axis, from the event the platform sent; another event does nothing. */
        void OnGamepadEvent(Event& InEvent);

        /** A character typed (the OS text input). Control characters and invalid codepoints are dropped. */
        void OnCharTyped(Uint32 InCodepoint);

        // =============================================================================
        // Frame + route control
        // =============================================================================
    public:
        /**
         * Releases everything and zeroes the deltas. Called on focus loss, and by the editor
         * when it stops feeding the engine. Produces no release events.
         */
        void ResetState();

        /**
         * Ends the frame: clears edge flags and scroll, resets the mouse delta.
         * Called by the application at the start of each loop iteration, before new events arrive.
         */
        void EndFrame();

        // =============================================================================
        // Override
        // =============================================================================
        //~Begin Subsystem interface
    public:
        bool Startup() override;
        void Shutdown() override;
        //~End Subsystem interface

        // =============================================================================
        // Functions
        // =============================================================================
    private:
        /**
         * @return The index for InKey, or KEY_STATE_COUNT when out of range. Warns once.
         */
        Uint16 ToIndex(EKeyCode InKey) const;

        /** Presses and releases InKey within this frame, as a notch does. */
        void TapThisFrame(EKeyCode InKey);

        /** A gamepad: what it is, and what it holds. */
        struct GamepadState
        {
            bool         bConnected = false;
            EGamepadType Type       = EGamepadType::Generic;
            OpaaxString  Name;

            /** By code, from Gamepad_FaceButton_Bottom. */
            TFixedArray<bool, GAMEPAD_KEY_COUNT> Held{};

            /** By code, from Gamepad_LeftTriggerAxis: as given, before any dead zone. */
            TFixedArray<float, GAMEPAD_AXIS_COUNT> Axes{};
        };

        /** InPad holds InButton or not: the key changes with the first pad that holds it, and the last. */
        void SetGamepadButton(Uint32 InPad, EKeyCode InButton, bool bInDown);

        /** InButton of InPad, from a value: down at PressAt, up under ReleaseAt. */
        void SetGamepadButtonFrom(Uint32 InPad, EKeyCode InButton, float InValue);

        /** The four directions of a stick of InPad, from where it is. */
        void SetStickDirections(Uint32 InPad, bool bInRight);

        /** A stick of InPad past its dead zone, and a trigger. */
        Vector2F StickOf(const GamepadState& InPad, bool bInRight) const noexcept;
        float    TriggerOf(const GamepadState& InPad, bool bInRight) const noexcept;

        /** The same, from the gamepad that moved it the most. */
        Vector2F GetStick(bool bInRight) const noexcept;
        float    GetTrigger(bool bInRight) const noexcept;

        // =============================================================================
        // Members
        // =============================================================================
    private:
        // Held state, plus press/release flags set by the feed and cleared by EndFrame
        // (so a tap within one frame is not lost).
        TFixedArray<bool, KEY_STATE_COUNT> m_Current{};
        TFixedArray<bool, KEY_STATE_COUNT> m_PressedThisFrame{};
        TFixedArray<bool, KEY_STATE_COUNT> m_ReleasedThisFrame{};
        TFixedArray<bool, KEY_STATE_COUNT> m_RepeatedThisFrame{};

        TDynArray<Uint32> m_TypedText;

        Vector2F m_MousePosition{0.f, 0.f};
        Vector2F m_MousePrevious{0.f, 0.f};
        Vector2F m_ScrollDelta{0.f, 0.f};

        // The first mouse event has no previous position: no delta.
        bool m_bHasMousePosition = false;

        // Set by the feed, cleared by EndFrame.
        bool m_bMouseMovedThisFrame      = false;
        bool m_bKeyboardPressedThisFrame = false;
        bool m_bGamepadPressedThisFrame  = false;

        TFixedArray<GamepadState, MAX_GAMEPADS> m_Gamepads{};
        GamepadSettings                         m_GamepadSettings;
        Uint32                                  m_LastGamepad = 0;

        mutable bool m_bWarnedOutOfRange = false;
    };
}
