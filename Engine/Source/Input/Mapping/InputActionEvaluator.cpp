#include "Input/Mapping/InputActionEvaluator.h"

#include "Core/Algo/Algo.h"

#include "Input/Mapping/InputModifiers.h"
#include "Input/InputManager.h"

namespace Opaax
{
    void ConsumeKey(InputKeyMask& InOutMask, const EKeyCode InKey) noexcept
    {
        const Uint16 lIndex = KeyIndex(InKey);
        if (lIndex >= InputManager::KEY_STATE_COUNT)
        {
            return;
        }
        InOutMask[lIndex] = true;

        const Uint8 lParts = GamepadPartsOf(InKey);
        if (lParts == 0)
        {
            return;
        }
        for (Uint16 lOther = KEYBOARD_MOUSE_KEY_COUNT; lOther < InputManager::KEY_STATE_COUNT; ++lOther)
        {
            if ((GamepadPartsOf(KeyFromIndex(lOther)) & lParts) != 0) { InOutMask[lOther] = true; }
        }
    }

    // =========================================================================
    // Actions
    // =========================================================================
    bool InputActionEvaluator::RegisterAction(const InputAction& InAction)
    {
        if (!InAction.Name.IsValid())
        {
            OPAAX_LOG(LogInputEvaluator, Error, "RegisterAction — refused an action with an empty name.");
            return false;
        }

        if (FindAction(InAction.Name) != nullptr)
        {
            OPAAX_LOG(LogInputEvaluator, Error,
                      "RegisterAction '{}' — that name is already taken. Two actions answering to one name is a binding that drives the wrong thing.",
                      InAction.Name);
            return false;
        }

        m_Actions.emplace_back(ActionEntry{InAction, InputActionState{}});
        return true;
    }

    const InputAction* InputActionEvaluator::FindAction(OpaaxStringID InName) const noexcept
    {
        for (const ActionEntry& lEntry : m_Actions)
        {
            if (lEntry.Action.Name == InName)
            {
                return &lEntry.Action;
            }
        }

        return nullptr;
    }

    InputActionEvaluator::ActionEntry* InputActionEvaluator::FindEntry(OpaaxStringID InName) noexcept
    {
        for (ActionEntry& lEntry : m_Actions)
        {
            if (lEntry.Action.Name == InName)
            {
                return &lEntry;
            }
        }

        return nullptr;
    }

    // =========================================================================
    // Contexts
    // =========================================================================
    bool InputActionEvaluator::AddContext(const InputMappingContext& InContext)
    {
        if (!InContext.Name.IsValid())
        {
            OPAAX_LOG(LogInputEvaluator, Error, "AddContext — refused a context with an empty name.");
            return false;
        }

        for (const InputMappingContext& lExisting : m_Contexts)
        {
            if (lExisting.Name == InContext.Name)
            {
                // Already active: nothing to do (adding it twice would double every binding).
                // Happens every level change (both worlds add the same context), so no log.
                return true;
            }
        }

        InputMappingContext lAccepted;
        lAccepted.Name     = InContext.Name;
        lAccepted.Priority = InContext.Priority;
        lAccepted.Bindings = AcceptBindings(InContext.Name, InContext.Bindings);

        // Count before moving and sorting (sorting changes which context is at back()).
        const Uint64 lAcceptedCount = static_cast<Uint64>(lAccepted.Bindings.size());

        m_Contexts.emplace_back(Move(lAccepted));

        // Highest priority first; stable_sort keeps insertion order for equal priorities.
        Algo::StableSort(m_Contexts,
                         [](const InputMappingContext& InLeft, const InputMappingContext& InRight)
                         {
                             return InLeft.Priority > InRight.Priority;
                         });

        OPAAX_LOG(LogInputEvaluator, Trace, "Context '{}' added at priority {} — {} of {} binding(s) accepted, {} context(s) active",
                  InContext.Name, InContext.Priority,
                  lAcceptedCount, static_cast<Uint64>(InContext.Bindings.size()),
                  static_cast<Uint64>(m_Contexts.size()));

        return true;
    }

    bool InputActionEvaluator::RemoveContext(OpaaxStringID InName)
    {
        for (auto lIt = m_Contexts.begin(); lIt != m_Contexts.end(); ++lIt)
        {
            if (lIt->Name == InName)
            {
                m_Contexts.erase(lIt);
                OPAAX_LOG(LogInputEvaluator, Trace, "Context '{}' removed", InName);
                return true;
            }
        }

        return false;
    }

    bool InputActionEvaluator::SetContextBindings(OpaaxStringID InName, const TDynArray<InputKeyBinding>& InBindings)
    {
        for (InputMappingContext& lContext : m_Contexts)
        {
            if (lContext.Name == InName)
            {
                lContext.Bindings = AcceptBindings(InName, InBindings);
                return true;
            }
        }
        return false;
    }

    TDynArray<InputKeyBinding> InputActionEvaluator::AcceptBindings(OpaaxStringID InContext,
                                                                    const TDynArray<InputKeyBinding>& InBindings) const
    {
        TDynArray<InputKeyBinding> lAccepted;
        lAccepted.reserve(InBindings.size());

        for (const InputKeyBinding& lBinding : InBindings)
        {
            if (KeyIndex(lBinding.Key) >= InputManager::KEY_STATE_COUNT)
            {
                OPAAX_LOG(LogInputEvaluator, Warn,
                          "AddContext '{}' — binding for action '{}' uses key code {}, which is no key's. Skipped.",
                          InContext, lBinding.Action, static_cast<Uint16>(lBinding.Key));
                continue;
            }

            if (FindAction(lBinding.Action) == nullptr)
            {
                OPAAX_LOG(LogInputEvaluator, Warn,
                          "AddContext '{}' — binding names action '{}', which is not registered. Skipped.",
                          InContext, lBinding.Action);
                continue;
            }

            lAccepted.emplace_back(lBinding);
        }
        return lAccepted;
    }

    const InputMappingContext* InputActionEvaluator::GetContextAt(Uint64 InIndex) const noexcept
    {
        return InIndex < m_Contexts.size() ? &m_Contexts[InIndex] : nullptr;
    }

    // =========================================================================
    // Per frame
    // =========================================================================
    void InputActionEvaluator::Evaluate(const InputManager& InInput, double InDeltaTime, const InputKeyMask* InPreConsumed)
    {
        // Captured before clearing: Started/Completed compare with the previous frame.
        TDynArray<bool> lWasActuated;
        TDynArray<bool> lWasMaskSuppressed;
        lWasActuated.reserve(m_Actions.size());
        lWasMaskSuppressed.reserve(m_Actions.size());

        for (ActionEntry& lEntry : m_Actions)
        {
            lWasActuated.emplace_back(lEntry.State.Value.AsBool());
            lWasMaskSuppressed.emplace_back(lEntry.State.bMaskSuppressed);

            lEntry.State.Value.Value      = Vector2F{0.f, 0.f};
            lEntry.State.Value.Type       = lEntry.Action.ValueType;
            lEntry.State.bStarted         = false;
            lEntry.State.bTriggered       = false;
            lEntry.State.bCompleted       = false;
            lEntry.State.bHold            = false;
            lEntry.State.bMaskSuppressed  = false;
            lEntry.State.bWheelThisFrame  = false;
        }

        // Consumed keys (per key, this frame only), starting with the keys the UI used.
        InputKeyMask lConsumed{};
        if (InPreConsumed != nullptr)
        {
            lConsumed = *InPreConsumed;
        }

        for (const InputMappingContext& lContext : m_Contexts)
        {
            for (const InputKeyBinding& lBinding : lContext.Bindings)
            {
                const Uint16 lIndex = KeyIndex(lBinding.Key);
                if (lIndex >= InputManager::KEY_STATE_COUNT)
                {
                    continue;
                }

                // The raw value goes in x; Negate and Swizzle move it (WASD -> Axis2D). A whole stick
                // gives both.
                const Vector2F lRaw      = InInput.GetKeyValue2D(lBinding.Key);
                const bool     bActuated = lRaw.x != 0.f || lRaw.y != 0.f;
                const bool     bWheel    = IsMouseWheel(lBinding.Key);

                ActionEntry* lEntry = FindEntry(lBinding.Action);
                if (lEntry == nullptr)
                {
                    continue;
                }

                // A masked binding gives no value, but remember a held key is down so unmasking does
                // not produce a false press. A notch is over by the next frame.
                if (lConsumed[lIndex])
                {
                    if (bActuated && !bWheel) { lEntry->State.bMaskSuppressed = true; }
                    continue;
                }

                lEntry->State.Value.Value += InputModifiers::ApplyAll(lRaw, lBinding.Modifiers);

                if (bActuated && bWheel)
                {
                    lEntry->State.bWheelThisFrame = true;
                }

                // Consume only pressed keys.
                if (lBinding.bConsume && bActuated)
                {
                    ConsumeKey(lConsumed, lBinding.Key);
                }
            }
        }

        for (Uint64 lIdx = 0; lIdx < m_Actions.size(); ++lIdx)
        {
            ActionEntry&     lEntry = m_Actions[lIdx];
            InputActionState& lState = lEntry.State;

            // Action modifiers apply to the sum (e.g. Normalize clamps the WASD diagonal to 1).
            lState.Value.Value = InputModifiers::ApplyAll(lState.Value.Value, lEntry.Action.Modifiers);

            lState.bTriggered = lState.Value.AsBool();
            // A key held through an unmask is not a new press: no Started. Each notch of the wheel is.
            lState.bStarted   = lState.bTriggered && (!lWasActuated[lIdx] || lState.bWheelThisFrame)
                             && !lWasMaskSuppressed[lIdx];
            lState.bCompleted = !lState.bTriggered && lWasActuated[lIdx];

            // A new press holds from zero.
            if (lState.bStarted)
            {
                lState.HeldSeconds  = 0.f;
                lState.bHoldLatched = false;
            }

            if (lState.bTriggered)
            {
                lState.HeldSeconds += static_cast<float>(InDeltaTime);

                if (!lState.bHoldLatched && lState.HeldSeconds >= lEntry.Action.HoldSeconds)
                {
                    lState.bHold       = true;
                    lState.bHoldLatched = true;
                }
            }
            else
            {
                // Reset rather than kept, so an interruption never leaves a partial hold.
                lState.HeldSeconds  = 0.f;
                lState.bHoldLatched = false;
            }
        }
    }

    // =========================================================================
    // Query
    // =========================================================================
    const InputActionState* InputActionEvaluator::FindState(OpaaxStringID InName) const noexcept
    {
        for (const ActionEntry& lEntry : m_Actions)
        {
            if (lEntry.Action.Name == InName)
            {
                return &lEntry.State;
            }
        }

        return nullptr;
    }

    InputActionValue InputActionEvaluator::GetValue(OpaaxStringID InName) const noexcept
    {
        const InputActionState* lState = FindState(InName);
        return lState != nullptr ? lState->Value : InputActionValue{};
    }
}
