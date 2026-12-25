#include "UI/Modifiers/UIInputTextModifier.h"

#include "Core/Log/Logger.h"
#include "Core/String/OpaaxTokenText.h"
#include "UI/Prompts/UIInputPrompts.h"
#include "UI/UICanvas.h"
#include "UI/UIWidget.h"

namespace Opaax
{
    OPAAX_LOG_CATEGORY(UIInputText);

    void UIInputTextModifier::PostEditChange()
    {
        InvalidateOwnerContent();
    }

    void UIInputTextModifier::OnAttach()
    {
        InvalidateOwnerContent();
    }

    void UIInputTextModifier::OnDetach()
    {
        InvalidateOwnerContent();
    }

    void UIInputTextModifier::ModifyText(OpaaxString& InOutText) const
    {
        const UIWidget* const        lOwner   = GetOwner();
        const UICanvas* const        lCanvas  = lOwner != nullptr ? lOwner->GetCanvas() : nullptr;
        const IUIInputPrompts* const lPrompts = lCanvas != nullptr ? lCanvas->GetInputPrompts() : nullptr;
        if (lPrompts == nullptr)
        {
            return;
        }

        const auto lWrite = [this, lPrompts](const OpaaxStringView InName, OpaaxString& InOutWritten)
        {
            const TOptional<InputPrompt> lPrompt = lPrompts->FindPrompt(OpaaxStringID(OpaaxString(InName)));
            if (!lPrompt.has_value())
            {
                return false;
            }
            InOutWritten += lPrompt->Keys.empty() ? Unbound : lPrompt->Text;
            return true;
        };

        OpaaxString lUnknown;
        InOutText = ExpandTokens(InOutText, lWrite, &lUnknown);
        WarnUnknownOnce(lUnknown);
    }

    void UIInputTextModifier::WarnUnknownOnce(const OpaaxString& InToken) const
    {
        if (InToken.IsEmpty() || InToken == m_WarnedToken)
        {
            return;
        }
        m_WarnedToken = InToken;
        OPAAX_LOG(LogUIInputText, Warn, "'{}' shows {} as written: no input context read so far has that action",
                  GetOwner()->Name.CStr(), InToken.CStr());
    }
}
