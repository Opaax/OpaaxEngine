#pragma once

#include "Core/EngineAPI.h"
#include "Core/OpaaxTypes.h"
#include "Core/Events/Event.h"
#include "Core/String/OpaaxString.hpp"
#include "Input/Gamepad/GamepadTypes.h"
#include "Input/InputCodes.h"

namespace Opaax
{
    // =============================================================================
    // Input events: a plain struct payload (KeyPressed) and an Event wrapper (KeyPressedEvent).
    // GetPayload() returns the struct, e.g. to publish it on the EventBus.
    // =============================================================================

    // -----------------------------------------------------------------------------
    // KeyPressed — bRepeat distinguishes initial press from OS key-repeat
    struct KeyPressed
    {
        EKeyCode Code    = EKeyCode::None;
        bool     bRepeat = false;
    };

    class KeyPressedEvent final : public Event
    {
    public:
        explicit KeyPressedEvent(const KeyPressed& InData) noexcept : m_Data(InData) {}
        KeyPressedEvent(EKeyCode InCode, bool InRepeat) noexcept : m_Data{InCode, InRepeat} {}

        FORCEINLINE const KeyPressed& GetPayload() const noexcept { return m_Data; }
        FORCEINLINE EKeyCode GetKeyCode() const noexcept { return m_Data.Code; }
        FORCEINLINE bool     IsRepeat()   const noexcept { return m_Data.bRepeat; }

        OPAAX_EVENT_CLASS_TYPE(EEventType::KeyPressed)
        OPAAX_EVENT_CLASS_CATEGORY(EEventCategory::Input | EEventCategory::Keyboard)

    private:
        KeyPressed m_Data;
    };

    // -----------------------------------------------------------------------------
    // KeyReleased
    struct KeyReleased
    {
        EKeyCode Code = EKeyCode::None;
    };

    class KeyReleasedEvent final : public Event
    {
    public:
        explicit KeyReleasedEvent(const KeyReleased& InData) noexcept : m_Data(InData) {}
        explicit KeyReleasedEvent(EKeyCode InCode) noexcept : m_Data{InCode} {}

        FORCEINLINE const KeyReleased& GetPayload() const noexcept { return m_Data; }
        FORCEINLINE EKeyCode GetKeyCode() const noexcept { return m_Data.Code; }

        OPAAX_EVENT_CLASS_TYPE(EEventType::KeyReleased)
        OPAAX_EVENT_CLASS_CATEGORY(EEventCategory::Input | EEventCategory::Keyboard)

    private:
        KeyReleased m_Data;
    };

    // -----------------------------------------------------------------------------
    // KeyTyped — Unicode codepoint, for text input (not for gameplay)
    struct KeyTyped
    {
        Uint32 Codepoint = 0;
    };

    class KeyTypedEvent final : public Event
    {
    public:
        explicit KeyTypedEvent(const KeyTyped& InData) noexcept : m_Data(InData) {}
        explicit KeyTypedEvent(Uint32 InCodepoint) noexcept : m_Data{InCodepoint} {}

        FORCEINLINE const KeyTyped& GetPayload() const noexcept { return m_Data; }

        OPAAX_EVENT_CLASS_TYPE(EEventType::KeyTyped)
        OPAAX_EVENT_CLASS_CATEGORY(EEventCategory::Input | EEventCategory::Keyboard)

    private:
        KeyTyped m_Data;
    };

    // -----------------------------------------------------------------------------
    // MouseButtonPressed
    struct MouseButtonPressed
    {
        EKeyCode Button = EKeyCode::None;
    };

    class MouseButtonPressedEvent final : public Event
    {
    public:
        explicit MouseButtonPressedEvent(const MouseButtonPressed& InData) noexcept : m_Data(InData) {}
        explicit MouseButtonPressedEvent(EKeyCode InButton) noexcept : m_Data{InButton} {}

        FORCEINLINE const MouseButtonPressed& GetPayload() const noexcept { return m_Data; }
        FORCEINLINE EKeyCode GetMouseButton() const noexcept { return m_Data.Button; }

        OPAAX_EVENT_CLASS_TYPE(EEventType::MouseButtonPressed)
        OPAAX_EVENT_CLASS_CATEGORY(EEventCategory::Input | EEventCategory::Mouse | EEventCategory::MouseButton)

    private:
        MouseButtonPressed m_Data;
    };

    // -----------------------------------------------------------------------------
    // MouseButtonReleased
    struct MouseButtonReleased
    {
        EKeyCode Button = EKeyCode::None;
    };

    class MouseButtonReleasedEvent final : public Event
    {
    public:
        explicit MouseButtonReleasedEvent(const MouseButtonReleased& InData) noexcept : m_Data(InData) {}
        explicit MouseButtonReleasedEvent(EKeyCode InButton) noexcept : m_Data{InButton} {}

        FORCEINLINE const MouseButtonReleased& GetPayload() const noexcept { return m_Data; }
        FORCEINLINE EKeyCode GetMouseButton() const noexcept { return m_Data.Button; }

        OPAAX_EVENT_CLASS_TYPE(EEventType::MouseButtonReleased)
        OPAAX_EVENT_CLASS_CATEGORY(EEventCategory::Input | EEventCategory::Mouse | EEventCategory::MouseButton)

    private:
        MouseButtonReleased m_Data;
    };

    // -----------------------------------------------------------------------------
    // MouseMoved — cursor position, window space, pixels
    struct MouseMoved
    {
        float X = 0.f;
        float Y = 0.f;
    };

    class MouseMovedEvent final : public Event
    {
    public:
        explicit MouseMovedEvent(const MouseMoved& InData) noexcept : m_Data(InData) {}
        MouseMovedEvent(float InX, float InY) noexcept : m_Data{InX, InY} {}

        FORCEINLINE const MouseMoved& GetPayload() const noexcept { return m_Data; }
        FORCEINLINE float GetX() const noexcept { return m_Data.X; }
        FORCEINLINE float GetY() const noexcept { return m_Data.Y; }

        OPAAX_EVENT_CLASS_TYPE(EEventType::MouseMoved)
        OPAAX_EVENT_CLASS_CATEGORY(EEventCategory::Input | EEventCategory::Mouse)

    private:
        MouseMoved m_Data;
    };

    // -----------------------------------------------------------------------------
    // MouseScrolled
    struct MouseScrolled
    {
        float XOffset = 0.f;
        float YOffset = 0.f;
    };

    class MouseScrolledEvent final : public Event
    {
    public:
        explicit MouseScrolledEvent(const MouseScrolled& InData) noexcept : m_Data(InData) {}
        MouseScrolledEvent(float InXOffset, float InYOffset) noexcept : m_Data{InXOffset, InYOffset} {}

        FORCEINLINE const MouseScrolled& GetPayload() const noexcept { return m_Data; }
        FORCEINLINE float GetXOffset() const noexcept { return m_Data.XOffset; }
        FORCEINLINE float GetYOffset() const noexcept { return m_Data.YOffset; }

        OPAAX_EVENT_CLASS_TYPE(EEventType::MouseScrolled)
        OPAAX_EVENT_CLASS_CATEGORY(EEventCategory::Input | EEventCategory::Mouse)

    private:
        MouseScrolled m_Data;
    };

    // -----------------------------------------------------------------------------
    // GamepadConnected — an application event: known whoever has the input then
    class GamepadConnectedEvent final : public Event
    {
    public:
        GamepadConnectedEvent(const Uint32 InPad, const EGamepadType InType, const OpaaxString& InName)
            : m_Pad(InPad), m_Type(InType), m_Name(InName) {}

        FORCEINLINE Uint32             GetPad()  const noexcept { return m_Pad; }
        FORCEINLINE EGamepadType       GetType() const noexcept { return m_Type; }
        FORCEINLINE const OpaaxString& GetPadName() const noexcept { return m_Name; }

        OPAAX_EVENT_CLASS_TYPE(EEventType::GamepadConnected)
        OPAAX_EVENT_CLASS_CATEGORY(EEventCategory::Application | EEventCategory::Gamepad)

    private:
        Uint32       m_Pad  = 0;
        EGamepadType m_Type = EGamepadType::Generic;
        OpaaxString  m_Name;
    };

    // -----------------------------------------------------------------------------
    // GamepadDisconnected
    class GamepadDisconnectedEvent final : public Event
    {
    public:
        explicit GamepadDisconnectedEvent(const Uint32 InPad) noexcept : m_Pad(InPad) {}

        FORCEINLINE Uint32 GetPad() const noexcept { return m_Pad; }

        OPAAX_EVENT_CLASS_TYPE(EEventType::GamepadDisconnected)
        OPAAX_EVENT_CLASS_CATEGORY(EEventCategory::Application | EEventCategory::Gamepad)

    private:
        Uint32 m_Pad = 0;
    };

    // -----------------------------------------------------------------------------
    // GamepadButton — which gamepad, which button
    struct GamepadButton
    {
        Uint32   Pad    = 0;
        EKeyCode Button = EKeyCode::None;
    };

    class GamepadButtonPressedEvent final : public Event
    {
    public:
        GamepadButtonPressedEvent(const Uint32 InPad, const EKeyCode InButton) noexcept : m_Data{InPad, InButton} {}

        FORCEINLINE const GamepadButton& GetPayload() const noexcept { return m_Data; }

        OPAAX_EVENT_CLASS_TYPE(EEventType::GamepadButtonPressed)
        OPAAX_EVENT_CLASS_CATEGORY(EEventCategory::Input | EEventCategory::Gamepad)

    private:
        GamepadButton m_Data;
    };

    class GamepadButtonReleasedEvent final : public Event
    {
    public:
        GamepadButtonReleasedEvent(const Uint32 InPad, const EKeyCode InButton) noexcept : m_Data{InPad, InButton} {}

        FORCEINLINE const GamepadButton& GetPayload() const noexcept { return m_Data; }

        OPAAX_EVENT_CLASS_TYPE(EEventType::GamepadButtonReleased)
        OPAAX_EVENT_CLASS_CATEGORY(EEventCategory::Input | EEventCategory::Gamepad)

    private:
        GamepadButton m_Data;
    };

    // -----------------------------------------------------------------------------
    // GamepadAxisMoved — a stick's axis (up and right positive) or a trigger, before any dead zone
    struct GamepadAxisMoved
    {
        Uint32   Pad   = 0;
        EKeyCode Axis  = EKeyCode::None;
        float    Value = 0.f;
    };

    class GamepadAxisMovedEvent final : public Event
    {
    public:
        GamepadAxisMovedEvent(const Uint32 InPad, const EKeyCode InAxis, const float InValue) noexcept
            : m_Data{InPad, InAxis, InValue} {}

        FORCEINLINE const GamepadAxisMoved& GetPayload() const noexcept { return m_Data; }

        OPAAX_EVENT_CLASS_TYPE(EEventType::GamepadAxisMoved)
        OPAAX_EVENT_CLASS_CATEGORY(EEventCategory::Input | EEventCategory::Gamepad)

    private:
        GamepadAxisMoved m_Data;
    };
}
