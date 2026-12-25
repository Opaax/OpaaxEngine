#include "Input/Prompts/InputKeyLabel.h"

#include "Core/String/OpaaxUtf8.h"
#include "Input/InputKeyNames.h"

namespace Opaax
{
    namespace
    {
        // =============================================================================
        // Names
        // =============================================================================

        struct KeyName
        {
            EKeyCode    Key;
            const char* Text;
        };

        constexpr KeyName KEYBOARD_MOUSE_NAMES[] = {
            { EKeyCode::Space, "Space" },
            { EKeyCode::Escape, "Esc" },
            { EKeyCode::PageUp, "Page Up" },
            { EKeyCode::PageDown, "Page Down" },
            { EKeyCode::CapsLock, "Caps Lock" },
            { EKeyCode::ScrollLock, "Scroll Lock" },
            { EKeyCode::NumLock, "Num Lock" },
            { EKeyCode::PrintScreen, "Print Screen" },
            { EKeyCode::Numpad_Zero, "Num 0" },
            { EKeyCode::Numpad_One, "Num 1" },
            { EKeyCode::Numpad_Two, "Num 2" },
            { EKeyCode::Numpad_Three, "Num 3" },
            { EKeyCode::Numpad_Four, "Num 4" },
            { EKeyCode::Numpad_Five, "Num 5" },
            { EKeyCode::Numpad_Six, "Num 6" },
            { EKeyCode::Numpad_Seven, "Num 7" },
            { EKeyCode::Numpad_Eight, "Num 8" },
            { EKeyCode::Numpad_Nine, "Num 9" },
            { EKeyCode::Numpad_Add, "Num +" },
            { EKeyCode::Numpad_Subtract, "Num -" },
            { EKeyCode::Numpad_Multiply, "Num *" },
            { EKeyCode::Numpad_Divide, "Num /" },
            { EKeyCode::Numpad_Enter, "Num Enter" },
            { EKeyCode::Numpad_Decimal, "Num ." },
            { EKeyCode::LeftShift, "Left Shift" },
            { EKeyCode::LeftControl, "Left Ctrl" },
            { EKeyCode::LeftAlt, "Left Alt" },
            { EKeyCode::LeftSuper, "Left Super" },
            { EKeyCode::RightShift, "Right Shift" },
            { EKeyCode::RightControl, "Right Ctrl" },
            { EKeyCode::RightAlt, "Right Alt" },
            { EKeyCode::RightSuper, "Right Super" },
            { EKeyCode::Mouse_Left, "Left Click" },
            { EKeyCode::Mouse_Right, "Right Click" },
            { EKeyCode::Mouse_Middle, "Middle Click" },
            { EKeyCode::Mouse_Button4, "Mouse 4" },
            { EKeyCode::Mouse_Button5, "Mouse 5" },
            { EKeyCode::Mouse_Button6, "Mouse 6" },
            { EKeyCode::Mouse_Button7, "Mouse 7" },
            { EKeyCode::Mouse_Button8, "Mouse 8" },
            { EKeyCode::Mouse_WheelUp, "Wheel Up" },
            { EKeyCode::Mouse_WheelDown, "Wheel Down" },
            { EKeyCode::Mouse_WheelAxis, "Mouse Wheel" },
        };

        /** A gamepad's button as each maker prints it. */
        struct GamepadName
        {
            EKeyCode    Key;
            const char* Xbox;
            const char* PlayStation;
            const char* Switch;
        };

        constexpr GamepadName GAMEPAD_NAMES[] = {
            { EKeyCode::Gamepad_FaceButton_Bottom, "A", "Cross", "B" },
            { EKeyCode::Gamepad_FaceButton_Right, "B", "Circle", "A" },
            { EKeyCode::Gamepad_FaceButton_Left, "X", "Square", "Y" },
            { EKeyCode::Gamepad_FaceButton_Top, "Y", "Triangle", "X" },
            { EKeyCode::Gamepad_Special_Left, "View", "Share", "-" },
            { EKeyCode::Gamepad_Special_Right, "Menu", "Options", "+" },
            { EKeyCode::Gamepad_LeftShoulder, "LB", "L1", "L" },
            { EKeyCode::Gamepad_RightShoulder, "RB", "R1", "R" },
            { EKeyCode::Gamepad_LeftTrigger, "LT", "L2", "ZL" },
            { EKeyCode::Gamepad_RightTrigger, "RT", "R2", "ZR" },
            { EKeyCode::Gamepad_LeftTriggerAxis, "LT", "L2", "ZL" },
            { EKeyCode::Gamepad_RightTriggerAxis, "RT", "R2", "ZR" },
            { EKeyCode::Gamepad_LeftStick, "LS", "L3", "LS" },
            { EKeyCode::Gamepad_RightStick, "RS", "R3", "RS" },
        };

        /** What every gamepad has, called the same. */
        constexpr KeyName GAMEPAD_SHARED_NAMES[] = {
            { EKeyCode::Gamepad_DPad_Up, "D-pad Up" },
            { EKeyCode::Gamepad_DPad_Down, "D-pad Down" },
            { EKeyCode::Gamepad_DPad_Right, "D-pad Right" },
            { EKeyCode::Gamepad_DPad_Left, "D-pad Left" },
            { EKeyCode::Gamepad_LeftX, "Left Stick" },
            { EKeyCode::Gamepad_LeftY, "Left Stick" },
            { EKeyCode::Gamepad_RightX, "Right Stick" },
            { EKeyCode::Gamepad_RightY, "Right Stick" },
            { EKeyCode::Gamepad_LeftStick_Up, "Left Stick Up" },
            { EKeyCode::Gamepad_LeftStick_Down, "Left Stick Down" },
            { EKeyCode::Gamepad_LeftStick_Right, "Left Stick Right" },
            { EKeyCode::Gamepad_LeftStick_Left, "Left Stick Left" },
            { EKeyCode::Gamepad_RightStick_Up, "Right Stick Up" },
            { EKeyCode::Gamepad_RightStick_Down, "Right Stick Down" },
            { EKeyCode::Gamepad_RightStick_Right, "Right Stick Right" },
            { EKeyCode::Gamepad_RightStick_Left, "Right Stick Left" },
            { EKeyCode::Gamepad_Left2D, "Left Stick" },
            { EKeyCode::Gamepad_Right2D, "Right Stick" },
        };

        template<Uint64 TCount>
        constexpr const char* FindName(const KeyName (&InNames)[TCount], const EKeyCode InKey) noexcept
        {
            for (const KeyName& lName : InNames)
            {
                if (lName.Key == InKey) { return lName.Text; }
            }
            return nullptr;
        }

        constexpr const char* NameFor(const GamepadName& InName, const EGamepadType InType) noexcept
        {
            switch (InType)
            {
            case EGamepadType::PlayStation: return InName.PlayStation;
            case EGamepadType::Switch:      return InName.Switch;
            case EGamepadType::Generic:
            case EGamepadType::Xbox:        return InName.Xbox;
            }
            return InName.Xbox;
        }

        constexpr const char* FindGamepadName(const EKeyCode InKey, const EGamepadType InType) noexcept
        {
            for (const GamepadName& lName : GAMEPAD_NAMES)
            {
                if (lName.Key == InKey) { return NameFor(lName, InType); }
            }
            return FindName(GAMEPAD_SHARED_NAMES, InKey);
        }

        // =============================================================================
        // The keyboard's layout
        // =============================================================================

        /** The end of the Latin letters: past them a game's font may have no glyph. */
        constexpr Uint32 LATIN_END = 0x250u;

        /** The letters and the signs are coded by their ASCII character, a letter by its capital. */
        InputKeyLabel LabelOfCharacter(const EKeyCode InKey)
        {
            const char lCharacter = static_cast<char>(static_cast<Uint16>(InKey));
            return { OpaaxString(&lCharacter, 1), InKey };
        }

        /** What InLayout prints on InKey, empty when it does not say or it is no Latin character. */
        TOptional<InputKeyLabel> LabelFromLayout(const EKeyCode InKey, const FKeyLayoutName& InLayout)
        {
            const OpaaxString lPrinted = InLayout ? InLayout(InKey).ToUpper() : OpaaxString();

            const char*  lCursor    = lPrinted.CStr();
            const Uint32 lCharacter = Utf8::Decode(lCursor);
            if (lCharacter <= static_cast<Uint32>(EKeyCode::Space) || lCharacter >= LATIN_END)
            {
                return NullOpt;
            }

            const EKeyCode lSame = static_cast<EKeyCode>(lCharacter);
            return InputKeyLabel{ lPrinted, IsLayoutKey(lSame) ? lSame : EKeyCode::None };
        }
    }

    InputKeyLabel LabelOf(const EKeyCode InKey, const EGamepadType InGamepad, const FKeyLayoutName& InLayout)
    {
        if (IsLayoutKey(InKey))
        {
            const TOptional<InputKeyLabel> lPrinted = LabelFromLayout(InKey, InLayout);
            return lPrinted.has_value() ? *lPrinted : LabelOfCharacter(InKey);
        }
        if (InKey >= EKeyCode::Zero && InKey <= EKeyCode::Nine)
        {
            return LabelOfCharacter(InKey);
        }

        const char* const lName = IsGamepadKey(InKey) ? FindGamepadName(InKey, InGamepad) : FindName(KEYBOARD_MOUSE_NAMES, InKey);
        return { OpaaxString(lName != nullptr ? lName : ToString(InKey)), InKey };   // "Enter", "F5": the code's own name
    }
}
