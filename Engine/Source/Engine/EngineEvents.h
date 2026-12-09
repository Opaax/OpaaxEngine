#pragma once

namespace Opaax
{
    // =============================================================================
    // Engine lifetime events (EventBus). Published immediately, never enqueued:
    // the queue is no longer flushed during teardown.
    // =============================================================================

    /**
     * Every engine subsystem has started. No world exists yet (use WorldCreated for that).
     */
    struct EngineStarted {};

    /**
     * The frame loop stopped and the engine is about to shut down. Everything is still alive.
     */
    struct EngineTearingDown {};

    /**
     * A level change was requested (IEngine::RequestOpenLevel); it happens at the start of the
     * next frame. The old world is still active. Use it to show a loading screen.
     */
    struct LevelLoadRequested {};

    /** The level change is done: the new world is active and the old one is gone. */
    struct LevelLoadFinished {};

    /**
     * The splash screens ended, shown or skipped (Docs/Splash.md). The game host opens the startup
     * level; the splash's black stays up until it is ready.
     */
    struct SplashFinished {};

    /**
     * Gameplay asked to quit (Behaviour::QuitGame). Queued, so it arrives at the start of the next
     * frame, outside any world update. The game host closes its window; the editor stops Play instead.
     */
    struct QuitGameRequested {};
}
