#pragma once

#include "Core/Color/LinearColor.h"
#include "Core/Maths/Bounds2D.h"
#include "Core/OpaaxTypes.h"
#include "Core/Reflection/OpaaxEnum.h"
#include "Core/String/OpaaxString.hpp"
#include "Renderer/Text/Text2D.h"
#include "Renderer/Text/TextDrawParams.h"
#include "UI/UIQuad.h"

namespace Opaax
{
    /** Vertical position of the lines in the rect. */
    enum class EUIVAlign : Uint8
    {
        Top,
        Middle,
        Bottom
    };

    inline const char* ToString(const EUIVAlign InAlign) noexcept
    {
        switch (InAlign)
        {
            case EUIVAlign::Top:    return "Top";
            case EUIVAlign::Middle: return "Middle";
            case EUIVAlign::Bottom: return "Bottom";
        }
        return "Top";
    }

    /** How a widget writes a text in its rect. */
    struct UITextStyle
    {
        LinearColor Color;
        float       Size            = 32.f;
        ETextAlign  HAlign          = ETextAlign::Left;
        EUIVAlign   VAlign          = EUIVAlign::Top;
        bool        bWrap           = true;
        float       LineHeightScale = 1.f;
        bool        bKerning        = true;
    };

    /**
     * Appends InText's quads, laid out in InRect with InFace, whose atlas is ready. A character the face
     * does not have is an outlined box.
     */
    void AppendTextQuads(const OpaaxString& InText, const Bounds2D& InRect, const FontFaceView& InFace,
                         const UITextStyle& InStyle, TDynArray<UIQuad>& OutQuads);
}

OPAAX_ENUM_VALUES(Opaax::EUIVAlign, Top, Middle, Bottom);
