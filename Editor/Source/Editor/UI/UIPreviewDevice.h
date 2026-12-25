#pragma once

#include "Core/OpaaxTypes.h"
#include "Core/Reflection/OpaaxEnum.h"
#include "Input/Prompts/InputPrompt.h"

namespace Opaax::Editor
{
    /** The device the UI panel's preview shows the prompts for. */
    enum class EUIPreviewDevice : Uint8
    {
        KeyboardMouse,
        Xbox,
        PlayStation,
        Switch
    };

    inline constexpr const char* ToString(const EUIPreviewDevice InDevice) noexcept
    {
        switch (InDevice)
        {
            case EUIPreviewDevice::KeyboardMouse: return "KeyboardMouse";
            case EUIPreviewDevice::Xbox:          return "Xbox";
            case EUIPreviewDevice::PlayStation:   return "PlayStation";
            case EUIPreviewDevice::Switch:        return "Switch";
        }
        return "KeyboardMouse";
    }

    inline constexpr InputPromptDevice ToPromptDevice(const EUIPreviewDevice InDevice) noexcept
    {
        switch (InDevice)
        {
            case EUIPreviewDevice::KeyboardMouse: return {};
            case EUIPreviewDevice::Xbox:          return { EInputDevice::Gamepad, EGamepadType::Xbox };
            case EUIPreviewDevice::PlayStation:   return { EInputDevice::Gamepad, EGamepadType::PlayStation };
            case EUIPreviewDevice::Switch:        return { EInputDevice::Gamepad, EGamepadType::Switch };
        }
        return {};
    }
}

OPAAX_ENUM_VALUES(Opaax::Editor::EUIPreviewDevice, KeyboardMouse, Xbox, PlayStation, Switch)
