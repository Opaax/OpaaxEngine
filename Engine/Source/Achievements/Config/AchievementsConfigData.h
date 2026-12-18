#pragma once

#include <nlohmann/json.hpp>

#include "Achievements/Assets/AchievementSchema.h"
#include "Core/Reflection/OpaaxProperty.h"
#include "Resources/Asset/AssetRef.h"

namespace Opaax
{
    // =============================================================================
    // AchievementsConfigData — <ProjectRoot>/Configs/Achievements.config: the game's stats and
    //   achievements. With no schema the game has none: nothing is kept, sent or registered.
    // =============================================================================
    struct AchievementsConfigData
    {
        TAssetRef<AchievementSchema> Schema;

        NLOHMANN_DEFINE_TYPE_INTRUSIVE_WITH_DEFAULT(AchievementsConfigData, Schema)

        OPAAX_PROPERTIES(AchievementsConfigData,
                         OPAAX_PROP(Schema).SetFlags(EPropertyFlags::NeedRestart)
                                           .SetTooltip("The game's stats and achievements (an Achievement Schema).\n"
                                                       "Empty: the game has none."))
    };
}
