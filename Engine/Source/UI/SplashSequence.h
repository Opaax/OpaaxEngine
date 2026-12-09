#pragma once

#include "Core/OpaaxTypes.h"
#include "Core/String/OpaaxString.hpp"

namespace Opaax
{
    class  CommandLine;
    struct SplashScreenSettings;

    /** One logo screen to show: from Engine.config Splash.Screens (Docs/Splash.md). */
    struct SplashScreenEntry
    {
        OpaaxString Screen;             // .opaaxui, the game's ("UI/...") or the engine's ("/Engine/UI/...")
        float       Seconds    = 0.f;   // time up once shown, before it hides
        bool        bSkippable = true;  // false: a press does not skip this screen
    };

    /**
     * The config's screens to show, in order. One without a screen or a time above 0 is left out,
     * and said in OutProblems.
     */
    TDynArray<SplashScreenEntry> MakeSplashEntries(const TDynArray<SplashScreenSettings>& InScreens,
                                                   TDynArray<OpaaxString>& OutProblems);

    /**
     * Why the splash does not play when a game starts, or empty when it plays. In order: the engine
     * config lists no screen, --nosplash / --novid / -novid, a script runs the game (bInScripted), the
     * player's Splash.bSkip.
     */
    OpaaxString ChooseSplashSkipReason(const CommandLine& InLine, bool bInHasScreens, bool bInScripted,
                                       bool bInSkipSetting);

    enum class ESplashPhase : Uint8
    {
        Idle,       // not started
        Showing,    // the current screen is up, for its seconds
        Hiding,     // the current screen plays its Hide tweens
        Done        // every screen shown, or skipped
    };

    /** What the canvas does after a Tick. */
    enum class ESplashAction : Uint8
    {
        None,
        ShowScreen,     // show GetCurrent()
        HideScreen,     // Hide() the screen up
        Finished        // the splash is over
    };

    // =============================================================================
    // SplashSequence — the splash's order and timing, without the canvas: which screen is up, when
    //   it hides, when the next one comes, what a press skips (Docs/Splash.md). Times are in seconds.
    // =============================================================================
    class SplashSequence
    {
    public:
        /** Presses before this time from the start do nothing (a key held from the launcher). */
        static constexpr float SKIP_GRACE_SECONDS = 0.3f;

        /** A screen still hiding this long after its Hide is taken down (a looping Hide tween). */
        static constexpr float HIDE_CAP_SECONDS = 2.f;

        /**
         * Starts at the first screen, shown at once (ShowScreen is not returned for it).
         * @return False when there is nothing to show: Done at once.
         */
        bool Start(TDynArray<SplashScreenEntry> InEntries);

        /**
         * Advances by InDeltaSeconds. bInPressed: a key or button went down this frame.
         * bInHideEnded: the screen up finished hiding (read while Hiding).
         */
        ESplashAction Tick(float InDeltaSeconds, bool bInPressed, bool bInHideEnded);

        ESplashPhase GetPhase() const noexcept { return m_Phase; }
        bool         IsUp() const noexcept { return m_Phase == ESplashPhase::Showing || m_Phase == ESplashPhase::Hiding; }

        /** The screen up, or null when none is. */
        const SplashScreenEntry* GetCurrent() const noexcept;
        Uint64 GetIndex() const noexcept { return m_Index; }
        Uint64 GetCount() const noexcept { return m_Entries.size(); }

        /** Time the screen up has been shown, its hide included. */
        float GetScreenElapsed() const noexcept { return m_ScreenElapsed; }

        /** Whether a press cut the splash short. */
        bool WasSkipped() const noexcept { return m_bSkipRequested; }

    private:
        ESplashAction BeginHide();
        ESplashAction Advance();

        TDynArray<SplashScreenEntry> m_Entries;
        ESplashPhase m_Phase          = ESplashPhase::Idle;
        Uint64       m_Index          = 0;
        float        m_TotalElapsed   = 0.f;
        float        m_ScreenElapsed  = 0.f;
        float        m_HideElapsed    = 0.f;
        bool         m_bSkipRequested = false;
    };
}
