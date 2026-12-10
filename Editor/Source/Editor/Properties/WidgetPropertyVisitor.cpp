#include "Editor/Properties/WidgetPropertyVisitor.h"

#include "Editor/Properties/PropertyDrawers.h"
#include "Object/Object.h"
#include "Object/ObjectTable.h"

namespace Opaax::Editor
{
    namespace
    {
        template<typename T>
        void DrawWithNote(IEditorWidgets& InWidgets, const char* InName, T& InValue, const PropertyMeta& InMeta)
        {
            TPropertyDrawer<T>::Draw(InWidgets, InName, InValue, InMeta);
            DrawPropertyNote(InWidgets, InMeta);
        }
    }

    void WidgetPropertyVisitor::Visit(const char* InName, bool& InValue, const PropertyMeta& InMeta)          { DrawWithNote(m_Widgets, InName, InValue, InMeta); }
    void WidgetPropertyVisitor::Visit(const char* InName, Int16& InValue, const PropertyMeta& InMeta)         { DrawWithNote(m_Widgets, InName, InValue, InMeta); }
    void WidgetPropertyVisitor::Visit(const char* InName, Int32& InValue, const PropertyMeta& InMeta)         { DrawWithNote(m_Widgets, InName, InValue, InMeta); }
    void WidgetPropertyVisitor::Visit(const char* InName, Uint32& InValue, const PropertyMeta& InMeta)        { DrawWithNote(m_Widgets, InName, InValue, InMeta); }
    void WidgetPropertyVisitor::Visit(const char* InName, float& InValue, const PropertyMeta& InMeta)         { DrawWithNote(m_Widgets, InName, InValue, InMeta); }
    void WidgetPropertyVisitor::Visit(const char* InName, Vector2F& InValue, const PropertyMeta& InMeta)      { DrawWithNote(m_Widgets, InName, InValue, InMeta); }
    void WidgetPropertyVisitor::Visit(const char* InName, Vector3F& InValue, const PropertyMeta& InMeta)      { DrawWithNote(m_Widgets, InName, InValue, InMeta); }
    void WidgetPropertyVisitor::Visit(const char* InName, Vector4F& InValue, const PropertyMeta& InMeta)      { DrawWithNote(m_Widgets, InName, InValue, InMeta); }
    void WidgetPropertyVisitor::Visit(const char* InName, LinearColor& InValue, const PropertyMeta& InMeta)   { DrawWithNote(m_Widgets, InName, InValue, InMeta); }
    void WidgetPropertyVisitor::Visit(const char* InName, OpaaxString& InValue, const PropertyMeta& InMeta)   { DrawWithNote(m_Widgets, InName, InValue, InMeta); }
    void WidgetPropertyVisitor::Visit(const char* InName, OpaaxStringID& InValue, const PropertyMeta& InMeta) { DrawWithNote(m_Widgets, InName, InValue, InMeta); }

    void WidgetPropertyVisitor::VisitEnum(const char* InName, const char* const* InLabels, const Uint32 InCount,
                                          Uint32& InOutIndex, const PropertyMeta& InMeta)
    {
        DrawEnumIndexField(m_Widgets, InName, InLabels, InCount, InOutIndex);
        DrawPropertyNote(m_Widgets, InMeta);
    }

    void WidgetPropertyVisitor::VisitAssetRef(const char* InName, OpaaxString& InPath, const ObjectClass& InClass,
                                              const PropertyMeta& InMeta)
    {
        DrawAssetRefField(m_Widgets, InName, InPath, InClass);
        DrawPropertyNote(m_Widgets, InMeta);
    }

    void WidgetPropertyVisitor::VisitObjectRef(const char* InName, ObjectHandle& InHandle,
                                               const ObjectClass& InClass, const PropertyMeta& InMeta)
    {
        // A link between live objects: shown, not edited (nothing would save it).
        const Object* lTarget = ObjectTable::Get().Resolve(InHandle);

        const OpaaxString lValue = (lTarget != nullptr)
                                       ? OpaaxString::Format("{} ({})", lTarget->GetName().CStr(),
                                                             lTarget->GetClass().GetName().CStr())
                                       : OpaaxString::Format("(no {})", InClass.GetName().CStr());

        m_Widgets.LabelText(InName, lValue.CStr());
        DrawPropertyNote(m_Widgets, InMeta);
    }

    void WidgetPropertyVisitor::VisitEntityRef(const char* InName, Guid& InOutId, const PropertyMeta& InMeta)
    {
        m_Widgets.EntityRefField(InName, InOutId);
        DrawPropertyNote(m_Widgets, InMeta);
    }

    void WidgetPropertyVisitor::VisitTag(const char* InName, OpaaxTag& InOutTag, const PropertyMeta& InMeta)
    {
        DrawWithNote(m_Widgets, InName, InOutTag, InMeta);
    }

    void WidgetPropertyVisitor::VisitTagContainer(const char* InName, OpaaxTagContainer& InOutTags,
                                                  const PropertyMeta& InMeta)
    {
        // The note sits beside the set's name, inside the drawer.
        TPropertyDrawer<OpaaxTagContainer>::Draw(m_Widgets, InName, InOutTags, InMeta);
    }

    void WidgetPropertyVisitor::VisitCurve(const char* InName, FloatCurve& InOutCurve, const PropertyMeta&)
    {
        m_Widgets.CurveField(InName, InOutCurve);
    }

    void WidgetPropertyVisitor::VisitGradient(const char* InName, ColorGradient& InOutGradient, const PropertyMeta&)
    {
        m_Widgets.GradientField(InName, InOutGradient);
    }

    bool WidgetPropertyVisitor::BeginGroup(const char* InName, const PropertyMeta& InMeta)
    {
        if (!m_Widgets.BeginTreeNode(InName))
        {
            return false;
        }

        DrawPropertyNote(m_Widgets, InMeta);
        return true;
    }

    void WidgetPropertyVisitor::EndGroup()
    {
        m_Widgets.EndTreeNode();
    }

    void WidgetPropertyVisitor::VisitUnsupported(const char* InName, const OpaaxStringView InTypeName)
    {
        // Shown, not hidden: a field that silently vanished is how the old blank-Inspector bug looked.
        const OpaaxString lText = OpaaxString(InName) + ": " + InTypeName.ToString() + " (no editor for this type)";
        m_Widgets.TextDisabled(lText.CStr());
    }

    void WidgetPropertyVisitor::VisitList(const char* InName, IPropertyList& InList, const PropertyMeta& InMeta)
    {
        DrawPropertyListField(m_Widgets, InName, InList, InMeta);
    }
}
