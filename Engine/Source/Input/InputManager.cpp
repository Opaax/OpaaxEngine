#include "Input/InputManager.h"

#include "Core/Maths/Maths.h"
#include "Core/String/OpaaxUtf8.h"
#include "Input/InputEvents.h"
#include "Input/Mapping/InputModifiers.h"

namespace Opaax
{
    namespace
    {
        float LengthOf(const Vector2F InValue) noexcept
        {
            return Maths::Sqrt(InValue.x * InValue.x + InValue.y * InValue.y);
        }

        Vector2F PastDeadZone(const Vector2F InValue, const float InLower, const float InUpper) noexcept
        {
            InputModifierData lDeadZone;
            lDeadZone.Type          = EInputModifier::DeadZone;
            lDeadZone.DeadZoneLower = InLower;
            lDeadZone.DeadZoneUpper = InUpper;
            return InputModifiers::Apply(InValue, lDeadZone);
        }
    }

    // =========================================================================
    // Lifecycle
    // =========================================================================
    bool InputManager::Startup()
    {
        ResetState();

        return true;
    }

    void InputManager::Shutdown()
    {
    }

    // =========================================================================
    // Query
    // =========================================================================
    Uint16 InputManager::ToIndex(EKeyCode InKey) const
    {
        const Uint16 lIndex = KeyIndex(InKey);

        if (lIndex == 0 || lIndex >= KEY_STATE_COUNT)
        {
            if (!m_bWarnedOutOfRange)
            {
                m_bWarnedOutOfRange = true;
                OPAAX_LOG(LogInputManager, Warn,
                          "Key code {} is no key's — ignored. Warned once.", static_cast<Uint16>(InKey));
            }

            return KEY_STATE_COUNT;
        }

        return lIndex;
    }

    bool InputManager::IsKeyDown(EKeyCode InKey) const noexcept
    {
        const Uint16 lIndex = ToIndex(InKey);
        return lIndex < KEY_STATE_COUNT && m_Current[lIndex];
    }

    bool InputManager::WasPressedThisFrame(EKeyCode InKey) const noexcept
    {
        const Uint16 lIndex = ToIndex(InKey);
        return lIndex < KEY_STATE_COUNT && m_PressedThisFrame[lIndex];
    }

    bool InputManager::WasReleasedThisFrame(EKeyCode InKey) const noexcept
    {
        const Uint16 lIndex = ToIndex(InKey);
        return lIndex < KEY_STATE_COUNT && m_ReleasedThisFrame[lIndex];
    }

    bool InputManager::WasRepeatedThisFrame(EKeyCode InKey) const noexcept
    {
        const Uint16 lIndex = ToIndex(InKey);
        return lIndex < KEY_STATE_COUNT && m_RepeatedThisFrame[lIndex];
    }

    float InputManager::GetKeyValue(EKeyCode InKey) const noexcept
    {
        if (InKey == EKeyCode::Mouse_WheelAxis)
        {
            return m_ScrollDelta.y;
        }
        if (IsGamepadAxis(InKey) || IsGamepadStick(InKey))
        {
            switch (InKey)
            {
            case EKeyCode::Gamepad_LeftTriggerAxis:  return GetTrigger(false);
            case EKeyCode::Gamepad_RightTriggerAxis: return GetTrigger(true);
            case EKeyCode::Gamepad_LeftX:            return GetStick(false).x;
            case EKeyCode::Gamepad_LeftY:            return GetStick(false).y;
            case EKeyCode::Gamepad_RightX:           return GetStick(true).x;
            case EKeyCode::Gamepad_RightY:           return GetStick(true).y;
            default:                                 return LengthOf(GetKeyValue2D(InKey));
            }
        }

        // Held, or pressed and released within this frame (a quick tap, a notch).
        return (IsKeyDown(InKey) || WasPressedThisFrame(InKey)) ? 1.f : 0.f;
    }

    Vector2F InputManager::GetKeyValue2D(const EKeyCode InKey) const noexcept
    {
        if (IsGamepadStick(InKey))
        {
            return GetStick(InKey == EKeyCode::Gamepad_Right2D);
        }
        return Vector2F{GetKeyValue(InKey), 0.f};
    }

    bool InputManager::IsShiftDown() const noexcept
    {
        return IsKeyDown(EKeyCode::LeftShift) || IsKeyDown(EKeyCode::RightShift);
    }

    bool InputManager::IsCtrlDown() const noexcept
    {
        return IsKeyDown(EKeyCode::LeftControl) || IsKeyDown(EKeyCode::RightControl);
    }

    bool InputManager::IsAltDown() const noexcept
    {
        return IsKeyDown(EKeyCode::LeftAlt) || IsKeyDown(EKeyCode::RightAlt);
    }

    TDynArray<EKeyCode> InputManager::GetKeysDown() const
    {
        TDynArray<EKeyCode> lKeys;

        for (Uint16 lIndex = 1; lIndex < KEY_STATE_COUNT; ++lIndex)
        {
            if (m_Current[lIndex])
            {
                lKeys.emplace_back(KeyFromIndex(lIndex));
            }
        }

        return lKeys;
    }

    Vector2F InputManager::GetMouseDelta() const noexcept
    {
        return Vector2F{m_MousePosition.x - m_MousePrevious.x, m_MousePosition.y - m_MousePrevious.y};
    }

    // =========================================================================
    // Query — gamepads
    // =========================================================================
    bool InputManager::IsGamepadConnected(const Uint32 InPad) const noexcept
    {
        return InPad < MAX_GAMEPADS && m_Gamepads[InPad].bConnected;
    }

    EGamepadType InputManager::GetGamepadType(const Uint32 InPad) const noexcept
    {
        return InPad < MAX_GAMEPADS ? m_Gamepads[InPad].Type : EGamepadType::Generic;
    }

    const OpaaxString& InputManager::GetGamepadName(const Uint32 InPad) const noexcept
    {
        static const OpaaxString s_None;
        return InPad < MAX_GAMEPADS ? m_Gamepads[InPad].Name : s_None;
    }

    TOptional<Uint32> InputManager::FindGamepadInUse() const noexcept
    {
        if (IsGamepadConnected(m_LastGamepad))
        {
            return m_LastGamepad;
        }
        for (Uint32 lPad = 0; lPad < MAX_GAMEPADS; ++lPad)
        {
            if (IsGamepadConnected(lPad)) { return lPad; }
        }
        return NullOpt;
    }

    Vector2F InputManager::StickOf(const GamepadState& InPad, const bool bInRight) const noexcept
    {
        const Vector2F lRaw{ InPad.Axes[GamepadAxisIndex(bInRight ? EKeyCode::Gamepad_RightX : EKeyCode::Gamepad_LeftX)],
                             InPad.Axes[GamepadAxisIndex(bInRight ? EKeyCode::Gamepad_RightY : EKeyCode::Gamepad_LeftY)] };
        return PastDeadZone(lRaw, m_GamepadSettings.StickDeadZone, m_GamepadSettings.StickFullAt);
    }

    float InputManager::TriggerOf(const GamepadState& InPad, const bool bInRight) const noexcept
    {
        const float lRaw = InPad.Axes[GamepadAxisIndex(bInRight ? EKeyCode::Gamepad_RightTriggerAxis
                                                            : EKeyCode::Gamepad_LeftTriggerAxis)];
        return PastDeadZone(Vector2F{lRaw, 0.f}, m_GamepadSettings.TriggerDeadZone, 1.f).x;
    }

    Vector2F InputManager::GetStick(const bool bInRight) const noexcept
    {
        Vector2F lMost{0.f, 0.f};
        for (const GamepadState& lPad : m_Gamepads)
        {
            const Vector2F lStick = StickOf(lPad, bInRight);
            if (LengthOf(lStick) > LengthOf(lMost))
            {
                lMost = lStick;
            }
        }
        return lMost;
    }

    float InputManager::GetTrigger(const bool bInRight) const noexcept
    {
        float lMost = 0.f;
        for (const GamepadState& lPad : m_Gamepads)
        {
            lMost = Maths::Max(lMost, TriggerOf(lPad, bInRight));
        }
        return lMost;
    }

    // =========================================================================
    // Feed
    // =========================================================================
    void InputManager::OnKeyPressed(EKeyCode InKey, bool InRepeat)
    {
        // A wheel is never held down.
        if (IsMouseWheel(InKey))
        {
            return;
        }

        if (IsGamepadKey(InKey))
        {
            if (!InRepeat) { OnGamepadButtonPressed(0, InKey); }
            return;
        }

        const Uint16 lIndex = ToIndex(InKey);

        // Key repeat does not change state (WasPressedThisFrame must not fire again): it is only told
        // to text entry, for a key still held.
        if (InRepeat)
        {
            if (lIndex < KEY_STATE_COUNT && m_Current[lIndex])
            {
                m_RepeatedThisFrame[lIndex] = true;
            }
            return;
        }

        if (lIndex < KEY_STATE_COUNT)
        {
            m_Current[lIndex]          = true;
            m_PressedThisFrame[lIndex] = true;
        }

        if (!IsMouseButton(InKey))
        {
            m_bKeyboardPressedThisFrame = true;
        }
    }

    void InputManager::OnKeyReleased(EKeyCode InKey)
    {
        if (IsMouseWheel(InKey))
        {
            return;
        }

        if (IsGamepadKey(InKey))
        {
            OnGamepadButtonReleased(0, InKey);
            return;
        }

        const Uint16 lIndex = ToIndex(InKey);
        if (lIndex < KEY_STATE_COUNT)
        {
            m_Current[lIndex]           = false;
            m_ReleasedThisFrame[lIndex] = true;
        }
    }

    void InputManager::OnMouseButtonPressed(EKeyCode InButton)
    {
        OnKeyPressed(InButton, false);
    }

    void InputManager::OnMouseButtonReleased(EKeyCode InButton)
    {
        OnKeyReleased(InButton);
    }

    void InputManager::OnMouseMoved(float InX, float InY)
    {
        // A position fed again unchanged (the editor feeds one each frame) is no move.
        if (!m_bHasMousePosition || InX != m_MousePosition.x || InY != m_MousePosition.y)
        {
            m_bMouseMovedThisFrame = true;
        }

        m_MousePosition = Vector2F{InX, InY};

        if (!m_bHasMousePosition)
        {
            // First position: no delta.
            m_MousePrevious      = m_MousePosition;
            m_bHasMousePosition  = true;
        }
    }

    void InputManager::OnMouseScrolled(float InXOffset, float InYOffset)
    {
        // Accumulated: several wheel events can arrive in one frame.
        m_ScrollDelta.x += InXOffset;
        m_ScrollDelta.y += InYOffset;

        if (InYOffset > 0.f) { TapThisFrame(EKeyCode::Mouse_WheelUp); }
        if (InYOffset < 0.f) { TapThisFrame(EKeyCode::Mouse_WheelDown); }
    }

    void InputManager::OnGamepadConnected(const Uint32 InPad, const EGamepadType InType, const OpaaxString& InName)
    {
        if (InPad >= MAX_GAMEPADS)
        {
            return;
        }

        m_Gamepads[InPad].bConnected = true;
        m_Gamepads[InPad].Type       = InType;
        m_Gamepads[InPad].Name       = InName;
        OPAAX_LOG(LogInputManager, Info, "Gamepad {} connected: '{}' ({})", InPad, InName.CStr(), ToString(InType));
    }

    void InputManager::OnGamepadDisconnected(const Uint32 InPad)
    {
        if (!IsGamepadConnected(InPad))
        {
            return;
        }

        // A stick held when the cable went must not walk forever.
        for (Uint16 lIndex = KEYBOARD_MOUSE_KEY_COUNT; lIndex < KEY_STATE_COUNT; ++lIndex)
        {
            SetGamepadButton(InPad, KeyFromIndex(lIndex), false);
        }

        OPAAX_LOG(LogInputManager, Info, "Gamepad {} disconnected: '{}'", InPad, m_Gamepads[InPad].Name.CStr());
        m_Gamepads[InPad] = GamepadState{};
    }

    void InputManager::OnGamepadButtonPressed(const Uint32 InPad, const EKeyCode InButton)
    {
        SetGamepadButton(InPad, InButton, true);
    }

    void InputManager::OnGamepadButtonReleased(const Uint32 InPad, const EKeyCode InButton)
    {
        SetGamepadButton(InPad, InButton, false);
    }

    void InputManager::OnGamepadAxis(const Uint32 InPad, const EKeyCode InAxis, const float InValue)
    {
        if (InPad >= MAX_GAMEPADS || !IsGamepadAxis(InAxis))
        {
            return;
        }

        GamepadState& lPad = m_Gamepads[InPad];
        const bool bTrigger = InAxis == EKeyCode::Gamepad_LeftTriggerAxis || InAxis == EKeyCode::Gamepad_RightTriggerAxis;
        lPad.Axes[GamepadAxisIndex(InAxis)] = Maths::Clamp(InValue, bTrigger ? 0.f : -1.f, 1.f);

        switch (InAxis)
        {
        case EKeyCode::Gamepad_LeftTriggerAxis:
            SetGamepadButtonFrom(InPad, EKeyCode::Gamepad_LeftTrigger, TriggerOf(lPad, false));
            break;

        case EKeyCode::Gamepad_RightTriggerAxis:
            SetGamepadButtonFrom(InPad, EKeyCode::Gamepad_RightTrigger, TriggerOf(lPad, true));
            break;

        default:
            SetStickDirections(InPad, InAxis == EKeyCode::Gamepad_RightX || InAxis == EKeyCode::Gamepad_RightY);
            break;
        }
    }

    void InputManager::OnGamepadEvent(Event& InEvent)
    {
        EventDispatcher lDispatcher(InEvent);

        lDispatcher.Dispatch<GamepadButtonPressedEvent>([this](const GamepadButtonPressedEvent& InButton)
        {
            OnGamepadButtonPressed(InButton.GetPayload().Pad, InButton.GetPayload().Button);
            return false;
        });

        lDispatcher.Dispatch<GamepadButtonReleasedEvent>([this](const GamepadButtonReleasedEvent& InButton)
        {
            OnGamepadButtonReleased(InButton.GetPayload().Pad, InButton.GetPayload().Button);
            return false;
        });

        lDispatcher.Dispatch<GamepadAxisMovedEvent>([this](const GamepadAxisMovedEvent& InAxis)
        {
            OnGamepadAxis(InAxis.GetPayload().Pad, InAxis.GetPayload().Axis, InAxis.GetPayload().Value);
            return false;
        });
    }

    void InputManager::SetStickDirections(const Uint32 InPad, const bool bInRight)
    {
        const Vector2F lStick = StickOf(m_Gamepads[InPad], bInRight);

        SetGamepadButtonFrom(InPad, bInRight ? EKeyCode::Gamepad_RightStick_Up    : EKeyCode::Gamepad_LeftStick_Up,     lStick.y);
        SetGamepadButtonFrom(InPad, bInRight ? EKeyCode::Gamepad_RightStick_Down  : EKeyCode::Gamepad_LeftStick_Down,  -lStick.y);
        SetGamepadButtonFrom(InPad, bInRight ? EKeyCode::Gamepad_RightStick_Right : EKeyCode::Gamepad_LeftStick_Right,  lStick.x);
        SetGamepadButtonFrom(InPad, bInRight ? EKeyCode::Gamepad_RightStick_Left  : EKeyCode::Gamepad_LeftStick_Left,  -lStick.x);
    }

    void InputManager::SetGamepadButtonFrom(const Uint32 InPad, const EKeyCode InButton, const float InValue)
    {
        const bool  bHeld     = m_Gamepads[InPad].Held[GamepadKeyIndex(InButton)];
        const float lPressAt  = m_GamepadSettings.PressAt;
        const float lStaysFor = Maths::Min(m_GamepadSettings.ReleaseAt, lPressAt);

        SetGamepadButton(InPad, InButton, bHeld ? InValue > 0.f && InValue >= lStaysFor : InValue >= lPressAt);
    }

    void InputManager::SetGamepadButton(const Uint32 InPad, const EKeyCode InButton, const bool bInDown)
    {
        if (InPad >= MAX_GAMEPADS || !IsGamepadButton(InButton))
        {
            return;
        }

        const Uint16 lPadKey = GamepadKeyIndex(InButton);
        if (m_Gamepads[InPad].Held[lPadKey] == bInDown)
        {
            return;
        }
        m_Gamepads[InPad].Held[lPadKey] = bInDown;
        if (bInDown)
        {
            m_LastGamepad = InPad;
        }

        bool bHeldByAny = false;
        for (const GamepadState& lPad : m_Gamepads)
        {
            bHeldByAny = bHeldByAny || lPad.Held[lPadKey];
        }

        const Uint16 lIndex = KeyIndex(InButton);
        if (bHeldByAny == m_Current[lIndex])
        {
            return;   // another gamepad holds it
        }

        m_Current[lIndex] = bHeldByAny;
        if (bHeldByAny)
        {
            m_PressedThisFrame[lIndex] = true;
            m_bGamepadPressedThisFrame = true;
        }
        else
        {
            m_ReleasedThisFrame[lIndex] = true;
        }
    }

    void InputManager::OnCharTyped(const Uint32 InCodepoint)
    {
        // Control characters are keys (Enter, Tab, Backspace, Delete); surrogates and values past
        // Unicode are not characters.
        const bool bControl = InCodepoint < 0x20u || (InCodepoint >= 0x7Fu && InCodepoint < 0xA0u);
        const bool bInvalid = (InCodepoint >= 0xD800u && InCodepoint <= 0xDFFFu) || InCodepoint > 0x10FFFFu;
        if (bControl || bInvalid)
        {
            return;
        }
        m_TypedText.push_back(InCodepoint);
    }

    OpaaxString InputManager::GetTypedTextUtf8() const
    {
        OpaaxString lText;
        for (const Uint32 lCodepoint : m_TypedText)
        {
            Utf8::Encode(lCodepoint, lText);
        }
        return lText;
    }

    void InputManager::TapThisFrame(EKeyCode InKey)
    {
        // Never held: the press is seen this frame, and EndFrame clears both edges.
        const Uint16 lIndex = KeyIndex(InKey);
        m_PressedThisFrame[lIndex]  = true;
        m_ReleasedThisFrame[lIndex] = true;
    }

    // =========================================================================
    // Frame + route control
    // =========================================================================
    void InputManager::ResetState()
    {
        m_Current.fill(false);

        // Edge flags are cleared, not set: a reset is not a release.
        m_PressedThisFrame.fill(false);
        m_ReleasedThisFrame.fill(false);
        m_RepeatedThisFrame.fill(false);
        m_TypedText.clear();

        // The gamepads stay connected; a stick still held is given again at the next poll.
        for (GamepadState& lPad : m_Gamepads)
        {
            lPad.Held.fill(false);
            lPad.Axes.fill(0.f);
        }

        m_ScrollDelta       = Vector2F{0.f, 0.f};
        m_MousePrevious     = m_MousePosition;
        m_bHasMousePosition = false;

        m_bMouseMovedThisFrame      = false;
        m_bKeyboardPressedThisFrame = false;
        m_bGamepadPressedThisFrame  = false;
    }

    void InputManager::EndFrame()
    {
        m_PressedThisFrame.fill(false);
        m_ReleasedThisFrame.fill(false);
        m_RepeatedThisFrame.fill(false);
        m_TypedText.clear();

        m_MousePrevious = m_MousePosition;
        m_ScrollDelta   = Vector2F{0.f, 0.f};

        m_bMouseMovedThisFrame      = false;
        m_bKeyboardPressedThisFrame = false;
        m_bGamepadPressedThisFrame  = false;
    }
}
