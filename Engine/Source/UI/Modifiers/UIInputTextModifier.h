#pragma once

#include "Core/String/OpaaxString.hpp"
#include "UI/UIModifier.h"

namespace Opaax
{
    // =============================================================================
    // UIInputTextModifier — an action's key in its text widget: each {Action} of the text is how the action
    //   is played on the device in use. "Press {Jump}" shows "Press Space", "Press A" or "Press Cross",
    //   with the key the player gave it. {{ and }} write a brace. It follows the canvas's prompts
    //   (IUIInputPrompts): the text changes when the player takes another device or rebinds the key.
    // =============================================================================
    class UIInputTextModifier final : public UIModifier
    {
        OPAAX_OBJECT(UIInputTextModifier, UIModifier)

    public:
        /** Written for an action that has no key on the device in use. */
        OpaaxString Unbound = "---";

        OPAAX_PROPERTIES(UIInputTextModifier,
                         OPAAX_PROP(Unbound).SetTooltip("Shown for an action with no key on the device in use.\n"
                                                        "The text names actions in braces: \"Press {Jump}\"."))

        //~Begin Object interface
        /** An edit shows at once, a toggled bEnabled too. */
        void PostEditChange() override;
        //~End Object interface

    protected:
        //~Begin UIModifier interface
        void OnAttach() override;
        void OnDetach() override;
        void ModifyText(OpaaxString& InOutText) const override;
        //~End UIModifier interface

    private:
        void WarnUnknownOnce(const OpaaxString& InToken) const;

        mutable OpaaxString m_WarnedToken;   // the last action said to be unknown
    };
}
