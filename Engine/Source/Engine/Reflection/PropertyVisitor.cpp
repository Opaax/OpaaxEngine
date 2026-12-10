#include "Engine/Reflection/PropertyVisitor.h"

#include "Core/Color/ColorGradient.h"
#include "Core/Maths/FloatCurve.h"

namespace Opaax
{
    namespace
    {
        template<typename TCurve>
        void VisitAsGroup(IPropertyVisitor& InVisitor, const char* InName, TCurve& InOutCurve, const PropertyMeta& InMeta)
        {
            if (InVisitor.BeginGroup(InName, InMeta))
            {
                VisitProperties(InOutCurve, InVisitor, InMeta);
                InVisitor.EndGroup();
            }
        }
    }

    void IPropertyVisitor::VisitCurve(const char* InName, FloatCurve& InOutCurve, const PropertyMeta& InMeta)
    {
        VisitAsGroup(*this, InName, InOutCurve, InMeta);
    }

    void IPropertyVisitor::VisitGradient(const char* InName, ColorGradient& InOutGradient, const PropertyMeta& InMeta)
    {
        VisitAsGroup(*this, InName, InOutGradient, InMeta);
    }
}
