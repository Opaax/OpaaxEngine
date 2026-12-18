#include "Renderer/RendererManager.h"

#include "Core/Algo/Algo.h"

#include "Application/OpaaxApplication.h"
#include "Application/Services/IWindowManager.h"
#include "Application/Services/IConfigSystem.h"
#include "Application/Services/IPaths.h"
#include "Application/Services/IEngine.h"
#include "Core/Profiling/Profiler.h"   // OPAAX_STAT_SCOPE

#include "Renderer/Config/Config_Renderer.h"

#include "Core/Events/EventBus.h"
#include "Platform/Window/Window.h"
#include "Platform/Window/WindowEvents.h"

#include "RHI/RHIBackend.h"
#include "RHI/IGraphicsContext.h"
#include "RHI/Framebuffer.h"
#include "RHI/Texture.h"

#include "Renderer/CameraView.h"
#include "Renderer/Camera/CameraComponent.h"
#include "Renderer/Camera/CameraManager.h"
#include "Renderer/RenderSystem.h"
#include "Particles/ParticleSubsystem.h"
#include "Renderer/RenderSystemDesc.h"
#include "Renderer/RendererInfo.h"
#include "Renderer/RenderView.h"
#include "Renderer/RenderTarget.hpp"
#include "Renderer/Renderer2D.h"
#include "UI/UICanvas.h"
#include "UI/UILayer.h"

#include "Renderer/ShaderSource.h"
#include "Engine/FrameClock.h"
#include "Application/Services/ContentIO.h"

#include "World/WorldManager.h"
#include "World/World.h"
#include "Renderer/Components/EnvironmentComponent.h"
#include "Renderer/Components/Light2DComponent.h"
#include "Renderer/Components/ShadowCaster2DComponent.h"
#include "Renderer/Lighting/Lighting2D.h"
#include "Resources/Asset/AssetHandle.h"
#include "Renderer/Components/QuadComponent.h"
#include "Renderer/Post/ScenePipeline2D.h"
#include "Renderer/Components/SpriteComponent.h"
#include "World/Components/TransformComponent.h"
#include "World/Components/TransformInterpolationComponent.h"
#include "World/Entity/Entity.h"
#include "World/Entity/EntityHierarchy.h"   // ComposeChain

#include "Core/Maths/Maths.h"

#include "Resources/ResourceManager.h"
#include "Renderer/Textures/Texture2D.h"
#include "Renderer/Textures/SpriteSheet.h"
#include "Renderer/Text/FontFace.h"
#include "Renderer/Text/FontFamily.h"

#include "Renderer/Text/Text2D.h"
#include "Renderer/Components/TextComponent.h"

#include "Engine/Subsystems/EngineEventBus.h"

namespace Opaax
{
    namespace
    {
        /**
         * The four style axes packed in one integer (one byte each), used as a warning key.
         */
        Uint32 PackStyle(const FontStyleKey& InKey) noexcept
        {
            return (static_cast<Uint32>(InKey.Subset)              << 24)
                 | ((WeightValue(InKey.Weight) / 100u)             << 16)
                 | (static_cast<Uint32>(InKey.Width)               << 8)
                 |  static_cast<Uint32>(InKey.Slant);
        }

        /**
         * The face used when a family has nothing for the requested script: draws boxes,
         * which makes the problem obvious.
         */
        const FontFaceData& TofuFace() noexcept
        {
            static const FontFaceData s_Tofu = FontFaceData::Tofu();
            return s_Tofu;
        }
    }

    RendererManager::RendererManager()  = default;
    RendererManager::~RendererManager() = default;
    
    bool RendererManager::Startup()
    {
        // Resolve host state and pack it into a plain desc for the render module.
        IConfigSystem&            lConfigSys = OpaaxApplication::GetAppService<IConfigSystem>();
        const RendererConfigData& lRenderCfg = lConfigSys.Get<Config_Renderer>().GetData();

        Window*           lWindow  = OpaaxApplication::GetAppService<IWindowManager>().GetMainWindow();
        IGraphicsContext* lSurface = lWindow ? lWindow->GetGraphicsContext() : nullptr;
        
        if (lSurface == nullptr)
        {
            OPAAX_LOG(LogRendererManager, Error, "No graphics context/surface for the render system");
            return false;
        }

        // The host reads the shader file; ShaderSource only parses and compiles the text.
        const OpaaxString lShaderPath =
            OpaaxApplication::GetAppService<IPaths>().AssetToAbsolute("/Engine/Shaders/Sprite.glsl");

        const OpaaxString lShaderSrc = ContentIO::ReadAllText(lShaderPath);
        if (lShaderSrc.IsEmpty())
        {
            OPAAX_LOG(LogRendererManager, Error, "cannot read shader file '{}'", lShaderPath.CStr());
        }

        // The HDR composite of worlds with an Environment. Without it they are drawn directly (logged).
        const OpaaxString lTonemapPath =
            OpaaxApplication::GetAppService<IPaths>().AssetToAbsolute("/Engine/Shaders/Tonemap.glsl");
        const OpaaxString lTonemapSrc = ContentIO::ReadAllText(lTonemapPath);

        // The shadow map, ambient occlusion and bloom passes. Without them, there are none (logged).
        const OpaaxString lShadowPath =
            OpaaxApplication::GetAppService<IPaths>().AssetToAbsolute("/Engine/Shaders/Shadow2D.glsl");
        const OpaaxString lShadowSrc = ContentIO::ReadAllText(lShadowPath);

        const OpaaxString lOcclusionPath =
            OpaaxApplication::GetAppService<IPaths>().AssetToAbsolute("/Engine/Shaders/AmbientOcclusion2D.glsl");
        const OpaaxString lOcclusionSrc = ContentIO::ReadAllText(lOcclusionPath);

        const OpaaxString lBloomPath =
            OpaaxApplication::GetAppService<IPaths>().AssetToAbsolute("/Engine/Shaders/Bloom2D.glsl");
        const OpaaxString lBloomSrc = ContentIO::ReadAllText(lBloomPath);

        const OpaaxString lFXAAPath =
            OpaaxApplication::GetAppService<IPaths>().AssetToAbsolute("/Engine/Shaders/FXAA.glsl");
        const OpaaxString lFXAASrc = ContentIO::ReadAllText(lFXAAPath);

        // The vertex stage of instanced quads. Without it, particles are not drawn.
        const OpaaxString lInstancedPath =
            OpaaxApplication::GetAppService<IPaths>().AssetToAbsolute("/Engine/Shaders/SpriteInstanced.glsl");
        m_InstancedVertexSrc = ShaderSource::ParseShaderStages(ContentIO::ReadAllText(lInstancedPath), lInstancedPath).VertexSrc;
        if (m_InstancedVertexSrc.IsEmpty())
        {
            OPAAX_LOG(LogRendererManager, Error, "cannot read shader file '{}'", lInstancedPath.CStr());
        }

        RenderSystemDesc lDesc;
        lDesc.InstancedVertexSrc = m_InstancedVertexSrc;
        lDesc.TonemapShader = lTonemapSrc.IsEmpty() ? ShaderDesc{} : ShaderSource::FromSource(lTonemapSrc, lTonemapPath);
        lDesc.ShadowShader  = lShadowSrc.IsEmpty() ? ShaderDesc{} : ShaderSource::FromSource(lShadowSrc, lShadowPath);
        lDesc.AmbientOcclusionShader =
            lOcclusionSrc.IsEmpty() ? ShaderDesc{} : ShaderSource::FromSource(lOcclusionSrc, lOcclusionPath);
        lDesc.BloomShader   = lBloomSrc.IsEmpty() ? ShaderDesc{} : ShaderSource::FromSource(lBloomSrc, lBloomPath);
        lDesc.FXAAShader    = lFXAASrc.IsEmpty() ? ShaderDesc{} : ShaderSource::FromSource(lFXAASrc, lFXAAPath);
        lDesc.Backend      = ResolveSupportedBackend(lRenderCfg.Backend);
        lDesc.Surface      = lSurface;
        lDesc.Width        = lWindow->GetWidth();
        lDesc.Height       = lWindow->GetHeight();
        lDesc.SpriteShader = ShaderSource::FromSource(lShaderSrc, lShaderPath);
        lDesc.ClearColor   = lRenderCfg.ClearColor;

        m_bInterpolate     = lRenderCfg.bInterpolation;

        lDesc.Limits.MaxQuads        = lRenderCfg.MaxQuadsPerBatch;
        lDesc.Limits.MaxTextureSlots = lRenderCfg.MaxTextureSlots;

        m_RenderSystem = MakeUnique<RenderSystem>();
        if (!m_RenderSystem->Init(lDesc))
        {
            OPAAX_LOG(LogRendererManager, Error, "RenderSystem failed to initialize");
            m_RenderSystem.reset();
            return false;
        }

        m_RenderSystem->SetTextureFilter(lRenderCfg.TextureFilter);

        m_MaterialShaders = MakeUnique<MaterialShaderCache>(
            [this](const ShaderDesc& InDesc) { return m_RenderSystem->CreateShader(InDesc); });

        // Window resize comes through the event bus.
        OpaaxApplication::GetAppService<IEngine>().GetEngineEventBus().GetEventBus()
            .Subscribe<WindowResize>(this, &RendererManager::HandleWindowResize);

        // Apply live config changes when notified.
        m_RendererConfig = &lConfigSys.Get<Config_Renderer>();
        m_RendererConfig->OnChanged().AddMember(this, &RendererManager::HandleRendererConfigChanged);

        m_Surface = lSurface;
        ApplyVSync();
        ApplySceneTargetSettings();

        // The active world is the one drawn.
        m_WorldManager = &OpaaxApplication::GetAppService<IEngine>().GetWorldManager();

        // 2x2 opaque magenta: a texture that decoded to transparent black would look like nothing drawn.
        constexpr Uint8 k_Magenta[] = { 255, 0, 255, 255,  255, 0, 255, 255,  255, 0, 255, 255,  255, 0, 255, 255 };
        m_MissingTexture = CreateTexture(TextureDesc{ 2u, 2u, 4 }, k_Magenta);

        return true;
    }

    void RendererManager::Shutdown()
    {
        // Unsubscribe before teardown: a late resize must not reach a destroyed m_RenderSystem.
        OpaaxApplication::GetAppService<IEngine>().GetEngineEventBus().GetEventBus().UnsubscribeAll(this);

        // Same for the config, which outlives us.
        if (m_RendererConfig != nullptr)
        {
            m_RendererConfig->OnChanged().RemoveAll(this);
            m_RendererConfig = nullptr;
        }

        // Release the resources first, while the ResourceManager and the GL context are alive.
        m_TextureCache.clear();
        m_SheetCache.clear();
        m_FaceCache.clear();     // holds the font atlases
        m_FamilyCache.clear();
        m_MaterialCache.clear();
        m_UIAssetCache.clear();
        m_MissingTexture.reset();
        m_PaintQueue.Reset();   // holds the textures it was to paint

        // The materials' shaders, after their pipelines.
        if (m_MaterialShaders != nullptr && m_RenderSystem != nullptr)
        {
            Renderer2D& lRenderer = m_RenderSystem->GetRenderer2D();
            m_MaterialShaders->Clear([&lRenderer](const IShader& InShader) { lRenderer.ForgetShader(InShader); });
        }
        m_MaterialShaders.reset();
        m_ShaderAssetCache.clear();

        // What was released and not destroyed yet (the worlds' at teardown, the editor's, the caches
        // above) goes now, while the device it was made on lives: no frame runs again to collect it.
        OpaaxApplication::GetAppService<IEngine>().GetResources().CollectReleased();

        m_RenderSystem.reset(); // waits idle, then tears down
        m_Surface = nullptr;
    }
    
    // =========================================================================
    // Render — the frame, then clear the per-frame queues.
    //   The queues (debug draw, submitted views) are cleared even when nothing
    //   could be rendered, so they never grow.
    // =========================================================================
    void RendererManager::Render(double InAlpha)
    {
        // Fraction of a fixed step past the last one, for display interpolation only.
        m_FrameAlpha = static_cast<float>(InAlpha);

        // Each frame's own length, unscaled: the app's time runs while a world is paused.
        m_AppTime += OpaaxApplication::GetAppService<IEngine>().GetFrameClock().GetDelta();

        // After the steps and the camera: what is queued now sits on the poses drawn.
        for (const BeforeDrawHook& lHook : m_BeforeDraw)
        {
            lHook.Hook(DrawAlpha());
        }

        {
            // Around RenderFrame only: the clears below must run even if nothing rendered.
            OPAAX_STAT_SCOPE("Renderer");
            RenderFrame();
        }

        // Log once when something was actually interpolated.
        if (!m_bLoggedFirstBlend && m_BlendedThisFrame > 0)
        {
            m_bLoggedFirstBlend = true;
            OPAAX_LOG(LogRendererManager, Info, "Interpolating {} drawn pose(s) — alpha {:.2f}",
                      m_BlendedThisFrame, m_FrameAlpha);
        }

        m_BlendedThisFrame = 0;

        SubmitRenderCounters();

        m_DebugDraw.Clear();
        m_SubmittedViews.clear();
        m_SubmittedCanvases.clear();
        m_PaintQueue.Reset();
    }

    DisplayPose RendererManager::PoseFor(World& InWorld, const EntityID InEntity,
                                         const TransformComponent& InTransform)
    {
        Entity lEntity{ InEntity, &InWorld };

        // Off means no blend (alpha 0 would be the previous pose, one step behind).
        if (!m_bInterpolate)
        {
            const TransformComponent lWorld = EntityHierarchy::WorldTransform(lEntity);
            return DisplayPose{ lWorld.Position, lWorld.Rotation, lWorld.Scale };
        }

        // Counted only when the entity itself has moved since its previous step.
        const TransformInterpolationComponent* lPrevious = lEntity.TryGet<TransformInterpolationComponent>();
        if (lPrevious != nullptr && lPrevious->bHasPrevious
            && (lPrevious->Position != InTransform.Position || lPrevious->Rotation != InTransform.Rotation))
        {
            ++m_BlendedThisFrame;
        }

        const TransformComponent lWorld = EntityHierarchy::DisplayTransform(lEntity, m_FrameAlpha);

        return DisplayPose{ lWorld.Position, lWorld.Rotation, lWorld.Scale };
    }

    void RendererManager::SubmitRenderCounters()
    {
        Profiler& lProfiler = Profiler::Get();

        // Per frame, whether it is shown or not.
        const Uint32 lPaintStamps = m_FramePaintStamps;
        m_FramePaintStamps = 0;

        if (!lProfiler.IsEnabled()) { return; }

        lProfiler.SubmitGpuMs(
            m_RenderSystem ? m_RenderSystem->GetGpuFrameTimeMs() : -1.0);

        // Outside RenderFrame, so a frame that drew nothing reports zeros.
        const Renderer2DStats lStats = m_RenderSystem
                                           ? m_RenderSystem->GetRenderer2D().GetStats()
                                           : Renderer2DStats{};

        // Published as named counters, so Core and the Stats panel know nothing of the renderer.
        lProfiler.AddCount("Draw Calls",    lStats.DrawCalls);
        lProfiler.AddCount("Quads",         lStats.Quads);
        lProfiler.AddCount("Texture Slots", lStats.PeakTextureSlots);
        lProfiler.AddCount("Paint Stamps",  lPaintStamps);

        // UI cost (0 / 0 on an idle frame).
        lProfiler.AddCount("UI Layouts",  m_UILayouts);
        lProfiler.AddCount("UI Rebuilds", m_UIRebuilds);
        m_UILayouts  = 0;
        m_UIRebuilds = 0;
    }

    // =========================================================================
    // RenderFrame — one device frame, one pass per view.
    //   With nothing submitted, the active world is drawn to the backbuffer.
    // =========================================================================
    void RendererManager::RenderFrame()
    {
        if (!m_RenderSystem)
        {
            return;
        }

        World* lWorld = (m_WorldManager != nullptr) ? m_WorldManager->GetActiveWorld() : nullptr;

        if (m_SubmittedViews.empty())
        {
            // Its own view (the default CameraView without a world).
            SubmitWorldView(m_RenderSystem->GetBackbuffer(), /*bInDrawOverlays*/ true, /*InSource*/ nullptr,
                            /*bInDrawUI*/ true);
        }

        // Counted before opening the device frame, so a frame with nothing to draw opens none.
        Uint32 lPasses = 0;

        for (const RenderPassRequest& lRequest : m_SubmittedViews)
        {
            if (lRequest.Target != nullptr && lRequest.Target->GetWidth() > 0 && lRequest.Target->GetHeight() > 0)
            {
                ++lPasses;
            }
        }

        // A canvas with its own target draws even without a viewport.
        for (const UICanvasRequest& lCanvasRequest : m_SubmittedCanvases)
        {
            if (lCanvasRequest.Target != nullptr && lCanvasRequest.Target->GetWidth() > 0
                && lCanvasRequest.Target->GetHeight() > 0)
            {
                ++lPasses;
            }
        }

        // Paint opens the device frame too: it is drawn even when no view is.
        if (lPasses == 0 && m_PaintQueue.IsEmpty()) { return; }

        ReportPassCount(lPasses);

        m_RenderSystem->BeginFrame();

        // Before the views: a sprite naming a painted texture shows the paint this frame.
        PaintTextures();

        for (const RenderPassRequest& lRequest : m_SubmittedViews)
        {
            if (lRequest.Target == nullptr || lRequest.Target->GetWidth() == 0 || lRequest.Target->GetHeight() == 0)
            {
                continue;
            }

            // The view's own world if it named one, else the active world.
            World* const lDrawn = lRequest.Source != nullptr ? lRequest.Source : lWorld;

            CameraView lView = lRequest.View;
            if (lDrawn != nullptr && lRequest.bWorldView)
            {
                lView = lDrawn->GetCameraView();
                lDrawn->SetViewAspect(static_cast<float>(lRequest.Target->GetWidth())
                                      / static_cast<float>(lRequest.Target->GetHeight()));
            }
            else if (lDrawn != nullptr && lRequest.Camera != ENTITY_NONE)
            {
                lView = FrameCamera(*lDrawn, lRequest.Camera);
            }

            if (lRequest.OutDrawnView != nullptr)
            {
                *lRequest.OutDrawnView = lView;
            }

            RenderPass(*lRequest.Target, lDrawn, lView, lRequest.bDrawOverlays);

            // The view on the window is the one a capture before the UI reads.
            const bool bOnWindow = lRequest.Target == &m_RenderSystem->GetBackbuffer();
            if (bOnWindow)
            {
                CaptureAt(ECaptureMoment::AfterWorld);
            }

            if (lRequest.bDrawUI && !m_SubmittedCanvases.empty())
            {
                RenderCanvases(*lRequest.Target, bOnWindow);
            }

            if (bOnWindow)
            {
                CaptureAt(ECaptureMoment::AfterUI);
            }
        }

        // A canvas with its own target gets its own pass, with no world (editor preview). Cleared.
        for (const UICanvasRequest& lCanvasRequest : m_SubmittedCanvases)
        {
            if (lCanvasRequest.Target != nullptr)
            {
                RenderCanvasPass(*lCanvasRequest.Canvas, *lCanvasRequest.Target, ELoadOp::Clear,
                                 lCanvasRequest.bHasView ? &lCanvasRequest.View : nullptr);
            }
        }

        m_RenderSystem->EndFrame();
    }

    void RendererManager::RenderPass(IRenderTarget& InTarget, World* InWorld, const CameraView& InView, bool bInDrawOverlays)
    {
        // The target's size drives the view, so a resized viewport rescales the render.
        const Uint32 lWidth  = InTarget.GetWidth();
        const Uint32 lHeight = InTarget.GetHeight();

        // The submitter gives the view; the matrix is built here, where the pixels are known.
        RenderView lView;
        lView.ViewProjection = MakeViewProjection(InView, lWidth, lHeight);
        lView.Viewport       = Viewport{ 0, 0, lWidth, lHeight };

        Renderer2D& lRenderer = m_RenderSystem->GetRenderer2D();

        // A world with an Environment is drawn in HDR (linear colour), then composited into the target.
        const EnvironmentComponent* lEnvironment = (InWorld != nullptr) ? FindEnvironment(*InWorld) : nullptr;
        ScenePipeline2D&            lPipeline    = m_RenderSystem->GetScenePipeline();
        ICommandBuffer*             lCommands    = m_RenderSystem->GetCommandBuffer();
        const bool                  bCanPost     = lPipeline.IsReady() && lCommands != nullptr;

        // Through a scene target when lit, or when a setting asks for one; else straight into the target.
        const SceneTargetPlan lPlan = m_RenderSystem->PlanWorldView(lWidth, lHeight, lEnvironment != nullptr && bCanPost);

        if (lPlan.bSceneTarget && bCanPost)
        {
            RenderView lSceneView = lView;
            lSceneView.Viewport   = Viewport{ 0, 0, lPlan.Width, lPlan.Height };

            const Vector4F* lClear = nullptr;
            Vector4F        lLinearClear;

            if (lPlan.bLit)
            {
                lSceneView.bLinearColor = true;

                // The clear colour is authored in screen colour too.
                const Vector4F& lScreenClear = m_RenderSystem->GetClearColor();
                lLinearClear = Vector4F{ Maths::Pow(lScreenClear.r, 2.2f), Maths::Pow(lScreenClear.g, 2.2f),
                                         Maths::Pow(lScreenClear.b, 2.2f), lScreenClear.a };
                lClear       = &lLinearClear;

                // The lights that reach this view (a rolled view reaches into its corners).
                const Bounds2D lViewBounds = ViewBounds(InView, static_cast<float>(lWidth) / static_cast<float>(Maths::Max(lHeight, 1u)));
                const Vector3F lAmbient{ lEnvironment->AmbientColor.r, lEnvironment->AmbientColor.g, lEnvironment->AmbientColor.b };

                LightsBlock2D lLights;
                PackLights2D(CollectLights(*InWorld), lViewBounds, lAmbient, lEnvironment->AmbientIntensity, lLights);

                // Shadows and ambient occlusion first: they are drawn from passes of their own, at the
                // scene's density, so a render scale below 1 makes them cheaper too.
                const float        lPixelsPerUnit = static_cast<float>(lPlan.Height) / Maths::Max(2.f * InView.OrthoSize, 1e-3f);
                const LightingMaps lMaps          = RenderLightingMaps(*InWorld, lRenderer, lViewBounds, lPixelsPerUnit,
                                                                       *lEnvironment, lLights);

                lRenderer.SetLighting(lLights);
                lRenderer.SetLightingMaps(lMaps.Shadow, lMaps.AmbientOcclusion);
            }

            // Overlays meant to be behind the world (the grid) go in with it.
            IRenderTarget& lScene = lPipeline.PrepareScene(lPlan.Width, lPlan.Height, lPlan.Format, lPlan.Samples);
            m_RenderSystem->BeginPass(lScene, lSceneView, ELoadOp::Clear, lClear);
            if (InWorld != nullptr) { DrawWorld(*InWorld, lRenderer); }
            if (bInDrawOverlays) { DrawOverlays(InWorld, lRenderer, EOverlayFilter::BehindWorld); }
            m_RenderSystem->EndPass();

            // With FXAA the finished picture goes to a middle target, and FXAA writes the view's.
            IRenderTarget& lFinished = lPlan.bFXAATarget ? lPipeline.PrepareFXAA(lWidth, lHeight) : InTarget;

            if (lPlan.bLit)
            {
                lRenderer.SetLightingMaps(nullptr, nullptr);
                lPipeline.Composite(*lCommands, lFinished, PostSettings::From(*lEnvironment));
            }
            else
            {
                lPipeline.CopyScene(*lCommands, lFinished);
            }

            if (lPlan.bFXAATarget)
            {
                lPipeline.RunFXAA(*lCommands, InTarget);
            }

            // The other overlays over the finished picture, in screen colour.
            if (bInDrawOverlays)
            {
                m_RenderSystem->BeginPass(InTarget, lView, ELoadOp::Load);
                DrawOverlays(InWorld, lRenderer, EOverlayFilter::OverWorld);
                m_RenderSystem->EndPass();
            }
            return;
        }

        // Lights need the HDR path: said once, since a level without an Environment ignores them.
        if (InWorld != nullptr && !m_bWarnedLightsIgnored && lEnvironment == nullptr)
        {
            bool bHasLight = false;
            InWorld->Each<Light2DComponent>([&bHasLight](EntityID, const Light2DComponent& InLight)
            {
                bHasLight = bHasLight || InLight.bEnabled;
            });

            if (bHasLight)
            {
                m_bWarnedLightsIgnored = true;
                OPAAX_LOG(LogRendererManager, Warn,
                          "World '{}' has Light2Ds but no EnvironmentComponent: they light nothing until one is added",
                          InWorld->GetName().CStr());
            }
        }

        m_RenderSystem->BeginPass(InTarget, lView);

        if (InWorld != nullptr)
        {
            DrawWorld(*InWorld, lRenderer);
        }

        if (bInDrawOverlays)
        {
            DrawOverlays(InWorld, lRenderer, EOverlayFilter::All);
        }

        m_RenderSystem->EndPass();
    }

    TDynArray<Light2DInstance> RendererManager::CollectLights(World& InWorld)
    {
        TDynArray<Light2DInstance> lLights;
        InWorld.Each<TransformComponent, Light2DComponent>(
            [this, &InWorld, &lLights](EntityID InEntity, TransformComponent& InXf, Light2DComponent& InLight)
            {
                // Where the entity is drawn this frame, so a light carried by a sprite stays on it.
                const DisplayPose lPose = PoseFor(InWorld, InEntity, InXf);
                lLights.push_back(Light2DInstance{ &InLight, lPose.Position, lPose.RotationDeg });
            });
        return lLights;
    }

    RendererManager::ResolvedMaterial RendererManager::ResolveMaterial(const TAssetRef<Material2D>& InMaterial,
                                                                       World& InWorld, const bool bInInstanced)
    {
        ResolvedMaterial lResolved;
        QuadLighting&    lLighting = lResolved.Lighting;
        if (InMaterial.IsEmpty())
        {
            return lResolved;
        }

        const OpaaxStringID lKey(InMaterial.Path);
        auto lIt = m_MaterialCache.find(lKey.GetId());
        if (lIt == m_MaterialCache.end())
        {
            // Kept even when it fails to load, so a missing file is not retried every frame.
            lIt = m_MaterialCache.emplace(lKey.GetId(),
                                          LoadAsset(OpaaxApplication::GetAppService<IEngine>().GetResources(),
                                                    OpaaxApplication::GetAppService<IPaths>(), InMaterial)).first;
        }

        const Material2D* lMaterial = lIt->second.Get();
        if (lMaterial == nullptr)
        {
            return lResolved;
        }

        lLighting.bLit      = lMaterial->bLit;
        lLighting.NormalMap = ResolveTexture(lMaterial->NormalMap);

        const float lStrength = Maths::Max(lMaterial->EmissiveStrength, 0.f);
        lLighting.Emissive = Vector3F{ ScreenToLinear(lMaterial->EmissiveColor.r) * lStrength,
                                       ScreenToLinear(lMaterial->EmissiveColor.g) * lStrength,
                                       ScreenToLinear(lMaterial->EmissiveColor.b) * lStrength };

        // Its own shader: the values are read every frame, so a saved edit shows on the next one.
        if (IShader* lShader = ResolveMaterialShader(lMaterial->Shader, bInInstanced))
        {
            QuadMaterial& lShading = lResolved.Shading;
            lShading.Shader   = lShader;
            lShading.Block    = MakeMaterialBlock(*lMaterial, WorldTimeFor(InWorld), m_AppTime);
            lShading.Texture0 = ResolveTexture(lMaterial->Texture0);
            lShading.Texture1 = ResolveTexture(lMaterial->Texture1);
        }
        return lResolved;
    }

    IShader* RendererManager::ResolveMaterialShader(const TAssetRef<SpriteShader>& InShader, const bool bInInstanced)
    {
        if (InShader.IsEmpty() || m_MaterialShaders == nullptr)
        {
            return nullptr;
        }

        const OpaaxStringID lKey(InShader.Path);
        auto lIt = m_ShaderAssetCache.find(lKey.GetId());
        if (lIt == m_ShaderAssetCache.end())
        {
            // Kept even when it fails to load: the cache below logs it once.
            lIt = m_ShaderAssetCache.emplace(lKey.GetId(),
                                             LoadAsset(OpaaxApplication::GetAppService<IEngine>().GetResources(),
                                                       OpaaxApplication::GetAppService<IPaths>(), InShader)).first;
        }

        return m_MaterialShaders->Resolve(InShader.Path, lIt->second.Get(), bInInstanced ? &m_InstancedVertexSrc : nullptr);
    }

    double RendererManager::WorldTimeFor(const World& InWorld) const
    {
        // A drawn world sits between its last two steps (PoseFor): its time does too. Paused, the
        // alpha holds, so the time stands still. An Edit world takes no fixed steps: its time (a
        // material preview's clock) is drawn as it is.
        const double lStepped = InWorld.GetSteppedTime();
        if (!m_bInterpolate || InWorld.GetStepCount() == 0 || InWorld.GetMode() != EWorldMode::Play)
        {
            return lStepped;
        }

        return lStepped - (1.0 - static_cast<double>(m_FrameAlpha)) * InWorld.GetLastStepDelta();
    }

    RendererManager::LightingMaps RendererManager::RenderLightingMaps(World& InWorld, Renderer2D& InRenderer,
                                                                      const Bounds2D& InView, const float InPixelsPerUnit,
                                                                      const EnvironmentComponent& InEnvironment,
                                                                      LightsBlock2D& InOutLights)
    {
        ScenePipeline2D& lPipeline = m_RenderSystem->GetScenePipeline();
        ICommandBuffer*  lCommands = m_RenderSystem->GetCommandBuffer();

        // What the view needs from the casters.
        ShadowBlock2D lShadows;
        const bool bShadows   = lPipeline.CanShadow() && BuildShadowBlock2D(InOutLights, lShadows) > 0;
        const bool bOcclusion = lPipeline.CanAmbientOcclusion() && InEnvironment.bAmbientOcclusion
                             && InEnvironment.AOStrength > 0.f;

        bool bHasCaster = false;
        if (bShadows || bOcclusion)
        {
            InWorld.Each<ShadowCaster2DComponent>([&bHasCaster](EntityID, const ShadowCaster2DComponent& InCaster)
            {
                bHasCaster = bHasCaster || InCaster.bEnabled;
            });
        }

        LightingMaps lMaps;
        if (lCommands == nullptr || !bHasCaster)
        {
            ClearShadowRows2D(InOutLights);
            return lMaps;
        }

        // Shadows need the lights' reach; ambient occlusion only the view.
        const OcclusionLayout2D lLayout = MakeOcclusionLayout2D(InView, InPixelsPerUnit, bShadows ? lShadows : ShadowBlock2D{});
        const Vector2F          lMin    = lLayout.Bounds.Min();
        const Vector2F          lSize   = lLayout.Bounds.Size();
        lShadows.OcclusionRect = Vector4F{ lMin.x, lMin.y, lSize.x, lSize.y };

        // The casters' coverage over the layout's area: its bounds match its pixels exactly.
        RenderView lView;
        lView.ViewProjection = MakeViewProjection(CameraView{ lLayout.Bounds.Center, lLayout.Bounds.HalfExtent.y },
                                                  lLayout.Width, lLayout.Height);
        lView.Viewport       = Viewport{ 0, 0, lLayout.Width, lLayout.Height };
        lView.bOcclusion     = true;

        const Vector4F lNothing{ 0.f, 0.f, 0.f, 0.f };
        m_RenderSystem->BeginPass(lPipeline.PrepareOcclusion(lLayout.Width, lLayout.Height), lView, ELoadOp::Clear, &lNothing);
        const Uint32 lCasters = DrawShadowCasters(InWorld, InRenderer);
        m_RenderSystem->EndPass();

        // Every caster hidden: nothing can cast or occlude.
        if (lCasters > 0 && bShadows)
        {
            lMaps.Shadow = lPipeline.BuildShadowMap(*lCommands, lShadows);
        }

        if (lMaps.Shadow == nullptr)
        {
            ClearShadowRows2D(InOutLights);
        }

        if (lCasters > 0 && bOcclusion)
        {
            lMaps.AmbientOcclusion = lPipeline.BuildAmbientOcclusion(
                *lCommands, AmbientOcclusionSigma2D(InEnvironment.AORadius, lLayout));
            if (lMaps.AmbientOcclusion != nullptr)
            {
                PackAmbientOcclusion2D(InOutLights, lLayout, InEnvironment.AOStrength);
            }
        }

        return lMaps;
    }

    Uint32 RendererManager::DrawShadowCasters(World& InWorld, Renderer2D& InRenderer)
    {
        Uint32 lDrawn = 0;
        InWorld.Each<TransformComponent, ShadowCaster2DComponent>(
            [this, &InRenderer, &InWorld, &lDrawn](EntityID InEntity, TransformComponent& InXf, ShadowCaster2DComponent& InCaster)
            {
                if (!InCaster.bEnabled)
                {
                    return;
                }

                Entity            lEntity(InEntity, &InWorld);
                const DisplayPose lPose     = PoseFor(InWorld, InEntity, InXf);
                const float       lRotation = Maths::DegreesToRadians(lPose.RotationDeg);

                // Its silhouette: the sprite's alpha, or the whole quad.
                if (const SpriteComponent* lSprite = lEntity.TryGet<SpriteComponent>())
                {
                    ResolvedSpriteImage lImage;
                    if (lSprite->bVisible && ResolveSpriteDraw(*lSprite, lImage))
                    {
                        DrawSpriteAt(InRenderer, *lSprite, lImage, lPose, QuadLighting{}, QuadMaterial{});
                        ++lDrawn;
                    }
                }
                else if (const QuadComponent* lQuad = lEntity.TryGet<QuadComponent>())
                {
                    InRenderer.DrawQuad(lPose.Position, lQuad->Size * lPose.Scale, lQuad->Color, lRotation);
                    ++lDrawn;
                }
            });
        return lDrawn;
    }

    bool RendererManager::ReceivesShadows(World& InWorld, const EntityID InEntity)
    {
        const ShadowCaster2DComponent* lCaster = Entity(InEntity, &InWorld).TryGet<ShadowCaster2DComponent>();
        return lCaster == nullptr || !lCaster->bEnabled || lCaster->bSelfShadows;
    }

    const EnvironmentComponent* RendererManager::FindEnvironment(World& InWorld)
    {
        const EnvironmentComponent* lFound = nullptr;
        InWorld.Each<EnvironmentComponent>([&lFound](EntityID, const EnvironmentComponent& InEnvironment)
        {
            if (lFound == nullptr) { lFound = &InEnvironment; }
        });
        return lFound;
    }

    void RendererManager::DrawWorld(World& InWorld, Renderer2D& InRenderer)
    {
        // A solid quad per QuadComponent, a textured one per Sprite, glyphs per Text.
        InWorld.Each<TransformComponent, QuadComponent>(
            [this, &InRenderer, &InWorld](EntityID InEntity, TransformComponent& InXf, QuadComponent& InComp)
            {
                const DisplayPose lPose = PoseFor(InWorld, InEntity, InXf);

                QuadLighting lLighting;
                lLighting.bReceiveShadows = ReceivesShadows(InWorld, InEntity);

                // Scale multiplies the component's Size.
                InRenderer.DrawQuad(lPose.Position, InComp.Size * lPose.Scale, InComp.Color,
                                    Maths::DegreesToRadians(lPose.RotationDeg), ERenderLayer::Default, 0,
                                    QuadMask{}, lLighting);
            });

        DrawWorldSprites(InWorld, InRenderer);
        DrawWorldTexts(InWorld, InRenderer);

        // Last: the workers had until now to finish the step.
        DrawWorldParticles(InWorld, InRenderer);
    }

    void RendererManager::DrawWorldParticles(World& InWorld, Renderer2D& InRenderer)
    {
        ParticleSubsystem* const lParticles = InWorld.GetSubsystems().GetSubsystem<ParticleSubsystem>();
        if (lParticles == nullptr || lParticles->GetPlaying().empty())
        {
            return;
        }

        lParticles->Finish();

        // Between the last two steps, as entities (PoseFor). Only the active world is stepped by the clock.
        const bool  bBetweenSteps = m_bInterpolate && m_WorldManager != nullptr && m_WorldManager->GetActiveWorld() == &InWorld;
        const float lRewind       = bBetweenSteps ? (1.f - m_FrameAlpha) * static_cast<float>(InWorld.GetLastStepDelta())
                                                  : 0.f;

        for (const TUniquePtr<ParticlePlaying>& lPlaying : lParticles->GetPlaying())
        {
            for (const ParticleEmitterInstance& lInstance : lPlaying->Instance.GetEmitters())
            {
                const ParticleEmitter* const   lEmitter = lInstance.GetEmitter();
                const TDynArray<QuadInstance>& lQuads   = lInstance.GetInstances();
                if (lEmitter == nullptr || lQuads.empty())
                {
                    continue;
                }

                // No image at all: plain squares.
                ITexture2D*  lTexture = nullptr;
                SpriteUVRect lUV;
                if ((!lEmitter->Texture.IsEmpty() || !lEmitter->Sheet.IsEmpty())
                    && !ResolveImage(lEmitter->Texture, lEmitter->Sheet, -1, lTexture, lUV, nullptr))
                {
                    continue;
                }

                ResolvedMaterial lMaterial = ResolveMaterial(lEmitter->Material, InWorld, /*bInInstanced*/ true);
                lMaterial.Shading.Blend    = lEmitter->Blend == EParticleBlend::Glow ? EBlendMode::Glow : EBlendMode::Alpha;

                InRenderer.DrawInstances({ lQuads.data(), static_cast<Uint32>(lQuads.size()), lEmitter->Aspect, lRewind },
                                         lTexture, lEmitter->Layer, lEmitter->OrderInLayer, lMaterial.Lighting,
                                         lMaterial.Shading);
            }
        }
    }

    void RendererManager::DrawOverlays(World* InWorld, Renderer2D& InRenderer, const EOverlayFilter InFilter)
    {
        // Read per pass, cleared once per frame. A primitive without a world belongs to the active
        // world; other worlds only draw what was queued for them.
        const World* const lActive = (m_WorldManager != nullptr) ? m_WorldManager->GetActiveWorld() : nullptr;
        const auto lBelongsHere = [InWorld, lActive](const World* InSource)
        {
            return (InSource != nullptr ? InSource : lActive) == InWorld;
        };

        const auto lPasses = [InFilter](const ERenderLayer InLayer)
        {
            const bool bBehind = InLayer < ERenderLayer::Default;
            return InFilter == EOverlayFilter::All || (InFilter == EOverlayFilter::BehindWorld) == bBehind;
        };

        // Helpers keep their colour whatever the level's lighting.
        QuadLighting lUnlit;
        lUnlit.bLit = false;

        // Each line is a thin rotated quad, on its own layer (the grid is behind world geometry).
        for (const DebugLine& lLine : m_DebugDraw.GetLines())
        {
            if (!lBelongsHere(lLine.Source) || !lPasses(lLine.Layer)) { continue; }

            const DebugQuad lQuad = ToQuad(lLine);
            InRenderer.DrawQuad(lQuad.Center, lQuad.Size, lLine.Color, lQuad.RotationRad, lLine.Layer, 0,
                                QuadMask{}, lUnlit);
        }

        // Boxes are one hollow quad each, same layer rule.
        for (const DebugBox& lBox : m_DebugDraw.GetBoxes())
        {
            if (!lBelongsHere(lBox.Source) || !lPasses(lBox.Layer)) { continue; }

            InRenderer.DrawQuadOutline(lBox.Center, lBox.Size, lBox.Color, lBox.Thickness,
                                       lBox.RotationRad, lBox.Layer, 0, QuadMask{}, lUnlit);
        }
    }

    void RendererManager::RenderCanvases(IRenderTarget& InTarget, const bool bInCaptures)
    {
        const Uint32 lWidth  = InTarget.GetWidth();
        const Uint32 lHeight = InTarget.GetHeight();

        for (const UICanvasRequest& lRequest : m_SubmittedCanvases)
        {
            // A canvas with its own target is drawn only there, and world canvases are not drawn into it.
            if (lRequest.Target != nullptr) { continue; }

            if (bInCaptures)
            {
                CaptureAt(ECaptureMoment::BeforeLayer, lRequest.Layer);
            }

            // Load, not Clear: the canvas goes over the world.
            RenderCanvasPass(*lRequest.Canvas, InTarget, ELoadOp::Load);
        }

        if (!m_bLoggedFirstUI)
        {
            m_bLoggedFirstUI = true;
            OPAAX_LOG(LogRendererManager, Info, "First UI frame: {} canvas(es) over a {}x{} target, {} layout(s)",
                      static_cast<Uint64>(m_SubmittedCanvases.size()), lWidth, lHeight, m_UILayouts);
        }
    }

    void RendererManager::RenderCanvasPass(UICanvas& InCanvas, IRenderTarget& InTarget, const ELoadOp InLoadOp,
                                           const CameraView* InView)
    {
        const Uint32 lWidth  = InTarget.GetWidth();
        const Uint32 lHeight = InTarget.GetHeight();

        if (lWidth == 0 || lHeight == 0) { return; }

        // A canvas with a hidden root opens no pass, so a loading screen costs nothing when hidden.
        if (!InCanvas.Root().bVisible) { return; }

        // The target size drives the layout, unless the submitter gave its own view
        // (then it already laid the canvas out).
        if (InView == nullptr)
        {
            InCanvas.SetTargetSize(lWidth, lHeight);
        }

        const UIBuildContext lContext{ this };
        const UICanvasStats  lStats = InCanvas.Update(lContext);
        m_UILayouts  += lStats.Layouts;
        m_UIRebuilds += lStats.Rebuilds;

        RenderView lView;
        lView.ViewProjection = MakeViewProjection(InView != nullptr ? *InView : InCanvas.MakeView(), lWidth, lHeight);
        lView.Viewport       = Viewport{ 0, 0, lWidth, lHeight };

        m_RenderSystem->BeginPass(InTarget, lView, InLoadOp);
        InCanvas.Submit(m_RenderSystem->GetRenderer2D());
        m_RenderSystem->EndPass();
    }

    void RendererManager::ReportPassCount(Uint32 InPasses)
    {
        if (InPasses <= 1 || m_bMultiPassLogged)
        {
            return;
        }

        m_bMultiPassLogged = true;

        OPAAX_LOG(LogRendererManager, Info, "Frame composed of {} render passes — the first multi-view frame", InPasses);
    }
    
    void RendererManager::DrawWorldSprites(World& InWorld, Renderer2D& InRenderer)
    {
        InWorld.Each<TransformComponent, SpriteComponent>(
            [this, &InRenderer, &InWorld](EntityID InEntity, TransformComponent& InXf, SpriteComponent& InSprite)
            {
                if (!InSprite.bVisible)
                {
                    return;
                }

                ResolvedSpriteImage lImage;
                if (!ResolveSpriteDraw(InSprite, lImage))
                {
                    return;
                }

                const DisplayPose lPose = PoseFor(InWorld, InEntity, InXf);

                ResolvedMaterial lMaterial         = ResolveMaterial(InSprite.Material, InWorld);
                lMaterial.Lighting.bReceiveShadows = ReceivesShadows(InWorld, InEntity);

                const SpritePiecesInfo lInfo = DrawSpriteAt(InRenderer, InSprite, lImage, lPose, lMaterial.Lighting,
                                                            lMaterial.Shading);
                if (lInfo.bStretched)
                {
                    const Entity lEntity(InEntity, &InWorld);
                    if (m_WarnedStretchedSprites.insert(lEntity.GetGuid()).second)
                    {
                        OPAAX_LOG(LogRendererManager, Warn,
                                  "Sprite '{}' would take more than {} tiles: drawn stretched. Raise BorderScale or use bigger art",
                                  lEntity.GetName().CStr(), WORLD_MAX_TILED_QUADS);
                    }
                }
            });
    }

    SpritePiecesInfo RendererManager::DrawSpriteAt(Renderer2D& InRenderer, const SpriteComponent& InSprite,
                                       const ResolvedSpriteImage& InImage, const DisplayPose& InPose,
                                       const QuadLighting& InLighting, const QuadMaterial& InMaterial)
    {
        const float    lRotation = Maths::DegreesToRadians(InPose.RotationDeg);
        const Vector4F lUVFrame  = MakeUVBounds(InImage.UVMin, InImage.UVMax);

        SpritePiecesInfo lInfo;
        if (InSprite.DrawMode != ESpriteDrawMode::Simple)
        {
            m_SpritePieces.clear();
            lInfo = BuildSpritePieces(InSprite, InImage.Pixels, InImage.FrameBorder, m_SpritePieces);
        }

        if (lInfo.Mode == ESpriteDrawMode::Simple)
        {
            InRenderer.DrawSprite(InPose.Position, InSprite.Size * InPose.Scale, *InImage.Texture, InSprite.Color,
                                  lRotation, InSprite.Layer, InSprite.OrderInLayer, InImage.UVMin, InImage.UVMax,
                                  QuadMask{}, InLighting, lUVFrame, InMaterial);
            return lInfo;
        }

        MapSliceUVsInto(m_SpritePieces, InImage.UVMin, InImage.UVMax);
        const SpritePlacement lPlacement = SpritePlacement::Make(InPose.Position, lRotation, InPose.Scale);

        for (const SliceQuad& lPiece : m_SpritePieces)
        {
            InRenderer.DrawSpritePiece(PlaceSpritePiece(lPiece, lPlacement), *InImage.Texture, InSprite.Color, lRotation,
                                       InSprite.Layer, InSprite.OrderInLayer, lPiece.UVMin, lPiece.UVMax,
                                       InLighting, lUVFrame, InMaterial);
        }

        return lInfo;
    }

    void RendererManager::DrawWorldTexts(World& InWorld, Renderer2D& InRenderer)
    {
        InWorld.Each<TransformComponent, TextComponent>(
            [this, &InRenderer, &InWorld](EntityID InEntity, TransformComponent& InXf, TextComponent& InText)
            {
                if (!InText.bVisible || InText.Text.IsEmpty())
                {
                    return;
                }

                const FontFaceView lFace = ResolveTextDraw(InText);
                if (!lFace.IsValid())
                {
                    return;
                }

                const DisplayPose lPose = PoseFor(InWorld, InEntity, InXf);

                // Scale multiplies the authored size (X only).
                TextDrawParams lParams;
                lParams.Color           = InText.Color;
                lParams.Size            = InText.Size * lPose.Scale.x;
                lParams.LineHeightScale = InText.LineHeightScale;
                lParams.bKerning        = InText.bKerning;
                lParams.Layer           = InText.Layer;
                lParams.OrderInLayer    = InText.OrderInLayer;

                Text2D::DrawString(InRenderer, InText.Text.CStr(), lPose.Position, lFace, lParams);
            });
    }

    bool RendererManager::ResolveImage(const TAssetRef<Texture2D>& InTexture, const TAssetRef<SpriteSheet>& InSheet,
                                       const Int32 InFrame, ITexture2D*& OutTexture, SpriteUVRect& OutUV,
                                       const SpriteFrame** OutFrame)
    {
        // A sheet wins over a texture. No image at all draws nothing.
        const SpriteSheet* lSheet = ResolveSheet(InSheet);

        if (lSheet == nullptr)
        {
            OutTexture = ResolveTexture(InTexture);
            OutUV      = SpriteUVRect{};

            return OutTexture != nullptr;
        }

        OutTexture = ResolveTexture(lSheet->Texture);
        if (OutTexture == nullptr)
        {
            return false;
        }

        const SpriteFrame* lFrame = lSheet->FrameAt(InFrame);

        if (lFrame == nullptr)
        {
            // A sheet with no frames is its whole texture. A missing frame index warns once.
            if (InFrame >= 0 && lSheet->FrameCount() > 0)
            {
                const Uint32 lKey = OpaaxStringID(InSheet.Path).GetId();

                if (m_WarnedFrameRange.emplace(lKey).second)
                {
                    OPAAX_LOG(LogRendererManager, Warn, "Sheet '{}' has no frame {} ({} frame(s)) — drawing the whole texture",
                              InSheet.Path.CStr(), InFrame, lSheet->FrameCount());
                }
            }

            OutUV = SpriteUVRect{};
            return true;
        }

        OutUV = MakeFrameUV(*lFrame, OutTexture->GetWidth(), OutTexture->GetHeight());

        if (OutFrame != nullptr)
        {
            *OutFrame = lFrame;
        }

        return true;
    }

    bool RendererManager::ResolveSpriteDraw(const SpriteComponent& InSprite, ResolvedSpriteImage& OutImage)
    {
        SpriteUVRect       lUV;
        const SpriteFrame* lFrame = nullptr;
        if (!ResolveImage(InSprite.Texture, InSprite.Sheet, InSprite.Frame, OutImage.Texture, lUV, &lFrame))
        {
            return false;
        }

        OutImage.UVMin = lUV.UVMin;
        OutImage.UVMax = lUV.UVMax;

        // A frame without a size draws the whole texture.
        if (lFrame != nullptr && lFrame->Size.x > 0.f && lFrame->Size.y > 0.f)
        {
            OutImage.Pixels      = lFrame->Size;
            OutImage.FrameBorder = lFrame->Border;
        }
        else
        {
            OutImage.Pixels      = { static_cast<float>(OutImage.Texture->GetWidth()),
                                     static_cast<float>(OutImage.Texture->GetHeight()) };
            OutImage.FrameBorder = Margin{};
        }

        return true;
    }

    bool RendererManager::DescribeSprite(const SpriteComponent& InSprite, SpritePiecesInfo& OutInfo)
    {
        ResolvedSpriteImage lImage;
        if (!ResolveSpriteDraw(InSprite, lImage))
        {
            return false;
        }

        TDynArray<SliceQuad> lPieces;
        OutInfo = BuildSpritePieces(InSprite, lImage.Pixels, lImage.FrameBorder, lPieces);
        return true;
    }

    // =========================================================================
    // Painting — the paint queued since the last frame, drawn before the frame's views so the sprites
    //   naming the textures show it the same frame.
    // =========================================================================
    void RendererManager::PaintTextures()
    {
        ICommandBuffer* lCmd = m_RenderSystem != nullptr ? m_RenderSystem->GetCommandBuffer() : nullptr;
        if (m_PaintQueue.IsEmpty() || lCmd == nullptr)
        {
            return;
        }

        Renderer2D& lRenderer = m_RenderSystem->GetRenderer2D();

        // Brushes read through their mipmaps whatever the project's filter: painted once, a stamp read
        // without them would keep its aliasing in the texture for good.
        const ETextureFilter lProjectFilter = m_RenderSystem->GetTextureFilter();
        if (lProjectFilter != ETextureFilter::Smooth)
        {
            m_RenderSystem->SetTextureFilter(ETextureFilter::Smooth);
        }

        for (const PaintWork& lWork : m_PaintQueue.GetWork())
        {
            Texture2D*    lTexture = lWork.Target.GetTexture();
            IFramebuffer* lTarget  = lTexture != nullptr ? lTexture->GetPaintTarget() : nullptr;
            ITexture2D*   lGpu     = lTexture != nullptr ? lTexture->GetTexture() : nullptr;
            if (lTarget == nullptr || lGpu == nullptr)
            {
                continue;
            }

            OffscreenRenderTarget lRenderTarget(lTarget);
            const Uint32 lWidth  = lGpu->GetWidth();
            const Uint32 lHeight = lGpu->GetHeight();

            for (const PaintOp& lOp : lWork.Ops)
            {
                if (lOp.Kind == EPaintOp::Clear)
                {
                    // No sprite pass: what a pass draws waits for its end, a clear does not.
                    const bool bWhole = lOp.Region.X == 0 && lOp.Region.Y == 0 && lOp.Region.Width == lWidth
                                     && lOp.Region.Height == lHeight;
                    lCmd->BeginRenderPass(lRenderTarget, bWhole ? ELoadOp::Clear : ELoadOp::Load, lOp.Color);
                    if (!bWhole)
                    {
                        lCmd->ClearRect(lOp.Region, lOp.Color);
                    }
                    lCmd->EndRenderPass();
                    ++m_PaintPasses;
                    continue;
                }

                const RenderView lView = MakePaintView(lWidth, lHeight, BlendModeOf(lOp.Mode));
                for (Uint32 lFirst = 0; lFirst < lOp.StampCount; lFirst += MAX_STAMPS_PER_PASS)
                {
                    const Uint32 lCount = Maths::Min(MAX_STAMPS_PER_PASS, lOp.StampCount - lFirst);

                    m_RenderSystem->BeginPass(lRenderTarget, lView, ELoadOp::Load);
                    for (Uint32 lIndex = 0; lIndex < lCount; ++lIndex)
                    {
                        DrawPaintStamp(lRenderer, lWork.Stamps[lOp.FirstStamp + lFirst + lIndex], lIndex, *lGpu);
                    }
                    m_RenderSystem->EndPass();
                    ++m_PaintPasses;
                }

                m_PaintedStamps    += lOp.StampCount;
                m_FramePaintStamps += lOp.StampCount;
            }

            // Once per texture and frame, after all of its paint.
            lGpu->GenerateMipmaps();
        }

        if (lProjectFilter != ETextureFilter::Smooth)
        {
            m_RenderSystem->SetTextureFilter(lProjectFilter);
        }
    }

    void RendererManager::DrawPaintStamp(Renderer2D& InRenderer, const PaintStamp& InStamp, const Uint32 InIndex,
                                         const ITexture2D& InTarget)
    {
        QuadLighting lUnlit;
        lUnlit.bLit = false;

        if (InStamp.Texture.IsEmpty() && InStamp.Sheet.IsEmpty())
        {
            InRenderer.DrawQuad(InStamp.Center, InStamp.Size, InStamp.Color, InStamp.Rotation, ERenderLayer::Default,
                                PaintOrderInLayer(InIndex), QuadMask{}, lUnlit);
            return;
        }

        ITexture2D*  lBrush = nullptr;
        SpriteUVRect lUV;
        const bool   bFound = ResolveImage(InStamp.Texture, InStamp.Sheet, InStamp.Frame, lBrush, lUV);

        // A missing brush would paint the placeholder's magenta in for good; the target itself cannot be read.
        if (!bFound || lBrush == m_MissingTexture.get() || lBrush == &InTarget)
        {
            const OpaaxString& lPath = InStamp.Sheet.IsEmpty() ? InStamp.Texture.Path : InStamp.Sheet.Path;
            if (m_WarnedPaint.emplace(OpaaxStringID(lPath).GetId()).second)
            {
                OPAAX_LOG(LogRendererManager, Warn, "Paint: the brush '{}' {} — its stamps are skipped", lPath.CStr(),
                          lBrush == &InTarget ? "is the texture painted" : "is not loaded");
            }
            return;
        }

        InRenderer.DrawSprite(InStamp.Center, InStamp.Size, *lBrush, InStamp.Color, InStamp.Rotation, ERenderLayer::Default,
                              PaintOrderInLayer(InIndex), lUV.UVMin, lUV.UVMax, QuadMask{}, lUnlit,
                              MakeUVBounds(lUV.UVMin, lUV.UVMax));
    }

    const SpriteSheet* RendererManager::ResolveSheet(const TAssetRef<SpriteSheet>& InRef)
    {
        if (InRef.IsEmpty())
        {
            return nullptr;
        }

        const OpaaxStringID lKey(InRef.Path);

        auto lIt = m_SheetCache.find(lKey.GetId());
        if (lIt == m_SheetCache.end())
        {
            // Cached even when loading failed, so a missing file is not retried every frame.
            lIt = m_SheetCache.emplace(lKey.GetId(),
                                       LoadAsset(OpaaxApplication::GetAppService<IEngine>().GetResources(),
                                                 OpaaxApplication::GetAppService<IPaths>(), InRef)).first;

            if (lIt->second.Get() == nullptr)
            {
                OPAAX_LOG(LogRendererManager, Warn, "Sheet '{}' did not load — the sprite draws nothing",
                          InRef.Path.CStr());
            }
        }

        return lIt->second.Get();
    }

    ITexture2D* RendererManager::ResolveTexture(const TAssetRef<Texture2D>& InRef)
    {
        if (InRef.IsEmpty())
        {
            return nullptr;
        }

        const OpaaxStringID lKey(InRef.Path);

        if (IsRuntimePath(OpaaxStringView(InRef.Path)))
        {
            return ResolveRuntimeTexture(InRef.Path, lKey.GetId());
        }

        auto lIt = m_TextureCache.find(lKey.GetId());
        if (lIt == m_TextureCache.end())
        {
            // Cached even when loading failed, so a missing file is not retried every frame.
            lIt = m_TextureCache.emplace(lKey.GetId(),
                                         LoadAsset(OpaaxApplication::GetAppService<IEngine>().GetResources(),
                                                   OpaaxApplication::GetAppService<IPaths>(), InRef)).first;

            // Logged once per texture, success or failure (on separate lines).
            if (const Texture2D* lLoaded = lIt->second.Get())
            {
                OPAAX_LOG(LogRendererManager, Trace, "Texture '{}' -> {}x{}",
                          InRef.Path.CStr(), lLoaded->GetWidth(), lLoaded->GetHeight());
            }
            else
            {
                OPAAX_LOG(LogRendererManager, Warn, "Texture '{}' did not load — drawing the placeholder",
                          InRef.Path.CStr());
            }
        }

        // Null without a device: not drawable. No log.
        const Texture2D* lTexture = lIt->second.Get();
        return (lTexture != nullptr) ? lTexture->GetTexture() : m_MissingTexture.get();
    }

    ITexture2D* RendererManager::ResolveRuntimeTexture(const OpaaxString& InPath, const Uint32 InKey)
    {
        // Looked up each time, never kept: the game's handle alone decides when it is released.
        // The pointer stays valid for this frame (released resources go at the next update).
        const TAssetHandle<Texture2D> lHandle =
            FindAsset<Texture2D>(OpaaxApplication::GetAppService<IEngine>().GetResources(),
                                 OpaaxApplication::GetAppService<IPaths>(), InPath);

        if (const Texture2D* lTexture = lHandle.Get())
        {
            m_WarnedRuntimeTextures.erase(InKey);
            return lTexture->GetTexture();
        }

        // Not made yet, or released: nothing drawn rather than magenta (a missing fog must not paint the level).
        if (m_WarnedRuntimeTextures.emplace(InKey).second)
        {
            OPAAX_LOG(LogRendererManager, Warn, "Runtime texture '{}' does not exist (not made yet, or released) — "
                      "drawing nothing", InPath.CStr());
        }

        return nullptr;
    }

    FontFaceView RendererManager::ResolveFace(const TAssetRef<FontFace>& InRef)
    {
        if (InRef.IsEmpty())
        {
            return FontFaceView{};
        }

        const OpaaxStringID lKey(InRef.Path);

        auto lIt = m_FaceCache.find(lKey.GetId());
        if (lIt == m_FaceCache.end())
        {
            // Cached even when loading failed, so a missing file is not retried every frame.
            lIt = m_FaceCache.emplace(lKey.GetId(),
                                      LoadAsset(OpaaxApplication::GetAppService<IEngine>().GetResources(),
                                                OpaaxApplication::GetAppService<IPaths>(), InRef)).first;

            if (lIt->second.Get() == nullptr)
            {
                OPAAX_LOG(LogRendererManager, Warn, "Face '{}' did not load — the text draws tofu",
                          InRef.Path.CStr());
            }
        }

        // A face that did not load lays out as boxes, which makes the problem obvious.
        const FontFace* lFace = lIt->second.Get();
        if (lFace == nullptr)
        {
            return FontFaceView{ &TofuFace(), nullptr };
        }

        // The atlas is null without a device; the layout is still done, nothing is drawn.
        return FontFaceView{ &lFace->GetData(), lFace->GetAtlas() };
    }

    FontFaceView RendererManager::ResolveFace(const char* InAssetPath)
    {
        TAssetRef<FontFace> lRef;
        lRef.Path = OpaaxString(InAssetPath);
        return ResolveFace(lRef);
    }

    ITexture2D* RendererManager::ResolveTexture(const char* InAssetPath)
    {
        TAssetRef<Texture2D> lRef;
        lRef.Path = OpaaxString(InAssetPath);
        return ResolveTexture(lRef);
    }

    const Asset* RendererManager::ResolveAsset(const char* InAssetPath)
    {
        if (InAssetPath == nullptr || *InAssetPath == 0)
        {
            return nullptr;
        }

        const OpaaxStringID lKey(InAssetPath);

        auto lIt = m_UIAssetCache.find(lKey.GetId());
        if (lIt == m_UIAssetCache.end())
        {
            // Cached even when loading failed, so a missing file is not retried every frame; the
            // modifier that asked says what it does instead.
            lIt = m_UIAssetCache.emplace(lKey.GetId(),
                                         LoadAsset<Asset>(OpaaxApplication::GetAppService<IEngine>().GetResources(),
                                                          OpaaxApplication::GetAppService<IPaths>(),
                                                          OpaaxString(InAssetPath))).first;
        }

        return lIt->second.Get();
    }

    Uint64 RendererManager::GetRevision()
    {
        return OpaaxApplication::GetAppService<IEngine>().GetResources().GetReloadCount();
    }

    UISheetFrameView RendererManager::ResolveSheetFrame(const char* InSheetPath, const Int32 InFrame)
    {
        TAssetRef<SpriteSheet> lRef;
        lRef.Path = OpaaxString(InSheetPath);

        UISheetFrameView lView;

        const SpriteSheet* lSheet = ResolveSheet(lRef);
        if (lSheet == nullptr)
        {
            return lView;
        }

        lView.Texture = ResolveTexture(lSheet->Texture);
        if (lView.Texture == nullptr)
        {
            return lView;   // still uploading
        }

        lView.SizePx = { static_cast<float>(lView.Texture->GetWidth()), static_cast<float>(lView.Texture->GetHeight()) };

        // A missing frame is the whole texture, warned once.
        const SpriteFrame* lFrame = lSheet->FrameAt(InFrame);
        if (lFrame == nullptr)
        {
            if (InFrame >= 0 && lSheet->FrameCount() > 0 && m_WarnedFrameRange.emplace(OpaaxStringID(lRef.Path).GetId()).second)
            {
                OPAAX_LOG(LogRendererManager, Warn, "Sheet '{}' has no frame {} ({} frame(s)) — drawing the whole texture",
                          InSheetPath, InFrame, lSheet->FrameCount());
            }
            return lView;
        }

        const SpriteUVRect lUV = MakeFrameUV(*lFrame, lView.Texture->GetWidth(), lView.Texture->GetHeight());
        lView.UVMin  = lUV.UVMin;
        lView.UVMax  = lUV.UVMax;
        lView.SizePx = lFrame->Size;
        lView.Border    = lFrame->Border;
        lView.SliceMode = lFrame->SliceMode;
        return lView;
    }

    const FontFamily* RendererManager::ResolveFamily(const TAssetRef<FontFamily>& InRef)
    {
        if (InRef.IsEmpty())
        {
            return nullptr;
        }

        const OpaaxStringID lKey(InRef.Path);

        auto lIt = m_FamilyCache.find(lKey.GetId());
        if (lIt == m_FamilyCache.end())
        {
            lIt = m_FamilyCache.emplace(lKey.GetId(),
                                        LoadAsset(OpaaxApplication::GetAppService<IEngine>().GetResources(),
                                                  OpaaxApplication::GetAppService<IPaths>(), InRef)).first;

            if (lIt->second.Get() == nullptr)
            {
                OPAAX_LOG(LogRendererManager, Warn, "Family '{}' did not load — the text draws nothing",
                          InRef.Path.CStr());
            }
        }

        return lIt->second.Get();
    }

    FontFaceView RendererManager::ResolveTextDraw(const TextComponent& InText)
    {
        // A family wins over a face. Neither draws nothing.
        const FontFamily* lFamily = ResolveFamily(InText.Font);

        if (lFamily == nullptr)
        {
            return ResolveFace(InText.Face);
        }

        const FontFamilyEntry* lEntry = lFamily->Find(InText.Style);

        // Warn once per (family, style), not every frame.
        const Uint64 lWarnKey = (static_cast<Uint64>(OpaaxStringID(InText.Font.Path).GetId()) << 32)
                              |  static_cast<Uint64>(PackStyle(InText.Style));

        if (lEntry == nullptr)
        {
            if (m_WarnedFontStyle.emplace(lWarnKey).second)
            {
                OPAAX_LOG(LogRendererManager, Warn, "Family '{}' has no {} face — the text draws tofu",
                          InText.Font.Path.CStr(), ToString(InText.Style.Subset));
            }

            return FontFaceView{ &TofuFace(), nullptr };
        }

        if (lEntry->Style != InText.Style && m_WarnedFontStyle.emplace(lWarnKey).second)
        {
            // Warn when falling back, naming both styles.
            OPAAX_LOG(LogRendererManager, Warn,
                      "Family '{}' has no {}/{}/{} face — drawing {}/{}/{} instead",
                      InText.Font.Path.CStr(),
                      ToString(InText.Style.Width), ToString(InText.Style.Slant), ToString(InText.Style.Weight),
                      ToString(lEntry->Style.Width), ToString(lEntry->Style.Slant), ToString(lEntry->Style.Weight));
        }

        return ResolveFace(lEntry->Face);
    }

    void RendererManager::SubmitRenderView(IRenderTarget& InTarget, const CameraView& InView, bool bInDrawOverlays,
                                           World* InSource, bool bInDrawUI)
    {
        m_SubmittedViews.emplace_back(RenderPassRequest{ &InTarget, InView, bInDrawOverlays, bInDrawUI, InSource });
    }

    void RendererManager::SubmitWorldView(IRenderTarget& InTarget, bool bInDrawOverlays, World* InSource, bool bInDrawUI)
    {
        m_SubmittedViews.emplace_back(RenderPassRequest{ &InTarget, CameraView{}, bInDrawOverlays, bInDrawUI, InSource,
                                                         /*bWorldView*/ true });
    }

    void RendererManager::SubmitCameraView(IRenderTarget& InTarget, const EntityID InCamera, const bool bInDrawOverlays,
                                           CameraView* OutDrawnView, World* InSource)
    {
        RenderPassRequest lRequest{ &InTarget, CameraView{}, bInDrawOverlays, /*bDrawUI*/ false, InSource };
        lRequest.Camera       = InCamera;
        lRequest.OutDrawnView = OutDrawnView;
        m_SubmittedViews.emplace_back(lRequest);
    }

    CameraView RendererManager::FrameCamera(World& InWorld, const EntityID InCamera) const
    {
        const Entity lCamera{ InCamera, &InWorld };
        if (!lCamera.IsValid() || !lCamera.Has<CameraComponent>())
        {
            return InWorld.GetCameraView();
        }

        // The alpha the poses of this pass are drawn with (PoseFor), so the camera matches them.
        CameraView lView = CameraManager::ResolveCamera(lCamera, DrawAlpha());
        CameraManager::GuardView(lView, InWorld.GetCameraView());
        return lView;
    }

    Uint64 RendererManager::AddBeforeDraw(TFunction<void(TOptional<float>)> InHook)
    {
        const Uint64 lHandle = m_NextBeforeDraw++;
        m_BeforeDraw.push_back(BeforeDrawHook{ lHandle, Move(InHook) });
        return lHandle;
    }

    void RendererManager::RemoveBeforeDraw(const Uint64 InHandle)
    {
        for (Uint64 lIndex = 0; lIndex < m_BeforeDraw.size(); ++lIndex)
        {
            if (m_BeforeDraw[lIndex].Handle == InHandle)
            {
                m_BeforeDraw.erase(m_BeforeDraw.begin() + static_cast<Int64>(lIndex));
                return;
            }
        }
    }

    void RendererManager::SubmitUICanvas(UICanvas& InCanvas, IRenderTarget* InTarget, const CameraView* InView,
                                         const Int32 InLayer)
    {
        UICanvasRequest lRequest{ &InCanvas, InTarget };
        if (InView != nullptr)
        {
            lRequest.View     = *InView;
            lRequest.bHasView = true;
        }
        lRequest.Layer = InLayer;
        UILayer::InsertByLayer(m_SubmittedCanvases, lRequest, [](const UICanvasRequest& InRequest) { return InRequest.Layer; });
    }
    
    TUniquePtr<IFramebuffer> RendererManager::CreateFramebuffer(const FramebufferSpec& InSpec)
    {
        if (!m_RenderSystem)
        {
            OPAAX_LOG(LogRendererManager, Error, "CreateFramebuffer before the render core started — none created.");
            return nullptr;
        }

        return m_RenderSystem->CreateFramebuffer(InSpec);
    }

    TUniquePtr<ITexture2D> RendererManager::CreateTexture(const TextureDesc& InDesc, const void* InPixels)
    {
        if (!m_RenderSystem)
        {
            OPAAX_LOG(LogRendererManager, Error, "CreateTexture before the render core started — none created.");
            return nullptr;
        }

        return m_RenderSystem->CreateTexture(InDesc, InPixels);
    }

    TUniquePtr<IFramebuffer> RendererManager::CreateTextureTarget(ITexture2D& InTexture)
    {
        if (!m_RenderSystem)
        {
            OPAAX_LOG(LogRendererManager, Error, "CreateTextureTarget before the render core started — none created.");
            return nullptr;
        }

        return m_RenderSystem->CreateTextureTarget(InTexture);
    }

    Uint32 RendererManager::QueuePaint(const RuntimeTexture& InTarget, const TDynArray<PaintStamp>& InStamps,
                                       const EPaintMode InMode)
    {
        return m_PaintQueue.AddStamps(InTarget, InStamps, InMode);
    }

    void RendererManager::QueueClear(const RuntimeTexture& InTarget, const TextureRegion& InRegion,
                                     const Vector4F& InPremultipliedColor)
    {
        m_PaintQueue.AddClear(InTarget, InRegion, InPremultipliedColor);
    }

    void RendererManager::Present()
    {
        // Before the swap: the backbuffer still holds the frame.
        if (m_Capture.HasRequests())
        {
            TDynArray<Uint8> lPixels;
            Uint32           lWidth  = 0;
            Uint32           lHeight = 0;
            if (!CaptureBackbuffer(lPixels, lWidth, lHeight))
            {
                lPixels.clear();
                lWidth  = 0;
                lHeight = 0;
            }
            m_Capture.Resolve(lPixels, lWidth, lHeight);
        }

        if (m_RenderSystem)
        {
            m_RenderSystem->Present();
        }
    }

    void RendererManager::CaptureAt(const ECaptureMoment InMoment, const Int32 InLayer)
    {
        if (!m_Capture.HasDue(InMoment, InLayer))
        {
            return;
        }

        TDynArray<Uint8> lPixels;
        Uint32           lWidth  = 0;
        Uint32           lHeight = 0;
        if (!CaptureBackbuffer(lPixels, lWidth, lHeight))
        {
            lPixels.clear();
            lWidth  = 0;
            lHeight = 0;
        }
        m_Capture.ResolveDue(InMoment, InLayer, lPixels, lWidth, lHeight);
    }

    bool RendererManager::CaptureBackbuffer(TDynArray<Uint8>& OutRGBA, Uint32& OutWidth, Uint32& OutHeight) const
    {
        return m_RenderSystem != nullptr && m_RenderSystem->CaptureBackbuffer(OutRGBA, OutWidth, OutHeight);
    }

    RendererInfo RendererManager::GetInfo() const
    {
        if (m_RenderSystem == nullptr)
        {
            return RendererInfo{};
        }

        RendererInfo lInfo = m_RenderSystem->GetInfo();
        if (m_MaterialShaders != nullptr)
        {
            for (const MaterialShaderCache::Entry& lEntry : m_MaterialShaders->GetEntries())
            {
                lInfo.MaterialShaders.emplace_back(RendererInfo::MaterialShader{ lEntry.Path, lEntry.bValid, lEntry.Error });
            }

            // By path: the order they are first drawn in follows the entities, which a script cannot rely on.
            Algo::Sort(lInfo.MaterialShaders, [](const RendererInfo::MaterialShader& InA, const RendererInfo::MaterialShader& InB)
                       { return InA.Path < InB.Path; });
        }
        lInfo.MaterialPipelines = m_RenderSystem->GetRenderer2D().GetMaterialPipelineCount();
        lInfo.PaintedStamps     = m_PaintedStamps;
        lInfo.PaintPasses       = m_PaintPasses;
        return lInfo;
    }

    // =========================================================================
    // Window resize (event bus): resizes the backbuffer.
    //   Offscreen targets (editor viewport) are sized by their owner.
    // =========================================================================
    void RendererManager::HandleWindowResize(const WindowResize& InResize)
    {
        if (m_RenderSystem)
        {
            m_RenderSystem->Resize(InResize.Width, InResize.Height);
        }
    }

    void RendererManager::HandleRendererConfigChanged()
    {
        if (!m_RenderSystem || m_RendererConfig == nullptr)
        {
            return;
        }

        m_RenderSystem->SetClearColor(m_RendererConfig->GetData().ClearColor);
        m_RenderSystem->SetTextureFilter(m_RendererConfig->GetData().TextureFilter);
        m_bInterpolate = m_RendererConfig->GetData().bInterpolation;
        ApplyVSync();
        ApplySceneTargetSettings();
    }

    void RendererManager::ApplySceneTargetSettings()
    {
        if (!m_RenderSystem || m_RendererConfig == nullptr)
        {
            return;
        }

        const RendererConfigData& lData = m_RendererConfig->GetData();

        const SceneTargetSettings& lCurrent = m_RenderSystem->GetSceneTargetSettings();

        SceneTargetSettings lSettings = lCurrent;
        lSettings.Samples = SamplesOf(lData.Multisampling);
        lSettings.bFXAA       = lData.bFXAA;
        lSettings.RenderScale = ClampRenderScale(lData.RenderScale);

        if (m_bSceneSettingsLogged && lSettings.Samples == lCurrent.Samples && lSettings.bFXAA == lCurrent.bFXAA
            && lSettings.RenderScale == lCurrent.RenderScale)
        {
            return;
        }

        m_RenderSystem->SetSceneTargetSettings(lSettings);
        m_bSceneSettingsLogged = true;

        // What is given, not only what is asked: a driver may have fewer samples.
        const Uint32 lGiven = PlanSceneTarget(1, 1, true, lSettings, m_RenderSystem->GetMaxSamples()).Samples;
        OPAAX_LOG(LogRendererManager, Info,
                  "World views: multisampling {} ({} samples asked, {} given), FXAA {}, render scale {}",
                  ToString(lData.Multisampling), lSettings.Samples, lGiven, lSettings.bFXAA ? "on" : "off",
                  lSettings.RenderScale);
    }

    void RendererManager::SetFramesPaced(const bool bInPaced)
    {
        m_bFramesPaced = bInPaced;
        ApplyVSync();
    }

    bool RendererManager::IsVSyncOn() const
    {
        return !m_bFramesPaced && (m_RendererConfig == nullptr || m_RendererConfig->GetData().bVSync);
    }

    Uint32 RendererManager::GetScreenRefreshRate() const
    {
        const Window* lWindow = OpaaxApplication::GetAppService<IWindowManager>().GetMainWindow();
        return lWindow != nullptr ? lWindow->GetRefreshRate() : 0;
    }

    void RendererManager::SetHeldRefreshes(const Uint32 InRefreshes)
    {
        const Uint32 lRefreshes = InRefreshes > 0 ? InRefreshes : 1;
        if (lRefreshes == m_HeldRefreshes)
        {
            return;
        }

        m_HeldRefreshes = lRefreshes;
        ApplyVSync();
    }

    void RendererManager::ApplyVSync()
    {
        if (m_Surface == nullptr)
        {
            return;
        }

        const bool   lVSync    = IsVSyncOn();
        const Uint32 lInterval = lVSync ? m_HeldRefreshes : 0;
        if (m_bSwapIntervalSet && lInterval == m_SwapInterval)
        {
            return;
        }

        m_Surface->SetSwapInterval(lInterval);
        m_SwapInterval     = lInterval;
        m_bSwapIntervalSet = true;

        if (lInterval > 1)
        {
            OPAAX_LOG(LogRendererManager, Info, "VSync on, each frame for {} refreshes (the frame cap)", lInterval);
        }
        else
        {
            OPAAX_LOG(LogRendererManager, Info, "VSync {}{}", lVSync ? "on" : "off",
                      m_bFramesPaced ? " (paced frames)" : "");
        }
    }
}
