#pragma once

#include "Core/Maths/Easing.h"
#include "Core/Maths/Maths.h"
#include "Core/OpaaxTypes.h"
#include "Core/Reflection/OpaaxProperty.h"

namespace Opaax
{
    /**
     * The value of InKeys at InTime: between two keys, shaped by the first one's Ease; before the first and
     * after the last, theirs. The keys may be in any order. No key gives InEmpty.
     */
    template<typename TKey, typename TValue>
    TValue SampleKeys(const TDynArray<TKey>& InKeys, const float InTime, const TValue& InEmpty)
    {
        const TKey* lBefore = nullptr;
        const TKey* lAfter  = nullptr;
        for (const TKey& lKey : InKeys)
        {
            if (lKey.Time <= InTime) { if (lBefore == nullptr || lKey.Time >= lBefore->Time) { lBefore = &lKey; } }
            else                     { if (lAfter == nullptr || lKey.Time < lAfter->Time)    { lAfter = &lKey; } }
        }

        if (lBefore == nullptr) { return lAfter != nullptr ? lAfter->Value : InEmpty; }
        if (lAfter == nullptr)  { return lBefore->Value; }

        const float lAlpha = Easing::Evaluate(lBefore->Ease, (InTime - lBefore->Time) / (lAfter->Time - lBefore->Time));
        return lBefore->Value + (lAfter->Value - lBefore->Value) * lAlpha;
    }

    /** A point of a FloatCurve. */
    struct FloatCurveKey
    {
        float Time  = 0.f;
        float Value = 1.f;

        /** The way to the next key. */
        EEase Ease  = EEase::Linear;

        OPAAX_PROPERTIES(FloatCurveKey,
                         OPAAX_PROP(Time).SetRange(0.f, 1.f).SetDragStep(0.01f),
                         OPAAX_PROP(Value).SetDragStep(0.01f),
                         OPAAX_PROP(Ease).SetTooltip("The way to the next key."))
    };

    // =============================================================================
    // FloatCurve — a number that changes over a time from 0 to 1. Without keys it is 1.
    // =============================================================================
    struct FloatCurve
    {
        using ValueType = float;

        TDynArray<FloatCurveKey> Keys;

        OPAAX_PROPERTIES(FloatCurve, OPAAX_PROP(Keys))

        float Evaluate(const float InTime) const { return SampleKeys(Keys, InTime, 1.f); }
    };

    // =============================================================================
    // TCurveTable — a curve (FloatCurve, ColorGradient) read at even times, to look up for many values
    //   without searching its keys each time. Cheap enough to build on the stack for each use.
    // =============================================================================
    template<typename TCurve>
    class TCurveTable
    {
    public:
        using ValueType = typename TCurve::ValueType;

        static constexpr Uint32 SEGMENTS = 64;

        explicit TCurveTable(const TCurve& InCurve)
        {
            for (Uint32 lIndex = 0; lIndex <= SEGMENTS; ++lIndex)
            {
                m_Values[lIndex] = InCurve.Evaluate(static_cast<float>(lIndex) / static_cast<float>(SEGMENTS));
            }
        }

        /** The curve at InTime, from 0 to 1. */
        ValueType At(const float InTime) const noexcept
        {
            const float  lAt    = Maths::Clamp(InTime, 0.f, 1.f) * static_cast<float>(SEGMENTS);
            const Uint32 lIndex = Maths::Min(static_cast<Uint32>(lAt), SEGMENTS - 1u);
            return m_Values[lIndex] + (m_Values[lIndex + 1] - m_Values[lIndex]) * (lAt - static_cast<float>(lIndex));
        }

    private:
        TFixedArray<ValueType, SEGMENTS + 1> m_Values;
    };
}
