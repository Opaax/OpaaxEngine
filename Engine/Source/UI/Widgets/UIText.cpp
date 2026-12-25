#include "UI/Widgets/UIText.h"

#include "Core/Reflection/OpaaxEnumJson.h"
#include "UI/UIBinding.h"

namespace Opaax
{
    // =============================================================================
    // Authored state
    // =============================================================================

    void UIText::SetText(const OpaaxString& InText)
    {
        Text = InText;
        InvalidateContent();
    }

    void UIText::SetFont(const OpaaxString& InFacePath)
    {
        Font.Path = InFacePath;
        InvalidateContent();
    }

    void UIText::SetSize(const float InSize)
    {
        Size = InSize;
        InvalidateContent();
    }

    void UIText::SetColor(const LinearColor& InColor)
    {
        Color = InColor;
        InvalidateContent();
    }

    void UIText::SetAlign(const ETextAlign InHAlign, const EUIVAlign InVAlign)
    {
        HAlign = InHAlign;
        VAlign = InVAlign;
        InvalidateContent();
    }

    // =============================================================================
    // UIWidget
    // =============================================================================

    void UIText::OnPullBindings(UIBindingTable& InBindings)
    {
        if (Binding.IsEmpty())
        {
            return;
        }

        UIBoundValue lValue;
        if (!InBindings.Read(Binding, lValue))
        {
            return;   // warned once; show the authored text
        }

        OpaaxString lText = FormatBoundText(Text, lValue.ToText());
        if (m_bBound && lText == m_BoundText)
        {
            return;   // unchanged: nothing to rebuild
        }

        if (!m_bBound)
        {
            OPAAX_LOG(LogUIBinding, Trace, "'{}' bound '{}' — shows \"{}\"", Name.CStr(), Binding.CStr(), lText.CStr());
        }

        m_BoundText = Move(lText);
        m_bBound    = true;
        InvalidateContent();
    }

    void UIText::Rebuild(const UIBuildContext& InContext, TDynArray<UIQuad>& OutQuads)
    {
        // The text first, whether or not it can be laid out yet: a script reads it before the font loads.
        m_DisplayText = m_bBound ? m_BoundText : Text;
        ApplyTextModifiers(m_DisplayText);
        m_bDisplayBuilt = true;

        const OpaaxString& lText = m_DisplayText;

        if (lText.IsEmpty() || Font.IsEmpty() || InContext.Assets == nullptr)
        {
            return;
        }

        const FontFaceView lFace = InContext.Assets->ResolveFace(Font.Path.CStr());
        if (!lFace.IsValid())
        {
            return;
        }

        // Atlas still uploading: retry next frame.
        if (lFace.Atlas == nullptr)
        {
            InvalidateContent();
            return;
        }

        UITextStyle lStyle;
        lStyle.Color           = Color;
        lStyle.Size            = Size;
        lStyle.HAlign          = HAlign;
        lStyle.VAlign          = VAlign;
        lStyle.bWrap           = bWrap;
        lStyle.LineHeightScale = LineHeightScale;
        lStyle.bKerning        = bKerning;
        AppendTextQuads(lText, GetBounds(), lFace, lStyle, OutQuads);
    }
}
