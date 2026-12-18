#pragma once

#include "Core/OpaaxTypes.h"
#include "Core/Reflection/OpaaxProperty.h"
#include "Core/String/OpaaxString.hpp"
#include "Save/SaveGame.h"

namespace Opaax
{
    /** A stat as the player has it. */
    struct AchievementStatRecord
    {
        OpaaxString Id;
        Int32       Value = 0;

        /** False until the game first reports it: a Min stat has no value before. */
        bool bSet = false;

        /** The value the store last took, for sending only what was counted since. */
        Int32 PushedValue = 0;
        bool  bPushedSet  = false;

        OPAAX_PROPERTIES(AchievementStatRecord, OPAAX_PROP(Id), OPAAX_PROP(Value), OPAAX_PROP(bSet),
                         OPAAX_PROP(PushedValue), OPAAX_PROP(bPushedSet))
    };

    /** An achievement as the player has it. */
    struct AchievementRecord
    {
        OpaaxString Id;
        bool        bUnlocked = false;

        /** When it was unlocked, local time ("2026-12-17 20:15:00"); empty while locked. */
        OpaaxString UnlockedAt;

        /** True once the store took the unlock; false while it waits for one. */
        bool bPushed = false;

        OPAAX_PROPERTIES(AchievementRecord, OPAAX_PROP(Id), OPAAX_PROP(bUnlocked), OPAAX_PROP(UnlockedAt),
                         OPAAX_PROP(bPushed))
    };

    // =============================================================================
    // AchievementSave — the player's stats and achievements, in the engine's "Achievements" slot. Records
    //   of ids the schema no longer lists are kept: a renamed achievement can be moved back.
    // =============================================================================
    class AchievementSave final : public SaveGame
    {
        OPAAX_OBJECT(AchievementSave, SaveGame)

    public:
        TDynArray<AchievementStatRecord> Stats;
        TDynArray<AchievementRecord>     Achievements;

        OPAAX_PROPERTIES(AchievementSave, OPAAX_PROP(Stats), OPAAX_PROP(Achievements))
    };
}
