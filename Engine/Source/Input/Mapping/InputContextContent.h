#pragma once

#include "Core/Log/Logger.h"
#include "Core/OpaaxTypes.h"
#include "Core/String/OpaaxString.hpp"
#include "Input/Mapping/InputTypes.h"

namespace Opaax
{
    class IPaths;
    class ResourceManager;

    inline constexpr LogCategory LogInputContext{"InputContext"};

    /** An input mapping context asset as an evaluator takes it: copied, so the asset may be unloaded. */
    struct InputContextContent
    {
        /** The asset's path (the converted file's, for an old format). */
        OpaaxString Path;

        Int32 Priority    = 0;
        bool  bRebindable = true;

        /** The actions its mappings name, once each. */
        TDynArray<InputAction> Actions;

        /** Its mappings, in the asset's order. */
        TDynArray<InputKeyBinding> Bindings;
    };

    /**
     * Reads InAssetPath and the actions it names. A mapping without an action, or whose action does not
     * load, is left out with a warning.
     * @return Empty when the context itself did not load
     */
    TOptional<InputContextContent> ReadContextContent(ResourceManager& InResources, const IPaths& InPaths,
                                                      const OpaaxString& InAssetPath);
}
