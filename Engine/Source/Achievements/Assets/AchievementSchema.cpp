#include "Achievements/Assets/AchievementSchema.h"

#include "Achievements/AchievementRules.h"

namespace Opaax
{
    const StatDefinition* AchievementSchema::FindStat(const OpaaxString& InId) const
    {
        return AchievementRules::FindStat(Stats, InId);
    }

    const AchievementDefinition* AchievementSchema::FindAchievement(const OpaaxString& InId) const
    {
        return AchievementRules::FindAchievement(Achievements, InId);
    }

    TDynArray<OpaaxString> AchievementSchema::GetProblems() const
    {
        return AchievementRules::CheckSchema(Stats, Achievements);
    }

    void AchievementSchema::PostEditChange()
    {
        for (AchievementDefinition& lAchievement : Achievements)
        {
            lAchievement.NoticeStep = Maths::Max(lAchievement.NoticeStep, 0);
        }
    }
}
