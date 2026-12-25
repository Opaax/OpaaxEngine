#pragma once

#include "Core/Color/LinearColor.h"
#include "Core/Color/LinearColorJson.h"
#include "Core/OpaaxTypes.h"
#include "Core/Reflection/OpaaxEnum.h"
#include "Core/String/OpaaxString.hpp"
#include "Core/String/OpaaxStringID.hpp"
#include "Core/String/OpaaxStringIDJson.h"
#include "Renderer/Text/FontFace.h"   // complete: a widget class visits its face reference
#include "Resources/Asset/AssetRef.h"
#include "UI/UIBrush.h"
#include "UI/UITextQuads.h"
#include "UI/UIWidget.h"

namespace Opaax
{
    struct InputPrompt;

    // =============================================================================
    // UIActionIcon — the picture of the key that plays an action, on the device in use: a sprite of the
    //   device's icon set (Input.config, Icons), several in a row for an axis (W, A, S and D). When a key
    //   has no picture, or the device no set, the keys are written with Font instead. It follows the
    //   canvas's prompts: another device or another key shows at once. The pointer goes through it.
    // =============================================================================
    class UIActionIcon final : public UIWidget
    {
        OPAAX_OBJECT(UIActionIcon, UIWidget)

        // =============================================================================
        // Authored state
        // =============================================================================
    public:
        UIActionIcon() { bHitTestable = false; }

        /** The input action's name ("Jump", "UI.Accept"). */
        OpaaxStringID Action;

        /** Multiplies the pictures. */
        LinearColor Tint;

        /** Canvas units between two pictures. */
        float Spacing = 4.f;

        ETextAlign HAlign = ETextAlign::Center;

        // What writes a key without a picture.
        TAssetRef<FontFace> Font;
        float               Size = 32.f;
        LinearColor         Color;

        OPAAX_PROPERTIES(UIActionIcon,
                         OPAAX_PROP(Action).SetTooltip("The input action's name, as its asset has it: Jump, UI.Accept."),
                         OPAAX_PROP(Tint).SetTooltip("Multiplies the pictures."),
                         OPAAX_PROP(Spacing).SetRange(0.f, 256.f).SetDragStep(1.f)
                             .SetTooltip("Between two pictures, for an action with a key each way."),
                         OPAAX_PROP(HAlign).SetTooltip("Where the pictures, or the text, are in a wider rect."),
                         OPAAX_PROP(Font).SetTooltip("Writes a key that has no picture."),
                         OPAAX_PROP(Size).SetRange(1.f, 512.f).SetTooltip("The size of that text."),
                         OPAAX_PROP(Color).SetTooltip("The colour of that text."))

        void SetAction(OpaaxStringID InAction);

        // =============================================================================
        // UIWidget
        // =============================================================================
    public:
        /** The frames shown ("Sheet#4 Sheet#5"), empty when the keys are written. */
        OpaaxString DescribeBrush() const override;

        /** The keys when they are written; none while pictures show. */
        TOptional<OpaaxString> DescribeText() const override;

    protected:
        void Rebuild(const UIBuildContext& InContext, TDynArray<UIQuad>& OutQuads) override;

        // =============================================================================
        // Internal
        // =============================================================================
    private:
        /** The picture of each of InPrompt's keys, all or none. */
        TDynArray<UIBrush> FindPictures(const UIBuildContext& InContext, const InputPrompt& InPrompt) const;

        void DrawPictures(const UIBuildContext& InContext, TDynArray<UIQuad>& OutQuads);
        void DrawWritten(const UIBuildContext& InContext, TDynArray<UIQuad>& OutQuads);

        // What the last build showed: pictures, or a text.
        TDynArray<UIBrush> m_Pictures;
        OpaaxString        m_Written;
    };

    /**
     * Where pictures of InSizes go in InRect, in a row: as tall as the rect, each at its own proportions, InGap
     * apart; all smaller when the row would be wider than the rect. Pure.
     */
    TDynArray<Bounds2D> LayoutPictureRow(const Bounds2D& InRect, const TDynArray<Vector2F>& InSizes, float InGap,
                                         ETextAlign InHAlign);
}
