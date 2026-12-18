#pragma once

#include "Core/OpaaxTypes.h"
#include "Core/Reflection/OpaaxEnum.h"
#include "Core/Reflection/OpaaxProperty.h"
#include "Core/String/OpaaxString.hpp"
#include "Online/OnlineTypes.h"
#include "Renderer/Textures/Texture2D.h"
#include "Resources/Asset/AssetRef.h"

namespace Opaax
{
    /** How a stat keeps the values the game reports, as the stores aggregate them. */
    enum class EStatAggregation : Uint8
    {
        Sum,    // each report is added: a count (jumps, wins, metres)
        Max,    // the highest report is kept: a best (longest jump, highest combo)
        Min,    // the lowest report is kept: a best time
        Latest  // the last report is kept: a level reached (no store unlocks an achievement from it)
    };

    /** Enum to string. */
    constexpr const char* ToString(const EStatAggregation InAggregation) noexcept
    {
        switch (InAggregation)
        {
            case EStatAggregation::Sum:    return "Sum";
            case EStatAggregation::Max:    return "Max";
            case EStatAggregation::Min:    return "Min";
            case EStatAggregation::Latest: return "Latest";
        }
        return "Sum";
    }
}

OPAAX_ENUM_VALUES(Opaax::EStatAggregation, Sum, Max, Min, Latest)

namespace Opaax
{
    // =============================================================================
    // StoreNameOverride — the name a store's portal knows a stat or an achievement by, when it is not
    //   its id.
    // =============================================================================
    struct StoreNameOverride
    {
        EOnlineBackend Store = EOnlineBackend::Steam;
        OpaaxString    Name;

        OPAAX_PROPERTIES(StoreNameOverride,
                         OPAAX_PROP(Store).SetTooltip("The store this name is for."),
                         OPAAX_PROP(Name).SetTooltip("The name in that store's portal (Steam: the API Name)."))
    };

    // =============================================================================
    // StatDefinition — a fact the game reports by name ("NumWins"), kept for the player and sent to the
    //   store's stat of the same name.
    // =============================================================================
    struct StatDefinition
    {
        /** The name game code reports, and the store's stat name unless StoreNames says otherwise. */
        OpaaxString                  Id;
        EStatAggregation             Aggregation = EStatAggregation::Sum;
        TDynArray<StoreNameOverride> StoreNames;

        OPAAX_PROPERTIES(StatDefinition,
                         OPAAX_PROP(Id).SetTooltip("The name game code reports (\"NumWins\").\n"
                                                   "Also the store's stat name (Steam: the API Name)."),
                         OPAAX_PROP(Aggregation).SetTooltip("Sum: each report is added (a count).\n"
                                                            "Max: the highest is kept (a best).\n"
                                                            "Min: the lowest is kept (a best time).\n"
                                                            "Latest: the last is kept; no store unlocks from it."),
                         OPAAX_PROP(StoreNames).SetTooltip("A different name in a store's portal, when needed."))
    };

    // =============================================================================
    // AchievementDefinition — an achievement: what the player sees, and the stat and target that unlock
    //   it. With no stat, the game unlocks it by its id.
    // =============================================================================
    struct AchievementDefinition
    {
        /** The store's API name too, unless StoreNames says otherwise. */
        OpaaxString Id;
        OpaaxString Name;
        OpaaxString Description;

        /** Shown as unknown until unlocked. */
        bool bHidden = false;

        /** The stat that unlocks it; empty: unlocked by the game, by its id. */
        OpaaxString Stat;

        /** The stat's value that unlocks it: reached at or over it, at or under it for a Min stat. */
        Int32 Target = 1;

        /** A store's progress notice each time the stat passes a multiple of it; 0: none. */
        Int32 NoticeStep = 0;

        TAssetRef<Texture2D> Icon;

        /** Shown while locked; empty: the game shows Icon greyed. */
        TAssetRef<Texture2D> LockedIcon;

        TDynArray<StoreNameOverride> StoreNames;

        OPAAX_PROPERTIES(AchievementDefinition,
                         OPAAX_PROP(Id).SetTooltip("The achievement's id, and the store's API Name\n"
                                                   "unless Store Names gives another."),
                         OPAAX_PROP(Name).SetTooltip("Its name, shown to the player."),
                         OPAAX_PROP(Description).SetTooltip("What earns it, shown to the player."),
                         OPAAX_PROP(bHidden).SetTooltip("Shown as unknown until unlocked."),
                         OPAAX_PROP(Stat).SetTooltip("The stat that unlocks it, by its id.\n"
                                                     "Empty: game code unlocks it by its id."),
                         OPAAX_PROP(Target).SetTooltip("The stat's value that unlocks it: reached at or over it,\n"
                                                       "at or under it for a Min stat."),
                         OPAAX_PROP(NoticeStep).SetTooltip("A store's progress notice each time the stat passes\n"
                                                           "a multiple of this (Steam's \"30/100\"). 0: none."),
                         OPAAX_PROP(Icon).SetTooltip("Its picture, for the game's own screens.\n"
                                                     "Stores show the icons uploaded to their portal."),
                         OPAAX_PROP(LockedIcon).SetTooltip("Shown while locked. Empty: the game greys Icon."),
                         OPAAX_PROP(StoreNames).SetTooltip("A different name in a store's portal, when needed."))
    };
}
