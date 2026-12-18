#pragma once

#include <nlohmann/json.hpp>

#include "Core/OpaaxTypes.h"
#include "Core/String/OpaaxString.hpp"

namespace Opaax::ConfigKeyMoves
{
    // =============================================================================
    // ConfigKeyMoves — values that moved from one config to another, and the upgrade of what still
    //   holds them where they were: a project's Configs/ files (when the config system starts) and a
    //   player's settings (IUserSettings, version 1). Each move takes a value out of its old config
    //   and puts it in the new one, unless the new one already has it; a group left empty is removed.
    //
    //   Engine.Render.Backend       -> Renderer.Backend
    //   Engine.Render.bInterpolation -> Renderer.bInterpolation
    //   Engine.Window.bVSync         -> Renderer.bVSync
    // =============================================================================

    /**
     * Moves the values in InOutConfigs, an object of configs by name ({"Engine": {...}, "Renderer": {...}}).
     * @return How many values moved
     */
    Uint32 Apply(nlohmann::json& InOutConfigs);

    /**
     * Upgrades the config files in InConfigsDir that hold a moved value: each file is read, moved and
     * written back (whole or not at all), logged. Files that hold none are not touched.
     * @return How many values moved
     */
    Uint32 UpgradeFiles(const OpaaxString& InConfigsDir);

    /**
     * Reads the config files in InConfigsDir as UpgradeFiles does, and writes nothing.
     * @return How many values UpgradeFiles would move
     */
    Uint32 FindMoves(const OpaaxString& InConfigsDir);
}
