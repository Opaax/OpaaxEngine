#pragma once

#include "Core/Log/Logger.h"
#include "Engine/GameInstance/GameInstanceSubsystem.h"
#include "Input/Device/InputDeviceTracker.h"

namespace Opaax
{
    class Config_Input;

    inline constexpr LogCategory LogInputDevice{"InputDevice"};

    // =============================================================================
    // InputDeviceSubsystem — which device the player uses, for the prompts, the cursor and the menus.
    //   Publishes InputDeviceChanged, GamepadConnected and GamepadDisconnected on the event bus.
    // =============================================================================
    class InputDeviceSubsystem final : public GameInstanceSubsystem
    {
        OPAAX_OBJECT(InputDeviceSubsystem, GameInstanceSubsystem)

    public:
        /** The device last used. The keyboard until a gamepad is, and again when the last one is unplugged. */
        EInputDevice GetDevice() const noexcept { return m_Tracker.GetDevice(); }

        bool IsUsingGamepad() const noexcept { return GetDevice() == EInputDevice::Gamepad; }

        /** The type of the gamepad last used, else of the first one connected; Generic without any. */
        EGamepadType GetGamepadType() const noexcept { return m_Tracker.GetGamepadType(); }

        //~Begin Subsystem interface
        /** Before the cursor (90) and the UI (100), which follow the device in the same frame. */
        Int32 GetTickOrder() const override { return 80; }

        bool Startup() override;
        void Update(double InDeltaTime) override;
        void Shutdown() override;
        //~End Subsystem interface

    private:
        /** Tells which gamepads came and went since the last frame. */
        void UpdateConnections(bool bInWasUsingGamepad);

        Config_Input*      m_Config = nullptr;   // resolved in Startup
        InputDeviceTracker m_Tracker;

        TFixedArray<bool, MAX_GAMEPADS> m_Connected{};
    };
}
