#pragma once

#include "Achievements/AchievementRules.h"

// =============================================================================
// AchievementStorePage — the text a store's portal asks for, field by field, so what is typed there is
//   copied from the schema and the names match the game's. A portal has no API to fill it: the editor
//   copies each field, or the whole list as a checklist, from these.
// =============================================================================
namespace Opaax::AchievementStorePage
{
    /** A field of a portal's achievement form, in the order Steam's "New Achievement" asks for them. */
    enum class EAchievementField : Uint8
    {
        ApiName,
        DisplayName,
        Description,
        ProgressStat
    };

    constexpr const char* ToString(const EAchievementField InField) noexcept
    {
        switch (InField)
        {
            case EAchievementField::ApiName:      return "ApiName";
            case EAchievementField::DisplayName:  return "DisplayName";
            case EAchievementField::Description:  return "Description";
            case EAchievementField::ProgressStat: return "ProgressStat";
        }
        return "ApiName";
    }

    /** The field named InText (as ToString writes it, case ignored); false when none is. */
    inline bool ParseAchievementField(const OpaaxString& InText, EAchievementField& OutField)
    {
        for (const EAchievementField lField : { EAchievementField::ApiName, EAchievementField::DisplayName,
                                                EAchievementField::Description, EAchievementField::ProgressStat })
        {
            if (InText.ToLower() == OpaaxString(ToString(lField)).ToLower())
            {
                OutField = lField;
                return true;
            }
        }
        return false;
    }

    /** True when InStore has a portal the editor writes for (Steam today). */
    constexpr bool HasPortal(const EOnlineBackend InStore) noexcept
    {
        return InStore == EOnlineBackend::Steam;
    }

    /** A stat's name in InStore's portal. */
    inline OpaaxString StatApiName(const StatDefinition& InStat, const EOnlineBackend InStore)
    {
        return AchievementRules::StoreName(InStat.Id, InStat.StoreNames, InStore);
    }

    /**
     * The stat InStore follows InAchievement's progress on, or null: none named, none known, or one the
     * store cannot follow (Min, Latest), which the game unlocks itself.
     */
    inline const StatDefinition* ProgressStat(const AchievementDefinition& InAchievement,
                                              const TDynArray<StatDefinition>& InStats)
    {
        const StatDefinition* lStat = AchievementRules::FindStat(InStats, InAchievement.Stat);
        return lStat != nullptr && AchievementRules::CanStoreTrackProgress(lStat->Aggregation) ? lStat : nullptr;
    }

    /** InField of InAchievement as InStore's portal takes it. Empty for a progress stat it has none. */
    inline OpaaxString AchievementFieldText(const AchievementDefinition& InAchievement,
                                            const TDynArray<StatDefinition>& InStats, const EOnlineBackend InStore,
                                            const EAchievementField InField)
    {
        switch (InField)
        {
            case EAchievementField::ApiName:
                return AchievementRules::StoreName(InAchievement.Id, InAchievement.StoreNames, InStore);
            case EAchievementField::DisplayName:
                return InAchievement.Name;
            case EAchievementField::Description:
                return InAchievement.Description;
            case EAchievementField::ProgressStat:
            {
                const StatDefinition* lStat = ProgressStat(InAchievement, InStats);
                return lStat != nullptr ? StatApiName(*lStat, InStore) : OpaaxString();
            }
        }
        return OpaaxString();
    }

    /** True when Steam's stat form should have Increment Only ticked: the stat never goes down. */
    constexpr bool IsIncrementOnly(const EStatAggregation InAggregation) noexcept
    {
        return AchievementRules::CanStoreTrackProgress(InAggregation);
    }

    /** InText made safe for a Markdown table cell: no line breaks, pipes escaped. */
    inline OpaaxString TableCell(const OpaaxString& InText)
    {
        return InText.Replace("\r", "").Replace("\n", " ").Replace("|", "\\|");
    }

    /**
     * Every stat and achievement as InStore's portal asks for them, as Markdown tables in the order of
     * its forms, with what is set by hand after (the icons, publishing). Kept beside the browser.
     */
    inline OpaaxString Checklist(const TDynArray<StatDefinition>& InStats,
                                 const TDynArray<AchievementDefinition>& InAchievements, const EOnlineBackend InStore)
    {
        OpaaxString lText = OpaaxString::Format("# {}: stats and achievements\n\n", ToString(InStore));

        lText.Append("## Stats (Stats tab, \"New Stat\")\n\n");
        lText.Append("| API Name | Type | Set By | Increment Only | Default |\n");
        lText.Append("|---|---|---|---|---|\n");
        for (const StatDefinition& lStat : InStats)
        {
            lText.Append(OpaaxString::Format("| {} | INT | Client | {} | 0 |\n", TableCell(StatApiName(lStat, InStore)).CStr(),
                                             IsIncrementOnly(lStat.Aggregation) ? "Yes" : "No"));
        }

        lText.Append("\n## Achievements (Achievements tab, \"New Achievement\")\n\n");
        lText.Append("| API Name | Display Name | Description | Set By | Hidden | Progress Stat | Min | Max |\n");
        lText.Append("|---|---|---|---|---|---|---|---|\n");
        for (const AchievementDefinition& lAchievement : InAchievements)
        {
            // No progress stat: the game unlocks it, and the range stays empty.
            const OpaaxString lStat = AchievementFieldText(lAchievement, InStats, InStore, EAchievementField::ProgressStat);
            const OpaaxString lMin  = lStat.IsEmpty() ? OpaaxString("-") : OpaaxString("0");
            const OpaaxString lMax  = lStat.IsEmpty() ? OpaaxString("-") : OpaaxString::Format("{}", lAchievement.Target);
            lText.Append(OpaaxString::Format(
                "| {} | {} | {} | Client | {} | {} | {} | {} |\n",
                TableCell(AchievementFieldText(lAchievement, InStats, InStore, EAchievementField::ApiName)).CStr(),
                TableCell(lAchievement.Name).CStr(),
                TableCell(lAchievement.Description).CStr(),
                lAchievement.bHidden ? "Yes" : "No",
                lStat.IsEmpty() ? "-" : TableCell(lStat).CStr(),
                lMin.CStr(),
                lMax.CStr()));
        }

        lText.Append("\nThen, for each achievement: upload its achieved icon (256x256 PNG, in colour) and Generate the "
                     "unachieved one (grey). Publish the changes when done.\n");
        return lText;
    }
}
