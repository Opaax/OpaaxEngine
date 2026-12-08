#pragma once

#include "Commands/CommandHandle.h"
#include "Core/Events/Delegate.h"
#include "Core/Events/DelegateHandle.h"
#include "Core/Log/Logger.h"
#include "Core/OpaaxTypes.h"
#include "Engine/GameInstance/GameInstanceSubsystem.h"
#include "Screenshots/Config/ScreenshotsConfigData.h"
#include "Screenshots/ScreenshotTypes.h"

namespace Opaax
{
    OPAAX_LOG_CATEGORY(Screenshots);

    // =============================================================================
    // ScreenshotSubsystem — the player's screenshots. A shot (the config's key, the store's key when
    //   taken over, TakeScreenshot) reads the frame at its content's point, goes to the store's
    //   screenshot library tagged with where it was taken and who is in it, and is saved as a PNG in
    //   the player's folder when no library keeps it (Screenshots.config). The tags are asked when the
    //   shot is taken: the level's name, then SetLocation, then the OnScreenshotInfo listeners, then
    //   the request's own. The conversion and the file are written off the main thread. Off in the
    //   editor. What is unanswered when the game ends is dropped.
    // =============================================================================
    class ScreenshotSubsystem final : public GameInstanceSubsystem
    {
        OPAAX_OBJECT(ScreenshotSubsystem, GameInstanceSubsystem)

        // =============================================================================
        // Shots
        // =============================================================================
    public:
        /**
         * Takes a shot of this frame.
         * @param InDone Once the shot is in the library or the file, or failed; may be empty
         */
        void TakeScreenshot(const ScreenshotRequest& InRequest, FOnScreenshotTaken InDone = {});

        /** What a key press takes (the game's key, the store's when taken over): a photo mode sets WorldOnly. */
        void               SetDefaultContent(EScreenshotContent InContent) noexcept { m_DefaultContent = InContent; }
        EScreenshotContent GetDefaultContent() const noexcept { return m_DefaultContent; }

        /** Fills a shot's tags when it is taken, after the level's name: each listener fills or overrides. */
        TMulticastDelegate<ScreenshotInfo&>& OnScreenshotInfo() noexcept { return m_OnScreenshotInfo; }

        /** A location kept for every shot until cleared (empty), for a game that just names its areas. */
        void               SetLocation(const OpaaxString& InLocation) { m_Location = InLocation; }
        const OpaaxString& GetLocation() const noexcept { return m_Location; }

        /** The PNGs' folder, absolute. */
        OpaaxString GetFolder() const;

        /** True outside the editor: shots can be taken. */
        bool IsEnabled() const noexcept { return m_bEnabled; }

        /** True while the config's key takes shots (set, and the store has no key of its own). */
        bool IsOwnKeyOn() const;

        /** Shots answered since the game started, and the last one's result. */
        Uint32                  GetAnsweredCount() const noexcept { return m_Answered; }
        const ScreenshotResult& GetLastResult() const noexcept { return m_LastResult; }

        /** Shots not answered yet. */
        Uint32 GetPendingCount() const noexcept { return static_cast<Uint32>(m_Pending.size()); }

        /**
         * Applies InConfig, on (bInEnabled) or off: the store's key taken over or let go. Startup calls it
         * with Screenshots.config and whether this is a game's own window; a test gives its own.
         */
        void Configure(const ScreenshotsConfigData& InConfig, bool bInEnabled);

        // =============================================================================
        // Override
        // =============================================================================
        //~Begin Subsystem interface
    public:
        bool Startup() override;
        void Update(double InDeltaTime) override;
        void Shutdown() override;
        //~End Subsystem interface

        // =============================================================================
        // Internal
        // =============================================================================
    private:
        struct PendingShot;

        /** The tags for a shot taken now, InOver last. */
        ScreenshotInfo BuildInfo(const ScreenshotInfo& InOver);

        /** The frame was read: converts (and writes) it off the main thread. */
        void OnFrameRead(const TSharedPtr<PendingShot>& InShot, const TDynArray<Uint8>& InRGBA, Uint32 InWidth, Uint32 InHeight);

        /** Sends the converted shot to the library, or ends it. */
        void SendToLibrary(const TSharedPtr<PendingShot>& InShot);

        /** Writes the PNG off the main thread, then ends the shot. */
        void WriteFileThenFinish(const TSharedPtr<PendingShot>& InShot);

        /** Logs what became of the shot, forgets it and answers. */
        void Finish(const TSharedPtr<PendingShot>& InShot);

        /** A free file name in the folder, kept from other shots in flight. Empty when none. */
        OpaaxString ReserveFile();

        /** Stops listening to the store and gives its key back. */
        void Unhook();

        /** A shot the store took itself: tagged as one of the game's. */
        void OnStoreShot(const OnlineScreenshotId& InId);

        void RegisterCommands();

        // =============================================================================
        // Members
        // =============================================================================
    private:
        ScreenshotsConfigData m_Config;
        bool                  m_bEnabled       = false;
        bool                  m_bHookedStore   = false;
        EScreenshotContent    m_DefaultContent = EScreenshotContent::WithUI;
        OpaaxString           m_Location;

        TMulticastDelegate<ScreenshotInfo&> m_OnScreenshotInfo;

        TDynArray<TSharedPtr<PendingShot>> m_Pending;
        Uint32                             m_Answered = 0;
        ScreenshotResult                   m_LastResult;

        /** File names of shots being written, so two in the same second do not share one. */
        TDynArray<OpaaxString> m_FilesInFlight;

        DelegateHandle           m_RequestedHandle;
        DelegateHandle           m_TakenHandle;
        TDynArray<CommandHandle> m_Commands;
    };
}
