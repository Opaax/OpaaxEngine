#include "Input/Gamepad/GamepadTypes.h"

#include "Input/InputEvents.h"

namespace Opaax
{
    namespace
    {
        /** GLFW's GUID of an XInput gamepad starts with this: "xinput" in hexadecimal. */
        constexpr OpaaxStringView XINPUT_GUID_START = "78696e707574";

        // SDL's GUID: the bus on 8 digits, then the maker's USB id on 4, its low byte first.
        constexpr Uint32 MAKER_ID_START  = 8;
        constexpr Uint32 MAKER_ID_LENGTH = 4;

        constexpr OpaaxStringView MAKER_ID_MICROSOFT = "5e04";
        constexpr OpaaxStringView MAKER_ID_SONY      = "4c05";
        constexpr OpaaxStringView MAKER_ID_NINTENDO  = "7e05";

        // What the names contain, in lower case.
        constexpr OpaaxStringView XBOX_NAMES[]        = { "xbox", "x-box", "xinput" };
        constexpr OpaaxStringView PLAYSTATION_NAMES[] = { "playstation", "dualsense", "dualshock", "ps3", "ps4", "ps5" };
        constexpr OpaaxStringView SWITCH_NAMES[]      = { "nintendo", "switch", "joy-con" };

        template<Uint32 TCount>
        constexpr bool ContainsAny(const OpaaxStringView InText, const OpaaxStringView (&InWords)[TCount]) noexcept
        {
            for (const OpaaxStringView lWord : InWords)
            {
                if (InText.Contains(lWord)) { return true; }
            }
            return false;
        }

        /** From a GUID in lower case; Generic when the maker is not known. */
        constexpr EGamepadType TypeFromGuid(const OpaaxStringView InGuid) noexcept
        {
            if (InGuid.StartsWith(XINPUT_GUID_START)) { return EGamepadType::Xbox; }

            const OpaaxStringView lMaker = InGuid.SubString(MAKER_ID_START, MAKER_ID_LENGTH);
            if (lMaker == MAKER_ID_MICROSOFT) { return EGamepadType::Xbox; }
            if (lMaker == MAKER_ID_SONY)      { return EGamepadType::PlayStation; }
            if (lMaker == MAKER_ID_NINTENDO)  { return EGamepadType::Switch; }
            return EGamepadType::Generic;
        }

        /** From a name in lower case; Generic when it says nothing. */
        constexpr EGamepadType TypeFromName(const OpaaxStringView InName) noexcept
        {
            if (ContainsAny(InName, XBOX_NAMES))        { return EGamepadType::Xbox; }
            if (ContainsAny(InName, PLAYSTATION_NAMES)) { return EGamepadType::PlayStation; }
            if (ContainsAny(InName, SWITCH_NAMES))      { return EGamepadType::Switch; }
            return EGamepadType::Generic;
        }

        void SendButton(const Uint32 InPad, const EKeyCode InButton, const bool bInDown, const TFunction<void(Event&)>& InSend)
        {
            if (bInDown)
            {
                GamepadButtonPressedEvent lEvent(InPad, InButton);
                InSend(lEvent);
            }
            else
            {
                GamepadButtonReleasedEvent lEvent(InPad, InButton);
                InSend(lEvent);
            }
        }

        void SendButtonChanges(const Uint32 InPad, const GamepadSnapshot& InBefore, const GamepadSnapshot& InNow,
                               const TFunction<void(Event&)>& InSend)
        {
            for (Uint16 lIndex = 0; lIndex < GAMEPAD_BUTTON_COUNT; ++lIndex)
            {
                if (InNow.Buttons[lIndex] != InBefore.Buttons[lIndex])
                {
                    SendButton(InPad, GamepadButtonAt(lIndex), InNow.Buttons[lIndex], InSend);
                }
            }
        }

        void SendMovedAxes(const Uint32 InPad, const GamepadSnapshot& InBefore, const GamepadSnapshot& InNow,
                           const TFunction<void(Event&)>& InSend)
        {
            for (Uint16 lIndex = 0; lIndex < GAMEPAD_AXIS_COUNT; ++lIndex)
            {
                if (InNow.Axes[lIndex] != 0.f || InBefore.Axes[lIndex] != 0.f)
                {
                    GamepadAxisMovedEvent lEvent(InPad, GamepadAxisAt(lIndex), InNow.Axes[lIndex]);
                    InSend(lEvent);
                }
            }
        }
    }

    EGamepadType GamepadTypeOf(const OpaaxString& InGuid, const OpaaxString& InName)
    {
        const EGamepadType lFromGuid = TypeFromGuid(InGuid.ToLower().View());
        return lFromGuid != EGamepadType::Generic ? lFromGuid : TypeFromName(InName.ToLower().View());
    }

    void SendGamepadChanges(const Uint32 InPad, const GamepadSnapshot& InBefore, const GamepadSnapshot& InNow,
                            const TFunction<void(Event&)>& InSend)
    {
        if (InNow.bConnected)
        {
            SendButtonChanges(InPad, InBefore, InNow, InSend);
            SendMovedAxes(InPad, InBefore, InNow, InSend);
        }
    }
}
