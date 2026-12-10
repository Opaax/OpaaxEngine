#pragma once

#include "Core/String/OpaaxString.hpp"
#include "Object/ObjectClassRegistry.h"
#include "Resources/Asset/Asset.h"
#include "Resources/Asset/AssetResource.h"
#include "Resources/ResourceManager.h"

namespace Opaax::Editor
{
    // =============================================================================
    // AssetLiveEdit — keeps the loaded copy of an asset (the one the renderer, the viewport and a game
    //   played in the editor read) showing its window's values while they are edited, saved or not.
    //   When the window closes with unsaved values, the copy takes the file's back.
    //   Header-only, so the tests drive it without the editor.
    // =============================================================================
    class AssetLiveEdit
    {
    public:
        /**
         * Holds the loaded copy of the asset at InAbsPath (loaded now if nothing has).
         * @param InClasses The classes of the objects it owns
         */
        void Bind(ResourceManager& InResources, const OpaaxString& InAbsPath, const ObjectClassRegistry& InClasses)
        {
            m_Resources = &InResources;
            m_Classes   = &InClasses;
            m_AbsPath   = InAbsPath;
            m_Loaded    = InResources.Load<AssetResource>(InAbsPath.CStr());
            m_bPushed   = false;
        }

        bool IsBound() const noexcept { return m_Resources != nullptr; }

        /** The loaded copy, or null when the file did not load. */
        Asset* GetLoaded() const
        {
            AssetResource* lResource = m_Loaded.IsValid() ? m_Loaded.Get() : nullptr;
            return lResource != nullptr ? lResource->Instance.Get() : nullptr;
        }

        /**
         * Copies InEdited's values into the loaded copy when they differ.
         * @return True when the loaded copy changed
         */
        bool Push(const Asset& InEdited)
        {
            Asset* lLoaded = GetLoaded();
            if (lLoaded == nullptr || lLoaded == &InEdited || &lLoaded->GetClass() != &InEdited.GetClass())
            {
                return false;
            }

            const ObjectClass&   lClass  = InEdited.GetClass();
            const nlohmann::json lValues = lClass.WriteProperties(InEdited);
            if (lValues == lClass.WriteProperties(*lLoaded) || !lClass.ReadProperties(*lLoaded, lValues, nullptr, m_Classes))
            {
                return false;
            }

            m_bPushed = true;
            return true;
        }

        /**
         * Lets the loaded copy go. With bInUnsaved and values pushed, the file is read back into it
         * first: what was not saved does not stay on screen.
         */
        void Release(const bool bInUnsaved)
        {
            if (bInUnsaved && m_bPushed && m_Resources != nullptr)
            {
                m_Resources->Reload<AssetResource>(m_AbsPath.CStr());
            }

            m_Loaded    = ResourceRef<AssetResource>();
            m_Resources = nullptr;
            m_bPushed   = false;
        }

    private:
        ResourceManager*           m_Resources = nullptr;
        const ObjectClassRegistry* m_Classes   = nullptr;
        OpaaxString                m_AbsPath;
        ResourceRef<AssetResource> m_Loaded;
        bool                       m_bPushed = false;
    };
}
