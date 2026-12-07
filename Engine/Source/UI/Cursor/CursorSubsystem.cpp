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
#include "UI/Cursor/Config_Cursor.h"
#include "UI/Cursor/WidgetCursor.h"
#include "UI/UISubsystem.h"

namespace Opaax
{
    bool CursorSubsystem::Startup()
    {
        // Every subsystem exists before any Startup, so the sibling is found whatever the order.
        if (GameInstance* lGame = OpaaxApplication::GetAppService<IEngine>().GetGameInstances().GetGameInstance())
        {
            m_UI = lGame->GetSubsystems().GetSubsystem<UISubsystem>();
        }

        m_Config = &OpaaxApplication::GetAppService<IConfigSystem>().Get<Config_Cursor>();

        // Only a game's own window: the editor's follows no game config, and its cursor is the editor's.
        const IWindowManager& lWindows = OpaaxApplication::GetAppService<IWindowManager>();
        m_Controller.Attach(lWindows.GetMainWindow(), lWindows.IsFollowingEngineConfig());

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

    void CursorSubsystem::Update(double)
    {
        m_InUse = ChooseCursor();

        CursorWish lWish;
        lWish.Shape = m_InUse.Choice.Shape;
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
        m_Pictures.clear();
        m_Config = nullptr;
        m_UI     = nullptr;
    }
}
