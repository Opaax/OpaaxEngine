#include "UI/Navigation/UINavigator.h"

#include "Core/Maths/Maths.h"
#include "Input/InputCodes.h"
#include "Input/InputManager.h"
#include "Input/Mapping/InputContextContent.h"
#include "UI/UICanvas.h"

namespace Opaax
{
    namespace
    {
        constexpr EUINavAction DIRECTIONS[] = { EUINavAction::Up, EUINavAction::Down, EUINavAction::Left, EUINavAction::Right };
        constexpr EUINavAction PRESSES[]    = { EUINavAction::Accept, EUINavAction::Back };

        constexpr EKeyCode SwapFaceButton(const EKeyCode InKey) noexcept
        {
            switch (InKey)
            {
                case EKeyCode::Gamepad_FaceButton_Bottom: return EKeyCode::Gamepad_FaceButton_Right;
                case EKeyCode::Gamepad_FaceButton_Right:  return EKeyCode::Gamepad_FaceButton_Bottom;
                default:                                  return InKey;
            }
        }

        bool IsHeld(const InputManager& InInput, const EKeyCode InKey)
        {
            return InInput.GetKeyValue(InKey) != 0.f;
        }

        void AddMask(InputKeyMask& InOutMask, const InputKeyMask& InAdded) noexcept
        {
            for (Uint64 lIndex = 0; lIndex < InOutMask.size(); ++lIndex)
            {
                InOutMask[lIndex] = InOutMask[lIndex] || InAdded[lIndex];
            }
        }
    }

    OpaaxStringID UINavigator::ActionName(const EUINavAction InAction)
    {
        static const TFixedArray<OpaaxStringID, UI_NAV_ACTION_COUNT> s_Names = {
            OPAAX_ID("UI.Up"), OPAAX_ID("UI.Down"), OPAAX_ID("UI.Left"),
            OPAAX_ID("UI.Right"), OPAAX_ID("UI.Accept"), OPAAX_ID("UI.Back") };
        return s_Names[static_cast<Uint8>(InAction)];
    }

    // =============================================================================
    // Settings
    // =============================================================================

    void UINavigator::SetContext(const InputContextContent& InContext)
    {
        m_Evaluator = InputActionEvaluator{};
        for (const InputAction& lAction : InContext.Actions)
        {
            m_Evaluator.RegisterAction(lAction);
        }

        m_Bindings = InContext.Bindings;

        InputMappingContext lContext;
        lContext.Name     = OPAAX_ID("UINavigation");
        lContext.Bindings = GetBindings();
        m_Evaluator.AddContext(lContext);
        m_Held.reset();
        ++m_Revision;
    }

    void UINavigator::SetFaceButtonsSwapped(const bool bInSwapped)
    {
        if (m_bSwapped != bInSwapped)
        {
            m_bSwapped = bInSwapped;
            m_Evaluator.SetContextBindings(OPAAX_ID("UINavigation"), GetBindings());
            ++m_Revision;
        }
    }

    void UINavigator::SetRepeat(const float InDelay, const float InInterval) noexcept
    {
        m_Delay    = Maths::Max(InDelay, 0.f);
        m_Interval = Maths::Max(InInterval, 0.f);
    }

    EKeyCode UINavigator::KeyOf(const InputKeyBinding& InBinding) const noexcept
    {
        return m_bSwapped ? SwapFaceButton(InBinding.Key) : InBinding.Key;
    }

    TDynArray<InputKeyBinding> UINavigator::GetBindings() const
    {
        TDynArray<InputKeyBinding> lBindings = m_Bindings;
        for (InputKeyBinding& lBinding : lBindings)
        {
            // Consuming would let one direction of a stick hide the next one as it turns.
            lBinding.bConsume = false;
            lBinding.Key      = KeyOf(lBinding);
        }
        return lBindings;
    }

    // =============================================================================
    // Per frame
    // =============================================================================

    void UINavigator::Route(const InputManager& InInput, UICanvas& InCanvas, const bool bInActive, const double InDeltaTime,
                            InputKeyMask& InOutConsumed)
    {
        InCanvas.UpdateScreens();

        UIWidget* const lScreen = bInActive ? InCanvas.GetActiveScreen() : nullptr;
        if (lScreen == nullptr || lScreen != m_Screen.Get())
        {
            BlockKeysDown(InInput);
            m_Held.reset();
        }
        m_Screen = lScreen;
        ForgetReleased(InInput);

        InputKeyMask lMasked = InOutConsumed;
        AddMask(lMasked, m_Blocked);
        m_Evaluator.Evaluate(InInput, InDeltaTime, &lMasked);

        if (lScreen == nullptr)
        {
            InCanvas.CancelNavPress();
        }
        else
        {
            KeepKeysUsed(InInput, lMasked);
            SendDirections(InCanvas, InDeltaTime);
            SendPresses(InCanvas);
        }
        AddMask(InOutConsumed, m_Used);
    }

    void UINavigator::BlockKeysDown(const InputManager& InInput)
    {
        for (Uint16 lIndex = 1; lIndex < InputManager::KEY_STATE_COUNT; ++lIndex)
        {
            m_Blocked[lIndex] = IsHeld(InInput, KeyFromIndex(lIndex));
        }
    }

    void UINavigator::ForgetReleased(const InputManager& InInput)
    {
        for (Uint16 lIndex = 1; lIndex < InputManager::KEY_STATE_COUNT; ++lIndex)
        {
            if ((m_Blocked[lIndex] || m_Used[lIndex]) && !IsHeld(InInput, KeyFromIndex(lIndex)))
            {
                m_Blocked[lIndex] = false;
                m_Used[lIndex]    = false;
            }
        }
    }

    void UINavigator::KeepKeysUsed(const InputManager& InInput, const InputKeyMask& InMasked)
    {
        for (const InputKeyBinding& lBinding : m_Bindings)
        {
            const EKeyCode lKey = KeyOf(lBinding);
            if (IsHeld(InInput, lKey) && !InMasked[KeyIndex(lKey)])
            {
                ConsumeKey(m_Used, lKey);
            }
        }
    }

    const InputActionState& UINavigator::StateOf(const EUINavAction InAction) const
    {
        static const InputActionState s_None;
        const InputActionState* const lState = m_Evaluator.FindState(ActionName(InAction));
        return lState != nullptr ? *lState : s_None;
    }

    void UINavigator::SendDirections(UICanvas& InCanvas, const double InDeltaTime)
    {
        // The last one pressed is the one that repeats: a stick turned from Down to Right goes right.
        bool bStarted = false;
        for (const EUINavAction lDirection : DIRECTIONS)
        {
            if (StateOf(lDirection).bStarted)
            {
                m_Held        = lDirection;
                m_HeldSeconds = 0.0;
                m_NextRepeat  = m_Delay;
                bStarted      = true;
                InCanvas.RouteNav({ lDirection, EUINavPhase::Pressed });
            }
        }

        if (!bStarted && UpdateRepeat(InDeltaTime))
        {
            InCanvas.RouteNav({ *m_Held, EUINavPhase::Repeated });
        }
    }

    bool UINavigator::UpdateRepeat(const double InDeltaTime) noexcept
    {
        if (!m_Held.has_value())
        {
            return false;
        }
        if (!StateOf(*m_Held).bTriggered)
        {
            m_Held.reset();
            return false;
        }

        m_HeldSeconds += InDeltaTime;
        if (m_Interval <= 0.0 || m_HeldSeconds < m_NextRepeat)
        {
            return false;
        }

        // From when it was due, so the pace is the same at any frame rate; a long frame repeats once.
        m_NextRepeat += m_Interval;
        if (m_NextRepeat <= m_HeldSeconds)
        {
            m_NextRepeat = m_HeldSeconds + m_Interval;
        }
        return true;
    }

    void UINavigator::SendPresses(UICanvas& InCanvas)
    {
        for (const EUINavAction lPress : PRESSES)
        {
            // Copied: a click may change the context.
            const InputActionState lState = StateOf(lPress);
            if (lState.bStarted)
            {
                InCanvas.RouteNav({ lPress, EUINavPhase::Pressed });
            }
            if (lState.bCompleted)
            {
                InCanvas.RouteNav({ lPress, EUINavPhase::Released });
            }
        }
    }
}
