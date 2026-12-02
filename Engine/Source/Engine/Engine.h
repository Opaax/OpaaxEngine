#pragma once

#include <Application/Services/IEngine.h>
#include <Engine/Subsystems/EngineSubsystem.h>
#include "Application/Services/IJobSystem.h"
#include "Core/Maths/MathsStatics.h"
#include "Core/Time/DateSource.h"
#include "Renderer/RendererManager.h"
#include "Engine/FrameClock.h"
#include "Engine/FrameLimiter.h"
#include "Engine/FramePacer.h"
#include "Core/Events/EventBus.h"
#include "Engine/Registries/EngineRegistries.h"

namespace Opaax
{
    class IPlatform;
    class IPaths;
    class IOnlineServices;
    class CameraManager;
    class Config_Engine;
    class Config_Tags;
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
        /** The frame clock's time: the paced time while paced (SetFramePacing), else the platform's. */
        double ClockTime() const;

        /** Engine.config changed: applies Time.FixedRate to the clock from the next step, and the refresh. */
        void HandleEngineConfigChanged();

        /** Tags.config into the tag registry. */
        void HandleTagsConfigChanged();

        /**
         * The refresh the frame clock snaps deltas to: a pacing's rate, else the window's screen with
         * vsync on; none with Time.bSnapToRefresh off. Logged when it changes. Reads the screen's stated
         * rate for the frame cap too.
         */
        void ApplyRefresh();

        /**
         * Holds this frame under Window.MaxFrameRate before its present: the swap interval when the cap
         * divides the screen's rate, else a wait. Only while a game runs, not paced.
         */
        void LimitFrameRate();

        /** The refresh vsync presents on, in seconds, as the screen states it; 0 without vsync or a screen. */
        double GetVSyncInterval() const;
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
        const FramePacing& GetFramePacing() const override { return m_Pacer.GetPacing(); }
        DateSource&        GetDates() override { return m_Dates; }
        const FrameClock&   GetFrameClock() const override { return m_Clock; }
        const FrameLimiter& GetFrameLimiter() const override { return m_FrameLimiter; }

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
        bool                        CaptureFrame(const OpaaxString& InPngPath) override;
        bool                        ReadFrame(TDynArray<Uint8>& OutRGBA, Uint32& OutWidth, Uint32& OutHeight) override;
        RendererInfo                GetRendererInfo() const override;
        TUniquePtr<IFramebuffer>    CreateFramebuffer(const FramebufferSpec& InSpec) override;
        TUniquePtr<ITexture2D>      CreateTexture(const TextureDesc& InDesc, const void* InPixels) override;
        TUniquePtr<IFramebuffer>    CreateTextureTarget(ITexture2D& InTexture) override;
        Uint32                      PaintTexture(const RuntimeTexture& InTarget, const TDynArray<PaintStamp>& InStamps,
                                                 EPaintMode InMode) override;
        void                        ClearTexture(const RuntimeTexture& InTarget, const TextureRegion& InRegion,
                                                 const Vector4F& InPremultipliedColor) override;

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

        // Frame deltas and fixed steps (Time.FixedRate, 60 a second until the config is read)
        FrameClock m_Clock{ D60_HZ };

        /** Read at Startup, followed on change. Not owned. */
        Config_Engine* m_EngineConfig = nullptr;
        Config_Tags*   m_TagsConfig   = nullptr;

        /** The refresh interval given to the clock (ApplyRefresh); 0 for none. */
        double m_SnappedInterval = 0.0;

        /** The window's screen's stated refresh rate, read with the refresh (ApplyRefresh); 0 when unknown. */
        Uint32 m_ScreenHertz = 0;

        // A paced run's frames (SetFramePacing), and the time they add up to.
        FramePacer m_Pacer;
        double     m_PacedTime = 0.0;

        // The UI's dates: the wall clock, or a date pinned by time.date.
        DateSource m_Dates;

        // Window.MaxFrameRate (0: none), and how it holds the frames; whether its fallback was logged.
        Uint32       m_MaxFrameRate = 0;
        FrameLimiter m_FrameLimiter;
        bool         m_bLoggedUnheld = false;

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
