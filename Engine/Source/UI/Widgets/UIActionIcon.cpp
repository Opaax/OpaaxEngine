#include "UI/Widgets/UIActionIcon.h"

#include "Core/Algo/Algo.h"
#include "Core/Maths/Maths.h"
#include "Core/Reflection/OpaaxEnumJson.h"
#include "Input/Prompts/InputIconSet.h"
#include "Object/Object.h"
#include "UI/Prompts/UIInputPrompts.h"
#include "UI/UICanvas.h"

namespace Opaax
{
    namespace
    {
        /** The asset at InPath when it is a T, else null. */
        template<typename T>
        const T* ResolveAs(IUIAssetProvider& InAssets, const OpaaxString& InPath)
        {
            return InPath.IsEmpty() ? nullptr : Cast<T>(InAssets.ResolveAsset(InPath.CStr()));
        }

        /** How far a row of InWidth starts from the rect's left edge. */
        constexpr float RowOffset(const ETextAlign InAlign, const float InFree) noexcept
        {
            switch (InAlign)
            {
                case ETextAlign::Left:   return 0.f;
                case ETextAlign::Center: return InFree * 0.5f;
                case ETextAlign::Right:  return InFree;
            }
            return 0.f;
        }
    }

    TDynArray<Bounds2D> LayoutPictureRow(const Bounds2D& InRect, const TDynArray<Vector2F>& InSizes, const float InGap,
                                         const ETextAlign InHAlign)
    {
        // Widths for a picture one unit tall: what the row takes grows with its height.
        float lWidthPerHeight = 0.f;
        for (const Vector2F& lSize : InSizes)
        {
            lWidthPerHeight += lSize.y > 0.f ? lSize.x / lSize.y : 0.f;
        }

        const Vector2F lRoom = InRect.Size();
        const float    lGaps = InSizes.empty() ? 0.f : InGap * static_cast<float>(InSizes.size() - 1);
        if (lWidthPerHeight <= 0.f || lRoom.y <= 0.f || lRoom.x <= lGaps)
        {
            return {};
        }

        const float lHeight = Maths::Min(lRoom.y, (lRoom.x - lGaps) / lWidthPerHeight);
        float       lLeft   = InRect.Min().x + RowOffset(InHAlign, lRoom.x - lHeight * lWidthPerHeight - lGaps);

        TDynArray<Bounds2D> lRow;
        lRow.reserve(InSizes.size());
        for (const Vector2F& lSize : InSizes)
        {
            const float lWidth = lSize.y > 0.f ? lHeight * lSize.x / lSize.y : 0.f;
            lRow.push_back(Bounds2D::FromCenterSize({ lLeft + lWidth * 0.5f, InRect.Center.y }, { lWidth, lHeight }));
            lLeft += lWidth + InGap;
        }
        return lRow;
    }

    void UIActionIcon::SetAction(const OpaaxStringID InAction)
    {
        Action = InAction;
        InvalidateContent();
    }

    OpaaxString UIActionIcon::DescribeBrush() const
    {
        OpaaxString lText;
        for (const UIBrush& lPicture : m_Pictures)
        {
            if (!lText.IsEmpty()) { lText += ' '; }
            lText += Opaax::DescribeBrush(lPicture, false, UIBrushClip{});
        }
        return lText;
    }

    TOptional<OpaaxString> UIActionIcon::DescribeText() const
    {
        return m_Pictures.empty() ? TOptional<OpaaxString>(m_Written) : NullOpt;
    }

    void UIActionIcon::Rebuild(const UIBuildContext& InContext, TDynArray<UIQuad>& OutQuads)
    {
        const UICanvas* const        lCanvas  = GetCanvas();
        const IUIInputPrompts* const lPrompts = lCanvas != nullptr ? lCanvas->GetInputPrompts() : nullptr;
        const TOptional<InputPrompt> lPrompt  = lPrompts != nullptr ? lPrompts->FindPrompt(Action) : NullOpt;

        // Nobody to ask, or an unknown action: its name, so the hole is seen.
        m_Written = lPrompt.has_value() ? lPrompt->Text : Action.ToString();
        m_Pictures.clear();
        if (InContext.Assets == nullptr)
        {
            return;
        }
        if (lPrompt.has_value())
        {
            m_Pictures = FindPictures(InContext, *lPrompt);
        }

        if (!m_Pictures.empty())
        {
            DrawPictures(InContext, OutQuads);
        }
        else
        {
            DrawWritten(InContext, OutQuads);
        }
    }

    TDynArray<UIBrush> UIActionIcon::FindPictures(const UIBuildContext& InContext, const InputPrompt& InPrompt) const
    {
        const auto* const lSet   = ResolveAs<InputIconSet>(*InContext.Assets, GetCanvas()->GetInputPrompts()->GetIconSetPath());
        const auto* const lSheet = lSet != nullptr ? ResolveAs<SpriteSheet>(*InContext.Assets, lSet->Sheet.Path) : nullptr;
        if (lSheet == nullptr)
        {
            return {};
        }

        TDynArray<UIBrush> lPictures;
        lPictures.reserve(InPrompt.Keys.size());
        for (const InputKeyLabel& lKey : InPrompt.Keys)
        {
            const OpaaxStringID lName  = lSet->FindFrame(lKey.Picture);
            const Int32         lFrame = lName.IsValid() ? lSheet->FindFrameIndex(lName) : -1;
            if (lFrame < 0)
            {
                return {};   // a row half drawn and half written reads badly: all of it is written
            }

            UIBrush lPicture = UIBrush::FromTint(Tint);
            lPicture.Sheet   = lSet->Sheet;
            lPicture.Frame   = lFrame;
            lPictures.push_back(Move(lPicture));
        }
        return lPictures;
    }

    void UIActionIcon::DrawPictures(const UIBuildContext& InContext, TDynArray<UIQuad>& OutQuads)
    {
        TDynArray<Vector2F> lSizes;
        lSizes.reserve(m_Pictures.size());
        for (const UIBrush& lPicture : m_Pictures)
        {
            lSizes.push_back(InContext.Assets->ResolveSheetFrame(lPicture.Sheet.Path.CStr(), lPicture.Frame).SizePx);
        }

        const TDynArray<Bounds2D> lRow = LayoutPictureRow(GetBounds(), lSizes, Spacing, HAlign);
        for (Uint64 lIndex = 0; lIndex < lRow.size(); ++lIndex)
        {
            if (DrawBrush(InContext, lRow[lIndex], m_Pictures[lIndex], nullptr, 0.f, OutQuads) == EUIBrushDraw::NotReady)
            {
                InvalidateContent();   // still uploading: again next frame
            }
        }
        if (Algo::AnyOf(lSizes, [](const Vector2F& InSize) { return InSize.y <= 0.f; }))
        {
            InvalidateContent();   // no size before the texture is there
        }
    }

    void UIActionIcon::DrawWritten(const UIBuildContext& InContext, TDynArray<UIQuad>& OutQuads)
    {
        if (m_Written.IsEmpty() || Font.IsEmpty())
        {
            return;
        }

        const FontFaceView lFace = InContext.Assets->ResolveFace(Font.Path.CStr());
        if (!lFace.IsValid())
        {
            return;
        }
        if (lFace.Atlas == nullptr)
        {
            InvalidateContent();   // still uploading: again next frame
            return;
        }

        UITextStyle lStyle;
        lStyle.Color  = Color;
        lStyle.Size   = Size;
        lStyle.HAlign = HAlign;
        lStyle.VAlign = EUIVAlign::Middle;
        lStyle.bWrap  = false;
        AppendTextQuads(m_Written, GetBounds(), lFace, lStyle, OutQuads);
    }
}
