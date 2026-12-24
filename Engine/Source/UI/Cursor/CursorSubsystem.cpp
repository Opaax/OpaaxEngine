#include "UI/Cursor/CursorSubsystem.h"

#include "Application/OpaaxApplication.h"
#include "Application/Services/IConfigSystem.h"
#include "Application/Services/IEngine.h"
#include "Application/Services/IPaths.h"
#include "Application/Services/IProjectManager.h"
#include "Application/Services/IWindowManager.h"
#include "Core/String/OpaaxStringID.hpp"
#include "Engine/GameInstance/GameInstance.h"
#include "Engine/GameInstance/GameInstanceContext.h"
#include "Engine/GameInstance/GameInstanceManager.h"
#include "Input/Device/InputDeviceSubsystem.h"
#include "Input/InputManager.h"
#include "Input/Mapping/InputMappingSubsystem.h"
#include "UI/Cursor/Config_Cursor.h"
#include "UI/Cursor/CursorPolicy.h"
#include "UI/Cursor/WidgetCursor.h"
#include "UI/UISubsystem.h"

namespace Opaax
{
    bool CursorSubsystem::Startup()
    {
        // Every subsystem exists before any Startup, so the sibling is found whatever the order.
        if (GameInstance* lGame = OpaaxApplication::GetAppService<IEngine>().GetGameInstances().GetGameInstance())
        {
            m_UI      = lGame->GetSubsystems().GetSubsystem<UISubsystem>();
            m_Device  = lGame->GetSubsystems().GetSubsystem<InputDeviceSubsystem>();
            m_Mapping = lGame->GetSubsystems().GetSubsystem<InputMappingSubsystem>();
        }

        m_Config = &OpaaxApplication::GetAppService<IConfigSystem>().Get<Config_Cursor>();

        // Only a game's own window: the editor's follows no game config, and its cursor is the editor's.
        const IWindowManager& lWindows = OpaaxApplication::GetAppService<IWindowManager>();
        m_Window = lWindows.IsFollowingEngineConfig() ? lWindows.GetMainWindow() : nullptr;
        m_Controller.Attach(m_Window, m_Window != nullptr);

        OPAAX_LOG(LogCursor, Trace, "Cursor: {}", m_Controller.IsApplying() ? "drives the game's window"
                                                                             : "not shown (no game window)");
        return true;
    }

    void CursorSubsystem::SetCursor(const CursorChoice& InChoice)
    {
        m_GameCursor = InChoice;
    }

    void CursorSubsystem::ResetCursor()
    {
        m_GameCursor = CursorChoice{};
    }

    void CursorSubsystem::SetVisible(const bool bInVisible)
    {
        m_ForcedVisible = bInVisible;
    }

    void CursorSubsystem::ReleaseVisible()
    {
        m_ForcedVisible.reset();
    }

    bool CursorSubsystem::UpdateVisible(const float InDeltaSeconds)
    {
        const InputManager& lInput = GetContext().Input;
        const bool          bMoved = lInput.WasMouseMovedThisFrame();
        m_IdleSeconds = bMoved ? 0.f : m_IdleSeconds + InDeltaSeconds;

        const EUIInputMode lMode = m_UI != nullptr ? m_UI->GetInputMode() : EUIInputMode::GameAndUI;
        const bool bPolicy = m_Config == nullptr
                          || CursorPolicy::IsVisible(m_Config->GetData(), lMode, bMoved,
                                                     lInput.WasKeyboardPressedThisFrame(), m_IdleSeconds,
                                                     m_bShownByMove,
                                                     m_Device != nullptr && m_Device->IsUsingGamepad());

        // Shown in GameOnly only because the mouse moved: hidden again by the idle time or a key.
        m_bShownByMove = bPolicy && lMode == EUIInputMode::GameOnly;

        return m_ForcedVisible.has_value() ? *m_ForcedVisible : bPolicy;
    }

    bool CursorSubsystem::IsHiddenByGamepad() const
    {
        // In GameOnly no one points: a click is the game's (it fires), whatever hides the cursor.
        return !m_bVisible && !m_ForcedVisible.has_value()
            && m_Config != nullptr && m_Config->GetData().bHideOnGamepad
            && m_Device != nullptr && m_Device->IsUsingGamepad()
            && m_UI != nullptr && m_UI->GetInputMode() != EUIInputMode::GameOnly;
    }

    CursorSubsystem::CursorInUse CursorSubsystem::ChooseCursor() const
    {
        if (m_UI != nullptr)
        {
            const UICanvas& lCanvas = m_UI->GetCanvas();
            if (const CursorChoice* lWidget = ResolveWidgetCursor(lCanvas.GetPressed(), lCanvas.GetHovered()))
            {
                return CursorInUse{ *lWidget, ECursorSource::Widget };
            }
        }
        if (m_GameCursor.IsSet())
        {
            return CursorInUse{ m_GameCursor, ECursorSource::Game };
        }
        return CursorInUse{ m_Config != nullptr ? m_Config->GetData().Default : CursorChoice{}, ECursorSource::Default };
    }

    const UICursor* CursorSubsystem::LoadPicture(const CursorChoice& InChoice)
    {
        if (InChoice.Asset.IsEmpty())
        {
            return nullptr;
        }

        auto lFound = m_Pictures.find(InChoice.Asset.Path);
        if (lFound == m_Pictures.end())
        {
            // Kept even when it fails, so a missing asset is reported once.
            TAssetHandle<UICursor> lHandle = LoadAsset<UICursor>(GetContext().Resources, GetContext().Paths, InChoice.Asset);
            if (lHandle.Get() == nullptr)
            {
                OPAAX_LOG(LogCursor, Warn, "Cursor '{}' did not load: its shape (or the OS's cursor) shows instead",
                          InChoice.Asset.Path.CStr());
            }
            lFound = m_Pictures.emplace(InChoice.Asset.Path, Move(lHandle)).first;
        }
        return lFound->second.Get();
    }

    float CursorSubsystem::ReferenceHeight() const
    {
        return m_UI != nullptr ? m_UI->GetCanvas().GetReferenceHeight()
                               : OpaaxApplication::GetAppService<IProjectManager>().UIReferenceHeight();
    }

    void CursorSubsystem::Update(const double InDeltaTime)
    {
        m_InUse    = ChooseCursor();
        m_bVisible = UpdateVisible(static_cast<float>(InDeltaTime));

        // A click on a hidden cursor only brings it back: the player could not see what it was on.
        m_Wake.Update(GetContext().Input, m_bHiddenByGamepad);
        m_bHiddenByGamepad = IsHiddenByGamepad();
        if (m_Wake.IsHolding() && m_Mapping != nullptr)
        {
            m_Mapping->ConsumeThisFrame(m_Wake.GetHeld());
        }

        // What cannot be seen cannot be pointed with: the UI's pointer is off while hidden.
        if (m_UI != nullptr)
        {
            m_UI->SetCursorHidden(!m_bVisible || m_Wake.IsHolding());
        }

        CursorWish lWish;
        lWish.Shape    = m_InUse.Choice.Shape;
        lWish.bVisible = m_bVisible;

        // Freed while the window has lost the focus (another program in front), held again on its return.
        m_bConfined     = m_Window != nullptr && m_Config != nullptr
                       && CursorPolicy::IsConfined(m_Config->GetData(), m_Window->GetWindowMode(), m_Window->IsFocused());
        lWish.bConfined = m_bConfined;
        if (const UICursor* lPicture = LoadPicture(m_InUse.Choice))
        {
            lWish.Pixels    = lPicture->GetPixels(GetContext().Paths);
            lWish.PictureId = OpaaxStringID(m_InUse.Choice.Asset.Path).GetId();
            lWish.HotSpot   = lPicture->HotSpot;
            lWish.Size      = lPicture->Size;
        }

        m_Controller.Apply(lWish, ReferenceHeight());
    }

    void CursorSubsystem::Shutdown()
    {
        // The window back as it was, if it is still there (the app may close it first).
        if (OpaaxApplication::GetAppService<IWindowManager>().GetMainWindow() != nullptr)
        {
            m_Controller.Release();
        }
        m_Controller.Attach(nullptr, false);
        if (m_UI != nullptr)
        {
            m_UI->SetCursorHidden(false);
        }
        m_Pictures.clear();
        m_Config  = nullptr;
        m_UI      = nullptr;
        m_Window  = nullptr;
        m_Device  = nullptr;
        m_Mapping = nullptr;
    }
}
