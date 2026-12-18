#pragma once

#include "Achievements/AchievementTypes.h"
#include "Core/Algo/Algo.h"
#include "Core/Maths/Maths.h"
#include "Core/String/Char.h"
#include "Core/Templates/TypeTraits.h"

// =============================================================================
// AchievementRules — what stats and achievements decide without a game or a store: the schema's
//   problems, how a report changes a stat, when a target is reached and a notice is due, a store's name
//   for an id, and how the player's state merges with a store's copy.
// =============================================================================
namespace Opaax::AchievementRules
{
    /** Steam's longest API name, its end included (k_cchStatNameMax). */
    inline constexpr Uint64 STEAM_NAME_SIZE = 128;

    /** True when Steam takes InName as a stat's or an achievement's API Name: letters, digits and _. */
    inline bool IsValidSteamName(const OpaaxString& InName)
    {
        if (InName.IsEmpty() || InName.GetLength() >= STEAM_NAME_SIZE)
        {
            return false;
        }

        return Algo::AllOf(InName, [](const char InChar) { return Char::IsAlnum(InChar) || InChar == '_'; });
    }

    /** True when InStore takes InName. A store with no rules of its own takes any name but an empty one. */
    inline bool IsValidStoreName(const EOnlineBackend InStore, const OpaaxString& InName)
    {
        return InStore == EOnlineBackend::Steam ? IsValidSteamName(InName) : !InName.IsEmpty();
    }

    /** The name InStore knows InId by: its override for that store, else the id itself. */
    inline OpaaxString StoreName(const OpaaxString& InId, const TDynArray<StoreNameOverride>& InOverrides,
                                 const EOnlineBackend InStore)
    {
        const auto lFound = Algo::FindIf(InOverrides, [InStore](const StoreNameOverride& InOverride)
        {
            return InOverride.Store == InStore && !InOverride.Name.IsEmpty();
        });
        return lFound != InOverrides.end() ? lFound->Name : InId;
    }

    inline const StatDefinition* FindStat(const TDynArray<StatDefinition>& InStats, const OpaaxString& InId)
    {
        const auto lFound = Algo::FindIf(InStats, [&InId](const StatDefinition& InStat) { return InStat.Id == InId; });
        return lFound != InStats.end() ? &*lFound : nullptr;
    }

    inline const AchievementDefinition* FindAchievement(const TDynArray<AchievementDefinition>& InAchievements,
                                                        const OpaaxString& InId)
    {
        const auto lFound = Algo::FindIf(InAchievements, [&InId](const AchievementDefinition& InAchievement)
        {
            return InAchievement.Id == InId;
        });
        return lFound != InAchievements.end() ? &*lFound : nullptr;
    }

    /** What is wrong with a schema, one line each; empty when nothing is. */
    inline TDynArray<OpaaxString> CheckSchema(const TDynArray<StatDefinition>&        InStats,
                                              const TDynArray<AchievementDefinition>& InAchievements)
    {
        TDynArray<OpaaxString> lProblems;

        for (Uint64 lIndex = 0; lIndex < InStats.size(); ++lIndex)
        {
            const StatDefinition& lStat = InStats[lIndex];
            if (lStat.Id.IsEmpty())
            {
                lProblems.push_back(OpaaxString::Format("Stat {} has no id", lIndex));
                continue;
            }
            if (FindStat(InStats, lStat.Id) != &lStat)
            {
                lProblems.push_back(OpaaxString::Format("Stat '{}' is listed twice", lStat.Id.CStr()));
            }

            const OpaaxString lSteamName = StoreName(lStat.Id, lStat.StoreNames, EOnlineBackend::Steam);
            if (!IsValidSteamName(lSteamName))
            {
                lProblems.push_back(OpaaxString::Format("Stat '{}': Steam refuses the name '{}' (letters, digits "
                                                        "and _ only, under {} characters)",
                                                        lStat.Id.CStr(), lSteamName.CStr(), STEAM_NAME_SIZE));
            }
        }

        for (Uint64 lIndex = 0; lIndex < InAchievements.size(); ++lIndex)
        {
            const AchievementDefinition& lAchievement = InAchievements[lIndex];
            if (lAchievement.Id.IsEmpty())
            {
                lProblems.push_back(OpaaxString::Format("Achievement {} has no id", lIndex));
                continue;
            }
            if (FindAchievement(InAchievements, lAchievement.Id) != &lAchievement)
            {
                lProblems.push_back(OpaaxString::Format("Achievement '{}' is listed twice", lAchievement.Id.CStr()));
            }

            const OpaaxString lSteamName = StoreName(lAchievement.Id, lAchievement.StoreNames, EOnlineBackend::Steam);
            if (!IsValidSteamName(lSteamName))
            {
                lProblems.push_back(OpaaxString::Format("Achievement '{}': Steam refuses the name '{}' (letters, "
                                                        "digits and _ only, under {} characters)",
                                                        lAchievement.Id.CStr(), lSteamName.CStr(), STEAM_NAME_SIZE));
            }

            if (lAchievement.NoticeStep < 0)
            {
                lProblems.push_back(OpaaxString::Format("Achievement '{}': Notice Step is below 0", lAchievement.Id.CStr()));
            }

            if (lAchievement.Stat.IsEmpty())
            {
                continue;
            }

            const StatDefinition* lStat = FindStat(InStats, lAchievement.Stat);
            if (lStat == nullptr)
            {
                lProblems.push_back(OpaaxString::Format("Achievement '{}': no stat named '{}'",
                                                        lAchievement.Id.CStr(), lAchievement.Stat.CStr()));
            }
            else if (lStat->Aggregation == EStatAggregation::Latest)
            {
                lProblems.push_back(OpaaxString::Format("Achievement '{}': its stat '{}' is Latest, which no store "
                                                        "unlocks from (Epic refuses it): use Max",
                                                        lAchievement.Id.CStr(), lStat->Id.CStr()));
            }
        }

        return lProblems;
    }

    /** InA + InB in Int32, saturating rather than wrapping. */
    inline Int32 SaturatingAdd(const Int32 InA, const Int32 InB) noexcept
    {
        const Int64 lSum = static_cast<Int64>(InA) + InB;
        return static_cast<Int32>(Maths::Min<Int64>(Maths::Max<Int64>(lSum, TNumericLimits<Int32>::min()),
                                                    TNumericLimits<Int32>::max()));
    }

    /** InCurrent after the game reports InReport. A stat never set takes the report as it is. */
    inline Int32 Aggregate(const EStatAggregation InAggregation, const bool bInSet, const Int32 InCurrent,
                           const Int32 InReport) noexcept
    {
        if (!bInSet)
        {
            return InReport;
        }

        switch (InAggregation)
        {
            // Kept in Int32, the one type every store takes: a count saturates rather than wraps.
            case EStatAggregation::Sum:    return SaturatingAdd(InCurrent, InReport);
            case EStatAggregation::Max:    return Maths::Max(InCurrent, InReport);
            case EStatAggregation::Min:    return Maths::Min(InCurrent, InReport);
            case EStatAggregation::Latest: return InReport;
        }
        return InReport;
    }

    /**
     * True when a store can follow an achievement's progress on a stat of this kind and unlock it at the
     * target (Steam's progress stat, Epic's threshold): a stat that only goes up, Sum or Max.
     */
    constexpr bool CanStoreTrackProgress(const EStatAggregation InAggregation) noexcept
    {
        return InAggregation == EStatAggregation::Sum || InAggregation == EStatAggregation::Max;
    }

    /** True when a stat at InValue reaches InTarget: at or over it, at or under it for a Min stat. */
    inline bool IsTargetReached(const EStatAggregation InAggregation, const bool bInSet, const Int32 InValue,
                                const Int32 InTarget) noexcept
    {
        if (!bInSet)
        {
            return false;
        }
        return InAggregation == EStatAggregation::Min ? InValue <= InTarget : InValue >= InTarget;
    }

    /**
     * True when a stat going from InBefore to InAfter passes a multiple of InStep below the target: a
     * store's progress notice is due. Never at the target, where the unlock shows instead.
     */
    inline bool IsNoticeDue(const Int32 InBefore, const Int32 InAfter, const Int32 InStep, const Int32 InTarget) noexcept
    {
        if (InStep <= 0 || InAfter <= InBefore || InAfter >= InTarget || InAfter < InStep)
        {
            return false;
        }
        return InAfter / InStep > Maths::Max(InBefore, 0) / InStep;
    }

    /**
     * A stat's value once the player's own and a store's copy are reconciled. The player's copy counts
     * what the store took last (InPushed) and what came since; the store's may count what another
     * computer sent. So for Sum, the store's value plus what was counted here since the last send:
     * a count made on two computers is never lost. Max and Min keep the better; Latest keeps the
     * player's unless it is still the value last sent (then the store's is newer). A side with no value
     * gives the other's.
     */
    inline Int32 ReconcileStat(const EStatAggregation InAggregation, const bool bInLocalSet, const Int32 InLocal,
                               const bool bInPushedSet, const Int32 InPushed, const bool bInStoreSet,
                               const Int32 InStore) noexcept
    {
        if (!bInStoreSet)
        {
            return InLocal;
        }
        if (!bInLocalSet)
        {
            return InStore;
        }

        switch (InAggregation)
        {
            case EStatAggregation::Sum:
            {
                const Int64 lUnsent = static_cast<Int64>(InLocal) - (bInPushedSet ? InPushed : 0);
                return SaturatingAdd(InStore, static_cast<Int32>(Maths::Max<Int64>(lUnsent, 0)));
            }
            case EStatAggregation::Max:    return Maths::Max(InLocal, InStore);
            case EStatAggregation::Min:    return Maths::Min(InLocal, InStore);
            case EStatAggregation::Latest: return (bInPushedSet && InLocal == InPushed) ? InStore : InLocal;
        }
        return InLocal;
    }
}
