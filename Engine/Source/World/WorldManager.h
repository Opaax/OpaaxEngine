#pragma once

#include "Core/EngineAPI.h"
#include "Core/OpaaxTypes.h"
#include "Core/String/OpaaxString.hpp"
#include "Core/Log/Logger.h"
#include "Engine/Subsystems/EngineSubsystem.h"
#include "World/World.h"
#include "World/WorldEvents.h"

namespace Opaax
{
    class AudioManager;
    class ICommandRegistry;
    class IJobSystem;
    class EngineRegistries;
    class ResourceManager;
    class EngineEventBus;
    class DebugDraw;
    class IPaths;
    struct EngineConfigData;
    class InputManager;
    class GameInstanceManager;

    inline constexpr LogCategory LogWorldManager{"WorldManager"};

    // =============================================================================
    // WorldManager — engine subsystem that owns every World. Several can coexist (edit world
    //   and its Play copy); one is active (ticked and drawn).
    //   CloneWorld makes the Play copy; the source is untouched, so Stop just re-activates it.
    //   Creates no world itself: Engine::FinishStartup creates the startup world.
    // =============================================================================
    class WorldManager final : public EngineSubsystem
    {
        OPAAX_OBJECT(WorldManager, EngineSubsystem)

        // =========================================================================
        // CTORS - DTORS
        // =========================================================================
    public:
        /**
         * @param InRegistries The engine's registries (owned by Engine), sealed at the first world.
         *                     May be null in tests.
         */
        explicit WorldManager(EngineRegistries* InRegistries = nullptr);
        ~WorldManager() override = default;

        // =========================================================================
        // Function
        // =========================================================================

        // =========================================================================
        // World Lifetime
    public:
        /**
         * Creates and owns a world. Does not activate it (call SetActiveWorld).
         * The first call seals the engine registries.
         * @param InName Its object name; its Level gets the same
         * @param InMode What the world is for (cannot change)
         */
        World* CreateWorld(OpaaxStringID InName = OPAAX_ID("World"), EWorldMode InMode = EWorldMode::Play);

        /**
         * Copies InSource into a new world (Play In Editor).
         * @param InSource The world to copy (read-only; need not be active)
         * @param InMode   What the clone is for
         * @return The clone, not activated; null without registries
         */
        World* CloneWorld(const World& InSource, EWorldMode InMode);

        void   DestroyWorld(World* InWorld);

        /**
         * Destroys every world in InMode (IEngine::EndGame destroys the Play worlds; the Edit world stays).
         * @return Number of worlds destroyed
         */
        Uint64 DestroyWorldsOfMode(EWorldMode InMode);

        /** @return Number of worlds in InMode */
        Uint64 CountWorldsOfMode(EWorldMode InMode) const noexcept;
        // End World Lifetime
        // =========================================================================

        // =========================================================================
        // Getters
    public:
        World* GetActiveWorld() const noexcept { return m_ActiveWorld; }
        bool   SetActiveWorld(World* InWorld) noexcept;

        Uint64 GetWorldCount() const noexcept { return static_cast<Uint64>(m_Worlds.size()); }

        /** The engine's registries. Null only in tests. */
        EngineRegistries* GetRegistries() const noexcept { return m_Registries; }

        // End Getters
        // =========================================================================

        // =========================================================================
        // Tick gate — Play In Editor pause / step
    public:
        /**
         * Pauses the active world's tick (editor Pause). Works for any mode.
         */
        void SetPaused(bool InPaused);
        bool IsPaused() const noexcept         { return m_bPaused; }

        /** The slowest and fastest game time scale. */
        static constexpr float MIN_TIME_SCALE = 0.05f;
        static constexpr float MAX_TIME_SCALE = 4.f;

        /**
         * The game's time for each second of real time, kept in [MIN_TIME_SCALE, MAX_TIME_SCALE]: the
         * world updates with the scaled delta and owes its fixed steps by it, each of its usual length.
         * Game instance subsystems (UI, input) keep real time. Back to 1 when the game ends.
         */
        void  SetTimeScale(float InScale) noexcept;
        float GetTimeScale() const noexcept { return m_TimeScale; }

        /**
         * Ticks one more frame, then stays paused (editor Step). Covers Update and FixedUpdate.
         */
        void RequestStep() noexcept { m_bStepRequested = true; }

        /** The most fixed steps waiting to run on a paused world. */
        static constexpr Uint32 MAX_QUEUED_STEPS = 1u << 20;

        /**
         * Runs InCount more fixed steps of the paused world, one a frame, whatever the frames' time and
         * the time scale; each frame that runs one also runs its Update, over the step's length. The
         * world is drawn on the last step. Resuming, or another active world, drops the steps not run.
         * @return False, and nothing asked, when the world is not paused or InCount is 0
         */
        bool RequestFixedSteps(Uint32 InCount) noexcept;

        /** The fixed steps asked of the paused world and not run yet. */
        Uint32 GetQueuedSteps() const noexcept { return m_QueuedSteps; }

        /** The asked steps this frame runs (decided in Update): 0 or 1. */
        Uint32 GetStepsThisFrame() const noexcept { return m_StepsThisFrame; }

        /** The length of a fixed step, seconds: an asked step's Update gets it. Given by the engine. */
        void   SetFixedDelta(double InFixedDelta) noexcept;
        double GetFixedDelta() const noexcept { return m_FixedDelta; }

        /** Whether the world ticks this frame (decided in Update). */
        bool IsTickingThisFrame() const noexcept { return m_bTickThisFrame; }

        // End Tick gate
        // =========================================================================

        // =========================================================================
        // Override
        // =========================================================================
        //~Begin Subsystem interface
    public:
        bool Startup()  override;

        /**
         * Ticks the active world's subsystems only.
         */
        void Update(double InDeltaTime) override;
        void FixedUpdate(double InFixedDeltaTime) override;

        /**
         * Presents the active world's subsystems (WorldSubsystem::Present): every frame, paused or
         * not, with the frame's real delta. Before the renderer's pass, which draws what they queue.
         */
        void Render(double InAlpha) override;

        /**
         * Destroys every world through DestroyWorld, while the event bus and its subscribers are alive.
         */
        void TearDown() override;

        void Shutdown() override;
        //~End Subsystem interface

        // =========================================================================
        // Functions
        // =========================================================================
    private:
        /**
         * Builds InWorld's context, creates the subsystems it qualifies for, and starts them.
         */
        void CreateSubsystemsFor(World& InWorld);

        // =========================================================================
        // Members
        // =========================================================================
    private:
        EngineRegistries*               m_Registries = nullptr; // owned by Engine
        TDynArray<TStrongObjectPtr<World>> m_Worlds;
        World*                          m_ActiveWorld = nullptr; // not owned
        
        ResourceManager* m_Resources = nullptr;
        EngineEventBus*  m_Events    = nullptr;
        DebugDraw*       m_Debug     = nullptr;

        // Resolves the manifest's asset-relative map paths.
        const IPaths*    m_Paths     = nullptr;

        // Engine config, given to every WorldContext (read-only).
        const EngineConfigData* m_Config = nullptr;

        // This frame's input, given to every WorldContext.
        const InputManager* m_Input = nullptr;

        // The sound mixer, given to every WorldContext.
        AudioManager* m_Audio = nullptr;

        /** The app's commands, for every world's context. */
        ICommandRegistry* m_Commands = nullptr;
        IJobSystem*       m_Jobs     = nullptr;

        // The running game, if any. Looked up per world (games come and go across Play sessions).
        GameInstanceManager* m_GameInstances = nullptr;

        
        bool m_bPaused        = false;
        float m_TimeScale     = 1.f;
        bool m_bStepRequested = false;
        bool m_bTickThisFrame = true;

        // Fixed steps asked of the paused world: waiting, and run this frame.
        Uint32 m_QueuedSteps    = 0;
        Uint32 m_StepsThisFrame = 0;
        double m_FixedDelta     = 1.0 / 60.0;

        // The frame's real delta (Update's), for the present pass.
        double m_FrameDeltaTime = 0.0;

        // =========================================================================
        // Events
        // =========================================================================
    public:
        FOnWorldCreated       OnWorldCreated;
        FOnWorldDestroyed     OnWorldDestroyed;
        FOnActiveWorldChanged OnActiveWorldChanged;
    };
}
