#pragma once

#include "Achievements/AchievementTypes.h"
#include "Resources/Asset/Asset.h"

namespace Opaax
{
    // =============================================================================
    // AchievementSchema — a game's stats and achievements: the facts game code reports, and which of
    //   them unlock what. The same lists a store's portal holds (Steam's Stats & Achievements), by the
    //   same names. Named by Configs/Achievements.config; a game without one has no achievements.
    // =============================================================================
    class AchievementSchema final : public Asset
    {
        OPAAX_OBJECT(AchievementSchema, Asset)

    public:
        TDynArray<StatDefinition>        Stats;
        TDynArray<AchievementDefinition> Achievements;

        OPAAX_PROPERTIES(AchievementSchema,
                         OPAAX_PROP(Stats).SetTooltip("The facts game code reports by name (\"NumWins\", \"BestTime\")."),
                         OPAAX_PROP(Achievements).SetTooltip("The achievements, and the stat and target that unlock each."))

        const StatDefinition*        FindStat(const OpaaxString& InId) const;
        const AchievementDefinition* FindAchievement(const OpaaxString& InId) const;

        /** What is wrong with the lists, one line each (AchievementRules::CheckSchema). */
        TDynArray<OpaaxString> GetProblems() const;

        //~Begin Object interface
        /** Keeps the numbers usable: no notice step below 0. */
        void PostEditChange() override;
        //~End Object interface
    };
}
