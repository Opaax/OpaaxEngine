#include "Input/Mapping/KeyCapture.h"

#include "Core/Maths/Maths.h"
#include "Input/Device/InputDevice.h"
#include "Input/InputKeyNames.h"   // IsKeyCodeBindable
#include "Input/InputManager.h"

namespace Opaax
{
    namespace
    {
        /** Pressed, these end the capture without a key. */
        constexpr EKeyCode CANCEL_KEYS[] = { EKeyCode::Escape, EKeyCode::Gamepad_Special_Left };

        /** Whether InKey is down, was tapped this frame, or is away from rest. */
        bool IsInUse(const InputManager& InInput, const EKeyCode InKey)
        {
            return KindOf(InKey) == EKeyKind::Button ? InInput.IsKeyDown(InKey) || InInput.WasPressedThisFrame(InKey)
                                                     : InInput.GetKeyValue(InKey) != 0.f;
        }
    }

    void KeyCapture::Begin(const InputManager& InInput, const TOptional<EKeyCode> InLike)
    {
        // From 1: code 0 is no key's.
        for (Uint16 lIndex = 1; lIndex < INPUT_KEY_COUNT; ++lIndex)
        {
            m_Ignored[lIndex] = IsInUse(InInput, KeyFromIndex(lIndex));
        }
        m_Like     = InLike;
        m_bWaiting = true;
    }

    bool KeyCapture::Takes(const EKeyCode InKey) const noexcept
    {
        if (!IsKeyCodeBindable(InKey))
        {
            return false;
        }
        if (!m_Like.has_value())
        {
            return KindOf(InKey) == EKeyKind::Button;
        }
        return DeviceOf(InKey) == DeviceOf(*m_Like) && KindOf(InKey) == KindOf(*m_Like);
    }

    bool KeyCapture::IsNewPress(const InputManager& InInput, const EKeyCode InKey) const
    {
        const bool bPressed = KindOf(InKey) == EKeyKind::Button ? InInput.WasPressedThisFrame(InKey)
                                                                : Maths::Abs(InInput.GetKeyValue(InKey)) >= TAKEN_AT;
        return bPressed && !m_Ignored[KeyIndex(InKey)];
    }

    TOptional<EKeyCode> KeyCapture::Update(const InputManager& InInput)
    {
        if (m_Held != EKeyCode::None && !IsInUse(InInput, m_Held))
        {
            m_Held = EKeyCode::None;
        }

        if (!m_bWaiting)
        {
            return {};
        }

        for (Uint16 lIndex = 1; lIndex < INPUT_KEY_COUNT; ++lIndex)
        {
            m_Ignored[lIndex] = m_Ignored[lIndex] && IsInUse(InInput, KeyFromIndex(lIndex));
        }

        // The key that cancels is held back as one taken: it does not close the menu too.
        for (const EKeyCode lCancel : CANCEL_KEYS)
        {
            if (IsNewPress(InInput, lCancel))
            {
                m_Held     = lCancel;
                m_bWaiting = false;
                return EKeyCode::None;
            }
        }

        // Several in one frame: the lowest index, so a run gives the same key every time.
        for (Uint16 lIndex = 1; lIndex < INPUT_KEY_COUNT; ++lIndex)
        {
            const EKeyCode lKey = KeyFromIndex(lIndex);
            if (Takes(lKey) && IsNewPress(InInput, lKey))
            {
                m_Held     = lKey;
                m_bWaiting = false;
                return lKey;
            }
        }
        return {};
    }
}
