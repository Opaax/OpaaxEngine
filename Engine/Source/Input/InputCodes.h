#pragma once

#include "Core/OpaaxTypes.h"

namespace Opaax
{
    // =============================================================================
    // EKeyCode — key, mouse and gamepad codes. Keyboard and mouse follow GLFW numbering;
    //   mouse and gamepad use reserved high ranges. A gamepad's face buttons are named by their place, not
    //   by the letter printed on them.
    // =============================================================================
    enum class EKeyCode : Uint16
    {
        // -----------------------------------------------------------------------------
        // None
        None = 0,

        // -----------------------------------------------------------------------------
        // Any
        AnyKey = 1,

        // -----------------------------------------------------------------------------
        // Printable Keys (ASCII-compatible)
        Space       = 32,
        Apostrophe  = 39,
        Comma       = 44,
        Minus       = 45,
        Period      = 46,
        Slash       = 47,

        // -----------------------------------------------------------------------------

        Zero    = 48, // D0
        One     = 49, // D1
        Two     = 50, // D2
        Three   = 51, // D3
        Four    = 52, // D4
        Five    = 53, // D5
        Six     = 54, // D6
        Seven   = 55, // D7
        Eight   = 56, // D8
        Nine    = 57, // D9

        // -----------------------------------------------------------------------------

        Semicolon   = 59,
        Equals      = 61,

        // -----------------------------------------------------------------------------

        A = 65,
        B = 66,
        C = 67,
        D = 68,
        E = 69,
        F = 70,
        G = 71,
        H = 72,
        I = 73,
        J = 74,
        K = 75,
        L = 76,
        M = 77,
        N = 78,
        O = 79,
        P = 80,
        Q = 81,
        R = 82,
        S = 83,
        T = 84,
        U = 85,
        V = 86,
        W = 87,
        X = 88,
        Y = 89,
        Z = 90,

        // -----------------------------------------------------------------------------

        LeftBracket     = 91,
        Backslash       = 92,
        RightBracket    = 93,
        GraveAccent     = 96, // Tilde/backtick ~

        // -----------------------------------------------------------------------------
        // Function Keys (GLFW/SDL-compatible)

        Escape      = 256,
        Enter       = 257,
        Tab         = 258,
        Backspace   = 259,
        Insert      = 260,
        Delete      = 261,

        // -----------------------------------------------------------------------------
        // Arrows

        Right   = 262,
        Left    = 263,
        Down    = 264,
        Up      = 265,

        // -----------------------------------------------------------------------------
        // Navigation

        PageUp      = 266,
        PageDown    = 267,
        Home        = 268,
        End         = 269,

        // -----------------------------------------------------------------------------
        // Lock / System

        CapsLock    = 280,
        ScrollLock  = 281,
        NumLock     = 282,
        PrintScreen = 283,
        Pause       = 284,

        // -----------------------------------------------------------------------------
        // Function Keys

        F1  = 290,
        F2  = 291,
        F3  = 292,
        F4  = 293,
        F5  = 294,
        F6  = 295,
        F7  = 296,
        F8  = 297,
        F9  = 298,
        F10 = 299,
        F11 = 300,
        F12 = 301,

        // -----------------------------------------------------------------------------
        // Numpad

        Numpad_Zero     = 320,
        Numpad_One      = 321,
        Numpad_Two      = 322,
        Numpad_Three    = 323,
        Numpad_Four     = 324,
        Numpad_Five     = 325,
        Numpad_Six      = 326,
        Numpad_Seven    = 327,
        Numpad_Eight    = 328,
        Numpad_Nine     = 329,

        // -----------------------------------------------------------------------------

        Numpad_Add      = 330,
        Numpad_Subtract = 331,
        Numpad_Multiply = 332,
        Numpad_Divide   = 333,
        Numpad_Enter    = 334,
        Numpad_Decimal  = 335,

        // -----------------------------------------------------------------------------
        // Modifiers

        LeftShift       = 340,
        LeftControl     = 341,
        LeftAlt         = 342,
        LeftSuper       = 343, // Windows/Command key
        RightShift      = 344,
        RightControl    = 345,
        RightAlt        = 346,
        RightSuper      = 347,

        // -----------------------------------------------------------------------------
        // Mouse Buttons

        Mouse_Left      = 500,
        Mouse_Right     = 501,
        Mouse_Middle    = 502,
        Mouse_Button4   = 503, // Side button 1
        Mouse_Button5   = 504, // Side button 2
        Mouse_Button6   = 505,
        Mouse_Button7   = 506,
        Mouse_Button8   = 507,

        // -----------------------------------------------------------------------------
        // Mouse Wheel — fed by the wheel only, never held.

        Mouse_WheelUp   = 508, // Pressed and released in the frame of a notch up
        Mouse_WheelDown = 509, // Pressed and released in the frame of a notch down
        Mouse_WheelAxis = 510, // The notches this frame, up positive (an Axis1D source)

        // -----------------------------------------------------------------------------
        // Gamepad - Buttons

        Gamepad_FaceButton_Bottom   = 10000,
        Gamepad_FaceButton_Right    = 10001,
        Gamepad_FaceButton_Left     = 10002,
        Gamepad_FaceButton_Top      = 10003,

        // -----------------------------------------------------------------------------

        Gamepad_Special_Left    = 10004,
        Gamepad_Special_Right   = 10005,

        // -----------------------------------------------------------------------------

        Gamepad_LeftStick   = 10006,
        Gamepad_RightStick  = 10007,

        // -----------------------------------------------------------------------------

        Gamepad_LeftShoulder    = 10008,
        Gamepad_RightShoulder   = 10009,

        // -----------------------------------------------------------------------------

        Gamepad_DPad_Up     = 10010,
        Gamepad_DPad_Down   = 10011,
        Gamepad_DPad_Right  = 10012,
        Gamepad_DPad_Left   = 10013,

        // -----------------------------------------------------------------------------
        // Triggers

        Gamepad_LeftTrigger     = 10014,
        Gamepad_RightTrigger    = 10015,

        // -----------------------------------------------------------------------------
        // Axes

        Gamepad_LeftTriggerAxis     = 10016,
        Gamepad_RightTriggerAxis    = 10017,

        // -----------------------------------------------------------------------------

        Gamepad_LeftX   = 10018,
        Gamepad_LeftY   = 10019,
        Gamepad_RightX  = 10020,
        Gamepad_RightY  = 10021,

        // -----------------------------------------------------------------------------

        Gamepad_LeftStick_Up    = 10022,
        Gamepad_LeftStick_Down  = 10023,
        Gamepad_LeftStick_Right = 10024,
        Gamepad_LeftStick_Left  = 10025,

        // -----------------------------------------------------------------------------

        Gamepad_RightStick_Up       = 10026,
        Gamepad_RightStick_Down     = 10027,
        Gamepad_RightStick_Right    = 10028,
        Gamepad_RightStick_Left     = 10029,

        // -----------------------------------------------------------------------------
        // Whole sticks — an Axis2D source: both axes at once, with a round dead zone

        Gamepad_Left2D  = 10030,
        Gamepad_Right2D = 10031,
    };

    // =============================================================================
    // Key index — every code at a dense place, for one flag or one value a key: the keyboard and the
    //   mouse at their own code, the gamepad right after.
    // =============================================================================

    /** Every keyboard and mouse code is below this. */
    inline constexpr Uint16 KEYBOARD_MOUSE_KEY_COUNT = 512;

    inline constexpr Uint16 GAMEPAD_FIRST_CODE = static_cast<Uint16>(EKeyCode::Gamepad_FaceButton_Bottom);
    inline constexpr Uint16 GAMEPAD_KEY_COUNT  = static_cast<Uint16>(EKeyCode::Gamepad_Right2D) - GAMEPAD_FIRST_CODE + 1;

    /** How many indices there are. */
    inline constexpr Uint16 INPUT_KEY_COUNT = KEYBOARD_MOUSE_KEY_COUNT + GAMEPAD_KEY_COUNT;

    /** The buttons a gamepad has, Gamepad_FaceButton_Bottom to Gamepad_DPad_Left, and its axes. */
    inline constexpr Uint16 GAMEPAD_BUTTON_COUNT = static_cast<Uint16>(EKeyCode::Gamepad_DPad_Left) - GAMEPAD_FIRST_CODE + 1;
    inline constexpr Uint16 GAMEPAD_AXIS_COUNT   = static_cast<Uint16>(EKeyCode::Gamepad_RightY)
                                                 - static_cast<Uint16>(EKeyCode::Gamepad_LeftTriggerAxis) + 1;

    /** Any gamepad code: a button, a trigger, an axis, a stick's direction or a whole stick. */
    inline constexpr bool IsGamepadKey(const EKeyCode InKey) noexcept
    {
        return InKey >= EKeyCode::Gamepad_FaceButton_Bottom && InKey <= EKeyCode::Gamepad_Right2D;
    }

    /** A trigger's or a stick's axis: a value, never pressed. */
    inline constexpr bool IsGamepadAxis(const EKeyCode InKey) noexcept
    {
        return InKey >= EKeyCode::Gamepad_LeftTriggerAxis && InKey <= EKeyCode::Gamepad_RightY;
    }

    /** A whole stick: a direction, never pressed. */
    inline constexpr bool IsGamepadStick(const EKeyCode InKey) noexcept
    {
        return InKey == EKeyCode::Gamepad_Left2D || InKey == EKeyCode::Gamepad_Right2D;
    }

    /** A gamepad code that is pressed and released, a trigger's and a stick's directions included. */
    inline constexpr bool IsGamepadButton(const EKeyCode InKey) noexcept
    {
        return IsGamepadKey(InKey) && !IsGamepadAxis(InKey) && !IsGamepadStick(InKey);
    }

    /** The place of a gamepad's code among a gamepad's, from Gamepad_FaceButton_Bottom. */
    inline constexpr Uint16 GamepadKeyIndex(const EKeyCode InKey) noexcept
    {
        return static_cast<Uint16>(static_cast<Uint16>(InKey) - GAMEPAD_FIRST_CODE);
    }

    /** The place of an axis among a gamepad's axes, from Gamepad_LeftTriggerAxis. */
    inline constexpr Uint16 GamepadAxisIndex(const EKeyCode InAxis) noexcept
    {
        return static_cast<Uint16>(static_cast<Uint16>(InAxis) - static_cast<Uint16>(EKeyCode::Gamepad_LeftTriggerAxis));
    }

    /** The button at InIndex (below GAMEPAD_BUTTON_COUNT). */
    inline constexpr EKeyCode GamepadButtonAt(const Uint16 InIndex) noexcept
    {
        return static_cast<EKeyCode>(GAMEPAD_FIRST_CODE + InIndex);
    }

    /** The axis at InIndex (below GAMEPAD_AXIS_COUNT). */
    inline constexpr EKeyCode GamepadAxisAt(const Uint16 InIndex) noexcept
    {
        return static_cast<EKeyCode>(static_cast<Uint16>(EKeyCode::Gamepad_LeftTriggerAxis) + InIndex);
    }

    /** InKey's index, or INPUT_KEY_COUNT when it is no key's code. */
    inline constexpr Uint16 KeyIndex(const EKeyCode InKey) noexcept
    {
        const Uint16 lCode = static_cast<Uint16>(InKey);
        if (lCode < KEYBOARD_MOUSE_KEY_COUNT)
        {
            return lCode;
        }
        return IsGamepadKey(InKey) ? static_cast<Uint16>(KEYBOARD_MOUSE_KEY_COUNT + (lCode - GAMEPAD_FIRST_CODE))
                                   : INPUT_KEY_COUNT;
    }

    /** The code at InIndex (below INPUT_KEY_COUNT). */
    inline constexpr EKeyCode KeyFromIndex(const Uint16 InIndex) noexcept
    {
        return static_cast<EKeyCode>(InIndex < KEYBOARD_MOUSE_KEY_COUNT
                                         ? InIndex
                                         : static_cast<Uint16>(GAMEPAD_FIRST_CODE + (InIndex - KEYBOARD_MOUSE_KEY_COUNT)));
    }

    /**
     * Which moving parts of a gamepad InKey reads, one bit each: several codes read one stick or one
     * trigger (Gamepad_Left2D, Gamepad_LeftY and Gamepad_LeftStick_Up). 0 for a key with a part of its own.
     */
    inline constexpr Uint8 GamepadPartsOf(const EKeyCode InKey) noexcept
    {
        constexpr Uint8 lLeftX = 1, lLeftY = 2, lRightX = 4, lRightY = 8, lLeftTrigger = 16, lRightTrigger = 32;

        switch (InKey)
        {
        case EKeyCode::Gamepad_LeftX:
        case EKeyCode::Gamepad_LeftStick_Left:
        case EKeyCode::Gamepad_LeftStick_Right:  return lLeftX;
        case EKeyCode::Gamepad_LeftY:
        case EKeyCode::Gamepad_LeftStick_Up:
        case EKeyCode::Gamepad_LeftStick_Down:   return lLeftY;
        case EKeyCode::Gamepad_Left2D:           return lLeftX | lLeftY;
        case EKeyCode::Gamepad_RightX:
        case EKeyCode::Gamepad_RightStick_Left:
        case EKeyCode::Gamepad_RightStick_Right: return lRightX;
        case EKeyCode::Gamepad_RightY:
        case EKeyCode::Gamepad_RightStick_Up:
        case EKeyCode::Gamepad_RightStick_Down:  return lRightY;
        case EKeyCode::Gamepad_Right2D:          return lRightX | lRightY;
        case EKeyCode::Gamepad_LeftTrigger:
        case EKeyCode::Gamepad_LeftTriggerAxis:  return lLeftTrigger;
        case EKeyCode::Gamepad_RightTrigger:
        case EKeyCode::Gamepad_RightTriggerAxis: return lRightTrigger;
        default:                                 return 0;
        }
    }

    /** Mouse_Left to Mouse_Button8. */
    inline constexpr bool IsMouseButton(const EKeyCode InKey) noexcept
    {
        return InKey >= EKeyCode::Mouse_Left && InKey <= EKeyCode::Mouse_Button8;
    }

    /** Mouse_WheelUp, Mouse_WheelDown and Mouse_WheelAxis: input that comes in notches, never held. */
    inline constexpr bool IsMouseWheel(const EKeyCode InKey) noexcept
    {
        return InKey >= EKeyCode::Mouse_WheelUp && InKey <= EKeyCode::Mouse_WheelAxis;
    }

    // =============================================================================
    // EKeyKind — what a code gives: a mapping takes another code of the same kind only.
    // =============================================================================
    enum class EKeyKind : Uint8
    {
        /** Pressed and released: a key, a button, a wheel's notch, a stick's direction. */
        Button,

        /** A value: a trigger, one axis of a stick, Mouse_WheelAxis. */
        Axis,

        /** A direction: a whole stick. */
        Stick
    };

    inline constexpr EKeyKind KindOf(const EKeyCode InKey) noexcept
    {
        if (IsGamepadStick(InKey))
        {
            return EKeyKind::Stick;
        }
        return IsGamepadAxis(InKey) || InKey == EKeyCode::Mouse_WheelAxis ? EKeyKind::Axis : EKeyKind::Button;
    }
}
