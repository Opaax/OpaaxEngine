#pragma once

#include "Core/EngineAPI.h"
#include "Core/OpaaxTypes.h"
#include "Application/Services/AppServiceLocator.h"
#include "Automation/IAutomationHost.h"
#include "World/WorldSpec.h"   // GetStartupWorldSpec returns one by value
#include "Core/Events/Event.h"
#include "Platform/CommandLine.h"

namespace Opaax
{
    // Forward-declared to keep World/ and entt out of this header.
    class ModuleRegistrar;
    class AutomationSession;
    class ICommandRegistry;

    class IEngine;
    class IContentFiles;
    class IConfigSystem;
    class IProjectManager;
    class ISaveStorage;
    class IOnlineServices;
    class IUserSettings;
    class IPlatform;
    class IPaths;
    class IDates;
    class IJobSystem;
    class IWindowManager;
    class Event;

    // =============================================================================
    // OpaaxApplication — base application host. Owns the AppServiceLocator and boots
    // the app-level services (Platform, Paths, ...) in dependency order. Hosts the engine's
    // commands (IAutomationHost): screenshots, quitting, the frame index.
    // =============================================================================
    class OpaaxApplication : public IAutomationHost
    {
        // =============================================================================
        // CTORS - DTORS
        // =============================================================================
    public:
        OpaaxApplication(int InArgc, char** InArgv);
        ~OpaaxApplication() override;

        // =============================================================================
        // Copy - Move = delete
        // =============================================================================
    private:
        OpaaxApplication(const OpaaxApplication&) = delete;
        OpaaxApplication& operator=(const OpaaxApplication&) = delete;

        OpaaxApplication(OpaaxApplication&&) = delete;
        OpaaxApplication& operator=(OpaaxApplication&&) = delete;

        // =============================================================================
        // Functions
        // =============================================================================
        
        // =============================================================================
        // Bootstrap
    private:
        IPlatform&          BootPlatform();
        IDates&             BootDates();
        IPaths&             BootPaths();

    protected:
        /**
         * Creates the Paths service. Editor and standalone use different paths.
         */
        virtual TUniquePtr<IPaths> CreatePaths(const IPlatform& InPlatform, const CommandLine& InCommandLine);

        /**
         * The paths are known and the log is up; nothing has read the project's files yet (configs, the
         * project, levels). The editor upgrades old asset files here.
         */
        virtual void OnPathsResolved(const IPaths& /*InPaths*/, const CommandLine& /*InCommandLine*/) {}
    private:
        /** The files the game ships, before anything reads one. A game that has none cannot start (CanStart). */
        IContentFiles&      BootContentFiles(const IPaths& Paths);
        IConfigSystem&      BootConfigSystem(const IPaths& Paths);
        IProjectManager&    BootProjectManager(const IPaths& Paths);
        IJobSystem&         BootJobSystem();
        ISaveStorage&       BootSaveStorage(const IPaths& Paths);

        /** The player's store (Steam...), or none. Before the window: a store's overlay hooks the GL context it makes. */
        IOnlineServices&    BootOnlineServices(IConfigSystem& ConfigSystem);

        /** The player's settings; read and put over the configs now when the app starts its game at once. */
        IUserSettings&      BootUserSettings(ISaveStorage& SaveStorage, IConfigSystem& ConfigSystem,
                                             const IWindowManager& WindowManager);

        /** Enables the Profiler: always in dev builds, from config in ship builds. */
        void                BootProfiler(IConfigSystem& ConfigSystem);
        IWindowManager&     BootWindowManager();

        /** The command registry, before the engine: its subsystems take it into their contexts. */
        ICommandRegistry&   BootCommands();
        IEngine&            BootEngine();
        
    protected:
        /**
         * Pre-registers configs at boot. IConfigSystem::Get also registers on first use.
         */
        virtual void PreRegisterConfig(IConfigSystem& ConfigSystem);

        /**
         * Child apps add their own services here.
         */
        virtual void OnProvideServices(AppServiceLocator& InServices) {}

    public:
        /**
         * Provides the app-level services, in dependency order.
         */
        void Bootstrap();

        /**
         * Whether the app has what it needs to run, after Bootstrap. When it has not, it says why in the log
         * and to the player (a run driven by a script has none), and the exit code is 1.
         */
        bool CanStart();
        
        // End Bootstrap
        // =============================================================================
        
        // =============================================================================
        // Initialization
    private:
        void CreateApplicationWindow();
        
    protected:
        virtual void OnInitializeApplication();
        
    public:
        /**
         * Initializes the app.
         */
        void InitializeApplication();
        
        // End Initialization
        // =============================================================================
        
        // =============================================================================
        // Flow
    protected:
        /**
         * Called once per loop iteration. Child apps can reorder the frame
         * (the editor renders into its viewport panel).
         */
        virtual void TickFrame();

    public:
        /**
         * The app loop.
         */
        void RunApplication();
        
        /**
         * Receives window events and forwards them to the engine.
         * Child apps (the editor) can intercept them first.
         */
        virtual void OnEvent(Event& InEvent);
        
        /**
         * Shuts the application down.
         */
        void ShutdownApplication();
        
        // End Flow
        // =============================================================================
        
        // =============================================================================
        // Engine
        /**
         * Called before the engine subsystems start.
         */
        virtual void PreEngineStartup() {}
        
        void EngineStartup();

        /**
         * Called after the engine subsystems started.
         */
        virtual void PostEngineStartup(){}
        
        void EngineTeardown();

    protected:
        /** Gameplay asked to quit (QuitGameRequested). Closes the main window; the editor stops Play. */
        virtual void OnQuitGameRequested();

        /**
         * The app adds its commands, in every run, once the engine started (after PostEngineStartup).
         * The engine's are in InCommands already; a name added again runs the app's.
         */
        virtual void OnRegisterCommands(ICommandRegistry& /*InCommands*/) {}

        /** A script drives the app: the window's own input is ignored (AutomationSession::OwnsInput). */
        bool IsInputScripted() const noexcept;

    public:
        
        // Engine
        // =============================================================================
        
        // =============================================================================
        // Modules
    protected:
        /**
         * Registers the game modules into the engine registries.
         */
        virtual void RegisterModules(ModuleRegistrar& InRegistrar) {}
        
        void PopulateEngineRegistries();
        
        /**
         * Called after RegisterModules, before the startup world is created.
         */
        virtual void OnModulesRegistered() {}
        
        // End Modules
        // =============================================================================
        
        // =============================================================================
        // Startup world
        /**
         * @return The startup world spec, from the project config
         */
        virtual WorldSpec GetStartupWorldSpec() const;

        /**
         * A game's start plays the project's splash screens on an empty world, and opens the startup
         * level when they end (Docs/Splash.md). False: no splash this run, the caller opens the level.
         */
        bool StartWithSplash(const WorldSpec& InStartupSpec);

        // End Startup world
        // =============================================================================
        
        // =============================================================================
        // Events Handles
    protected:
        virtual void HandleApplicationEvent(EventDispatcher& Dispatcher, Event& InEvent);
        virtual void HandleAllInputEvent(EventDispatcher& Dispatcher, Event& InEvent);
        virtual void UnknownEvent(EventDispatcher& Dispatcher, Event& InEvent);
        // End Events Handles
        // =============================================================================
        
        // =============================================================================
        // Get - Set
        // =============================================================================
    public:
        static AppServiceLocator& GetServices() noexcept { return m_Services; }
        
        template<typename T>
        static T& GetAppService(){ return GetServices().Get<T>(); }

        // Never null: the locator returns a null object when a service is missing.
        IPlatform&          Platform();
        IDates&             Dates();
        IPaths&             Paths();
        IProjectManager&    ProjectManager();
        IContentFiles&      ContentFiles();
        IConfigSystem&      ConfigSystem();
        IJobSystem&         JobSystem();
        ISaveStorage&       SaveStorage();
        IUserSettings&      UserSettings();
        IOnlineServices&    Online();
        IWindowManager&     WindowManager();
        ICommandRegistry&   Commands();
        IEngine&            Engine();

        /** The process exit code main() returns. 0 unless something set it. */
        int  GetExitCode() const noexcept { return m_ExitCode; }

        /** Sets the process exit code (e.g. a failed automated test run). */
        void SetExitCode(int InExitCode) noexcept { m_ExitCode = InExitCode; }

        //~Begin IAutomationHost interface
    public:
        void   RequestScreenshot(const OpaaxString& InPath, CapturePoint InPoint) override;
        void   RequestFrameRead(FrameReader InReader) override;
        void   RequestQuit() override { m_bQuitRequested = true; }
        Uint64 GetFrameIndex() const override { return m_FrameIndex; }
        //~End IAutomationHost interface

        // =============================================================================
        // Members
        // =============================================================================
    private:
        CommandLine m_CommandLine;
        int         m_ExitCode = 0;
        OpaaxString m_StartError;        // why the app cannot run; empty: it can (CanStart)
        
        bool bHasBootstrap      = false;
        bool bHasInitialized    = false;
        bool bIsRunning         = false;
        bool bHasShutdown       = false;

        /** The app starts its game at once (a Play startup world): its window and settings are the game's. */
        bool m_bStartsGame      = false;
        
        TUniquePtr<ModuleRegistrar> m_ModuleRegistrar;

        /** Set while the app is driven from outside. */
        TUniquePtr<AutomationSession> m_Automation;

        /** Frames since the loop started, counted before each frame ticks. */
        Uint64      m_FrameIndex = 0;

        /** Asked by a command, done at the end of the frame. */
        bool        m_bQuitRequested = false;

        static AppServiceLocator m_Services;
    };
}
