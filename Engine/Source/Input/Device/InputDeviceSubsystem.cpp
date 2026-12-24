#include "Input/Device/InputDeviceSubsystem.h"

#include "Application/OpaaxApplication.h"
#include "Application/Services/IConfigSystem.h"
#include "Engine/GameInstance/GameInstanceContext.h"
#include "Engine/Subsystems/EngineEventBus.h"
#include "Input/Config_Input.h"
#include "Input/InputManager.h"

namespace Opaax
{
    bool InputDeviceSubsystem::Startup()
    {
        m_Config = &OpaaxApplication::GetAppService<IConfigSystem>().Get<Config_Input>();
        return true;
    }

    void InputDeviceSubsystem::Update(const double InDeltaTime)
    {
        const bool bWasUsingGamepad = IsUsingGamepad();
        const bool bChanged = m_Tracker.Update(GetContext().Input, m_Config->GetData().Device,
                                               static_cast<float>(InDeltaTime));

        UpdateConnections(bWasUsingGamepad);

        if (bChanged)
        {
            OPAAX_LOG(LogInputDevice, Info, "Playing with {}{}", ToString(GetDevice()),
                      IsUsingGamepad() ? OpaaxString::Format(" ({})", ToString(GetGamepadType())).CStr() : "");
            GetContext().Events.GetEventBus().Publish(InputDeviceChanged{ GetDevice(), GetGamepadType() });
        }
    }

    void InputDeviceSubsystem::UpdateConnections(const bool bInWasUsingGamepad)
    {
        const InputManager& lInput = GetContext().Input;
        for (Uint32 lPad = 0; lPad < MAX_GAMEPADS; ++lPad)
        {
            const bool bConnected = lInput.IsGamepadConnected(lPad);
            if (bConnected == m_Connected[lPad])
            {
                continue;
            }
            m_Connected[lPad] = bConnected;

            if (bConnected)
            {
                GetContext().Events.GetEventBus().Publish(GamepadConnected{ lPad, lInput.GetGamepadType(lPad) });
            }
            else
            {
                GetContext().Events.GetEventBus().Publish(
                    GamepadDisconnected{ lPad, bInWasUsingGamepad && !IsUsingGamepad() });
            }
        }
    }

    void InputDeviceSubsystem::Shutdown()
    {
        m_Config = nullptr;
    }
}
