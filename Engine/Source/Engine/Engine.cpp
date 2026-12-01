#include "Engine/Engine.h"

#include "Core/OpaaxTypes.h"

#include "Application/OpaaxApplication.h"
#include "Core/Log/Logger.h"
#include "Application/Services/IConfigSystem.h"
#include "Application/Services/IJobSystem.h"
#include "Application/Services/IOnlineServices.h"
#include "Application/Services/IPaths.h"
#include "Application/Services/IUserSettings.h"
#include "Application/Services/IWindowManager.h"
#include "Audio/AudioManager.h"
#include "Core/Profiling/Profiler.h"
#include "Platform/IPlatform.h"
#include "Platform/Window/Window.h"

#include "Core/Image/PngWriter.h"
#include "Core/Maths/Maths.h"
#include "Core/Maths/MathsStatics.h"
#include "Engine/Config/Config_Engine.h"
#include "Engine/Tags/Config_Tags.h"
#include "Engine/EngineEvents.h"
#include "Engine/GameInstance/GameInstanceManager.h"
#include "Engine/Registries/AutoRegistration.h"
#include "Engine/Subsystems/EngineEventBus.h"
#include "Input/InputManager.h"
#include "Renderer/Camera/CameraManager.h"
#include "Renderer/RendererManager.h"
#include "Renderer/RendererInfo.h"
#include "Resources/Asset/AssetHandle.h"
#include "Resources/Asset/AssetResource.h"
#include "Resources/ResourceManager.h"
#include "RHI/Framebuffer.h"
#include "RHI/Texture.h"
#include "World/Level.h"
#include "World/Serialization/LevelAsset.h"
#include "World/WorldEvents.h"
#include "World/WorldManager.h"

namespace Opaax
{
    Engine::Engine()
    {
        RegisterTypes();
        RegisterNativeSubsystems();
    }

    Engine::~Engine()
    {
        Shutdown();
    }
    
    // =============================================================================
    // Native Engine
    // =============================================================================

    bool Engine::CanFinishStartup()
    {
        bool lReturnState = true;
        
        if (!m_bStarted)
        {
            OPAAX_ENGINE_LOG(Error, "FinishStartup called before Startup — no world created");
            lReturnState = false;
        }

        if (m_WorldManager == nullptr)
        {
            OPAAX_ENGINE_LOG(Error, "FinishStartup: no WorldManager subsystem — no world created");
            lReturnState = false;
        }
        
        return lReturnState;
    }

    void Engine::RegisterTypes()
    {
        // Every type the program registered with an OPAAX_REGISTER_* macro: the engine's and the
        // game modules'. Runs before any world exists, so the registries are still open.
        ModuleRegistrar lRegistrar;
        lRegistrar.BindEngineRegistries(m_Registries);

        // The one resource format: every asset file, whatever its class. A game adds asset classes.
        m_Registries.Resources().Register<AssetResource>(OPAAX_ID("Asset"));

        const Uint64 lCount = RunAutoRegistrations(lRegistrar);

        OPAAX_ENGINE_LOG(Trace, "Registered {} type(s): {} object class(es), {} component(s), {} resource format(s)",
                         lCount, m_Registries.ObjectClasses().Count(), m_Registries.Components().Count(),
                         m_Registries.Resources().Count());
    }

    void Engine::RegisterNativeSubsystems()
    {
        m_Subsystems.Add<EngineEventBus>();

        // Before the renderer: it shuts down after it, so the renderer can destroy what was released
        // while its device lives.
        m_Subsystems.Add<ResourceManager>();
        m_Subsystems.Add<InputManager>();

        // Before the worlds: they stop their sounds when they end, so audio shuts down after them.
        m_Subsystems.Add<AudioManager>();

        // Before WorldManager: updates run in the order added (session before worlds)
        // and teardown in reverse (worlds destroyed before the session). WorldManager renders before
        // RendererManager: what its worlds present is queued before the frame is drawn.
        m_Subsystems.Add<GameInstanceManager>(&m_Registries);
        m_Subsystems.Add<WorldManager>(&m_Registries);

        // The camera before the renderer: CameraManager sets the world's view in the render pass,
        // after the fixed steps, and the renderer draws with it.
        m_Subsystems.Add<CameraManager>();
        m_Subsystems.Add<RendererManager>();
    }
    
    void Engine::CacheSubsystems()
    {
        m_Resources       = m_Subsystems.GetSubsystem<ResourceManager>();
        m_RendererManager = m_Subsystems.GetSubsystem<RendererManager>();
        m_EngineEventBus  = m_Subsystems.GetSubsystem<EngineEventBus>();
        m_WorldManager    = m_Subsystems.GetSubsystem<WorldManager>();
        m_InputManager    = m_Subsystems.GetSubsystem<InputManager>();
        m_AudioManager    = m_Subsystems.GetSubsystem<AudioManager>();
        m_GameInstances   = m_Subsystems.GetSubsystem<GameInstanceManager>();
        m_CameraManager   = m_Subsystems.GetSubsystem<CameraManager>();
    }
    
    void Engine::CacheAppServices()
    {        
        AppServiceLocator& lServices = OpaaxApplication::GetServices();
        
        m_Platform = &lServices.Get<IPlatform>();
        if (m_Platform->IsNull())
        {
            OPAAX_ENGINE_LOG(Warn, "Platform service is a Null service");
        }
        
        m_JobSystem = &lServices.Get<IJobSystem>();
        if (m_JobSystem->IsNull())
        {
            OPAAX_ENGINE_LOG(Warn, "JobSystem service is a Null service");
        }
        
        m_Paths = &lServices.Get<IPaths>();
        if (m_Paths->IsNull())
        {
            OPAAX_ENGINE_LOG(Warn, "Paths service is a Null service");
        }

        // Its null object is a normal case (a test's app): no store, nothing to pump.
        m_Online = &lServices.Get<IOnlineServices>();

    }

    // =========================================================================
    // Startup
    // =========================================================================

    TAssetHandle<LevelAsset> Engine::ResolveLevel(const OpaaxString& InAssetRelPath) const
    {
        // The user may want to create a new world each time.
        if (InAssetRelPath.IsEmpty())
        {
            OPAAX_ENGINE_LOG(Info, "No startup level configured — booting '{}'", NULL_LEVEL_WORLD_NAME);
            return {};
        }

        if (m_Resources == nullptr)
        {
            OPAAX_ENGINE_LOG(Error, "No ResourceManager — cannot open startup level '{}'", InAssetRelPath.CStr());
            return {};
        }

        // A missing or unreadable level gives no asset.
        TAssetHandle<LevelAsset> lLevel = LoadAsset<LevelAsset>(*m_Resources, *m_Paths, InAssetRelPath);
        if (lLevel.Get() == nullptr)
        {
            // The project names a level that cannot be opened: warn, then boot an empty world.
            OPAAX_ENGINE_LOG(Warn, "Startup level '{}' could not be opened — falling back to '{}'",
                             InAssetRelPath.CStr(), NULL_LEVEL_WORLD_NAME);
        }

        return lLevel;
    }

    World* Engine::OpenLevel(const WorldSpec& InSpec)
    {
        if (m_WorldManager == nullptr)
        {
            OPAAX_ENGINE_LOG(Error, "OpenLevel: no WorldManager subsystem — no world created");
            return nullptr;
        }

        // The current world is kept until the new one is up.
        World* const lPrevious = m_WorldManager->GetActiveWorld();

        // Read the level first: the world takes its name from it.
        const TAssetHandle<LevelAsset> lLevelHandle = ResolveLevel(InSpec.LevelPath);
        const LevelAsset* const        lLevel       = lLevelHandle.Get();

        const OpaaxStringID lName = (lLevel != nullptr) ? OpaaxStringID(lLevel->GetData().Name)
                                                        : OpaaxStringID(NULL_LEVEL_WORLD_NAME);

        World* lWorld = m_WorldManager->CreateWorld(lName, InSpec.Mode);
        if (lWorld == nullptr)
        {
            return nullptr;
        }

        // Mount before activating, so OnActiveWorldChanged subscribers see the content.
        if (lLevel != nullptr && lWorld->GetLevel() != nullptr)
        {
            lWorld->GetLevel()->SetData(lLevel->GetData());

            const Level::MountResult lResult = lWorld->GetLevel()->MountAll();
            if (!lResult.IsValid())
            {
                // A half-opened level looks fine but misses content: report it.
                OPAAX_ENGINE_LOG(Error, "Level '{}' did not open cleanly ({} map(s) mounted, {} failed)",
                                 lLevel->GetData().Name.CStr(), lResult.MapsMounted, lResult.MapsFailed);
            }
        }

        m_WorldManager->SetActiveWorld(lWorld);

        // The time spent opening the level is not simulated: the next frame counts from now.
        m_Clock.Restart(ClockTime());

        OPAAX_ENGINE_LOG(Info, "World '{}' ({}) opened and activated", lName.CStr(), ToString(InSpec.Mode));

        // Destroy the old world last, so there is always an active world.
        if (lPrevious != nullptr && lPrevious != lWorld)
        {
            m_WorldManager->DestroyWorld(lPrevious);
        }

        return lWorld;
    }

    void Engine::RequestOpenLevel(const WorldSpec& InSpec)
    {
        if (m_bLevelPending)
        {
            OPAAX_ENGINE_LOG(Warn, "RequestOpenLevel: '{}' replaces the pending '{}' — last wins",
                             InSpec.LevelPath.CStr(), m_PendingLevel.LevelPath.CStr());
        }

        m_PendingLevel  = InSpec;
        m_bLevelPending = true;

        // Published now, so a loading screen can be drawn this frame.
        if (m_EngineEventBus != nullptr)
        {
            m_EngineEventBus->GetEventBus().Publish(LevelLoadRequested{});
        }

        OPAAX_ENGINE_LOG(Info, "Level '{}' requested — opens at the next frame's start", InSpec.LevelPath.CStr());
    }

    void Engine::ResolvePendingLevel()
    {
        if (!m_bLevelPending)
        {
            return;
        }

        // Clear first: a level that fails to open is not retried every frame.
        m_bLevelPending = false;
        const WorldSpec lSpec = m_PendingLevel;

        OpenLevel(lSpec);

        if (m_EngineEventBus != nullptr)
        {
            m_EngineEventBus->GetEventBus().Publish(LevelLoadFinished{});
        }
    }

    // =========================================================================
    // World
    // =========================================================================
    
    void Engine::BindToWorldMgrEvents()
    {
        if (m_WorldManager != nullptr && m_EngineEventBus != nullptr)
        {
            m_WorldManager->OnWorldCreated.AddMember(this, &Engine::HandleWorldCreated);
            m_WorldManager->OnWorldDestroyed.AddMember(this, &Engine::HandleWorldDestroyed);
            m_WorldManager->OnActiveWorldChanged.AddMember(this, &Engine::HandleActiveWorldChanged);
        }
    }

    void Engine::UnbindFromWorldMgrEvents()
    {
        if (m_WorldManager != nullptr)
        {
            m_WorldManager->OnWorldCreated.RemoveAll(this);
            m_WorldManager->OnWorldDestroyed.RemoveAll(this);
            m_WorldManager->OnActiveWorldChanged.RemoveAll(this);
        }
    }
    
    void Engine::HandleWorldCreated(World* InWorld)
    {
        m_EngineEventBus->GetEventBus().Publish(WorldCreated{InWorld});
    }

    void Engine::HandleWorldDestroyed(World* InWorld)
    {
        m_EngineEventBus->GetEventBus().Publish(WorldDestroyed{InWorld});
    }

    void Engine::HandleActiveWorldChanged(World* InOldWorld, World* InNewWorld)
    {
        m_EngineEventBus->GetEventBus().Publish(ActiveWorldChanged{InOldWorld, InNewWorld});
    }
    
    // =========================================================================
    // Overrides
    // =========================================================================
    // =========================================================================
    // IAppService
    // =========================================================================
    void Engine::OnShutdown()
    {
        Shutdown();
    }
    
    // =========================================================================
    // IEngine
    // =========================================================================
    // =========================================================================
    // Lifecycle
    // =========================================================================

    bool Engine::Startup()
    {
        if (m_bStarted)
        {
            return true;
        }

        CacheAppServices();

        m_Subsystems.StartupAll();

        CacheSubsystems();
        
        if (m_Resources != nullptr)
        {
            m_Resources->SetJobSystem(OpaaxApplication::GetAppService<IJobSystem>());
            m_Resources->SetObjectClasses(&m_Registries.ObjectClasses());
        }

        // Every config class has its config from now on, read or not: the editor lists them all.
        OpaaxApplication::GetAppService<IConfigSystem>().RegisterClasses(m_Registries.ObjectClasses());

        // The fixed rate now and whenever Engine.config changes.
        m_EngineConfig = &OpaaxApplication::GetAppService<IConfigSystem>().Get<Config_Engine>();
        m_EngineConfig->OnChanged().AddMember(this, &Engine::HandleEngineConfigChanged);
        HandleEngineConfigChanged();

        // The project's tags now and whenever Tags.config changes.
        m_TagsConfig = &OpaaxApplication::GetAppService<IConfigSystem>().Get<Config_Tags>();
        m_TagsConfig->OnChanged().AddMember(this, &Engine::HandleTagsConfigChanged);
        HandleTagsConfigChanged();
        
        BindToWorldMgrEvents();

        m_bStarted  = true;

        if (m_EngineEventBus != nullptr)
        {
            m_EngineEventBus->GetEventBus().Publish(EngineStarted{});
        }

        OPAAX_ENGINE_LOG(Info, "Engine started — {} subsystem(s)", m_Subsystems.GetSystems().size());
        return true;
    }

    bool Engine::StartGame()
    {
        if (!m_bStarted)
        {
            OPAAX_ENGINE_LOG(Error, "StartGame called before Startup — no game created");
            return false;
        }

        if (m_GameInstances == nullptr)
        {
            OPAAX_ENGINE_LOG(Error, "StartGame: no GameInstanceManager subsystem — no game created");
            return false;
        }

        // A second game is refused, with its log; the first keeps the player's settings.
        if (m_GameInstances->IsGameRunning())
        {
            return m_GameInstances->StartGame();
        }

        // The player's settings for the game's lifetime, from the slot as it is now. A game app read them
        // at boot, before its window; the editor reads them at each Play and gives them back at Stop.
        IUserSettings& lSettings = OpaaxApplication::GetAppService<IUserSettings>();
        m_bGameActivatedSettings = !lSettings.IsActive();
        if (m_bGameActivatedSettings)
        {
            lSettings.Load();
            lSettings.Activate();
        }

        if (!m_GameInstances->StartGame())
        {
            ReleaseUserSettings();
            return false;
        }
        return true;
    }

    void Engine::ReleaseUserSettings()
    {
        if (m_bGameActivatedSettings)
        {
            OpaaxApplication::GetAppService<IUserSettings>().Deactivate();
            m_bGameActivatedSettings = false;
        }
    }

    bool Engine::EndGame()
    {
        if (m_GameInstances == nullptr || !m_GameInstances->IsGameRunning())
        {
            return false;
        }

        // Worlds first: a world subsystem may point into a session subsystem.
        const Uint64 lDestroyed = (m_WorldManager != nullptr)
                                      ? m_WorldManager->DestroyWorldsOfMode(EWorldMode::Play)
                                      : 0;

        // Logged here so the log follows execution order.
        OPAAX_ENGINE_LOG(Trace, "EndGame — {} play world(s) destroyed, now ending the game instance", lDestroyed);

        const bool bEnded = m_GameInstances->EndGame();

        // A slowed game does not slow the next one.
        if (m_WorldManager != nullptr)
        {
            m_WorldManager->SetTimeScale(1.f);
        }

        // After the game: its OnEnd still read the player's settings.
        ReleaseUserSettings();
        return bEnded;
    }

    World* Engine::FinishStartup(const WorldSpec& InSpec)
    {
        if (!CanFinishStartup())
        {
            return nullptr;
        }

        // Startup opens the level the same way as OpenLevel.
        return OpenLevel(InSpec);
    }
    
    void Engine::Loop()
    {
        // Run the completions of finished jobs first.
        m_JobSystem->DrainCompletions();

        // The store's callbacks, then the online requests that are done.
        m_Online->Pump();

        // Deliver this frame's queued events (window/input, job completions) before update.
        m_EngineEventBus->GetEventBus().Flush();

        // A level requested last frame is swapped in here, before anything ticks.
        ResolvePendingLevel();

        // ----------------------------------------------------------------
        // 2. Time
        // ----------------------------------------------------------------

        // A paced run makes its own frames' time; any other follows the platform's clock.
        if (m_Pacer.GetPacing().IsActive())
        {
            m_PacedTime += m_Pacer.Next();
        }

        // The world's time scale owes the fixed steps from this frame on.
        m_Clock.SetTimeScale(m_WorldManager != nullptr ? m_WorldManager->GetTimeScale() : 1.0);
        const double lDeltaTime = m_Clock.BeginFrame(ClockTime());

        // A step asked of a paused world updates it by the step's own length.
        if (m_WorldManager != nullptr)
        {
            m_WorldManager->SetFixedDelta(m_Clock.GetFixedDelta());
        }

        {
            OPAAX_STAT_SCOPE("Update");
            Update(lDeltaTime);
        }

        // A paused world holds still: it is drawn as it was, and goes on from there. Asked for steps
        // (RequestFixedSteps), it runs them whatever the time, and is drawn on the last one.
        const Uint32 lAskedSteps = m_WorldManager != nullptr ? m_WorldManager->GetStepsThisFrame() : 0;
        if (lAskedSteps > 0)
        {
            m_Clock.SetWorldSteps(lAskedSteps);
        }
        else
        {
            m_Clock.SetWorldTicks(m_WorldManager == nullptr || m_WorldManager->IsTickingThisFrame());
        }

        const Uint64 lDroppedBefore = m_Clock.GetDroppedSteps();
        while (m_Clock.TakeFixedStep())
        {
            // Inside the loop: the scope's Calls is the step count.
            OPAAX_STAT_SCOPE("FixedUpdate");

            FixedUpdate(m_Clock.GetFixedDelta());
        }

        if (m_Clock.GetDroppedSteps() != lDroppedBefore)
        {
            OPAAX_ENGINE_LOG(Warn, "A frame owed {} fixed steps past Time.MaxStepsPerFrame ({}): dropped, the game slowed "
                                   "for it", m_Clock.GetDroppedSteps() - lDroppedBefore, m_Clock.GetMaxStepsPerFrame());
        }

        {
            OPAAX_STAT_SCOPE("Render");
            Render(m_Clock.GetDisplayAlpha());
        }
    }
    
    void Engine::SetFramePacing(const FramePacing& InPacing)
    {
        m_Pacer     = FramePacer(InPacing);
        m_PacedTime = 0.0;

        // The next frame counts from now, on the clock now in use.
        m_Clock.Restart(ClockTime());
        m_FrameLimiter.Restart();

        if (m_RendererManager != nullptr)
        {
            m_RendererManager->SetFramesPaced(InPacing.IsActive());
        }

        OPAAX_ENGINE_LOG(Info, "Frame pacing: {}", InPacing.ToString().CStr());
        ApplyRefresh();
    }

    double Engine::ClockTime() const
    {
        if (m_Pacer.GetPacing().IsActive())
        {
            return m_PacedTime;
        }
        return m_Platform != nullptr ? m_Platform->GetTimeSeconds() : 0.0;
    }

    void Engine::HandleEngineConfigChanged()
    {
        if (m_EngineConfig == nullptr)
        {
            return;
        }

        const float  lRate  = Maths::Clamp(m_EngineConfig->GetData().Time.FixedRate, TimeSettings::MIN_FIXED_RATE,
                                           TimeSettings::MAX_FIXED_RATE);
        const double lDelta = 1.0 / static_cast<double>(lRate);
        if (lDelta != m_Clock.GetFixedDelta())
        {
            m_Clock.SetFixedDelta(lDelta);
            OPAAX_ENGINE_LOG(Info, "Fixed steps: {} a second", lRate);
        }

        m_Clock.SetMaxStepsPerFrame(m_EngineConfig->GetData().Time.MaxStepsPerFrame);

        const Uint32 lCap = Maths::Min(m_EngineConfig->GetData().Window.MaxFrameRate, WindowSettings::MAX_FRAME_RATE);
        if (lCap != m_MaxFrameRate)
        {
            m_MaxFrameRate = lCap;
            if (lCap > 0)
            {
                OPAAX_ENGINE_LOG(Info, "Frame cap: {} a second, while a game runs", lCap);
            }
            else
            {
                OPAAX_ENGINE_LOG(Info, "Frame cap: none");
            }
        }

        ApplyRefresh();
    }

    void Engine::ApplyRefresh()
    {
        const FramePacing& lPacing = m_Pacer.GetPacing();
        double             lHertz  = 0.0;
        bool               bStated = false;

        // The screen's stated rate, whole hertz: what the swap interval counts in (the frame cap).
        const Window* lWindow = OpaaxApplication::GetAppService<IWindowManager>().GetMainWindow();
        m_ScreenHertz = lWindow != nullptr ? lWindow->GetRefreshRate() : 0;

        // A pacing is its own screen, at its exact rate; else the window's, which only vsync keeps to.
        if (m_EngineConfig == nullptr || m_EngineConfig->GetData().Time.bSnapToRefresh)
        {
            if (lPacing.IsActive())
            {
                lHertz = lPacing.Deltas.empty() ? lPacing.Rate : 0.0;
            }
            else if (m_EngineConfig == nullptr || m_EngineConfig->GetData().Window.bVSync)
            {
                lHertz  = static_cast<double>(m_ScreenHertz);
                bStated = true;
            }
        }

        const double lInterval = lHertz > 0.0 ? 1.0 / lHertz : 0.0;
        if (lInterval == m_SnappedInterval)
        {
            return;
        }

        m_SnappedInterval = lInterval;
        m_Clock.SetRefreshInterval(lInterval, bStated);

        if (lInterval > 0.0)
        {
            OPAAX_ENGINE_LOG(Info, "Frame deltas snapped to a {} Hz refresh{}", lHertz,
                             bStated ? " (the screen's stated rate: the real one is measured)" : "");
        }
        else
        {
            OPAAX_ENGINE_LOG(Info, "Frame deltas as measured");
        }
    }

    void Engine::TearDown()
    {
        if (!m_bStarted)
        {
            return;
        }
        
        if (m_EngineEventBus != nullptr)
        {
            m_EngineEventBus->GetEventBus().Publish(EngineTearingDown{});
        }

        m_Subsystems.TearDownAll();
    }

    void Engine::HandleTagsConfigChanged()
    {
        if (m_TagsConfig != nullptr)
        {
            m_Registries.Tags().SetConfigTags(m_TagsConfig->GetData().Tags);
        }
    }

    void Engine::Shutdown()
    {
        if (!m_bStarted)
        {
            return;
        }
        
        UnbindFromWorldMgrEvents();

        // The config outlives the engine.
        if (m_EngineConfig != nullptr)
        {
            m_EngineConfig->OnChanged().RemoveAll(this);
            m_EngineConfig = nullptr;
        }
        if (m_TagsConfig != nullptr)
        {
            m_TagsConfig->OnChanged().RemoveAll(this);
            m_TagsConfig = nullptr;
        }

        m_Subsystems.ShutdownAll();
        
        m_Resources         = nullptr;
        m_EngineEventBus    = nullptr;
        m_RendererManager   = nullptr;
        m_CameraManager     = nullptr;
        m_WorldManager      = nullptr;
        m_InputManager      = nullptr;
        
        m_bStarted  = false;

        OPAAX_ENGINE_LOG(Info, "Engine shutdown");
    }
    
    // =========================================================================
    // Tick
    // =========================================================================
    
    void Engine::Update(double InDeltaTime)
    {
        m_Subsystems.UpdateAll(InDeltaTime);
    }
    
    void Engine::FixedUpdate(double InFixedDeltaTime)
    {
        m_Subsystems.FixedUpdateAll(InFixedDeltaTime);
    }
    void Engine::Render(double InAlphaPhysicStep)
    {
        m_Subsystems.RenderAll(InAlphaPhysicStep);
    }
    
    // =========================================================================
    // Render
    // =========================================================================
    
    void Engine::PresentBackbuffer()
    {
        LimitFrameRate();

        {
            // Scoped here: the host calls it after the UI pass, and vsync blocks here.
            OPAAX_STAT_SCOPE("Present");

            if (m_RendererManager != nullptr)
            {
                m_RendererManager->Present();
            }
        }

        if (m_Platform != nullptr)
        {
            m_FrameLimiter.OnPresented(m_Platform->GetTimeSeconds());
        }
    }

    void Engine::LimitFrameRate()
    {
        // A paced run goes as fast as it can; the editor's own frames are not capped, only Play's.
        const bool bCapped = m_Platform != nullptr && !m_Pacer.GetPacing().IsActive() && m_GameInstances != nullptr
                          && m_GameInstances->IsGameRunning();

        m_FrameLimiter.SetMaxFrameRate(bCapped ? m_MaxFrameRate : 0);
        m_FrameLimiter.SetRefreshInterval(GetVSyncInterval());

        if (m_FrameLimiter.IsRefreshUnheld() && !m_bLoggedUnheld)
        {
            OPAAX_ENGINE_LOG(Info, "Frame cap: the screen shows frames at every refresh whatever the swap interval "
                                   "(the driver, or a variable-refresh screen): the cap waits for its frames instead");
        }
        m_bLoggedUnheld = m_FrameLimiter.IsRefreshUnheld();

        if (m_RendererManager != nullptr)
        {
            m_RendererManager->SetHeldRefreshes(m_FrameLimiter.GetHeldRefreshes());
        }

        if (!bCapped)
        {
            return;
        }

        const double lWait = m_FrameLimiter.WaitBeforePresent(m_Platform->GetTimeSeconds());
        if (lWait > 0.0)
        {
            OPAAX_STAT_SCOPE("FrameCap");
            m_Platform->SleepPrecise(lWait);
        }
    }

    double Engine::GetVSyncInterval() const
    {
        if (m_Pacer.GetPacing().IsActive() || (m_EngineConfig != nullptr && !m_EngineConfig->GetData().Window.bVSync))
        {
            return 0.0;
        }

        // The stated rate, not the clock's measured one: the swap interval counts the screen's own
        // refreshes, and a measure that drifts near a whole number would flip the cap between the
        // swap interval and the beat.
        return m_ScreenHertz > 0 ? 1.0 / static_cast<double>(m_ScreenHertz) : 0.0;
    }
    
    bool Engine::CaptureFrame(const OpaaxString& InPngPath)
    {
        TDynArray<Uint8> lPixels;
        Uint32           lWidth  = 0;
        Uint32           lHeight = 0;

        if (!ReadFrame(lPixels, lWidth, lHeight))
        {
            OPAAX_ENGINE_LOG(Error, "CaptureFrame: no frame to read (no render device)");
            return false;
        }

        if (!PngWriter::Write(InPngPath, lWidth, lHeight, 4, lPixels.data()))
        {
            OPAAX_ENGINE_LOG(Error, "CaptureFrame: '{}' could not be written", InPngPath.CStr());
            return false;
        }

        OPAAX_ENGINE_LOG(Info, "Frame captured to '{}' ({}x{})", InPngPath.CStr(), lWidth, lHeight);
        return true;
    }

    bool Engine::ReadFrame(TDynArray<Uint8>& OutRGBA, Uint32& OutWidth, Uint32& OutHeight)
    {
        return m_RendererManager != nullptr && m_RendererManager->CaptureBackbuffer(OutRGBA, OutWidth, OutHeight);
    }

    RendererInfo Engine::GetRendererInfo() const
    {
        return m_RendererManager != nullptr ? m_RendererManager->GetInfo() : RendererInfo{};
    }

    void Engine::SubmitRenderView(IRenderTarget& InTarget, const CameraView& InView, bool bInDrawOverlays,
                                  World* InSource, bool bInDrawUI)
    {
        if (m_RendererManager != nullptr)
        {
            m_RendererManager->SubmitRenderView(InTarget, InView, bInDrawOverlays, InSource, bInDrawUI);
        }
    }

    void Engine::SubmitWorldView(IRenderTarget& InTarget, bool bInDrawOverlays, World* InSource, bool bInDrawUI)
    {
        if (m_RendererManager != nullptr)
        {
            m_RendererManager->SubmitWorldView(InTarget, bInDrawOverlays, InSource, bInDrawUI);
        }
    }

    void Engine::SubmitCameraView(IRenderTarget& InTarget, const EntityID InCamera, const bool bInDrawOverlays,
                                  CameraView* OutDrawnView, World* InSource)
    {
        if (m_RendererManager != nullptr)
        {
            m_RendererManager->SubmitCameraView(InTarget, InCamera, bInDrawOverlays, OutDrawnView, InSource);
        }
    }

    Uint64 Engine::AddBeforeDraw(TFunction<void(TOptional<float>)> InHook)
    {
        return m_RendererManager != nullptr ? m_RendererManager->AddBeforeDraw(Move(InHook)) : 0;
    }

    void Engine::RemoveBeforeDraw(const Uint64 InHandle)
    {
        if (m_RendererManager != nullptr)
        {
            m_RendererManager->RemoveBeforeDraw(InHandle);
        }
    }

    void Engine::SubmitUICanvas(UICanvas& InCanvas, IRenderTarget* InTarget, const CameraView* InView, const Int32 InLayer)
    {
        if (m_RendererManager != nullptr)
        {
            m_RendererManager->SubmitUICanvas(InCanvas, InTarget, InView, InLayer);
        }
    }

    TUniquePtr<IFramebuffer> Engine::CreateFramebuffer(const FramebufferSpec& InSpec)
    {
        if (m_RendererManager == nullptr)
        {
            OPAAX_ENGINE_LOG(Error, "Engine::CreateFramebuffer before Startup — no renderer; none created.");
            return nullptr;
        }

        return m_RendererManager->CreateFramebuffer(InSpec);
    }

    TUniquePtr<ITexture2D> Engine::CreateTexture(const TextureDesc& InDesc, const void* InPixels)
    {
        if (m_RendererManager == nullptr)
        {
            OPAAX_ENGINE_LOG(Error, "Engine::CreateTexture before Startup — no renderer; none created.");
            return nullptr;
        }

        return m_RendererManager->CreateTexture(InDesc, InPixels);
    }

    TUniquePtr<IFramebuffer> Engine::CreateTextureTarget(ITexture2D& InTexture)
    {
        if (m_RendererManager == nullptr)
        {
            OPAAX_ENGINE_LOG(Error, "Engine::CreateTextureTarget before Startup — no renderer; none created.");
            return nullptr;
        }

        return m_RendererManager->CreateTextureTarget(InTexture);
    }

    Uint32 Engine::PaintTexture(const RuntimeTexture& InTarget, const TDynArray<PaintStamp>& InStamps, const EPaintMode InMode)
    {
        return m_RendererManager != nullptr ? m_RendererManager->QueuePaint(InTarget, InStamps, InMode) : 0u;
    }

    void Engine::ClearTexture(const RuntimeTexture& InTarget, const TextureRegion& InRegion,
                              const Vector4F& InPremultipliedColor)
    {
        if (m_RendererManager != nullptr)
        {
            m_RendererManager->QueueClear(InTarget, InRegion, InPremultipliedColor);
        }
    }
    
    // =========================================================================
    // Getters
    // =========================================================================
    
    ResourceManager& Engine::GetResources()
    {
        if (m_Resources == nullptr)
        {
            m_Resources = m_Subsystems.GetSubsystem<ResourceManager>();
        }

        // Still nothing: the engine has not started yet.
        if (m_Resources == nullptr && !m_bStarted)
        {
            Startup();
            m_Resources = m_Subsystems.GetSubsystem<ResourceManager>();
        }

        OPAAX_ASSERT(m_Resources != nullptr);
        return *m_Resources;
    }

    EngineEventBus& Engine::GetEngineEventBus()
    {
        // Look in the manager first: a subsystem may need the bus during its own Startup.
        if (m_EngineEventBus == nullptr)
        {
            m_EngineEventBus = m_Subsystems.GetSubsystem<EngineEventBus>();
        }

        if (m_EngineEventBus == nullptr && !m_bStarted)
        {
            Startup();
            m_EngineEventBus = m_Subsystems.GetSubsystem<EngineEventBus>();
        }

        OPAAX_ASSERT(m_EngineEventBus != nullptr);
        return *m_EngineEventBus;
    }

    WorldManager& Engine::GetWorldManager()
    {
        // Look in the manager first (see GetResources).
        if (m_WorldManager == nullptr)
        {
            m_WorldManager = m_Subsystems.GetSubsystem<WorldManager>();
        }

        if (m_WorldManager == nullptr && !m_bStarted)
        {
            Startup();
            m_WorldManager = m_Subsystems.GetSubsystem<WorldManager>();
        }

        OPAAX_ASSERT(m_WorldManager != nullptr);
        return *m_WorldManager;
    }

    GameInstanceManager& Engine::GetGameInstances()
    {
        // Look in the manager first (see GetResources).
        if (m_GameInstances == nullptr)
        {
            m_GameInstances = m_Subsystems.GetSubsystem<GameInstanceManager>();
        }

        if (m_GameInstances == nullptr && !m_bStarted)
        {
            Startup();
            m_GameInstances = m_Subsystems.GetSubsystem<GameInstanceManager>();
        }

        OPAAX_ASSERT(m_GameInstances != nullptr);
        return *m_GameInstances;
    }

    InputManager& Engine::GetInput()
    {
        // Look in the manager first (see GetResources).
        if (m_InputManager == nullptr)
        {
            m_InputManager = m_Subsystems.GetSubsystem<InputManager>();
        }

        if (m_InputManager == nullptr && !m_bStarted)
        {
            Startup();
            m_InputManager = m_Subsystems.GetSubsystem<InputManager>();
        }

        OPAAX_ASSERT(m_InputManager != nullptr);
        return *m_InputManager;
    }
    
    AudioManager& Engine::GetAudio()
    {
        // Look in the manager first (see GetResources).
        if (m_AudioManager == nullptr)
        {
            m_AudioManager = m_Subsystems.GetSubsystem<AudioManager>();
        }

        if (m_AudioManager == nullptr && !m_bStarted)
        {
            Startup();
            m_AudioManager = m_Subsystems.GetSubsystem<AudioManager>();
        }

        OPAAX_ASSERT(m_AudioManager != nullptr);
        return *m_AudioManager;
    }

    DebugDraw& Engine::GetDebugDraw()
    {
        // Look in the manager first (see GetResources).
        if (m_RendererManager == nullptr)
        {
            m_RendererManager = m_Subsystems.GetSubsystem<RendererManager>();
        }

        if (m_RendererManager == nullptr && !m_bStarted)
        {
            Startup();
            m_RendererManager = m_Subsystems.GetSubsystem<RendererManager>();
        }

        OPAAX_ASSERT(m_RendererManager != nullptr);
        return m_RendererManager->GetDebugDraw();
    }
}
