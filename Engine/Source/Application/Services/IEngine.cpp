#include "Application/Services/IEngine.h"

#include "Core/Time/DateSource.h"
#include "Audio/AudioManager.h"

#include "Engine/FrameClock.h"
#include "Engine/FrameLimiter.h"
#include "Engine/FramePacer.h"
#include "Engine/GameInstance/GameInstanceManager.h"
#include "Engine/Subsystems/EngineEventBus.h"
#include "Input/InputManager.h"
#include "Resources/ResourceManager.h"
#include "Renderer/DebugDraw.h"
#include "Renderer/RendererInfo.h"
#include "RHI/Framebuffer.h"
#include "RHI/Texture.h"
#include "World/WorldManager.h"
#include "Engine/Registries/EngineRegistries.h"

namespace Opaax
{
    namespace
    {
        // =====================================================================
        // NullEngine — used when no engine is provided. Does nothing; getters
        // return empty static subsystems.
        // =====================================================================
        class NullEngine final : public IEngine
        {
        public:
            bool IsNull() const noexcept override { return true; }

            bool Startup()                override { return true; }

            World* FinishStartup(const WorldSpec&) override { return nullptr; }
            World* OpenLevel(const WorldSpec&)     override { return nullptr; }
            void   RequestOpenLevel(const WorldSpec&) override {}

            bool StartGame() override { return false; }
            bool EndGame()   override { return false; }

            void Loop()                   override {}
            void SetFramePacing(const FramePacing&) override {}

            const FramePacing& GetFramePacing() const override
            {
                static const FramePacing s_Off;
                return s_Off;
            }

            DateSource& GetDates() override
            {
                static DateSource s_Dates;
                return s_Dates;
            }

            CameraManager* GetCameras() override { return nullptr; }
            RendererManager* GetRenderer() override { return nullptr; }

            const FrameClock& GetFrameClock() const override
            {
                static const FrameClock s_Clock(1.0 / 60.0);
                return s_Clock;
            }

            const FrameLimiter& GetFrameLimiter() const override
            {
                static const FrameLimiter s_NoCap;
                return s_NoCap;
            }

            void PresentBackbuffer()      override {}
            bool CaptureFrame(const OpaaxString&) override { return false; }
            bool ReadFrame(TDynArray<Uint8>&, Uint32&, Uint32&) override { return false; }
            RendererInfo GetRendererInfo() const override { return RendererInfo{}; }
            void SubmitRenderView(IRenderTarget&, const CameraView&, bool, World*, bool) override {}
            void SubmitWorldView(IRenderTarget&, bool, World*, bool) override {}
            void SubmitCameraView(IRenderTarget&, EntityID, bool, CameraView*, World*) override {}
            Uint64 AddBeforeDraw(TFunction<void(TOptional<float>)>) override { return 0; }
            void RemoveBeforeDraw(Uint64) override {}
            void SubmitUICanvas(UICanvas&, IRenderTarget*, const CameraView*, Int32) override {}

            TUniquePtr<IFramebuffer> CreateFramebuffer(const FramebufferSpec&) override { return nullptr; }

            // Lets headless tests load textures as CPU images.
            TUniquePtr<ITexture2D> CreateTexture(const TextureDesc&, const void*) override { return nullptr; }
            TUniquePtr<IFramebuffer> CreateTextureTarget(ITexture2D&) override { return nullptr; }
            Uint32 PaintTexture(const RuntimeTexture&, const TDynArray<PaintStamp>&, EPaintMode) override { return 0; }
            void ClearTexture(const RuntimeTexture&, const TextureRegion&, const Vector4F&) override {}

            void Update(double)           override {}
            void FixedUpdate(double)      override {}
            void Render(double)           override {}
            void TearDown()               override {}
            void Shutdown()               override {}

            EngineRegistries& GetRegistries() override
            {
                static EngineRegistries s_NullRegistries;
                return s_NullRegistries;
            }

            ResourceManager& GetResources() override
            {
                static ResourceManager s_NullResources;
                return s_NullResources;
            }

            EngineEventBus& GetEngineEventBus() override
            {
                static EngineEventBus s_NullBus;
                return s_NullBus;
            }

            WorldManager& GetWorldManager() override
            {
                static WorldManager s_NullWorlds;
                return s_NullWorlds;
            }

            GameInstanceManager& GetGameInstances() override
            {
                static GameInstanceManager s_NullGameInstances;
                return s_NullGameInstances;
            }

            InputManager& GetInput() override
            {
                static InputManager s_NullInput;
                return s_NullInput;
            }

            DebugDraw& GetDebugDraw() override
            {
                static DebugDraw s_NullDebugDraw;
                return s_NullDebugDraw;
            }

            // Never started: every sound is refused.
            AudioManager& GetAudio() override
            {
                static AudioManager s_NullAudio{ AudioManager::Desc{} };
                return s_NullAudio;
            }
        };
    }

    // =========================================================================
    // Type tag + null object (defined here so there is one of each).
    // =========================================================================
    ServiceTypeID IEngine::StaticTypeID() noexcept
    {
        static const int s_Tag = 0;
        return reinterpret_cast<ServiceTypeID>(&s_Tag);
    }

    IEngine& IEngine::Null()
    {
        static NullEngine s_Null;
        return s_Null;
    }
}
