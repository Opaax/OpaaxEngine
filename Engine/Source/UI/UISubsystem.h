#pragma once

#include "Core/EngineAPI.h"
#include "Core/Log/Logger.h"
#include "Engine/GameInstance/GameInstanceSubsystem.h"
#include "UI/Navigation/UINavigator.h"
#include "UI/Prompts/GameInputPrompts.h"
#include "UI/UIInputMode.h"
#include "UI/UIAudioPlayer.h"
#include "UI/UICanvas.h"
#include "UI/UILayerSettings.h"
#include "UI/SplashSequence.h"
#include "Resources/Asset/AssetRef.h"

namespace Opaax
{
    struct LevelLoadFinished;
    struct LevelLoadRequested;
    class  Config_Engine;
    class  Config_Input;
    class  InputDeviceSubsystem;
    class  InputMappingSubsystem;
    class  UICanvasAsset;

    inline constexpr LogCategory LogUISubsystem{"UI"};

    // =============================================================================
    // UISubsystem — owns the game's UI canvas (HUD, menus). Lives for the whole game,
    //   across level changes. Submitted every frame.
    //
    //   A menu that calls GetCanvas().FocusScreen on its tree is played with the arrows and a gamepad:
    //   the keys are Input.config's Navigation context, read again when the config changes.
    //
    //   Its trees draw by layer, the engine config's UI.Layers (Hud, Menu, Debug, Loading by default),
    //   a higher layer on top whatever the order they were mounted in. An edit of the list applies at once.
    //
    //   The loading screen is a second canvas drawn on top, shown from a level request until
    //   the new level is ready (at least the project's loadingScreenMinSeconds).
    //   The canvas uses the project's UI reference height.
    //
    //   The splash screens are a third canvas, over both, played when a game starts (Docs/Splash.md).
    //
    //   Gameplay reaches it through WorldContext::UI.
    // =============================================================================
    class UISubsystem final : public GameInstanceSubsystem
    {
        OPAAX_OBJECT(UISubsystem, GameInstanceSubsystem)

        // =========================================================================
        // CTORS - DTORS
        // =========================================================================
    public:
        UISubsystem();
        ~UISubsystem() override;

        // =========================================================================
        // Canvas
        // =========================================================================
    public:
        UICanvas&       GetCanvas()       noexcept { return m_Canvas; }
        const UICanvas& GetCanvas() const noexcept { return m_Canvas; }

        /**
         * Loads a .opaaxui and adds its tree under InParent (the root when null), in InLayer: under the
         * root, over the trees of a lower layer and those of its own mounted before, under a higher layer.
         * A layer the engine config does not list draws in its nearest listed parent ("Menu.Extra" in
         * Menu), with a warning once. Warns once if the asset was designed at another height.
         * @return The tree's root (owned by the canvas), or null if it did not load
         */
        UIWidget* MountAsset(const OpaaxString& InAssetPath, UIWidget* InParent = nullptr,
                             OpaaxTag InLayer = UILayerHud());

        /** MountAsset for the canvas a TAssetRef property names (the path stays in data). */
        template<EResourceLoad TLoad>
        UIWidget* MountAsset(const TAssetRef<UICanvasAsset, TLoad>& InAsset, UIWidget* InParent = nullptr,
                             OpaaxTag InLayer = UILayerHud())
        {
            return MountAsset(InAsset.Path, InParent, InLayer);
        }

        /** Loads a .opaaxui tree without adding it (for another canvas). */
        TStrongObjectPtr<UIWidget> LoadTree(const OpaaxString& InAssetPath, float& OutAuthoredHeight) const;

        // =========================================================================
        // Loading screen
        // =========================================================================
    public:
        /** The loading screen's canvas. */
        UICanvas& GetLoadingCanvas() noexcept { return m_LoadingCanvas; }

        /** Shown from RequestOpenLevel until the level is ready. */
        bool IsCoverUp() const noexcept { return m_LoadingCanvas.Root().bVisible; }

        // =========================================================================
        // Splash screens
        // =========================================================================
    public:
        /**
         * Plays the screens over everything, on black, in order (Docs/Splash.md). SplashFinished is
         * published when they end; the black stays until the next level is ready.
         * @return False when there is nothing to play (nothing published).
         */
        bool PlaySplash(const TDynArray<SplashScreenEntry>& InEntries);

        /** The splash does not play this run, and why (said in the log and by splash.info). */
        void SetSplashSkipped(const OpaaxString& InReason);

        /** The splash's canvas: its screens, or the black kept while the first level opens. */
        UICanvas&             GetSplashCanvas() noexcept { return m_SplashCanvas; }
        bool                  IsSplashUp() const noexcept { return m_SplashCanvas.Root().bVisible; }
        const SplashSequence& GetSplash() const noexcept { return m_Splash; }

        /** Why the splash did not play, "press" when a press cut it short, or empty. */
        const OpaaxString& GetSplashSkipReason() const noexcept { return m_SplashSkipReason; }

        // =========================================================================
        // Input mode
        // =========================================================================
    public:
        void         SetInputMode(EUIInputMode InMode) noexcept;
        EUIInputMode GetInputMode() const noexcept { return m_InputMode; }

        /**
         * The UI's pointer on or off, apart from the input mode. Off: the UI hears no move, hover,
         * press, click or scroll, lets go of what was hovered or pressed, and keeps its keys; the mouse
         * buttons still reach the input mapping (a jump bound to the left button still jumps). On by default.
         */
        void SetPointerEnabled(bool bInEnabled) noexcept { m_bPointerEnabled = bInEnabled; }

        /** Whether the UI hears the pointer: on, and the cursor not hidden. */
        bool IsPointerEnabled() const noexcept { return m_bPointerEnabled && !m_bCursorHidden; }

        /** Routes a pointer move next frame even if the mouse is still (a script put the pointer on a widget). */
        void RefreshPointer() noexcept { m_bRefreshPointer = true; }

        /** Told by CursorSubsystem each frame: a hidden cursor turns the pointer off until it shows. */
        void SetCursorHidden(bool bInHidden) noexcept { m_bCursorHidden = bInHidden; }

        // =========================================================================
        // Override
        // =========================================================================
    public:
        //~Begin Subsystem interface
        /** After the global audio bank, before the input mapping. */
        Int32 GetTickOrder() const override { return 100; }

        bool Startup() override;
        void Update(double InDeltaTime) override;
        void Shutdown() override;
        //~End Subsystem interface

        // =========================================================================
        // Internal
        // =========================================================================
    private:
        /** Loads the project's loading screen, or a black image if none. */
        void BuildLoadingCover();

        void OnLevelLoadRequested(const LevelLoadRequested&);
        void OnLevelLoadFinished(const LevelLoadFinished&);

        /** Puts the splash's current screen on its canvas, over the black. */
        void ShowSplashScreen();

        /** Runs the splash one frame: the press, the screen's hide, the next screen. */
        void UpdateSplash(double InDeltaTime);

        /** The engine config's UI.Layers to the canvas, when the list changed; what is wrong with it is logged. */
        void ApplyLayers();

        /** Input.config's Navigation: the mapping context when its path changed, and the repeat. */
        void ApplyNavigation();

        /** The frame's input to the canvas; what it used is told to the input mapping. */
        void RouteInput(double InDeltaTime);

        // =========================================================================
        // Members
        // =========================================================================
    private:
        InputMappingSubsystem* m_Mapping = nullptr;   // resolved in Startup; may be null
        InputDeviceSubsystem*  m_Device  = nullptr;   // resolved in Startup; may be null
        Config_Engine*         m_EngineConfig = nullptr;   // resolved in Startup
        Config_Input*          m_InputConfig  = nullptr;   // resolved in Startup
        UINavigator            m_Navigator;
        OpaaxString            m_NavigationContext;        // the asset m_Navigator has
        /** The keys the canvases' prompts show. */
        TUniquePtr<GameInputPrompts> m_Prompts;
        /** The UI.Layers the canvas has, and the unlisted layers already warned about. */
        TDynArray<UILayerSettings> m_AppliedLayers;
        TUnorderedSet<OpaaxTag>    m_WarnedLayers;
        UICanvas               m_Canvas;
        UICanvas               m_LoadingCanvas;
        EUIInputMode           m_InputMode = EUIInputMode::GameAndUI;
        bool                   m_bPointerEnabled = true;
        bool                   m_bCursorHidden   = false;
        bool                   m_bRefreshPointer = false;
        /** The canvases' sounds, on the UI bus: a paused world does not silence them. */
        TUniquePtr<UIAudioPlayer> m_Audio;

        /** Loading screen timer: time shown, minimum time, and whether loading is done. */
        double m_CoverElapsed    = 0.0;
        float  m_CoverMinSeconds = 0.f;
        bool   m_bLoadFinished   = false;

        /** The splash: its timing, its canvas (black under the screen up), the screen up. */
        SplashSequence m_Splash;
        UICanvas       m_SplashCanvas;
        UIWidget*      m_SplashScreen = nullptr;   // owned by the canvas
        OpaaxString    m_SplashSkipReason = OpaaxString("not a game start");
        double         m_SplashElapsed = 0.0;
        /** The splash ended: its black stays until the level asked after it is ready. */
        bool           m_bSplashHolding = false;
    };
}
