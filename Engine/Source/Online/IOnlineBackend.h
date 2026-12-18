#pragma once

#include "Core/OpaaxTypes.h"
#include "Core/String/OpaaxString.hpp"
#include "Online/OnlineTypes.h"

namespace Opaax
{
    // =============================================================================
    // Callbacks a backend answers through. A backend may call them inside the call or at a later Pump;
    //   OnlineServices delivers them to the game at its own next Pump either way.
    // =============================================================================
    using FOnOnlineDone        = TFunction<void(EOnlineResult)>;
    using FOnLeaderboardFound  = TFunction<void(EOnlineResult, const OnlineLeaderboardHandle&)>;
    using FOnScoreUploaded     = TFunction<void(EOnlineResult, const ScoreUploadResult&)>;
    using FOnEntries           = TFunction<void(EOnlineResult, const TDynArray<LeaderboardEntry>&)>;
    using FOnFile              = TFunction<void(EOnlineResult, const TDynArray<Uint8>&)>;
    using FOnAchievements      = TFunction<void(EOnlineResult, const TDynArray<OnlineAchievement>&)>;
    using FOnStats             = TFunction<void(EOnlineResult, const TDynArray<OnlineStat>&)>;
    using FOnScreenshotAdded   = TFunction<void(EOnlineResult, const OnlineScreenshotId&)>;

    // =============================================================================
    // Feature interfaces — what a store can do, one interface per feature. A backend gives the ones
    //   its store has; for the others the services answer Unsupported. Called on the main thread only.
    // =============================================================================

    /** The signed-in player, other players' names, the friends list. */
    class IOnlineIdentity
    {
    public:
        virtual ~IOnlineIdentity() = default;

        virtual OnlinePlayer GetLocalPlayer() const = 0;

        /** InId's name, empty while the store has not said. */
        virtual OpaaxString GetPlayerName(const OnlinePlayerId& InId) const = 0;

        /** Asks the store for names it does not know yet; Ok once they are known. */
        virtual void RequestPlayerNames(const TDynArray<OnlinePlayerId>& InIds, FOnOnlineDone InDone) = 0;

        virtual TDynArray<OnlinePlayerId> GetFriends() const = 0;
    };

    /** Leaderboards: found by their definition, scores kept at the player's best. */
    class IOnlineLeaderboards
    {
    public:
        virtual ~IOnlineLeaderboards() = default;

        /** The store's leaderboard for InDefinition, made if the store makes them at run time. */
        virtual void FindLeaderboard(const LeaderboardDefinition& InDefinition, FOnLeaderboardFound InDone) = 0;

        /** Uploads InScore, keeping the player's best by the board's sort. */
        virtual void UploadScore(const OnlineLeaderboardHandle& InBoard, Int32 InScore, const TDynArray<Int32>& InDetails,
                                 FOnScoreUploaded InDone) = 0;

        /** The entries of InRange (see ELeaderboardRange for First and Last). */
        virtual void DownloadEntries(const OnlineLeaderboardHandle& InBoard, ELeaderboardRange InRange, Int32 InFirst,
                                     Int32 InLast, FOnEntries InDone) = 0;

        /** The entries of these players (those who have one), with their ranks on the whole board. */
        virtual void DownloadEntriesForPlayers(const OnlineLeaderboardHandle& InBoard, const TDynArray<OnlinePlayerId>& InPlayers,
                                               FOnEntries InDone) = 0;
    };

    /** A file on a leaderboard entry: bytes the game alone reads (a ghost, a replay, a level, a picture). */
    class IOnlineFiles
    {
    public:
        virtual ~IOnlineFiles() = default;

        /** Attaches InBytes to the player's entry on InBoard, replacing its file. */
        virtual void AttachFile(const OnlineLeaderboardHandle& InBoard, const TDynArray<Uint8>& InBytes, FOnOnlineDone InDone) = 0;

        virtual void DownloadFile(const OnlineFileId& InFile, FOnFile InDone) = 0;
    };

    /** The player's achievements. */
    class IOnlineAchievements
    {
    public:
        virtual ~IOnlineAchievements() = default;

        virtual void Unlock(const OpaaxString& InName, FOnOnlineDone InDone) = 0;

        /** Shows the store's progress notice (InCurrent of InMax); unlocking stays the game's call. */
        virtual void IndicateProgress(const OpaaxString& InName, Uint32 InCurrent, Uint32 InMax, FOnOnlineDone InDone) = 0;

        virtual void GetAchievements(FOnAchievements InDone) = 0;

        /** Locks InName again. For development and tests: a shipped game never calls it. */
        virtual void Clear(const OpaaxString& InName, FOnOnlineDone InDone) = 0;
    };

    /** The player's stats. */
    class IOnlineStats
    {
    public:
        virtual ~IOnlineStats() = default;

        /** Sends these values together; the store keeps them (Steam: one StoreStats). */
        virtual void WriteStats(const TDynArray<OnlineStatWrite>& InWrites, FOnOnlineDone InDone) = 0;

        /** The store's values of InNames; a name it has no value for comes with bSet false. */
        virtual void ReadStats(const TDynArray<OpaaxString>& InNames, FOnStats InDone) = 0;

        /** Clears InNames on the store. For development and tests: a shipped game never calls it. */
        virtual void ResetStats(const TDynArray<OpaaxString>& InNames, FOnOnlineDone InDone) = 0;
    };

    /** The store's overlay. Its opening and closing come through the backend's listener. */
    class IOnlineOverlay
    {
    public:
        virtual ~IOnlineOverlay() = default;

        virtual bool IsActive() const = 0;

        /** Opens InPage (InPlayer for a profile). False when the store cannot show it now. */
        virtual bool Open(EOverlayPage InPage, const OnlinePlayerId& InPlayer) = 0;
    };

    /**
     * The store's screenshot library. Its key and the shots it takes itself come through the backend's
     * listener (ScreenshotRequested, ScreenshotTakenByStore).
     */
    class IOnlineScreenshots
    {
    public:
        virtual ~IOnlineScreenshots() = default;

        /** Adds InImage to the library, tagged with InInfo once the store has it. Ok with the shot's id. */
        virtual void Add(const ScreenshotImage& InImage, const ScreenshotInfo& InInfo, FOnScreenshotAdded InDone) = 0;

        /**
         * True: the store's key asks the game (ScreenshotRequested). False: the store takes its own shot.
         * @return False when the store has no key
         */
        virtual bool SetGameTakesScreenshots(bool bInGameTakes) = 0;

        /** Takes a shot as the store's key does. False when the store cannot now. */
        virtual bool Trigger() = 0;

        /** Tags a shot the store took itself. */
        virtual void Tag(const OnlineScreenshotId& InId, const ScreenshotInfo& InInfo, FOnOnlineDone InDone) = 0;
    };

    // =============================================================================
    // OnlineBackendListener — what a backend tells its owner without being asked (OnlineServices sets it).
    //   An empty function hears nothing.
    // =============================================================================
    struct OnlineBackendListener
    {
        /** The overlay opened (true) or closed. */
        TFunction<void(bool)> OverlayChanged;

        /** The store's screenshot key was pressed while the game takes the shots. */
        TFunction<void()> ScreenshotRequested;

        /** The store took a shot itself (its key, its overlay): the game may tag it. */
        TFunction<void(const OnlineScreenshotId&)> ScreenshotTakenByStore;
    };

    // =============================================================================
    // IOnlineBackend — one store. Made by OnlineAPI, owned by OnlineServices, used on the main thread.
    // =============================================================================
    class IOnlineBackend
    {
    public:
        virtual ~IOnlineBackend() = default;

        virtual EOnlineBackend     GetType() const noexcept = 0;
        virtual OnlineCapabilities GetCapabilities() const = 0;

        /** Runs the store's callbacks. Once a frame, from OnlineServices::Pump. */
        virtual void Pump() {}

        /** Stops the store. Nothing is called on the backend after. */
        virtual void Shutdown() {}

        // The features this store has; null for the others.
        virtual IOnlineIdentity*     GetIdentity()     { return nullptr; }
        virtual IOnlineLeaderboards* GetLeaderboards() { return nullptr; }
        virtual IOnlineFiles*        GetFiles()        { return nullptr; }
        virtual IOnlineAchievements* GetAchievements() { return nullptr; }
        virtual IOnlineStats*        GetStats()        { return nullptr; }
        virtual IOnlineOverlay*      GetOverlay()      { return nullptr; }
        virtual IOnlineScreenshots*  GetScreenshots()  { return nullptr; }

        /** Who hears the backend's events (OnlineServices). */
        void SetListener(OnlineBackendListener InListener) { m_Listener = Move(InListener); }

    protected:
        /** Called by a backend when its overlay opens (true) or closes. */
        void NotifyOverlayChanged(const bool bInActive) const
        {
            if (m_Listener.OverlayChanged)
            {
                m_Listener.OverlayChanged(bInActive);
            }
        }

        /** Called by a backend when its screenshot key asks the game for a shot. */
        void NotifyScreenshotRequested() const
        {
            if (m_Listener.ScreenshotRequested)
            {
                m_Listener.ScreenshotRequested();
            }
        }

        /** Called by a backend when it took a shot itself. */
        void NotifyScreenshotTakenByStore(const OnlineScreenshotId& InId) const
        {
            if (m_Listener.ScreenshotTakenByStore)
            {
                m_Listener.ScreenshotTakenByStore(InId);
            }
        }

    private:
        OnlineBackendListener m_Listener;
    };
}
