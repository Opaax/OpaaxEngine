#pragma once

#include "Achievements/AchievementSave.h"
#include "Achievements/Assets/AchievementSchema.h"
#include "Application/Services/ICommandRegistry.h"
#include "Core/Events/Delegate.h"
#include "Engine/GameInstance/GameInstanceSubsystem.h"
#include "Online/OnlineTypes.h"
#include "Resources/Asset/AssetHandle.h"
#include "Save/SaveResult.h"

namespace Opaax
{
    OPAAX_LOG_CATEGORY(Achievements);

    /** An achievement and where the player stands on it, for a game's achievements screen. */
    struct AchievementState
    {
        const AchievementDefinition* Definition = nullptr;
        bool                         bUnlocked  = false;

        /** Its stat's value (0 for a one-off, or a stat never reported). */
        Int32 Value = 0;

        /** 0 to 1 towards the target; 1 once unlocked. A Min stat counts down to it. */
        float Progress = 0.f;

        /** Local time of the unlock; empty while locked. */
        OpaaxString UnlockedAt;

        /** Unlocked and taken by the store; false while it waits for one. */
        bool bPushed = false;
    };

    // =============================================================================
    // AchievementSubsystem — the player's stats and achievements for a game whose
    //   Configs/Achievements.config names a schema; a game without one has none (null).
    //
    //   Game code reports facts by stat name; the schema says which unlock what:
    //
    //   if (Opaax::AchievementSubsystem* lAchievements = GetGameSubsystem<Opaax::AchievementSubsystem>())
    //   {
    //       lAchievements->ReportStat("NumWins", 1);        // Sum: one more
    //       lAchievements->ReportStat("BestTime", 41);      // Min: kept if lower
    //       lAchievements->Unlock("DEMO_SECRET");           // a one-off, with no stat
    //   }
    //
    //   The state is kept in the player's "Achievements" slot: written at the end of a frame that
    //   unlocked something, at most once a second for stats alone, and when the game ends.
    //
    //   The player's store mirrors it: when a store runs (at the start, or when the store changes),
    //   the store's unlocks are taken (earned on another computer) and those it lacks are sent (earned
    //   offline); later unlocks are sent at once, and a progress notice as a stat passes a step.
    //   Stats are reconciled the same way (a count made on two computers adds up), then sent with each
    //   unlock and every few seconds; what is unsent when the game ends goes at the next start.
    // =============================================================================
    class AchievementSubsystem final : public GameInstanceSubsystem
    {
        OPAAX_OBJECT(AchievementSubsystem, GameInstanceSubsystem)

    public:
        /** Seconds between two writes of the save when only stats changed. */
        static constexpr double STAT_WRITE_INTERVAL = 1.0;

        /** Seconds between two sends of the stats to the store, which asks games not to write too often. */
        static constexpr double STAT_PUSH_INTERVAL = 5.0;

        // =========================================================================
        // Subsystem
        // =========================================================================
    public:
        /** Only for a project whose Achievements.config names a schema. */
        bool ShouldCreate(const GameInstanceContext& InContext) const override;

        bool Startup() override;
        void Update(double InDeltaTime) override;
        void TearDown() override;
        void Shutdown() override;

        // =========================================================================
        // Reporting
        // =========================================================================
    public:
        /**
         * Reports a fact: the stat InId takes InValue by its kind (Sum adds it, Max and Min keep the
         * better, Latest replaces), then every achievement on it reaching its target unlocks.
         * @return False for a stat the schema does not list (logged once)
         */
        bool ReportStat(const OpaaxString& InId, Int32 InValue);

        /**
         * Unlocks InId: a one-off, or any achievement given by hand (a cheat).
         * @return False for an achievement the schema does not list (logged once); true when already unlocked
         */
        bool Unlock(const OpaaxString& InId);

        // =========================================================================
        // Queries
        // =========================================================================
    public:
        const AchievementSchema* GetSchema() const { return m_Schema.Get(); }

        bool  IsUnlocked(const OpaaxString& InId) const;
        Int32 GetStat(const OpaaxString& InId) const;

        /** Every achievement and the player's state on it, in the schema's order. */
        TDynArray<AchievementState> GetAll() const;

        /** The saved records, as the save holds them. */
        const AchievementSave& GetSave() const { return *m_Save; }

        /** Broadcast once per unlock, with the achievement's id: a game's toast. Not for unlocks taken from a store. */
        TMulticastDelegate<const OpaaxString&>& OnUnlocked() noexcept { return m_OnUnlocked; }

        /** Broadcast when a stat's value changes, with its id and value. */
        TMulticastDelegate<const OpaaxString&, Int32>& OnStatChanged() noexcept { return m_OnStatChanged; }

        // =========================================================================
        // Development
        // =========================================================================
    public:
        /** Locks InId again (an achievement), or clears it (a stat). For tests and development. */
        bool Reset(const OpaaxString& InId);

        /** Locks every achievement and clears every stat. */
        void ResetAll();

        /** Writes the save now, if anything changed since. */
        void Flush();

        /** Reads the store's unlocks and sends it what it lacks, as at the start. */
        void Sync();

        /** The store requests not answered yet. */
        Uint32 GetPendingStoreRequests() const;

        // =========================================================================
        // Internal
        // =========================================================================
    private:
        void Load();
        void Write();
        void RegisterCommands();
        nlohmann::json Describe() const;

        AchievementStatRecord& FindOrAddStat(const OpaaxString& InId);
        AchievementRecord&     FindOrAddAchievement(const OpaaxString& InId);
        const AchievementStatRecord* FindStatRecord(const OpaaxString& InId) const;
        const AchievementRecord*     FindAchievementRecord(const OpaaxString& InId) const;

        /** Unlocks InDefinition (its record not unlocked yet): saved, broadcast. */
        void UnlockNow(const AchievementDefinition& InDefinition);

        /** Logs InId once as unknown to the schema. */
        void WarnUnknown(const char* InWhat, const OpaaxString& InId);

        // The store mirror
        OpaaxString StoreName(const AchievementDefinition& InDefinition) const;
        bool        HasStoreAchievements() const;
        void        OnStoreAchievements(EOnlineResult InResult, const TDynArray<OnlineAchievement>& InList);
        void        Push(const AchievementDefinition& InDefinition);
        bool        HasStoreStats() const;
        OpaaxString StatStoreName(const StatDefinition& InDefinition) const;
        void        OnStoreStats(EOnlineResult InResult, const TDynArray<OnlineStat>& InStats);
        void        PushStats();
        void        Track(OnlineRequestId InRequest);

        TAssetHandle<AchievementSchema>   m_Schema;
        TStrongObjectPtr<AchievementSave> m_Save;

        /** The file could not be read (Corrupt, NewerVersion): the state lives in memory, never written over it. */
        bool m_bReadOnly = false;

        bool   m_bDirty          = false;
        bool   m_bUnlockedSince  = false;   // an unlock waits to be written: at the frame's end
        double m_SinceWrite      = 0.0;

        TDynArray<OpaaxString> m_Warned;

        /** The store last synced with: a change (online.use, a store started late) syncs again. */
        EOnlineBackend            m_SyncedStore = EOnlineBackend::None;
        TDynArray<OnlineRequestId> m_Requests;

        bool   m_bStatsUnsent    = false;   // a stat changed since the store last took the stats
        bool   m_bStatsInFlight  = false;   // one write at a time: a count's delta is counted from the last one taken
        double m_SinceStatPush   = 0.0;

        TMulticastDelegate<const OpaaxString&>        m_OnUnlocked;
        TMulticastDelegate<const OpaaxString&, Int32> m_OnStatChanged;

        TDynArray<CommandHandle> m_Commands;
    };
}
