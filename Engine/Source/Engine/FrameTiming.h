#pragma once

#include "Core/OpaaxTypes.h"
#include "Engine/FrameClock.h"
#include "Engine/FrameLimiter.h"
#include "Engine/FramePacer.h"

namespace Opaax
{
    class IPlatform;
    class RendererManager;
    struct TimeSettings;

    // =============================================================================
    // FrameTiming — the time of the engine's frames: the clock that gives deltas and fixed steps, a
    //   test's pacing that replaces the platform's clock, the snap of deltas to the screen's refresh,
    //   and the frame cap held before each present. The engine owns one and runs it each frame; the
    //   renderer says whether vsync is on and what the screen's rate is (it owns the swap).
    // =============================================================================
    class FrameTiming
    {
    public:
        explicit FrameTiming(double InFixedDelta) : m_Clock(InFixedDelta) {}

        /** What the frames read the time from and present through. Either may be null (a bare engine). */
        void Bind(IPlatform* InPlatform, RendererManager* InRenderer) noexcept;

        /**
         * Time.FixedRate, Time.MaxStepsPerFrame, Time.bSnapToRefresh and Window.MaxFrameRate, from the
         * next step. Logged when they change.
         */
        void ApplySettings(const TimeSettings& InTime, Uint32 InMaxFrameRate);

        /**
         * Gives the frames the time of InPacing instead of the platform's clock, from the next frame. An
         * inactive pacing gives the clock back. Vsync is off while paced.
         */
        void SetPacing(const FramePacing& InPacing);
        const FramePacing& GetPacing() const noexcept { return m_Pacer.GetPacing(); }

        /**
         * The refresh the clock snaps deltas to: a pacing's rate, else the screen's with vsync on; none
         * with Time.bSnapToRefresh off. Logged when it changes. Reads the screen's stated rate for the
         * frame cap too.
         */
        void ApplyRefresh();

        /** The next frame counts from now (time spent loading is not simulated). */
        void Restart() noexcept;

        /** Starts a frame at InTimeScale (the world's): advances a pacing, then gives the frame's delta. */
        double BeginFrame(double InTimeScale);

        /**
         * Holds the frame under Window.MaxFrameRate before its present: the swap interval when the cap
         * divides the screen's rate, else a wait. Only while bInCapped (a game runs), never while paced.
         */
        void HoldFrame(bool bInCapped);

        /** The frame was presented: the cap counts the next one from now. */
        void OnPresented();

        FrameClock&         GetClock() noexcept { return m_Clock; }
        const FrameClock&   GetClock() const noexcept { return m_Clock; }
        const FrameLimiter& GetLimiter() const noexcept { return m_Limiter; }

    private:
        /** The paced time while paced, else the platform's. */
        double Now() const;

        /** The refresh vsync presents on, in seconds, as the screen states it; 0 without vsync or a screen. */
        double GetVSyncInterval() const;

        IPlatform*       m_Platform = nullptr;
        RendererManager* m_Renderer = nullptr;

        FrameClock m_Clock;

        // A paced run's frames, and the time they add up to.
        FramePacer m_Pacer;
        double     m_PacedTime = 0.0;

        bool   m_bSnapToRefresh  = true;
        double m_SnappedInterval = 0.0;   // given to the clock; 0 for none
        Uint32 m_ScreenHertz     = 0;     // the screen's stated rate, read with the refresh; 0 when unknown

        // Window.MaxFrameRate (0: none), how it holds the frames, and whether its fallback was logged.
        Uint32       m_MaxFrameRate  = 0;
        FrameLimiter m_Limiter;
        bool         m_bLoggedUnheld = false;
    };
}
