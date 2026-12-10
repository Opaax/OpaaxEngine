#pragma once

#include "Core/Color/LinearColor.h"
#include "Core/Maths/FloatCurve.h"

namespace Opaax
{
    /** A colour of a ColorGradient. */
    struct ColorGradientKey
    {
        float       Time = 0.f;
        LinearColor Value;

        /** The way to the next key. */
        EEase       Ease = EEase::Linear;

        OPAAX_PROPERTIES(ColorGradientKey,
                         OPAAX_PROP(Time).SetRange(0.f, 1.f).SetDragStep(0.01f),
                         OPAAX_PROP(Value),
                         OPAAX_PROP(Ease).SetTooltip("The way to the next key."))
    };

    // =============================================================================
    // ColorGradient — a colour that changes over a time from 0 to 1. Without keys it is white.
    // =============================================================================
    struct ColorGradient
    {
        using ValueType = Vector4F;

        TDynArray<ColorGradientKey> Keys;

        OPAAX_PROPERTIES(ColorGradient, OPAAX_PROP(Keys))

        Vector4F Evaluate(const float InTime) const { return SampleKeys(Keys, InTime, Vector4F{ 1.f, 1.f, 1.f, 1.f }); }
    };
}
