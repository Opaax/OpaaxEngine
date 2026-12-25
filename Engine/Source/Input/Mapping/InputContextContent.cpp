#include "Input/Mapping/InputContextContent.h"

#include "Application/Services/IPaths.h"
#include "Core/Algo/Algo.h"
#include "Input/Assets/InputActionAsset.h"
#include "Input/Assets/InputMappingContextAsset.h"
#include "Input/InputKeyNames.h"   // ToString(EKeyCode)
#include "Resources/Asset/AssetHandle.h"
#include "Resources/ResourceManager.h"

namespace Opaax
{
    TOptional<InputContextContent> ReadContextContent(ResourceManager& InResources, const IPaths& InPaths,
                                                      const OpaaxString& InAssetPath)
    {
        const TAssetHandle<InputMappingContextAsset> lMapHandle =
            LoadAsset<InputMappingContextAsset>(InResources, InPaths, InAssetPath);

        const InputMappingContextAsset* lMap = lMapHandle.Get();
        if (lMap == nullptr)
        {
            return NullOpt;
        }

        InputContextContent lContent;
        lContent.Path        = lMapHandle.GetPath();
        lContent.Priority    = lMap->Priority;
        lContent.bRebindable = lMap->bRebindable;

        for (const InputMappingEntry& lEntry : lMap->Mappings)
        {
            if (lEntry.Action.IsEmpty())
            {
                OPAAX_LOG(LogInputContext, Warn, "Context '{}' — a mapping for key '{}' names no action. Skipped.",
                          lContent.Path.CStr(), ToString(lEntry.Key));
                continue;
            }

            const TAssetHandle<InputActionAsset> lActionHandle = LoadAsset(InResources, InPaths, lEntry.Action);
            const InputActionAsset* const        lAction       = lActionHandle.Get();
            if (lAction == nullptr)
            {
                OPAAX_LOG(LogInputContext, Warn, "Context '{}' — action '{}' did not load. Skipped.",
                          lContent.Path.CStr(), lEntry.Action.Path.CStr());
                continue;
            }

            const OpaaxStringID lName = lAction->GetActionName();
            if (!Algo::AnyOf(lContent.Actions, [lName](const InputAction& InKnown) { return InKnown.Name == lName; }))
            {
                lContent.Actions.push_back(lAction->ToAction());
            }

            InputKeyBinding lBinding;
            lBinding.Action    = lName;
            lBinding.Key       = lEntry.Key;
            lBinding.Modifiers = lEntry.Modifiers;
            lBinding.bConsume  = lEntry.bConsume;
            lContent.Bindings.push_back(Move(lBinding));
        }
        return lContent;
    }
}
