#include "Input/Prompts/InputIconSet.h"

#include "Core/Algo/Algo.h"

namespace Opaax
{
    OpaaxStringID InputIconSet::FindFrame(const EKeyCode InKey) const noexcept
    {
        const auto lIt = Algo::FindIf(Icons, [InKey](const InputIcon& InIcon) { return InIcon.Key == InKey; });
        return InKey != EKeyCode::None && lIt != Icons.end() ? lIt->Frame : OpaaxStringID();
    }

    const TAssetRef<InputIconSet>& InputIconSets::For(const InputPromptDevice& InDevice) const noexcept
    {
        if (InDevice.Device == EInputDevice::KeyboardMouse)
        {
            return KeyboardMouse;
        }
        switch (InDevice.GamepadType)
        {
        case EGamepadType::PlayStation: return PlayStation;
        case EGamepadType::Switch:      return Switch;
        case EGamepadType::Generic:
        case EGamepadType::Xbox:        return Xbox;
        }
        return Xbox;
    }
}
