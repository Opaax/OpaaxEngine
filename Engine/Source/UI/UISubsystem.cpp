#include "UI/UISubsystem.h"

#include "Application/OpaaxApplication.h"
#include "Application/Services/IConfigSystem.h"
#include "Application/Services/IEngine.h"
#include "Application/Services/IDates.h"
#include "Application/Services/IPaths.h"
#include "Application/Services/IProjectManager.h"
#include "Application/Services/IWindowManager.h"
#include "Engine/Config/Config_Engine.h"
#include "Engine/Tags/TagRegistry.h"
#include "Engine/EngineEvents.h"
#include "Engine/GameInstance/GameInstance.h"
#include "Engine/GameInstance/GameInstanceContext.h"
#include "Engine/GameInstance/GameInstanceManager.h"
#include "Input/Config_Input.h"
#include "Input/Device/InputDeviceSubsystem.h"
#include "Input/InputManager.h"
#include "Input/Mapping/InputContextContent.h"
#include "Input/Mapping/InputMappingSubsystem.h"
#include "Engine/Registries/EngineRegistries.h"
#include "Engine/Subsystems/EngineEventBus.h"
#include "Resources/Asset/AssetHandle.h"
#include "Resources/ResourceManager.h"
#include "UI/UICanvasAsset.h"
#include "UI/UIInputRouter.h"
#include "UI/UICanvasFile.h"
#include "UI/Widgets/UIImage.h"

namespace Opaax
{
    namespace
    {
        bool SameLayers(const TDynArray<UILayerSettings>& InA, const TDynArray<UILayerSettings>& InB)
        {
            if (InA.size() != InB.size())
            {
                return false;
            }
            for (Uint64 i = 0; i < InA.size(); ++i)
            {
                if (InA[i].Name != InB[i].Name || InA[i].Order != InB[i].Order)
                {
                    return false;
                }
            }
            return true;
        }

        /** A black image over the whole canvas. */
        TStrongObjectPtr<UIImage> MakeBlack(const char* InName)
        {
            auto lBlack = NewObject<UIImage>();
            lBlack->Name = InName;
            lBlack->SetColor({ 0.f, 0.f, 0.f, 1.f });

            UIRect lStretched;
            lStretched.AnchorMin = { 0.f, 0.f };
            lStretched.AnchorMax = { 1.f, 1.f };
            lStretched.SizeDelta = { 0.f, 0.f };
            lBlack->SetRect(lStretched);
            return lBlack;
        }

        /** A key, a mouse button or a gamepad's button went down this frame. */
        bool WasAnythingPressed(const InputManager& InInput)
        {
            return InInput.WasKeyboardPressedThisFrame() || InInput.WasGamepadPressedThisFrame()
                || InInput.WasPressedThisFrame(EKeyCode::Mouse_Left)
                || InInput.WasPressedThisFrame(EKeyCode::Mouse_Right)
                || InInput.WasPressedThisFrame(EKeyCode::Mouse_Middle);
        }
    }

    UISubsystem::UISubsystem()  = default;
    UISubsystem::~UISubsystem() = default;

    bool UISubsystem::Startup()
    {
        // Every subsystem exists before any Startup, so the sibling is found whatever the order.
        // May be null (a game without input mapping).
        if (GameInstance* lGame = OpaaxApplication::GetAppService<IEngine>().GetGameInstances().GetGameInstance())
        {
            m_Mapping = lGame->GetSubsystems().GetSubsystem<InputMappingSubsystem>();
            m_Device  = lGame->GetSubsystems().GetSubsystem<InputDeviceSubsystem>();
        }

        // Every UI asset uses the project's reference height.
        m_Canvas.SetReferenceHeight(OpaaxApplication::GetAppService<IProjectManager>().UIReferenceHeight());

        BuildLoadingCover();

        // The splash: hidden until a game start plays it; black under its screens.
        m_SplashCanvas.Root().bVisible = false;
        m_SplashCanvas.Root().AddChild(MakeBlack("SplashBlack"));

        // The layers, now and whenever the engine config changes.
        m_EngineConfig = &OpaaxApplication::GetAppService<IConfigSystem>().Get<Config_Engine>();
        ApplyLayers();
        m_EngineConfig->OnChanged().AddMember(this, &UISubsystem::ApplyLayers);

        m_InputConfig = &OpaaxApplication::GetAppService<IConfigSystem>().Get<Config_Input>();
        ApplyNavigation();
        m_InputConfig->OnChanged().AddMember(this, &UISubsystem::ApplyNavigation);

        m_Audio = MakeUnique<UIAudioPlayer>(OpaaxApplication::GetAppService<IEngine>().GetAudio(),
                                            GetContext().Resources, GetContext().Paths);
        m_Canvas.SetAudio(&*m_Audio);
        m_LoadingCanvas.SetAudio(&*m_Audio);
        m_SplashCanvas.SetAudio(&*m_Audio);

        DateSource& lDates = OpaaxApplication::GetAppService<IDates>().GetSource();
        m_Canvas.SetDates(&lDates);
        m_LoadingCanvas.SetDates(&lDates);
        m_SplashCanvas.SetDates(&lDates);

        const IWindowManager& lWindows = OpaaxApplication::GetAppService<IWindowManager>();
        m_Prompts = MakeUnique<GameInputPrompts>(GameInputPrompts::Sources{
            m_Mapping, m_Device, m_Navigator, *m_InputConfig,
            [&lWindows](const EKeyCode InKey) { return lWindows.GetKeyName(InKey); } });
        m_Canvas.SetInputPrompts(&*m_Prompts);
        m_LoadingCanvas.SetInputPrompts(&*m_Prompts);
        m_SplashCanvas.SetInputPrompts(&*m_Prompts);

        GetContext().Events.GetEventBus().Subscribe<LevelLoadRequested>(this, &UISubsystem::OnLevelLoadRequested);
        GetContext().Events.GetEventBus().Subscribe<LevelLoadFinished>(this, &UISubsystem::OnLevelLoadFinished);

        return true;
    }

    TStrongObjectPtr<UIWidget> UISubsystem::LoadTree(const OpaaxString& InAssetPath, float& OutAuthoredHeight) const
    {
        const TAssetHandle<UICanvasAsset> lHandle =
            LoadAsset<UICanvasAsset>(GetContext().Resources, GetContext().Paths, InAssetPath);
        const UICanvasAsset* const lCanvas = lHandle.Get();

        if (lCanvas == nullptr)
        {
            OPAAX_LOG(LogUISubsystem, Error, "UI asset '{}' did not load", InAssetPath.CStr());
            return nullptr;
        }

        bool bEmpty = false;
        TStrongObjectPtr<UIWidget> lTree =
            lCanvas->BuildTree(OpaaxApplication::GetAppService<IEngine>().GetRegistries().ObjectClasses(), OutAuthoredHeight,
                               &bEmpty);

        if (bEmpty)
        {
            OPAAX_LOG(LogUISubsystem, Warn, "UI asset '{}' is empty (no root): nothing to mount", InAssetPath.CStr());
        }
        else if (!lTree)
        {
            OPAAX_LOG(LogUISubsystem, Error, "UI asset '{}' did not parse", InAssetPath.CStr());
        }

        return lTree;
    }

    UIWidget* UISubsystem::MountAsset(const OpaaxString& InAssetPath, UIWidget* InParent, const OpaaxTag InLayer)
    {
        float lAuthoredHeight = 0.f;
        TStrongObjectPtr<UIWidget> lTree = LoadTree(InAssetPath, lAuthoredHeight);
        if (!lTree)
        {
            return nullptr;   // LoadTree logged why
        }

        // Warn when the asset was designed at another height than the project's.
        if (lAuthoredHeight != m_Canvas.GetReferenceHeight())
        {
            OPAAX_LOG(LogUISubsystem, Warn, "'{}' was authored at a reference height of {} but the canvas is {} — it will not look like the panel (set uiReferenceHeight in the project, or re-save the asset at {})",
                      InAssetPath.CStr(), lAuthoredHeight, m_Canvas.GetReferenceHeight(), m_Canvas.GetReferenceHeight());
        }

        // A layer is a UI.Layer tag: a short name ("Menu") is read under that root.
        const OpaaxTag lLayer = WithRoot(UILayerRoot(), InLayer);

        // A layer the config does not list draws in its nearest listed parent: said once a layer.
        const UILayerTable& lLayers = m_Canvas.GetLayers();
        if (lLayer.IsValid() && !lLayers.IsListed(lLayer) && m_WarnedLayers.insert(lLayer).second)
        {
            const OpaaxTag    lDrawnIn = lLayers.Resolve(lLayer);
            const OpaaxString lWhere   = lDrawnIn.IsValid() ? OpaaxString::Format("in '{}'", lDrawnIn) : OpaaxString("at 0");
            OPAAX_LOG(LogUISubsystem, Warn, "UI layer '{}' is not in Engine.config UI.Layers: '{}' draws {}", lLayer,
                      InAssetPath.CStr(), lWhere.CStr());
        }

        lTree->SetLayer(lLayer);

        UIWidget& lParent  = InParent != nullptr ? *InParent : m_Canvas.Root();
        UIWidget* lMounted = lParent.AddChild(Move(lTree));

        OPAAX_LOG(LogUISubsystem, Trace, "Mounted '{}' — {} widget(s) under '{}', layer '{}'",
                  InAssetPath.CStr(), UICanvasFile::CountWidgets(*lMounted), lParent.Name.CStr(), lLayer);
        return lMounted;
    }

    void UISubsystem::BuildLoadingCover()
    {
        UIWidget& lRoot = m_LoadingCanvas.Root();
        lRoot.bVisible  = false;   // hidden until a level is requested

        const IProjectManager& lProject = OpaaxApplication::GetAppService<IProjectManager>();
        const OpaaxString      lAsset   = lProject.LoadingScreen();
        m_CoverMinSeconds = lProject.LoadingScreenMinSeconds();

        if (!lAsset.IsEmpty())
        {
            // Alone on its canvas, so the asset's own height is used.
            float lAuthoredHeight = 0.f;
            if (TStrongObjectPtr<UIWidget> lTree = LoadTree(lAsset, lAuthoredHeight))
            {
                m_LoadingCanvas.SetReferenceHeight(lAuthoredHeight);
                lRoot.AddChild(Move(lTree));

                OPAAX_LOG(LogUISubsystem, Trace, "Loading cover: '{}' — {} widget(s), up at least {} s",
                          lAsset.CStr(), UICanvasFile::CountWidgets(lRoot), m_CoverMinSeconds);
                return;
            }

            OPAAX_LOG(LogUISubsystem, Warn, "Loading screen '{}' did not load — a black cover stands in.", lAsset.CStr());
        }

        lRoot.AddChild(MakeBlack("Cover"));

        OPAAX_LOG(LogUISubsystem, Trace, "Loading cover: black (the project names no loadingScreen)");
    }

    // =========================================================================
    // Splash screens
    // =========================================================================

    bool UISubsystem::PlaySplash(const TDynArray<SplashScreenEntry>& InEntries)
    {
        if (!m_Splash.Start(InEntries))
        {
            SetSplashSkipped(OpaaxString("no screens in Engine.config Splash.Screens"));
            return false;
        }

        m_SplashSkipReason.Clear();
        m_SplashElapsed  = 0.0;
        m_bSplashHolding = false;
        m_SplashCanvas.Root().bVisible = true;

        OPAAX_LOG(LogUISubsystem, Info, "Splash: {} screen(s)", m_Splash.GetCount());
        ShowSplashScreen();
        return true;
    }

    void UISubsystem::SetSplashSkipped(const OpaaxString& InReason)
    {
        m_SplashSkipReason = InReason;
        OPAAX_LOG(LogUISubsystem, Info, "Splash: skipped ({})", InReason.CStr());
    }

    void UISubsystem::ShowSplashScreen()
    {
        UIWidget& lRoot = m_SplashCanvas.Root();
        if (m_SplashScreen != nullptr)
        {
            lRoot.RemoveChild(*m_SplashScreen);
            m_SplashScreen = nullptr;
        }

        const SplashScreenEntry* const lEntry = m_Splash.GetCurrent();
        if (lEntry == nullptr)
        {
            return;
        }

        // Alone on its canvas, so the screen's own height is used. Joining a ticked canvas plays its Show tweens.
        float lAuthoredHeight = 0.f;
        if (TStrongObjectPtr<UIWidget> lTree = LoadTree(lEntry->Screen, lAuthoredHeight))
        {
            m_SplashCanvas.SetReferenceHeight(lAuthoredHeight);
            m_SplashScreen = lRoot.AddChild(Move(lTree));
        }
        else
        {
            OPAAX_LOG(LogUISubsystem, Warn, "Splash screen '{}' did not load: black for its {} s", lEntry->Screen.CStr(),
                      lEntry->Seconds);
        }

        OPAAX_LOG(LogUISubsystem, Trace, "Splash: screen {}/{} '{}', {} s", m_Splash.GetIndex() + 1, m_Splash.GetCount(),
                  lEntry->Screen.CStr(), lEntry->Seconds);
    }

    void UISubsystem::UpdateSplash(const double InDeltaTime)
    {
        if (!m_Splash.IsUp())
        {
            return;
        }

        m_SplashElapsed += InDeltaTime;

        const bool bPressed    = WasAnythingPressed(GetContext().Input);
        const bool bHideEnded  = m_SplashScreen == nullptr || !m_SplashScreen->bVisible;

        switch (m_Splash.Tick(static_cast<float>(InDeltaTime), bPressed, bHideEnded))
        {
        case ESplashAction::ShowScreen:
            ShowSplashScreen();
            break;

        case ESplashAction::HideScreen:
            if (m_SplashScreen != nullptr)
            {
                m_SplashScreen->Hide();
            }
            break;

        case ESplashAction::Finished:
            // The black stays until the level asked now is ready.
            ShowSplashScreen();   // no current screen: takes the last one down
            m_bSplashHolding = true;
            if (m_Splash.WasSkipped())
            {
                m_SplashSkipReason = OpaaxString("press");
            }
            OPAAX_LOG(LogUISubsystem, Info, "Splash: done after {:.2f} s{}", m_SplashElapsed,
                      m_Splash.WasSkipped() ? " (skipped by a press)" : "");
            GetContext().Events.GetEventBus().Publish(SplashFinished{});
            break;

        case ESplashAction::None:
            break;
        }
    }

    void UISubsystem::OnLevelLoadRequested(const LevelLoadRequested&)
    {
        // The level opened after the splash: its black covers the load, the loading screen is not shown.
        if (m_bSplashHolding || m_Splash.IsUp())
        {
            return;
        }

        // Visibility is read at draw time, so this frame is already covered.
        // A new request while visible restarts the timer.
        m_LoadingCanvas.Root().bVisible = true;
        m_CoverElapsed  = 0.0;
        m_bLoadFinished = false;
    }

    void UISubsystem::OnLevelLoadFinished(const LevelLoadFinished&)
    {
        // Only the loading screen is ours to hide, once the minimum time is reached.
        m_bLoadFinished = true;

        if (m_bSplashHolding)
        {
            m_bSplashHolding = false;
            m_SplashCanvas.Root().bVisible = false;
            OPAAX_LOG(LogUISubsystem, Trace, "Splash: black down, the level is ready");
        }
    }

    void UISubsystem::ApplyLayers()
    {
        // Any engine value may have changed: the trees move and the list is checked only when it did.
        const TDynArray<UILayerSettings>& lSettings = m_EngineConfig->GetData().UI.Layers;
        if (SameLayers(lSettings, m_AppliedLayers))
        {
            return;
        }
        m_AppliedLayers = lSettings;

        TDynArray<OpaaxString> lProblems;
        UILayerTable           lLayers = UILayerTable::Build(lSettings, lProblems);
        for (const OpaaxString& lProblem : lProblems)
        {
            OPAAX_LOG(LogUISubsystem, Warn, "{} (Engine.config)", lProblem.CStr());
        }

        // Layers are named by registered tags (code's, or Tags.config): an unknown one is most likely a typo.
        const TagRegistry& lTags = OpaaxApplication::GetAppService<IEngine>().GetRegistries().Tags();
        for (const UILayerTable::Entry& lLayer : lLayers.GetLayers())
        {
            if (!lTags.IsRegistered(lLayer.Name))
            {
                OPAAX_LOG(LogUISubsystem, Warn, "UI layer '{}' (Engine.config UI.Layers) is not a registered tag: "
                          "add it to Tags.config", lLayer.Name);
            }
        }

        m_Canvas.SetLayers(Move(lLayers));
        OPAAX_LOG(LogUISubsystem, Trace, "UI layers: {} listed", m_Canvas.GetLayers().GetLayers().size());
    }

    void UISubsystem::ApplyNavigation()
    {
        const InputNavigationSettings& lSettings = m_InputConfig->GetData().Navigation;
        m_Navigator.SetRepeat(lSettings.RepeatDelay, lSettings.RepeatInterval);

        if (lSettings.Context.Path == m_NavigationContext)
        {
            return;
        }
        m_NavigationContext = lSettings.Context.Path;

        const TOptional<InputContextContent> lContent =
            ReadContextContent(GetContext().Resources, GetContext().Paths, m_NavigationContext);
        if (!lContent.has_value())
        {
            OPAAX_LOG(LogUISubsystem, Error, "'{}' (Input.config Navigation.Context) did not load: no key moves in the menus",
                      m_NavigationContext.CStr());
        }
        m_Navigator.SetContext(lContent.has_value() ? *lContent : InputContextContent{});
    }

    void UISubsystem::RouteInput(const double InDeltaTime)
    {
        // While a key capture holds the input (a controls menu's "press a key"), the UI gets none of it:
        // the click that gives a key presses no button.
        const bool bHeld = m_Mapping != nullptr && m_Mapping->IsHoldingInput();

        m_Navigator.SetFaceButtonsSwapped(m_InputConfig != nullptr && m_InputConfig->GetData().Navigation.bSwapOnSwitch
                                          && m_Device != nullptr && m_Device->GetGamepadType() == EGamepadType::Switch);

        UIInputRouter::RouteOptions lOptions;
        lOptions.bPointerEnabled = IsPointerEnabled();
        lOptions.bMoveOnMotion   = m_EngineConfig == nullptr || m_EngineConfig->GetData().UI.bMoveOnMotion;
        lOptions.bForceMove      = m_bRefreshPointer;
        lOptions.Navigator       = &m_Navigator;
        lOptions.DeltaTime       = InDeltaTime;
        m_bRefreshPointer        = false;

        InputKeyMask lConsumed{};
        UIInputRouter::Route(GetContext().Input, m_Canvas, bHeld ? EUIInputMode::GameOnly : m_InputMode, lConsumed,
                             lOptions);

        if (m_Mapping != nullptr)
        {
            m_Mapping->ConsumeThisFrame(lConsumed);
        }
    }

    void UISubsystem::SetInputMode(const EUIInputMode InMode) noexcept
    {
        m_InputMode = InMode;
    }

    void UISubsystem::Update(const double InDeltaTime)
    {
        if (m_LoadingCanvas.Root().bVisible)
        {
            m_CoverElapsed += InDeltaTime;

            if (m_bLoadFinished && m_CoverElapsed >= m_CoverMinSeconds)
            {
                m_LoadingCanvas.Root().bVisible = false;
                OPAAX_LOG(LogUISubsystem, Trace, "Loading cover down after {:.2f} s (floor {} s)", m_CoverElapsed, m_CoverMinSeconds);
            }
        }

        // Before input mapping runs, which skips what the UI used.
        RouteInput(InDeltaTime);

        // Animations after the input, so a press shows from its own frame; on the frame's own time, so
        // menus animate while the game is paused or slowed.
        m_Canvas.Tick(static_cast<float>(InDeltaTime));
        m_LoadingCanvas.Tick(static_cast<float>(InDeltaTime));

        // After the canvas tick of last frame: a screen that finished hiding is seen as hidden here.
        UpdateSplash(InDeltaTime);
        m_SplashCanvas.Tick(static_cast<float>(InDeltaTime));

        // Submitted every frame. The loading screen goes after, so it draws on top; the splash over both.
        IEngine& lEngine = OpaaxApplication::GetAppService<IEngine>();
        lEngine.SubmitUICanvas(m_Canvas);
        lEngine.SubmitUICanvas(m_LoadingCanvas);
        lEngine.SubmitUICanvas(m_SplashCanvas);
    }

    void UISubsystem::Shutdown()
    {
        GetContext().Events.GetEventBus().UnsubscribeAll(this);

        // Before the config and the subsystems it reads.
        m_Canvas.SetInputPrompts(nullptr);
        m_LoadingCanvas.SetInputPrompts(nullptr);
        m_SplashCanvas.SetInputPrompts(nullptr);
        m_Prompts.reset();

        if (m_EngineConfig != nullptr)
        {
            m_EngineConfig->OnChanged().RemoveAll(this);
            m_EngineConfig = nullptr;
        }
        if (m_InputConfig != nullptr)
        {
            m_InputConfig->OnChanged().RemoveAll(this);
            m_InputConfig = nullptr;
        }

        m_Canvas.SetAudio(nullptr);
        m_LoadingCanvas.SetAudio(nullptr);
        m_SplashCanvas.SetAudio(nullptr);
        m_Audio.reset();
        m_Canvas.SetDates(nullptr);
        m_LoadingCanvas.SetDates(nullptr);
        m_SplashCanvas.SetDates(nullptr);
    }
}
