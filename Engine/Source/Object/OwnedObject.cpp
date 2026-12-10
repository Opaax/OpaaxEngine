#include "Object/OwnedObject.h"

#include "Core/String/OpaaxStringJson.h"
#include "Object/Object.h"
#include "Object/ObjectClass.h"
#include "Object/ObjectClassRegistry.h"
#include "Object/ObjectPtr.h"

namespace Opaax
{
    namespace
    {
        constexpr const char* KEY_CLASS      = "Class";
        constexpr const char* KEY_PROPERTIES = "Properties";
    }

    nlohmann::json OwnedObject::Write(const Object* InObject)
    {
        if (InObject == nullptr)
        {
            return nullptr;
        }

        const ObjectClass& lClass = InObject->GetClass();
        return { { KEY_CLASS, lClass.GetName().CStr() }, { KEY_PROPERTIES, lClass.WriteProperties(*InObject) } };
    }

    TStrongObjectPtr<Object> OwnedObject::Read(const nlohmann::json& InJson, const ObjectClass& InBase,
                                               const ObjectClassRegistry* InClasses, const OpaaxString& InPath,
                                               TDynArray<OpaaxString>* OutBadFields)
    {
        const ObjectClass* lClass = nullptr;
        if (InClasses != nullptr && InJson.is_object())
        {
            const auto lName = InJson.find(KEY_CLASS);
            if (lName != InJson.end() && lName->is_string())
            {
                lClass = InClasses->FindByName(OpaaxStringID(lName->get<OpaaxString>()));
            }
        }

        TStrongObjectPtr<Object> lObject = lClass != nullptr ? Make(InBase, *lClass) : TStrongObjectPtr<Object>();
        if (!lObject)
        {
            if (OutBadFields != nullptr) { OutBadFields->push_back(InPath); }
            return lObject;
        }

        // No properties: every field keeps its default.
        if (const auto lProperties = InJson.find(KEY_PROPERTIES); lProperties != InJson.end())
        {
            TDynArray<OpaaxString> lBadFields;
            const bool bRead = lClass->ReadProperties(*lObject, *lProperties, &lBadFields, InClasses);

            if (OutBadFields != nullptr)
            {
                if (!bRead) { OutBadFields->push_back(InPath); }
                for (const OpaaxString& lField : lBadFields) { OutBadFields->push_back(InPath + "." + lField); }
            }
        }

        lObject->PostLoad();
        return lObject;
    }

    TStrongObjectPtr<Object> OwnedObject::Make(const ObjectClass& InBase, const ObjectClass& InClass)
    {
        return InClass.IsChildOf(InBase) && !InClass.IsAbstract() ? InClass.CreateInstance() : TStrongObjectPtr<Object>();
    }

    const char* OwnedObject::GetTitle(const Object& InObject)
    {
        return InObject.GetClass().GetName().CStr();
    }

    void OwnedObject::Visit(Object& InObject, IPropertyVisitor& InVisitor)
    {
        InObject.GetClass().VisitProperties(InObject, InVisitor);
    }
}
