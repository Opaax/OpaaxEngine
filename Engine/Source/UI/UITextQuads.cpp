#include "UI/UITextQuads.h"

namespace Opaax
{
    void AppendTextQuads(const OpaaxString& InText, const Bounds2D& InRect, const FontFaceView& InFace,
                         const UITextStyle& InStyle, TDynArray<UIQuad>& OutQuads)
    {
        TextDrawParams lParams;
        lParams.Color           = InStyle.Color;
        lParams.Size            = InStyle.Size;
        lParams.LineHeightScale = InStyle.LineHeightScale;
        lParams.bKerning        = InStyle.bKerning;
        lParams.BoxWidth        = InRect.Size().x;
        lParams.HAlign          = InStyle.HAlign;
        lParams.bWrap           = InStyle.bWrap;

        const Uint64 lFirst = OutQuads.size();

        // Text2D starts at the top-left and goes down.
        const Vector2F lExtent = Text2D::Layout(InText.CStr(), { InRect.Min().x, InRect.Max().y }, InFace, lParams,
            [&InStyle, &OutQuads, &InFace](const TextQuad& InQuad)
            {
                UIQuad& lQuad = OutQuads.emplace_back();
                lQuad.Bounds  = Bounds2D::FromCenterSize(InQuad.Centre, InQuad.Size);
                lQuad.Color   = InStyle.Color;

                if (InQuad.bTofu)
                {
                    lQuad.Outline = InStyle.Size * Text2D::TOFU_THICKNESS_RATIO;
                }
                else
                {
                    lQuad.Texture = InFace.Atlas;
                    lQuad.UVMin   = InQuad.UVMin;
                    lQuad.UVMax   = InQuad.UVMax;
                }
            });

        const float lFree  = InRect.Size().y - lExtent.y;
        const float lShift = InStyle.VAlign == EUIVAlign::Middle ? lFree * 0.5f
                           : InStyle.VAlign == EUIVAlign::Bottom ? lFree : 0.f;

        if (lShift != 0.f)
        {
            for (Uint64 lIndex = lFirst; lIndex < OutQuads.size(); ++lIndex)
            {
                OutQuads[lIndex].Bounds.Center.y -= lShift;
            }
        }
    }
}
