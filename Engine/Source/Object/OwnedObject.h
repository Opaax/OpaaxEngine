#pragma once

#include <nlohmann/json.hpp>

#include "Core/OpaaxTypes.h"
#include "Core/String/OpaaxString.hpp"

namespace Opaax
{
    class IPropertyVisitor;
    class Object;
    class ObjectClass;
    class ObjectClassRegistry;

    template<typename T>
    class TStrongObjectPtr;

    // =============================================================================
    // Owned objects in a property list — a TDynArray<TStrongObjectPtr<T>> field holds objects of T's
    //   subclasses, saved, copied and edited with the object that lists them (Unreal's Instanced).
    //   Each is saved as { "Class": "Drag", "Properties": { ... } }.
    // =============================================================================

    /**
     * A field that owns an object (TStrongObjectPtr), recognised by its marker so that the reflection
     * headers need not include the pointer types.
     */
    template<typename T>
    concept COwnedObjectField = requires
    {
        typename T::ObjectType;
        requires T::k_IsOwnedObject;
    };

    namespace OwnedObject
    {
        /** InObject's class and properties; null for no object. */
        nlohmann::json Write(const Object* InObject);

        /**
         * A new object read from what Write gives, its PostLoad called. Never changes an existing one, so
         * whoever still holds the object it replaces can go on reading it.
         * @param InBase The class it must be or derive from
         * @param InClasses Where its class is looked up; null refuses every object
         * @param InPath Where it is, for OutBadFields ("Modules[1]")
         * @return Empty, with InPath in OutBadFields, when its class is unknown, abstract or not a InBase
         */
        TStrongObjectPtr<Object> Read(const nlohmann::json& InJson, const ObjectClass& InBase,
                                      const ObjectClassRegistry* InClasses, const OpaaxString& InPath,
                                      TDynArray<OpaaxString>* OutBadFields);

        /** A new InClass with its defaults; empty when it is abstract or not a InBase. */
        TStrongObjectPtr<Object> Make(const ObjectClass& InBase, const ObjectClass& InClass);

        /** What an editor calls InObject: its class's name. */
        const char* GetTitle(const Object& InObject);

        void Visit(Object& InObject, IPropertyVisitor& InVisitor);
    }
}
