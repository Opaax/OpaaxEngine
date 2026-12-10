#pragma once

#include "Core/Maths/FloatCurve.h"
#include "Core/Maths/Maths.h"
#include "Core/OpaaxTypes.h"

namespace Opaax::Editor
{
    // =============================================================================
    // CurveEditing — what the curve and gradient widgets do to the keys of a FloatCurve or a ColorGradient,
    //   without a window. Keys stay in time order: a key never passes its neighbours.
    // =============================================================================
    namespace CurveEditing
    {
        /** Adds a key at InTime with the curve's value there, so its shape holds. @return Its index */
        template<typename TCurve>
        Int32 AddKey(TCurve& InOutCurve, const float InTime)
        {
            const float lTime = Maths::Clamp(InTime, 0.f, 1.f);

            auto lKey  = InOutCurve.Keys.empty() ? typename decltype(InOutCurve.Keys)::value_type{} : InOutCurve.Keys.front();
            lKey.Value = InOutCurve.Evaluate(lTime);
            lKey.Time  = lTime;
            lKey.Ease  = EEase::Linear;

            Uint64 lAt = 0;
            while (lAt < InOutCurve.Keys.size() && InOutCurve.Keys[lAt].Time <= lTime) { ++lAt; }
            InOutCurve.Keys.insert(InOutCurve.Keys.begin() + static_cast<Int64>(lAt), lKey);
            return static_cast<Int32>(lAt);
        }

        /** Moves a key in time, kept between its neighbours. */
        template<typename TCurve>
        void MoveKey(TCurve& InOutCurve, const Int32 InIndex, const float InTime)
        {
            const Int32 lCount = static_cast<Int32>(InOutCurve.Keys.size());
            if (InIndex < 0 || InIndex >= lCount) { return; }

            float lMin = InIndex > 0 ? InOutCurve.Keys[InIndex - 1].Time : 0.f;
            float lMax = InIndex + 1 < lCount ? InOutCurve.Keys[InIndex + 1].Time : 1.f;
            if (lMin > lMax)
            {
                // Written by hand in another order.
                lMin = 0.f;
                lMax = 1.f;
            }
            InOutCurve.Keys[InIndex].Time = Maths::Clamp(InTime, lMin, lMax);
        }

        /** Removes a key; the last one stays (no key at all would mean something else: 1, or white). */
        template<typename TCurve>
        bool RemoveKey(TCurve& InOutCurve, const Int32 InIndex)
        {
            if (InIndex < 0 || InIndex >= static_cast<Int32>(InOutCurve.Keys.size()) || InOutCurve.Keys.size() < 2)
            {
                return false;
            }
            InOutCurve.Keys.erase(InOutCurve.Keys.begin() + InIndex);
            return true;
        }

        /** The values a curve's picture spans: 0, 1 and all of the curve, with some room. */
        struct ValueRange
        {
            float Min = 0.f;
            float Max = 1.f;
        };

        inline ValueRange MeasureRange(const FloatCurve& InCurve)
        {
            ValueRange lRange;
            for (Uint32 i = 0; i <= 64; ++i)
            {
                const float lValue = InCurve.Evaluate(static_cast<float>(i) / 64.f);
                lRange.Min = Maths::Min(lRange.Min, lValue);
                lRange.Max = Maths::Max(lRange.Max, lValue);
            }

            const float lRoom = (lRange.Max - lRange.Min) * 0.1f;
            return { lRange.Min - lRoom, lRange.Max + lRoom };
        }
    }
}
