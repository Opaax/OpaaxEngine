#pragma once

#include <Application/Services/IEngine.h>
#include <Engine/Subsystems/EngineSubsystem.h>
#include "Application/Services/IJobSystem.h"
#include "Core/Maths/MathsStatics.h"
#include "Renderer/RendererManager.h"
#include "Engine/FrameTiming.h"
#include "Core/Events/EventBus.h"
#include "Engine/Registries/EngineRegistries.h"

namespace Opaax
{
    class IPlatform;
    class IPaths;
    class IOnlineServices;
    class CameraManager;
    class Config_Engine;
    class Config_Input;
    class Config_Tags;
    class Config_Renderer;
    class ResourceManager;
    class AudioManager;
    class EngineEventBus;
    class WorldManager;
    class GameInstanceManager;
    class World;
    class IFramebuffer;
    class IRenderTarget;
    struct FramebufferSpec;
    class LevelAsset;

    template<typename T>
    class TAssetHandle;

    // =============================================================================
    // Engine — the concrete IEngine. Owns the engine subsystems and runs the frame.
    // Provided last to the service locator, so it shuts down first (before the window).
    // =============================================================================
    class Engine final : public IEngine
    {
        // =============================================================================
        // CTORS - DTORS
        // =============================================================================
    public:
        Engine();
        ~Engine() override;

        // =============================================================================
        // Copy - Move Delete
        // =============================================================================
        Engine(const Engine&)            = delete;
        Engine& operator=(const Engine&) = delete;
        Engine(Engine&&)                 = delete;
        Engine& operator=(Engine&&)      = delete;
        
        // =============================================================================
        // Function
        // =============================================================================
        // =============================================================================
        // Native Engine
    private:
        /** @return True if not started yet and the world is not null */
        bool CanFinishStartup();
    
        /**
         * Registers every self-registered type (OPAAX_REGISTER_* macros) of the engine and the game
         * modules: components, behaviours, subsystems, resource formats, widgets, mover modes.
         */
        void RegisterTypes();

        /** Registers the default engine subsystems. */
        void RegisterNativeSubsystems();
        
        /** Caches frequently used subsystems. */
        void CacheSubsystems();
        /** Caches frequently used app services. */
        void CacheAppServices();
        // End Native Engine
        // =============================================================================
        
        // =============================================================================
        // Startup
    private:
        /**
         * Loads the level named by InSpec, before the world is created.
         * @return An empty handle for an empty path (no warning) or a missing level (warning)
         */
        TAssetHandle<LevelAsset> ResolveLevel(const OpaaxString& InAssetRelPath) const;

        /** Opens the level requested by RequestOpenLevel, at the start of the frame. */
        void ResolvePendingLevel();

        /** Takes the player's settings off the configs, when StartGame put them on. */
        void ReleaseUserSettings();
        // End Startup
        // =============================================================================

        // =============================================================================
        // Time
    private:
        /** Engine.config changed: gives the frame timing its Time settings and Window.MaxFrameRate. */
        void HandleEngineConfigChanged();

        /** Tags.config into the tag registry. */
        void HandleTagsConfigChanged();

        /** Input.config to the input manager. */
        void HandleInputConfigChanged();
        // End Time
        // =============================================================================

        // =============================================================================
        // World event bridge
    private:
        void BindToWorldMgrEvents();
        void UnbindFromWorldMgrEvents();
        void HandleWorldCreated(World* InWorld);
        void HandleWorldDestroyed(World* InWorld);
        void HandleActiveWorldChanged(World* InOldWorld, World* InNewWorld);
        // End World event bridge
        // =============================================================================
        
        
        // =============================================================================
        // Override
        // =============================================================================
        
        //~Begin IAppService interface
    public:
        void OnShutdown() override;
        //~End IAppService interface
        
        //~Begin IEngine interface
    public:
        //Life cycle
        bool    Startup() override;
        bool    StartGame() override;
        bool    EndGame() override;
        World*  FinishStartup(const WorldSpec& InSpec) override;
        World*  OpenLevel(const WorldSpec& InSpec) override;
        void    RequestOpenLevel(const WorldSpec& InSpec) override;
        void    Loop() override;
        void    TearDown() override;
        void    Shutdown() override;

        //Time
        void               SetFramePacing(const FramePacing& InPacing) override;
        const FramePacing& GetFramePacing() const override { return m_Timing.GetPacing(); }
        const FrameClock&   GetFrameClock() const override { return m_Timing.GetClock(); }
        const FrameLimiter& GetFrameLimiter() const override { return m_Timing.GetLimiter(); }

        //Tick
        void Update(double InDeltaTime) override;
        void FixedUpdate(double InFixedDeltaTime) override;
        void Render(double InAlphaPhysicStep) override;
        
        //Render
        void                        PresentBackbuffer() override;
        void                        SubmitRenderView(IRenderTarget& InTarget, const CameraView& InView,
                                                     bool bInDrawOverlays, World* InSource = nullptr,
                                                     bool bInDrawUI = false) override;
        void                        SubmitWorldView(IRenderTarget& InTarget, bool bInDrawOverlays,
                                                    World* InSource = nullptr, bool bInDrawUI = false) override;
        void                        SubmitCameraView(IRenderTarget& InTarget, EntityID InCamera, bool bInDrawOverlays,
                                                     CameraView* OutDrawnView = nullptr,
                                                     World* InSource = nullptr) override;
        Uint64                      AddBeforeDraw(TFunction<void(TOptional<float>)> InHook) override;
        void                        RemoveBeforeDraw(Uint64 InHandle) override;
        void                        SubmitUICanvas(UICanvas& InCanvas, IRenderTarget* InTarget = nullptr,
                                                   const CameraView* InView = nullptr, Int32 InLayer = 0) override;
        RendererInfo                GetRendererInfo() const override;

        //Getters
        EngineRegistries&   GetRegistries()     override { return m_Registries; }
        ResourceManager&    GetResources()      override;
        EngineEventBus&     GetEngineEventBus() override;
        WorldManager&       GetWorldManager()   override;
        GameInstanceManager& GetGameInstances() override;
        DebugDraw&          GetDebugDraw()      override;
        InputManager&       GetInput()          override;
        AudioManager&       GetAudio()          override;
        CameraManager*      GetCameras()        override { return m_CameraManager; }
        RendererManager*    GetRenderer()       override { return m_RendererManager; }
        //~End IEngine interface

        // =============================================================================
        // Members
        // =============================================================================
    private:
        // App system
        IJobSystem* m_JobSystem = nullptr;
        IPlatform*  m_Platform  = nullptr;
        IPaths*     m_Paths     = nullptr;
        IOnlineServices* m_Online = nullptr;

        // The frames' time: deltas, fixed steps (Time.FixedRate, 60 a second until the config is read),
        // pacing, refresh snap, frame cap.
        FrameTiming m_Timing{ D60_HZ };

        /** Read at Startup, followed on change. Not owned. */
        Config_Engine* m_EngineConfig = nullptr;
        Config_Tags*   m_TagsConfig   = nullptr;
        Config_Input*  m_InputConfig  = nullptr;
        Config_Renderer* m_RendererConfig = nullptr;   // bVSync changes the refresh snap

        //Handle Subsystem lifetime
        EngineSubsystemMgr m_Subsystems;

        // Owned here: registration state, not a subsystem's state (see EngineRegistries.h)
        EngineRegistries m_Registries;
        
        // Convenient ptrs
        EngineEventBus*     m_EngineEventBus = nullptr;
        ResourceManager*    m_Resources = nullptr;
        RendererManager*    m_RendererManager = nullptr;
        CameraManager*      m_CameraManager = nullptr;
        WorldManager*       m_WorldManager = nullptr;
        InputManager*       m_InputManager = nullptr;
        AudioManager*       m_AudioManager = nullptr;
        GameInstanceManager* m_GameInstances = nullptr;

        //Internal
        bool m_bStarted = false;

        /** StartGame put the player's settings over the configs (the editor's Play): EndGame takes them off. */
        bool m_bGameActivatedSettings = false;

        /** Level requested by RequestOpenLevel, opened at the start of the next frame. */
        WorldSpec m_PendingLevel;
        bool      m_bLevelPending = false;
    };
}
