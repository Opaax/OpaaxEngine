#include "Input/Prompts/InputPrompt.h"

#include "Core/Algo/Algo.h"
#include "Core/Maths/Maths.h"
#include "Input/Mapping/InputModifiers.h"

namespace Opaax
{
    namespace
    {
        /** The ways an axis goes, in the order a prompt lists them: the letters read "WASD". */
        enum class EAxisWay : Uint8
        {
            Up,
            Left,
            Down,
            Right
        };

        constexpr Uint8 AXIS_WAY_COUNT = 4;

        constexpr EAxisWay OppositeOf(const EAxisWay InWay) noexcept
        {
            return static_cast<EAxisWay>((static_cast<Uint8>(InWay) + AXIS_WAY_COUNT / 2) % AXIS_WAY_COUNT);
        }

        /** The way InBinding's key moves its action, empty when its modifiers leave nothing. */
        TOptional<EAxisWay> WayOf(const InputKeyBinding& InBinding)
        {
            const Vector2F lValue = InputModifiers::ApplyAll({ 1.f, 0.f }, InBinding.Modifiers);
            if (lValue.x == 0.f && lValue.y == 0.f)
            {
                return NullOpt;
            }
            if (Maths::Abs(lValue.x) >= Maths::Abs(lValue.y))
            {
                return lValue.x > 0.f ? EAxisWay::Right : EAxisWay::Left;
            }
            return lValue.y > 0.f ? EAxisWay::Up : EAxisWay::Down;
        }

        /** The first key of each way; a key that is an axis itself goes both ways of its line. */
        TDynArray<EKeyCode> FindKeyPerWay(const TDynArray<const InputKeyBinding*>& InBindings)
        {
            TFixedArray<EKeyCode, AXIS_WAY_COUNT> lByWay{};
            const auto lTake = [&lByWay](const EAxisWay InWay, const EKeyCode InKey)
            {
                EKeyCode& lKey = lByWay[static_cast<Uint8>(InWay)];
                lKey           = lKey == EKeyCode::None ? InKey : lKey;
            };

            for (const InputKeyBinding* lBinding : InBindings)
            {
                const TOptional<EAxisWay> lWay = WayOf(*lBinding);
                if (!lWay.has_value()) { continue; }

                lTake(*lWay, lBinding->Key);
                if (KindOf(lBinding->Key) == EKeyKind::Axis) { lTake(OppositeOf(*lWay), lBinding->Key); }
            }

            TDynArray<EKeyCode> lKeys;
            for (const EKeyCode lKey : lByWay)
            {
                if (lKey != EKeyCode::None && !Algo::Contains(lKeys, lKey)) { lKeys.push_back(lKey); }
            }
            return lKeys;
        }

        /** Four keys of one part of a gamepad read as that part, whichever order they are in. */
        struct KeyGroup
        {
            TFixedArray<EKeyCode, AXIS_WAY_COUNT> Keys;
            const char*                           Text;
        };

        constexpr KeyGroup KEY_GROUPS[] = {
            { { EKeyCode::Gamepad_DPad_Up, EKeyCode::Gamepad_DPad_Left, EKeyCode::Gamepad_DPad_Down,
                EKeyCode::Gamepad_DPad_Right }, "D-pad" },
            { { EKeyCode::Gamepad_LeftStick_Up, EKeyCode::Gamepad_LeftStick_Left, EKeyCode::Gamepad_LeftStick_Down,
                EKeyCode::Gamepad_LeftStick_Right }, "Left Stick" },
            { { EKeyCode::Gamepad_RightStick_Up, EKeyCode::Gamepad_RightStick_Left, EKeyCode::Gamepad_RightStick_Down,
                EKeyCode::Gamepad_RightStick_Right }, "Right Stick" },
        };

        const char* FindGroupText(const TDynArray<EKeyCode>& InKeys)
        {
            for (const KeyGroup& lGroup : KEY_GROUPS)
            {
                const bool bWhole = InKeys.size() == lGroup.Keys.size()
                                 && Algo::AllOf(lGroup.Keys, [&InKeys](const EKeyCode InKey) { return Algo::Contains(InKeys, InKey); });
                if (bWhole) { return lGroup.Text; }
            }
            return nullptr;
        }

        /** "WASD" for four keys of one character, else "Left/Right". */
        OpaaxString JoinLabels(const TDynArray<InputKeyLabel>& InKeys)
        {
            const bool bShort = InKeys.size() == AXIS_WAY_COUNT
                             && Algo::AllOf(InKeys, [](const InputKeyLabel& InKey) { return InKey.Text.GetLength() == 1; });

            OpaaxString lText;
            for (const InputKeyLabel& lKey : InKeys)
            {
                if (!lText.IsEmpty() && !bShort) { lText += '/'; }
                lText += lKey.Text;
            }
            return lText;
        }
    }

    TDynArray<EKeyCode> FindPromptKeys(const InputAction& InAction, const TDynArray<InputKeyBinding>& InBindings,
                                       const EInputDevice InDevice)
    {
        TDynArray<const InputKeyBinding*> lOnDevice;
        for (const InputKeyBinding& lBinding : InBindings)
        {
            if (lBinding.Action == InAction.Name && lBinding.Key != EKeyCode::None && DeviceOf(lBinding.Key) == InDevice)
            {
                lOnDevice.push_back(&lBinding);
            }
        }
        if (lOnDevice.empty())
        {
            return {};
        }
        if (InAction.ValueType == EInputValueType::Bool)
        {
            return { lOnDevice.front()->Key };
        }

        const auto lStick = Algo::FindIf(lOnDevice, [](const InputKeyBinding* InBinding)
                                                    { return KindOf(InBinding->Key) == EKeyKind::Stick; });
        return lStick != lOnDevice.end() ? TDynArray<EKeyCode>{ (*lStick)->Key } : FindKeyPerWay(lOnDevice);
    }

    InputPrompt MakeInputPrompt(const InputAction& InAction, const TDynArray<InputKeyBinding>& InBindings,
                                const InputPromptDevice& InDevice, const FKeyLayoutName& InLayout)
    {
        const TDynArray<EKeyCode> lKeys = FindPromptKeys(InAction, InBindings, InDevice.Device);

        InputPrompt lPrompt;
        lPrompt.Keys.reserve(lKeys.size());
        for (const EKeyCode lKey : lKeys)
        {
            lPrompt.Keys.push_back(LabelOf(lKey, InDevice.GamepadType, InLayout));
        }

        const char* const lGroup = FindGroupText(lKeys);
        lPrompt.Text = lGroup != nullptr ? OpaaxString(lGroup) : JoinLabels(lPrompt.Keys);
        return lPrompt;
    }
}
