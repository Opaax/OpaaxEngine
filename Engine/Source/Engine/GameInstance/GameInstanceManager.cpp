#include "Engine/GameInstance/GameInstanceManager.h"

#include "Application/OpaaxApplication.h"
#include "Application/Services/ICommandRegistry.h"
#include "Application/Services/IConfigSystem.h"
#include "Application/Services/IEngine.h"
#include "Application/Services/IJobSystem.h"
#include "Application/Services/IPaths.h"
#include "Application/Services/IProjectManager.h"
#include "Application/Services/ISaveStorage.h"
#include "Application/Services/IUserSettings.h"
#include "Engine/Config/Config_Engine.h"
#include "Engine/Registries/EngineRegistries.h"
#include "Input/InputManager.h"
#include "Renderer/RendererManager.h"
#include "World/WorldManager.h"

namespace Opaax
{
    namespace
    {
        // =====================================================================
        // EngineFrameReader — the engine's frame, through its renderer. Asked for the renderer at each
        //   read: none (a run without a device) answers at once with no pixels.
        // =====================================================================
        class EngineFrameReader final : public IFrameReader
        {
        public:
            void ReadFrame(CaptureSink InSink, const CapturePoint InPoint) override
            {
                if (RendererManager* const lRenderer = OpaaxApplication::GetAppService<IEngine>().GetRenderer())
                {
                    lRenderer->GetCapture().Request(Move(InSink), InPoint);
                    return;
                }
                IFrameReader::Null().ReadFrame(Move(InSink), InPoint);
            }
        };
    }

    GameInstanceManager::GameInstanceManager(EngineRegistries* InRegistries)
        : m_Registries(InRegistries)
    {
    }

    GameInstanceManager::~GameInstanceManager() = default;

    bool GameInstanceManager::Startup()
    {
        IEngine& lEngine = OpaaxApplication::GetAppService<IEngine>();

        m_Worlds    = &lEngine.GetWorldManager();
        m_Resources = &lEngine.GetResources();
        m_Events    = &lEngine.GetEngineEventBus();
        m_Input     = &lEngine.GetInput();
        m_Paths     = &OpaaxApplication::GetAppService<IPaths>();
        m_Configs   = &OpaaxApplication::GetAppService<IConfigSystem>();
        m_Config    = &m_Configs->Get<Config_Engine>().GetData();
        m_Jobs      = &OpaaxApplication::GetAppService<IJobSystem>();
        m_Saves     = &OpaaxApplication::GetAppService<ISaveStorage>();
        m_Settings  = &OpaaxApplication::GetAppService<IUserSettings>();
        m_Online    = &OpaaxApplication::GetAppService<IOnlineServices>();
        m_Commands  = &OpaaxApplication::GetAppService<ICommandRegistry>();
        m_Frames    = MakeUnique<EngineFrameReader>();

        m_GameInstanceClass = OpaaxStringID(OpaaxApplication::GetAppService<IProjectManager>().GameInstanceClass());

        return true;
    }

    bool GameInstanceManager::StartGame()
    {
        if (m_GameInstance != nullptr)
        {
            OPAAX_LOG(LogGameInstanceManager, Error,
                      "StartGame refused — a game is already running ({} subsystem(s)). EndGame first.",
                      m_GameInstance->GetSubsystemCount());
            return false;
        }

        if (m_Registries == nullptr)
        {
            // No registry (e.g. in a test): refuse.
            OPAAX_LOG(LogGameInstanceManager, Error, "StartGame refused — no registries to create candidates from.");
            return false;
        }

        if (m_Worlds == nullptr || m_Resources == nullptr || m_Events == nullptr || m_Input == nullptr
            || m_Paths == nullptr || m_Config == nullptr || m_Jobs == nullptr || m_Saves == nullptr || m_Settings == nullptr
            || m_Online == nullptr || m_Commands == nullptr)
        {
            OPAAX_LOG(LogGameInstanceManager, Error,
                      "StartGame refused — this manager was never started, so there is no engine context.");
            return false;
        }

        // A new game starts with no cheat run: one Play session does not mark the next.
        m_Commands->ClearCheatsRun();

        m_GameInstance = GameInstance::Create(m_GameInstanceClass, m_Registries->ObjectClasses());
        m_GameInstance->Init(GameInstanceContext{*m_Worlds, *m_Resources, *m_Paths, *m_Events, *m_Input, *m_Config,
                                                 *m_Jobs, *m_Saves, *m_Settings, *m_Online, *m_Commands, *m_Frames,
                                                 m_Configs});
        ++m_SessionsStarted;

        const Uint64 lCreated = m_GameInstance->Start(m_Registries->ObjectClasses());

        OPAAX_LOG(LogGameInstanceManager, Info, "GAME STARTED (session #{}) — {}, {} session subsystem(s) created",
                  m_SessionsStarted, m_GameInstance->GetClass().GetName().CStr(), lCreated);
        return true;
    }

    bool GameInstanceManager::EndGame()
    {
        if (m_GameInstance == nullptr)
        {
            return false;
        }

        const Uint64 lCount = m_GameInstance->GetSubsystemCount();

        // While everything it uses is still alive.
        m_GameInstance->End();
        m_GameInstance.Reset();

        OPAAX_LOG(LogGameInstanceManager, Info, "GAME ENDED (session #{}) — {} session subsystem(s) destroyed",
                  m_SessionsStarted, lCount);
        return true;
    }

    void GameInstanceManager::Update(double InDeltaTime)
    {
        if (m_GameInstance != nullptr)
        {
            // Held for the update: EndGame from inside it (a command that stops Play) ends the game at
            // once, and the game is destroyed once its update is over.
            const TStrongObjectPtr<GameInstance> lUpdating = m_GameInstance;
            lUpdating->Update(InDeltaTime);
        }
    }

    void GameInstanceManager::TearDown()
    {
        // In case the host never called EndGame; the context's references are still alive here.
        EndGame();
    }

    void GameInstanceManager::Shutdown()
    {
    }
}
