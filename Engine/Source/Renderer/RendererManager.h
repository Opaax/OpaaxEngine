#pragma once

#include "Core/EngineAPI.h"
#include "Core/OpaaxTypes.h"
#include "Core/Log/Logger.h"
#include "Core/GUID/Guid.h"
#include "Engine/Subsystems/EngineSubsystem.h"
#include "Resources/ResourceRef.hpp"
#include "RHI/ICommandBuffer.h"    // ELoadOp
#include "Renderer/CameraView.h"
#include "Renderer/Capture/FrameCapture.h"
#include "Renderer/DebugDraw.h"
#include "Renderer/Lighting/Lighting2D.h"
#include "Renderer/Materials/Material2D.h"
#include "Renderer/Materials/MaterialShaderCache.h"
#include "Renderer/Renderer2D.h"           // QuadLighting
#include "Renderer/SpriteSlicing.h"
#include "Renderer/Textures/TexturePaint.h"
#include "Resources/Asset/AssetHandle.h"
#include "UI/UIAssetProvider.h"
#include "World/Entity/EntityTypes.h"   // EntityID


// =============================================================================
// RendererManager
// =============================================================================
namespace Opaax
{
    class RenderSystem;
    struct RendererInfo;
    class Renderer2D;
    class Config_Renderer;
    class World;
    struct EnvironmentComponent;
    class WorldManager;
    class IFramebuffer;
    class IGraphicsContext;
    class IRenderTarget;
    class ITexture2D;
    struct TextureDesc;
    struct FramebufferSpec;
    class Texture2D;
    class SpriteSheet;
    struct SpriteComponent;
    struct SpriteUVRect;
    struct SpriteFrame;
    struct WindowResize;
    class FontFace;
    class FontFamily;
    struct FontStyleKey;
    struct FontFaceView;
    struct TextComponent;
    struct TransformComponent;
    class UICanvas;
    struct DisplayPose;

    inline constexpr LogCategory LogRendererManager{"RendererManager"};

    // =============================================================================
    // RendererManager — engine adapter for the portable RenderSystem. Reads the engine
    //   config, services and paths, builds a RenderSystemDesc, owns the RenderSystem and
    //   drives its frame. The RenderSystem itself knows nothing about the engine.
    // =============================================================================
    class RendererManager final : public EngineSubsystem, public IUIAssetProvider
    {
        OPAAX_OBJECT(RendererManager, EngineSubsystem)

        // =============================================================================
        // CTORS - DTORS
        // =============================================================================
    public:
        // Out-of-line: RenderSystem is forward-declared.
        RendererManager();
        ~RendererManager() override;

        // =============================================================================
        // Copy - Move Delete
        // =============================================================================
        RendererManager(const RendererManager&)            = delete;
        RendererManager& operator=(const RendererManager&) = delete;
        RendererManager(RendererManager&&)                 = delete;
        RendererManager& operator=(RendererManager&&)      = delete;
        
        // =============================================================================
        // Functions
        // =============================================================================
    private:
        /**
         * Window resize (event bus): resizes the backbuffer.
         */
        void HandleWindowResize(const WindowResize& InResize);

        /**
         * Renderer.config changed: applies ClearColor, TextureFilter, bInterpolation, bVSync and the world
         * views' settings.
         * Batch limits need a restart.
         */
        void HandleRendererConfigChanged();

        /** Gives the RenderSystem Renderer.config's world view settings. Logged when they change. */
        void ApplySceneTargetSettings();

        /**
         * Sets the surface's swap interval: Renderer.config bVSync, each frame for the refreshes a frame cap holds
         * it (SetHeldRefreshes), off while the frames are paced. Logged when it changes.
         */
        void ApplyVSync();

        /**
         * The actual rendering. Separate from Render() so the per-frame queues are always cleared.
         */
        void RenderFrame();

        /**
         * One pass: builds the matrices for InTarget's size, draws the world, then the debug overlays.
         * @param bInDrawOverlays False for a game-looking view (no grid, outline or icons)
         */
        void RenderPass(IRenderTarget& InTarget, World* InWorld, const CameraView& InView, bool bInDrawOverlays);

        /**
         * Draws every submitted canvas over a world view, laid out for this target's size
         * (second pass, keeps what the world pass drew).
         * @param bInCaptures The target is the window: captures below a canvas's layer are read before it
         */
        void RenderCanvases(IRenderTarget& InTarget, bool bInCaptures);

        /** Reads the backbuffer for the captures due at InMoment, if any (InLayer: the layer of BeforeLayer). */
        void CaptureAt(ECaptureMoment InMoment, Int32 InLayer = 0);

        /**
         * Draws one canvas into InTarget. With InView, the submitter already laid it out
         * (editor zoom); otherwise the target size drives the layout.
         */
        void RenderCanvasPass(UICanvas& InCanvas, IRenderTarget& InTarget, ELoadOp InLoadOp, const CameraView* InView = nullptr);

        /**
         * Logs once the first time a frame needs more than one pass.
         */
        void ReportPassCount(Uint32 InPasses);

        /** The first EnvironmentComponent of InWorld, or null (then the world is drawn without HDR). */
        static const EnvironmentComponent* FindEnvironment(World& InWorld);

        /** InWorld's lights, where they are drawn this frame. */
        TDynArray<Light2DInstance> CollectLights(World& InWorld);

        /** How a sprite with a material is drawn: how it takes light, and its own shader if it names one. */
        struct ResolvedMaterial
        {
            QuadLighting Lighting;
            QuadMaterial Shading;   // inactive: the engine's sprite shader
        };

        /** How a sprite with InMaterial is drawn in InWorld (materials and shaders cached per path). */
        ResolvedMaterial ResolveMaterial(const TAssetRef<Material2D>& InMaterial, World& InWorld, bool bInInstanced = false);

        /** The compiled shader of a material's Shader, or null: the engine's sprite shader. Instanced: for DrawInstances. */
        IShader* ResolveMaterialShader(const TAssetRef<SpriteShader>& InShader, bool bInInstanced);

        /** InWorld's time where it is drawn this frame: between its last two steps, by the frame's alpha. */
        double WorldTimeFor(const World& InWorld) const;

        /** The maps a lit pass reads, drawn from the shadow casters. Null: none this frame. */
        struct LightingMaps
        {
            ITexture2D* Shadow           = nullptr;
            ITexture2D* AmbientOcclusion = nullptr;
        };

        /**
         * Draws InWorld's shadow casters into the occlusion map around InView, then fills the
         * shadow map for InOutLights' shadowed lights and the ambient occlusion map when
         * InEnvironment asks for it. InOutLights loses the shadow rows of a shadow map not drawn
         * and gains the ambient occlusion drawn.
         * @param InPixelsPerUnit The view's density, kept by the occlusion map when it can
         */
        LightingMaps RenderLightingMaps(World& InWorld, Renderer2D& InRenderer, const Bounds2D& InView,
                                        float InPixelsPerUnit, const EnvironmentComponent& InEnvironment,
                                        LightsBlock2D& InOutLights);

        /** Draws the silhouettes of InWorld's enabled shadow casters (sprite or quad). */
        Uint32 DrawShadowCasters(World& InWorld, Renderer2D& InRenderer);

        /** False for a shadow caster that does not shadow itself. */
        static bool ReceivesShadows(World& InWorld, EntityID InEntity);

        /** Draws InWorld's quads, sprites and texts. */
        void DrawWorld(World& InWorld, Renderer2D& InRenderer);

        /** Which debug overlays a pass draws: all of them, or those behind / over the world. */
        enum class EOverlayFilter : Uint8
        {
            All,
            BehindWorld,   // layers below Default (the grid)
            OverWorld
        };

        /** Draws the debug shapes queued for InWorld that pass InFilter. */
        void DrawOverlays(World* InWorld, Renderer2D& InRenderer, EOverlayFilter InFilter);

        /** Draws every SpriteComponent in InWorld. */
        void DrawWorldSprites(World& InWorld, Renderer2D& InRenderer);

        /** Draws every TextComponent in InWorld. */
        void DrawWorldTexts(World& InWorld, Renderer2D& InRenderer);

        /** Finishes the particles' step and draws each emitter in one call. */
        void DrawWorldParticles(World& InWorld, Renderer2D& InRenderer);

        /**
         * Publishes the batch counters as named stats. Called even when nothing was drawn.
         */
        void SubmitRenderCounters();

        /**
         * The GPU texture of the image InRef names. Loaded once and cached. Null for an empty reference
         * or without a device; an image that did not load gives a magenta texture.
         */
        ITexture2D* ResolveTexture(const TAssetRef<Texture2D>& InRef);

        /**
         * A texture made in code (RuntimeTexture), found by its runtime path and not kept: released
         * once the game lets go. Null, with one warning per path, while it does not exist.
         */
        ITexture2D* ResolveRuntimeTexture(const OpaaxString& InPath, Uint32 InKey);

        /**
         * The sprite sheet InRef names. Loaded once and cached. Null for an empty reference.
         */
        const SpriteSheet* ResolveSheet(const TAssetRef<SpriteSheet>& InRef);

        /**
         * What an image names draws: its texture and the region to sample. A sheet wins over a texture.
         * A missing sheet frame warns once and uses the whole texture.
         * @return False when there is nothing to draw
         */
        bool ResolveImage(const TAssetRef<Texture2D>& InTexture, const TAssetRef<SpriteSheet>& InSheet, Int32 InFrame,
                          ITexture2D*& OutTexture, SpriteUVRect& OutUV, const SpriteFrame** OutFrame = nullptr);

        /**
         * Draws the paint queued since the last frame into its textures, before the frame's views: each
         * step a pass that keeps what the texture holds, then the texture's mipmaps remade once.
         * Brushes are read through their mipmaps whatever the project's filter.
         */
        void PaintTextures();

        /** Draws one stamp of a paint pass, InIndex-th of the pass, into InTarget. Skips (warning once) a brush that is missing or is the target. */
        void DrawPaintStamp(Renderer2D& InRenderer, const PaintStamp& InStamp, Uint32 InIndex, const ITexture2D& InTarget);

        /** A sprite's image as drawn: its texture, the frame's UVs, its size in pixels and the frame's border. */
        struct ResolvedSpriteImage
        {
            ITexture2D* Texture = nullptr;
            Vector2F    UVMin   = { 0.f, 0.f };
            Vector2F    UVMax   = { 1.f, 1.f };
            Vector2F    Pixels  = { 0.f, 0.f };
            Margin      FrameBorder;
        };

        /**
         * What a sprite draws: its texture and the region to sample. A sheet wins over a texture.
         * A missing sheet frame warns once and uses the whole texture.
         * @return False when there is nothing to draw
         */
        bool ResolveSpriteDraw(const SpriteComponent& InSprite, ResolvedSpriteImage& OutImage);

        /**
         * Draws a sprite at InPose: one quad (Simple, or a slice without a border), else its pieces
         * from shared corners, each with the frame's UVFrame and the pose's rotation for its normals.
         * @return What it drew (stretched when tiling went past the cap)
         */
        SpritePiecesInfo DrawSpriteAt(Renderer2D& InRenderer, const SpriteComponent& InSprite, const ResolvedSpriteImage& InImage,
                          const DisplayPose& InPose, const QuadLighting& InLighting, const QuadMaterial& InMaterial);

        /**
         * The font face (metrics and atlas) for an asset-relative .ttf path. Loaded once and cached.
         */
        FontFaceView ResolveFace(const TAssetRef<FontFace>& InRef);

        /** IUIAssetProvider — the same caches, for UI widgets. */
        FontFaceView     ResolveFace(const char* InAssetPath) override;
        ITexture2D*      ResolveTexture(const char* InAssetPath) override;
        UISheetFrameView ResolveSheetFrame(const char* InSheetPath, Int32 InFrame) override;
        const Asset*     ResolveAsset(const char* InAssetPath) override;
        Uint64           GetRevision() override;

        /**
         * The font family InRef names. Loaded once and cached. Null for an empty reference.
         */
        const FontFamily* ResolveFamily(const TAssetRef<FontFamily>& InRef);

        /**
         * What a text component draws with. A family wins over a face.
         * Warns once when a family has nothing for the script, or gives a different style.
         */
        FontFaceView ResolveTextDraw(const TextComponent& InText);

        // =============================================================================
        // Getters - Setter
    public:
        /**
         * Gives the frame to the captures asked for (GetCapture), then swaps the backbuffer. Called by
         * Engine::PresentBackbuffer, after the editor UI. Without a render core, the captures get no
         * pixels and nothing is swapped.
         */
        void Present();

        /** The frames asked for, read when the frame is presented (screenshots, --capture). */
        FrameCapture& GetCapture() noexcept { return m_Capture; }

        /**
         * Whether the frames are paced (Engine::SetFramePacing): a paced run presents without waiting
         * for the screen, so it goes as fast as it can.
         */
        void SetFramesPaced(bool bInPaced);

        /** Whether presents wait for the screen's refresh: Renderer.config bVSync, never while the frames are paced. */
        bool IsVSyncOn() const;

        /** The main window's screen's stated refresh rate, whole hertz; 0 without a window or when unknown. */
        Uint32 GetScreenRefreshRate() const;

        /**
         * With vsync, each frame is shown for InRefreshes refreshes: a frame cap that divides the
         * screen's rate (FrameLimiter). 0 or 1 for every refresh.
         */
        void SetHeldRefreshes(Uint32 InRefreshes);

        /**
         * The frame drawn so far into the backbuffer (call before Present).
         * @param OutRGBA RGBA, rows from top to bottom
         * @return False if the render core failed to start, or the frame cannot be read
         */
        bool CaptureBackbuffer(TDynArray<Uint8>& OutRGBA, Uint32& OutWidth, Uint32& OutHeight) const;

        /** What the renderer is using now. Not valid if the render core failed to start. */
        RendererInfo GetInfo() const;

        /**
         * What InSprite draws: the mode in effect, its border and where it comes from, its pieces.
         * @return False when it has no image to draw
         */
        bool DescribeSprite(const SpriteComponent& InSprite, SpritePiecesInfo& OutInfo);

        /**
         * Draws the active world into InTarget for this frame only. Submit again every frame.
         * With no submission, the world is drawn to the backbuffer.
         * @param InTarget Borrowed for the frame
         * @param InView Camera view, in world units
         * @param bInDrawOverlays Draw debug shapes in this view
         * @param bInDrawUI Draw the submitted UI canvases over this view
         */
        void SubmitRenderView(IRenderTarget& InTarget, const CameraView& InView, bool bInDrawOverlays,
                              World* InSource = nullptr, bool bInDrawUI = false);

        /**
         * Draws InCanvas for this frame only. Submit again every frame.
         * @param InCanvas Borrowed for the frame
         * @param InTarget Null draws over every view with UI enabled; otherwise only into this
         *   target, cleared first (editor preview)
         * @param InView Optional view for InTarget (zoom/pan). Null uses the canvas's own view.
         * @param InLayer Higher draws on top; equal layers in submit order (UI/UILayer.h)
         */
        void SubmitUICanvas(UICanvas& InCanvas, IRenderTarget* InTarget = nullptr, const CameraView* InView = nullptr,
                            Int32 InLayer = 0);

        /**
         * Draws a world into InTarget with the world's own view, read when the frame is drawn.
         * Same parameters as SubmitRenderView.
         */
        void SubmitWorldView(IRenderTarget& InTarget, bool bInDrawOverlays, World* InSource = nullptr,
                             bool bInDrawUI = false);

        /**
         * Draws a world into InTarget framed by InCamera, resolved when the frame is drawn at the alpha
         * its poses are drawn with. See IEngine::SubmitCameraView.
         */
        void SubmitCameraView(IRenderTarget& InTarget, EntityID InCamera, bool bInDrawOverlays,
                              CameraView* OutDrawnView = nullptr, World* InSource = nullptr);

        /**
         * Runs InHook on every frame just before it is drawn, after the fixed steps and the camera.
         * See IEngine::AddBeforeDraw. A hook does not add or remove hooks.
         * @return The handle RemoveBeforeDraw takes
         */
        Uint64 AddBeforeDraw(TFunction<void(TOptional<float>)> InHook);

        /** Stops the hook InHandle names. An unknown handle does nothing. */
        void RemoveBeforeDraw(Uint64 InHandle);

        /**
         * Creates an offscreen framebuffer. Release it before the render core shuts down.
         * @return Null before Startup or without a device
         */
        TUniquePtr<IFramebuffer> CreateFramebuffer(const FramebufferSpec& InSpec);

        /**
         * Uploads decoded pixels to a GPU texture (RenderResources::CreateTexture).
         * Release it before the render core shuts down.
         * @return Null before Startup
         */
        TUniquePtr<ITexture2D> CreateTexture(const TextureDesc& InDesc, const void* InPixels);

        /**
         * A framebuffer drawing into a paintable InTexture (RenderResources::CreateTextureTarget).
         * Release it before InTexture and before the render core shuts down.
         * @return Null before Startup or for a texture that is not paintable
         */
        TUniquePtr<IFramebuffer> CreateTextureTarget(ITexture2D& InTexture);

        /**
         * Queues InStamps for a paintable InTarget, drawn when the next frame starts (see RenderResources::Paint).
         * @return How many were dropped because they draw nothing
         */
        Uint32 QueuePaint(const RuntimeTexture& InTarget, const TDynArray<PaintStamp>& InStamps, EPaintMode InMode);

        /** Queues a clear of InRegion of a paintable InTarget, in order with its paint. */
        void QueueClear(const RuntimeTexture& InTarget, const TextureRegion& InRegion, const Vector4F& InPremultipliedColor);

        /**
         * @return The debug shape queue, cleared every frame by Render()
         */
        DebugDraw& GetDebugDraw() noexcept { return m_DebugDraw; }

        // End Getters - Setter
        // =============================================================================

        // =============================================================================
        // Override
        // =============================================================================
        //~Begin Subsystem interface
    public:
        bool Startup()             override;
        void Shutdown()            override;
        void Render(double InAlpha) override;
        //~End Subsystem interface

        // =============================================================================
        // Types
        // =============================================================================
    private:
        /** One submitted view: target, camera view and what it shows. */
        struct RenderPassRequest
        {
            IRenderTarget* Target        = nullptr;  // not owned
            CameraView     View;
            bool           bDrawOverlays = true;
            bool           bDrawUI       = false;

            /**
             * The world this view draws. Null means the active world.
             */
            World*         Source        = nullptr;  // not owned

            /** View is ignored: the drawn world's own view is used, read at draw time. */
            bool           bWorldView    = false;

            /** View is ignored: this camera of the drawn world frames it, resolved at draw time. */
            EntityID       Camera        = ENTITY_NONE;

            /** Receives the view drawn. Not owned. */
            CameraView*    OutDrawnView  = nullptr;
        };

        /**
         * InCamera's view in InWorld on this frame: at the alpha the poses are drawn with, guarded
         * (InWorld's own view stands in for one that is not a number).
         */
        CameraView FrameCamera(World& InWorld, EntityID InCamera) const;

        /** The alpha this frame's poses are drawn at (PoseFor); none when they are drawn as they are. */
        TOptional<float> DrawAlpha() const noexcept { return m_bInterpolate ? TOptional<float>(m_FrameAlpha) : NullOpt; }

        struct BeforeDrawHook
        {
            Uint64                            Handle = 0;
            TFunction<void(TOptional<float>)> Hook;
        };

        // =============================================================================
        // Members
        // =============================================================================
    private:
        TUniquePtr<RenderSystem> m_RenderSystem;

        /** Subscribed in Startup, released in Shutdown. Not owned. */
        Config_Renderer* m_RendererConfig = nullptr;
        WorldManager*           m_WorldManager  = nullptr; // not owned

        // This frame's views, cleared every frame. Keeps its capacity.
        TDynArray<RenderPassRequest> m_SubmittedViews;

        /** One submitted canvas, and optionally its own target. */
        struct UICanvasRequest
        {
            UICanvas*      Canvas = nullptr;   // not owned
            IRenderTarget* Target = nullptr;   // null = over the world views
            CameraView     View;               // used only with bHasView
            bool           bHasView = false;
            Int32          Layer    = 0;
        };

        /** This frame's canvases, by layer then submit order. */
        TDynArray<UICanvasRequest> m_SubmittedCanvases;

        /** This frame's UI counters. */
        Uint32 m_UILayouts  = 0;
        Uint32 m_UIRebuilds = 0;
        bool   m_bLoggedFirstUI = false;

        /** Whether ReportPassCount already logged. */
        bool m_bMultiPassLogged = false;

        /**
         * Where InEntity is drawn: its pose, or interpolated from the previous fixed step.
         * Counts the blends it performs.
         */
        DisplayPose PoseFor(World& InWorld, EntityID InEntity, const TransformComponent& InTransform);

        /**
         * Progress through the fixed step, for display only. Zero when interpolation is off.
         */
        float m_FrameAlpha = 0.f;

        /** The paint asked for since the last frame, drawn when the frame starts. Emptied every Render. */
        PaintQueue m_PaintQueue;

        /** The frames asked for, given their pixels in Present. */
        FrameCapture m_Capture;

        /** Painting counters: totals since startup (renderer.info), and this frame's stamps (the profiler). */
        Uint64 m_PaintedStamps    = 0;
        Uint64 m_PaintPasses      = 0;
        Uint32 m_FramePaintStamps = 0;

        /** Paint brushes (by path) and targets already warned about. */
        TUnorderedSet<Uint32> m_WarnedPaint;

        /** Run before each frame is drawn, in the order they were added. */
        TDynArray<BeforeDrawHook> m_BeforeDraw;
        Uint64                    m_NextBeforeDraw = 1;

        /** bInterpolation — read at Startup, updated on Renderer.config change. */
        bool m_bInterpolate = true;

        /** The window's surface, for its vsync. Not owned. */
        IGraphicsContext* m_Surface = nullptr;

        /** Paced frames present without vsync; the refreshes a frame cap holds each frame for. */
        bool   m_bFramesPaced  = false;
        Uint32 m_HeldRefreshes = 1;

        /** The swap interval last set (logged when it changes). */
        Uint32 m_SwapInterval     = 1;
        bool   m_bSwapIntervalSet = false;

        /** Blends done last frame, and whether the first one was logged. */
        Uint64 m_BlendedThisFrame  = 0;
        bool   m_bLoggedFirstBlend = false;

        /** Logged once: a world with lights and no EnvironmentComponent. */
        bool   m_bWarnedLightsIgnored = false;
        bool   m_bSceneSettingsLogged = false;   // the world view settings were applied once

        // Debug shapes. Owned here because the renderer consumes them.
        DebugDraw               m_DebugDraw;

        // Images by path, kept for the session. Released in Shutdown, before the ResourceManager's,
        // while the GL context is still alive.
        TUnorderedMap<Uint32, TAssetHandle<Texture2D>> m_TextureCache;

        /** What an image that did not load draws: a magenta square, loud on purpose. */
        TUniquePtr<ITexture2D> m_MissingTexture;

        /** Sprite sheets by path, kept for the session (a saved sheet reloads in place). */
        TUnorderedMap<Uint32, TAssetHandle<SpriteSheet>> m_SheetCache;

        /** The UI's other assets by path (modifier presets), kept for the session (a saved one reloads in place). */
        TUnorderedMap<Uint32, TAssetHandle<Asset>> m_UIAssetCache;

        /** Materials by path, kept for the session (a saved material reloads in place). */
        TUnorderedMap<Uint32, TAssetHandle<Material2D>> m_MaterialCache;

        /** The shader files materials name, by path, and what they compiled to (released before the device). */
        TUnorderedMap<Uint32, TAssetHandle<SpriteShader>> m_ShaderAssetCache;
        TUniquePtr<MaterialShaderCache>                   m_MaterialShaders;

        /** The vertex stage instanced quads are drawn with, whatever their fragment stage. */
        OpaaxString                                       m_InstancedVertexSrc;

        /** The app's time a material's shader reads: the frames' lengths added up, so paced runs repeat. */
        double m_AppTime = 0.0;

        /** Sheets already warned about for a missing frame. */
        TUnorderedSet<Uint32> m_WarnedFrameRange;

        /** A sliced sprite's pieces, reused from sprite to sprite. */
        TDynArray<SliceQuad> m_SpritePieces;

        /** Entities already warned that their tiling went past the cap. */
        TUnorderedSet<Guid> m_WarnedStretchedSprites;

        /** Runtime texture paths warned about while missing; forgotten once found, to warn again if released. */
        TUnorderedSet<Uint32> m_WarnedRuntimeTextures;

        /** Same caches for fonts: .ttf faces and font families. */
        TUnorderedMap<Uint32, TAssetHandle<FontFace>>   m_FaceCache;
        TUnorderedMap<Uint32, TAssetHandle<FontFamily>> m_FamilyCache;

        /**
         * (family, style) pairs already warned about. Font path id and packed style in one Uint64.
         */
        TUnorderedSet<Uint64> m_WarnedFontStyle;
    };
}
