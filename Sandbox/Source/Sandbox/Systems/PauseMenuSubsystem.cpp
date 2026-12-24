#include "Systems/PauseMenuSubsystem.h"

#include "Config/Config_Sandbox.h"

#include "Engine/Registries/AutoRegistration.h"

#include "Core/Maths/Maths.h"

#include "Application/OpaaxApplication.h"
#include "Application/Services/IEngine.h"          // RequestOpenLevel
#include "Core/Log/Logger.h"
#include "Core/String/OpaaxPathString.h"
#include "Input/Mapping/InputMappingSubsystem.h"
#include "Input/Mapping/InputTypes.h"
#include "Input/InputCodes.h"
#include "UI/UISubsystem.h"
#include "UI/UICanvas.h"
#include "UI/Widgets/UIButton.h"
#include "UI/Widgets/UIText.h"
#include "World/Systems/WorldContext.h"
#include "World/World.h"

using namespace Opaax;

namespace Sandbox
{
    namespace
    {
        constexpr LogCategory LogPauseMenu{"PauseMenu"};

        const OpaaxStringID kMenuToggleAction = OPAAX_ID("MenuToggle");

        /** The two buttons this drives inside the authored modal. */
        constexpr const char* kResumeName    = "ResumeButton";
        constexpr const char* kNextLevelName = "NextLevelButton";

        /** How long the menu takes to fade in or out. */
        constexpr float kFadeSeconds = 0.15f;

        /** The modal's root: focused while the menu is up, so Escape, or a gamepad's
         *  Start or right button, reaches it in UIOnly. */
        class PauseMenuPanel final : public UIWidget
        {
            OPAAX_OBJECT(PauseMenuPanel, UIWidget)

        public:
            TFunction<void()> OnEscape;

            EUIReply OnKeyEvent(const UIKeyEvent& InEvent) override
            {
                const bool bCloses = InEvent.Key == EKeyCode::Escape || InEvent.Key == EKeyCode::Gamepad_Special_Right
                                  || InEvent.Key == EKeyCode::Gamepad_FaceButton_Right;
                if (InEvent.bPressed && bCloses && OnEscape)
                {
                    OnEscape();
                    return EUIReply::Handled;
                }
                return EUIReply::Unhandled;
            }
        };

        UIRect Anchored(const Vector2F& InAnchor, const Vector2F& InOffset, const Vector2F& InSize)
        {
            UIRect lRect;
            lRect.AnchorMin = lRect.AnchorMax = lRect.Pivot = InAnchor;
            lRect.AnchoredPosition = InOffset;
            lRect.SizeDelta        = InSize;
            return lRect;
        }

        UIRect Stretched()
        {
            UIRect lRect;
            lRect.AnchorMin = { 0.f, 0.f };
            lRect.AnchorMax = { 1.f, 1.f };
            lRect.SizeDelta = { 0.f, 0.f };
            return lRect;
        }

        /** A button with a centred label, sized InSize, at InRect. */
        UIButton* AddButton(UIWidget& InParent, const char* InName, const char* InLabel, const UIRect& InRect, float InTextSize)
        {
            auto lButton  = NewObject<UIButton>();
            lButton->Name = InName;
            lButton->SetRect(InRect);

            auto lLabel = NewObject<UIText>();
            lLabel->Name = OpaaxString(InName) + "Label";
            lLabel->SetRect(Stretched());
            lLabel->bHitTestable = false;   // the button is the target, not its text
            lLabel->SetFont(GetSandboxConfig().PauseMenuFont);
            lLabel->SetSize(InTextSize);
            lLabel->SetAlign(ETextAlign::Center, EUIVAlign::Middle);
            lLabel->SetText(InLabel);
            lButton->AddChild(Move(lLabel));

            return static_cast<UIButton*>(InParent.AddChild(Move(lButton)));
        }
    }

    bool PauseMenuSubsystem::ShouldCreate(const World& InWorld) const
    {
        return InWorld.GetMode() == EWorldMode::Play;
    }

    bool PauseMenuSubsystem::Startup()
    {
        if (GetContext().UI == nullptr)
        {
            OPAAX_LOG(LogPauseMenu, Error, "Pause menu started with NO UI subsystem — this world has no game instance, nothing is drawn.");
            return true;
        }

        UICanvas& lCanvas = GetContext().UI->GetCanvas();

        // The HUD button, in GameAndUI: a click opens the menu, everything else still reaches the game.
        m_MenuButton = AddButton(lCanvas.Root(), "MenuButton", "Menu",
                                 Anchored({ 1.f, 1.f }, { -24.f, -24.f }, { 160.f, 56.f }), 32.f);
        m_MenuButton->OnClick.AddMember(this, &PauseMenuSubsystem::Open);

        // The modal's root is built in code (it handles Escape); its content is the authored asset. Added
        // after the button so it draws over it and is hit-tested first.
        auto lMenu     = NewObject<PauseMenuPanel>();
        lMenu->Name    = "PauseMenu";
        lMenu->bVisible = false;
        lMenu->Opacity  = 0.f;   // so the first Open fades in too
        lMenu->SetRect(Stretched());
        lMenu->OnEscape = [this]() { Close(); };
        m_Menu = lCanvas.Root().AddChild(Move(lMenu));

        UIButton* lResume = nullptr;
        UIButton* lNext   = nullptr;

        // Loads the tree, checks its height against the canvas, and adds it under the modal's root.
        const TAssetRef<UICanvasAsset>& lMenuAsset = GetSandboxConfig().PauseMenuCanvas;
        if (UIWidget* const lRoot = GetContext().UI->MountAsset(lMenuAsset, m_Menu))
        {
            // Found by name in the authored tree: a renamed button stops working, and logs it.
            lResume = dynamic_cast<UIButton*>(lRoot->FindByName(OpaaxString(kResumeName)));
            lNext   = dynamic_cast<UIButton*>(lRoot->FindByName(OpaaxString(kNextLevelName)));

            if (lResume != nullptr) { lResume->OnClick.AddMember(this, &PauseMenuSubsystem::Close); }
            if (lNext   != nullptr) { lNext->OnClick.AddMember(this, &PauseMenuSubsystem::NextLevel); }
        }
        else
        {
            OPAAX_LOG(LogPauseMenu, Error, "Menu asset '{}' did not mount — the menu opens EMPTY (Escape still closes it). "
                      "See Configs/Sandbox.config, PauseMenuCanvas.", lMenuAsset.Path.CStr());
        }

        if (GetContext().Actions != nullptr)
        {
            GetContext().Actions->Bind(kMenuToggleAction, EInputTrigger::Started, this, &PauseMenuSubsystem::OnMenuToggle);
        }

        OPAAX_LOG(LogPauseMenu, Info, "Pause menu up — {} {}, {} {}, mode {}",
                  kResumeName,    lResume != nullptr ? "bound" : "MISSING",
                  kNextLevelName, lNext   != nullptr ? "bound" : "MISSING",
                  ToString(GetContext().UI->GetInputMode()));
        return true;
    }

    void PauseMenuSubsystem::Update(const double InDeltaTime)
    {
        if (m_Menu == nullptr || !m_Menu->bVisible)
        {
            return;
        }

        // Opacity is read at draw time, so this is just a write. The panel is hidden once the fade-out
        // ends, so hit-testing stops when it stops being visible.
        const float lStep   = static_cast<float>(InDeltaTime) / kFadeSeconds;
        const float lTarget = m_bOpen ? 1.f : 0.f;

        m_Menu->Opacity = m_Menu->Opacity < lTarget ? Maths::Min(m_Menu->Opacity + lStep, lTarget)
                                                    : Maths::Max(m_Menu->Opacity - lStep, lTarget);

        if (!m_bOpen && m_Menu->Opacity <= 0.f)
        {
            m_Menu->bVisible = false;
        }
    }

    void PauseMenuSubsystem::Shutdown()
    {
        if (GetContext().Actions != nullptr)
        {
            GetContext().Actions->UnbindAll(this);
        }

        if (GetContext().UI != nullptr)
        {
            // A world leaving with the menu up must not leave the session muted.
            if (m_bOpen)
            {
                GetContext().UI->SetInputMode(EUIInputMode::GameAndUI);
            }

            UIWidget& lRoot = GetContext().UI->GetCanvas().Root();
            if (m_Menu       != nullptr) { lRoot.RemoveChild(*m_Menu); }
            if (m_MenuButton != nullptr) { lRoot.RemoveChild(*m_MenuButton); }
        }

        m_Menu       = nullptr;
        m_MenuButton = nullptr;
        m_bOpen      = false;
    }

    void PauseMenuSubsystem::Open()
    {
        if (m_bOpen || m_Menu == nullptr || GetContext().UI == nullptr)
        {
            return;
        }

        m_bOpen = true;
        ++m_Opens;

        // Visible at once, faded in by Update; reopening mid-fade-out reverses it.
        m_Menu->bVisible = true;
        GetContext().UI->GetCanvas().SetFocus(m_Menu);
        GetContext().UI->SetInputMode(EUIInputMode::UIOnly);

        OPAAX_LOG(LogPauseMenu, Info, "OPEN (UIOnly)");
    }

    void PauseMenuSubsystem::Close()
    {
        if (!m_bOpen || m_Menu == nullptr || GetContext().UI == nullptr)
        {
            return;
        }

        m_bOpen = false;

        // Input goes back to the game NOW; the panel stays visible while Update fades it out.
        GetContext().UI->GetCanvas().SetFocus(nullptr);
        GetContext().UI->SetInputMode(EUIInputMode::GameAndUI);

        OPAAX_LOG(LogPauseMenu, Info, "CLOSE (GameAndUI)");
    }

    void PauseMenuSubsystem::NextLevel()
    {
        // A request, not a call: this runs inside the UI tick, and opening a level now would destroy this
        // world under its own button. The engine swaps at the start of the next frame.
        // The two levels Next Level swaps between; the world is named after its level's file.
        const SandboxConfigData& lConfig = GetSandboxConfig();
        const bool               bInMain = GetContext().OwningWorld.GetName() == PathString::Stem(lConfig.MainLevel.Path).ToString();

        const WorldSpec lSpec = WorldSpec::Of(bInMain ? lConfig.PhysicsLevel : lConfig.MainLevel, EWorldMode::Play);

        OPAAX_LOG(LogPauseMenu, Info, "Next Level — '{}' requested from '{}'",
                  lSpec.LevelPath.CStr(), GetContext().OwningWorld.GetName().CStr());

        OpaaxApplication::GetAppService<IEngine>().RequestOpenLevel(lSpec);
    }

    void PauseMenuSubsystem::OnMenuToggle(const InputActionValue& /*InValue*/)
    {
        // Bindings outlive worlds. Only opens: while the menu is up the mapping is muted, so closing is
        // Escape or the Resume button.
        if (!GetContext().OwningWorld.IsActive())
        {
            return;
        }

        Open();
    }

    // The pause menu: a HUD button (GameAndUI) and a dimmed modal (UIOnly).
    OPAAX_REGISTER_OBJECT(PauseMenuSubsystem);
}
