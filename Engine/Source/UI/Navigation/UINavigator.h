#pragma once

#include "Core/OpaaxTypes.h"
#include "Core/String/OpaaxStringID.hpp"
#include "Input/Mapping/InputActionEvaluator.h"
#include "Object/ObjectPtr.h"
#include "UI/Navigation/UINavigation.h"
#include "UI/UIWidget.h"

namespace Opaax
{
    class  InputManager;
    class  UICanvas;
    struct InputContextContent;

    // =============================================================================
    // UINavigator — turns keys and gamepad buttons into a menu's directions, Accept and Back
    //   (UICanvas::RouteNav), through a mapping context of its own: the UI.Up... actions. Repeats a held
    //   direction. A key held when a screen takes the focus counts once released and pressed again; one
    //   used in a screen stays the UI's until released, so closing a menu with Accept does not jump.
    // =============================================================================
    class UINavigator
    {
    public:
        /** The keys of InContext's UI.Up, UI.Down, UI.Left, UI.Right, UI.Accept and UI.Back actions. */
        void SetContext(const InputContextContent& InContext);

        /** Exchanges what the gamepad's bottom and right buttons do. */
        void SetFaceButtonsSwapped(bool bInSwapped);

        /** Seconds before a held direction repeats, then between repeats (0: it does not). */
        void SetRepeat(float InDelay, float InInterval) noexcept;

        /**
         * One frame: tells InCanvas what was asked, and marks in InOutConsumed the keys used. Those marked
         * already (a widget took them) ask nothing.
         * @param bInActive The UI hears the keys this frame. Without it, or an active screen, nothing is asked.
         */
        void Route(const InputManager& InInput, UICanvas& InCanvas, bool bInActive, double InDeltaTime,
                   InputKeyMask& InOutConsumed);

        /** An action of the context, or null. */
        const InputAction* FindAction(OpaaxStringID InAction) const noexcept { return m_Evaluator.FindAction(InAction); }

        /** The context's keys as they work: exchanged when the buttons are swapped. */
        TDynArray<InputKeyBinding> GetBindings() const;

        /** Changes with the context and the swap: a prompt is written again. */
        Uint64 GetRevision() const noexcept { return m_Revision; }

        /** The action's name in a mapping context: "UI.Up"... */
        static OpaaxStringID ActionName(EUINavAction InAction);

    private:
        /** InBinding's key as it works: exchanged when the buttons are swapped. */
        EKeyCode KeyOf(const InputKeyBinding& InBinding) const noexcept;

        /** Every key down now asks nothing until released. */
        void BlockKeysDown(const InputManager& InInput);

        /** Lets go of the blocked and used keys that are up. */
        void ForgetReleased(const InputManager& InInput);

        /** The context's keys that are down and not in InMasked are the UI's until released. */
        void KeepKeysUsed(const InputManager& InInput, const InputKeyMask& InMasked);

        void SendDirections(UICanvas& InCanvas, double InDeltaTime);
        void SendPresses(UICanvas& InCanvas);

        /** Whether the held direction repeats this frame. */
        bool UpdateRepeat(double InDeltaTime) noexcept;

        const InputActionState& StateOf(EUINavAction InAction) const;

        InputActionEvaluator       m_Evaluator;
        TDynArray<InputKeyBinding> m_Bindings;   // as the asset has them
        bool                       m_bSwapped = false;
        Uint64                     m_Revision = 0;

        /** The screen of the last frame: another one starts with the keys down blocked. */
        TWeakObjectPtr<UIWidget> m_Screen;
        InputKeyMask             m_Blocked{};
        InputKeyMask             m_Used{};

        // The direction pressed last, while held.
        TOptional<EUINavAction> m_Held;
        double                  m_HeldSeconds = 0.0;
        double                  m_NextRepeat  = 0.0;
        double                  m_Delay       = 0.4;
        double                  m_Interval    = 0.1;
    };
}
