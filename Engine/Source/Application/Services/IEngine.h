#pragma once

#include "Application/Services/IAppService.h"
#include "Core/OpaaxTypes.h"
#include "Core/Maths/MathTypes.h"
#include "World/Entity/EntityTypes.h"
#include "World/WorldSpec.h"

namespace Opaax
{
    class AudioManager;
    class CameraManager;
    class EngineEventBus;
    class ResourceManager;
    class WorldManager;
    class InputManager;
    class GameInstanceManager;
    class World;
    class UICanvas;
    class IFramebuffer;
    class IRenderTarget;
    class ITexture2D;
    struct TextureDesc;
    class RendererManager;
    class DebugDraw;
    class EngineRegistries;
    struct FramebufferSpec;
    struct FramePacing;
    class DateSource;
    class FrameClock;
    class FrameLimiter;
    struct CameraView;
    struct RendererInfo;
    class RuntimeTexture;
    struct PaintStamp;
    struct TextureRegion;
    enum class EPaintMode : Uint8;

    // =============================================================================
    // IEngine — the engine as an application service. Owns the engine subsystems
    // and ticks them each frame. The application drives its lifecycle.
    // =============================================================================
    class IEngine : public IAppService
    {
    public:
        OPAAX_SERVICE_TYPE(IEngine)
        
        // =============================================================================
        // Functions
        // =============================================================================

        // =============================================================================
        // Lifecycle — driven by the application host
    public:
        /**
         * Starts the engine subsystems. Call once.
         */
        virtual bool Startup() = 0;

        /**
         * Starts a game: creates the GameInstance and its subsystems.
         * Must be called before the first world is created. Fails if a game is already running.
         * @return True if a game is now running
         */
        virtual bool StartGame() = 0;

        /**
         * Ends the game: destroys every Play world, then the GameInstance.
         * Does nothing if no game is running.
         * @return True if a game was ended
         */
        virtual bool EndGame() = 0;

        /**
         * Opens the startup world.
         * @param InSpec Which world to open, in which mode
         * @return The created world, already active. Null if the engine is not started.
         */
        virtual World* FinishStartup(const WorldSpec& InSpec) = 0;

        /**
         * Opens a level into a new world, activates it, then destroys the previous one.
         * An empty LevelPath gives an empty world.
         * @return The new world, already active. Null if the engine is not started.
         */
        virtual World* OpenLevel(const WorldSpec& InSpec) = 0;

        /**
         * Opens a level at the start of the next frame (for gameplay code).
         * Publishes LevelLoadRequested now and LevelLoadFinished after the swap,
         * so a loading screen can be shown. A newer request replaces a pending one.
         */
        virtual void RequestOpenLevel(const WorldSpec& InSpec) = 0;

        /**
         * Runs one engine frame.
         */
        virtual void Loop()                             = 0;

        /**
         * Gives the frames the time of InPacing instead of the platform's clock, from the next frame:
         * a test plays at a screen rate it does not have, the same frames every run. An inactive
         * pacing gives the clock back. VSync is off while paced, so a paced run goes as fast as it can.
         */
        virtual void SetFramePacing(const FramePacing& InPacing) = 0;

        /** The pacing in use; inactive when the frames follow the platform's clock. */
        virtual const FramePacing& GetFramePacing() const = 0;

        /** Where the date and time of day are read (the UI's dates): the wall clock, or a date a test pinned. */
        virtual DateSource& GetDates() = 0;

        /** The frame clock: the fixed step, the refresh it snaps to, the steps dropped. */
        virtual const FrameClock& GetFrameClock() const = 0;

        /**
         * The frame cap (Window.MaxFrameRate) as it holds the frames: while a game runs, not paced. The
         * editor's own frames are not capped, only Play's.
         */
        virtual const FrameLimiter& GetFrameLimiter() const = 0;

        /**
         * Swaps the window backbuffer. Called once per frame, after rendering.
         */
        virtual void PresentBackbuffer()                = 0;

        /**
         * Saves the frame drawn so far (world, UI, editor) as a PNG. Call before PresentBackbuffer.
         * @param InPngPath Absolute path; its folders are created
         * @return False without a render device, or when the file cannot be written (logged)
         */
        virtual bool CaptureFrame(const OpaaxString& InPngPath) = 0;

        /**
         * The frame drawn so far (world, UI, editor), as pixels. Call before PresentBackbuffer.
         * @param OutRGBA RGBA, rows from top to bottom, opaque
         * @return False without a render device, or when the frame cannot be read
         */
        virtual bool ReadFrame(TDynArray<Uint8>& OutRGBA, Uint32& OutWidth, Uint32& OutHeight) = 0;

        /** What the renderer is using now (its device, its limits). Not valid without a render device. */
        virtual RendererInfo GetRendererInfo() const = 0;

        /**
         * Draws the active world into InTarget for this frame only. Submit again every frame.
         * With no submission, the world is drawn to the backbuffer.
         * @param InTarget Borrowed for the frame
         * @param InView Camera view, in world units
         * @param bInDrawOverlays Draw debug shapes in this view
         * @param bInDrawUI Draw the submitted UI canvases over this view
         */
        virtual void SubmitRenderView(IRenderTarget& InTarget, const CameraView& InView, bool bInDrawOverlays,
                                      World* InSource = nullptr, bool bInDrawUI = false) = 0;

        /**
         * Draws a world into InTarget with the world's own view, read when the frame is drawn (after
         * the fixed steps, where its camera frames it). For this frame only. Same parameters as
         * SubmitRenderView.
         */
        virtual void SubmitWorldView(IRenderTarget& InTarget, bool bInDrawOverlays, World* InSource = nullptr,
                                     bool bInDrawUI = false) = 0;

        /**
         * Draws a world into InTarget framed by InCamera, its view resolved when the frame is drawn: at
         * the alpha the world's poses are drawn with, as the game frames that camera
         * (CameraManager::ResolveCamera, guarded). For this frame only.
         * @param OutDrawnView Optional: receives the view drawn, when the frame is drawn
         * @param InSource The world InCamera is in; null means the active world
         */
        virtual void SubmitCameraView(IRenderTarget& InTarget, EntityID InCamera, bool bInDrawOverlays,
                                      CameraView* OutDrawnView = nullptr, World* InSource = nullptr) = 0;

        /**
         * Runs InHook on every frame just before it is drawn: after the fixed steps and the camera,
         * with the alpha the poses are drawn at (none when they are drawn as they are). Debug shapes
         * queued there sit on what is drawn (the editor's selection outline in Play).
         * @return The handle RemoveBeforeDraw takes; 0 without a renderer
         */
        virtual Uint64 AddBeforeDraw(TFunction<void(TOptional<float>)> InHook) = 0;

        /** Stops the hook InHandle names. */
        virtual void RemoveBeforeDraw(Uint64 InHandle) = 0;

        /**
         * Draws InCanvas for this frame only. Submit again every frame.
         * @param InCanvas Borrowed for the frame
         * @param InTarget Null draws over every view with UI enabled; otherwise only into
         *   this target, cleared first (editor preview)
         * @param InView Optional view for InTarget (zoom/pan). Null uses the canvas's own view.
         * @param InLayer Higher draws on top; equal layers in submit order (UI/UILayer.h)
         */
        virtual void SubmitUICanvas(UICanvas& InCanvas, IRenderTarget* InTarget = nullptr,
                                    const CameraView* InView = nullptr, Int32 InLayer = 0) = 0;
        
        /**
         * Creates a framebuffer. Release it while the engine is still alive.
         * @return Null before Startup or without a device
         */
        virtual TUniquePtr<IFramebuffer> CreateFramebuffer(const FramebufferSpec& InSpec) = 0;

        /**
         * Creates a GPU texture from decoded pixels, read and written as InDesc says (TextureDesc).
         * @param InPixels Tightly packed, Width * Height * Channels bytes, bottom row first. Copied.
         * @return Release it while the engine is still alive. Null before Startup or without a device.
         */
        virtual TUniquePtr<ITexture2D> CreateTexture(const TextureDesc& InDesc, const void* InPixels) = 0;

        /**
         * Creates a framebuffer that draws into InTexture, a paintable texture (TextureDesc::bPaintable).
         * @return Release it before InTexture, while the engine is still alive. Null before Startup,
         *   without a device or for a texture that is not paintable.
         */
        virtual TUniquePtr<IFramebuffer> CreateTextureTarget(ITexture2D& InTexture) = 0;

        /**
         * Queues InStamps to be painted into InTarget, a paintable texture, before the next frame's views
         * (see RuntimeTexture::Paint, which checks it is paintable).
         * @return How many stamps were dropped because they draw nothing
         */
        virtual Uint32 PaintTexture(const RuntimeTexture& InTarget, const TDynArray<PaintStamp>& InStamps,
                                    EPaintMode InMode) = 0;

        /** Queues a clear of InRegion (inside InTarget) to InPremultipliedColor, in order with its paint. */
        virtual void ClearTexture(const RuntimeTexture& InTarget, const TextureRegion& InRegion,
                                  const Vector4F& InPremultipliedColor) = 0;

        /**
         * Called once per frame, before physics and render.
         */
        virtual void Update(double InDeltaTime)         = 0;

        /**
         * Called zero or more times per frame, after Update and before Render.
         */
        virtual void FixedUpdate(double InFixedDeltaTime) = 0;

        /**
         * Called once per frame, after Update and physics.
         * @param InAlphaPhysicStep Interpolation factor between physics steps
         */
        virtual void Render(double InAlphaPhysicStep)   = 0;
        
        /**
         * First shutdown step: everything is still alive. Subsystems release here
         * anything that depends on another subsystem.
         */
        virtual void TearDown()                         = 0;

        /**
         * Second shutdown step: destroys the subsystems in reverse order. Safe to call twice.
         * Other subsystems may already be gone.
         */
        virtual void Shutdown()                         = 0;
        
        // End Lifecycle — driven by the application host
        // =============================================================================

        // =============================================================================
        // Foundation subsystems — exposed directly
    public:
        virtual EngineRegistries&   GetRegistries() = 0;

        virtual ResourceManager&            GetResources() = 0;
        virtual EngineEventBus&             GetEngineEventBus() = 0;
        virtual WorldManager&               GetWorldManager() = 0;

        /**
         * Owns the running GameInstance, if any. Check IsGameRunning first.
         */
        virtual GameInstanceManager&        GetGameInstances() = 0;

        /**
         * Debug shapes, cleared every frame. Submit before the render, every frame.
         */
        virtual DebugDraw& GetDebugDraw() = 0;

        /**
         * Keyboard and mouse state, fed by the application. Read-only for everyone else.
         */
        virtual InputManager& GetInput() = 0;

        /**
         * The sound mixer and audio device. Headless (silent) when there is no device.
         */
        virtual AudioManager& GetAudio() = 0;

        /** What frames the Play worlds and records camera traces; null without it (a bare engine). */
        virtual CameraManager* GetCameras() = 0;

        /** What draws the frames; null without a render device. */
        virtual RendererManager* GetRenderer() = 0;

        // End Foundation subsystems
        // =============================================================================
        
    public:
        //----- null object ----------------------------------------------------
        static IEngine& Null();
    };
}
