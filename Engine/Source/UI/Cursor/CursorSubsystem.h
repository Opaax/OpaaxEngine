#pragma once

#include "Core/Log/Logger.h"
#include "Engine/GameInstance/GameInstanceSubsystem.h"
#include "Resources/Asset/AssetHandle.h"
#include "UI/Cursor/CursorController.h"
#include "UI/Cursor/PointerWake.h"
#include "UI/Cursor/UICursor.h"

namespace Opaax
{
    class Config_Cursor;
    class InputDeviceSubsystem;
    class InputMappingSubsystem;
    class UISubsystem;
    class Window;

    inline constexpr LogCategory LogCursor{"Cursor"};

    /** Where the cursor in use comes from. */
    enum class ECursorSource : Uint8
    {
        Widget,    // the widget under the pointer, or its nearest parent that sets one
        Game,      // CursorSubsystem::SetCursor
        Default    // Cursor.config's Default (unset: the OS's arrow)
    };

    inline const char* ToString(const ECursorSource InSource) noexcept
    {
        switch (InSource)
        {
        case ECursorSource::Widget:  return "widget";
        case ECursorSource::Game:    return "game";
        case ECursorSource::Default: return "default";
        }
        return "default";
    }

    // =============================================================================
    // CursorSubsystem — the game's mouse cursor: a picture (UICursor) or an OS shape, the default from
    //   Cursor.config, another while a call asks for it (a drawing tool picked). Shown or hidden by
    //   Cursor.config's policy (CursorPolicy), or as a call forces it.
    //
    //   It drives the game's own window only. In the editor the game runs in a viewport of the
    //   editor's window, whose cursor stays the editor's: the cursor is worked out (cursor.info says
    //   which) but never shown.
    // =============================================================================
    class CursorSubsystem final : public GameInstanceSubsystem
    {
        OPAAX_OBJECT(CursorSubsystem, GameInstanceSubsystem)

    public:
        /** The cursor in use and where it comes from. */
        struct CursorInUse
        {
            CursorChoice  Choice;
            ECursorSource Source = ECursorSource::Default;
        };

        // =========================================================================
        // The game's cursor
        // =========================================================================
    public:
        /** Shows InChoice when no widget sets one, until ResetCursor. An unset choice is ResetCursor. */
        void SetCursor(const CursorChoice& InChoice);

        /** Back to Cursor.config's Default. */
        void ResetCursor();

        /** The game's cursor set by SetCursor (unset: the default is used). */
        const CursorChoice& GetGameCursor() const noexcept { return m_GameCursor; }

        /** The cursor shown this frame. */
        const CursorInUse& GetCursorInUse() const noexcept { return m_InUse; }

        // =========================================================================
        // Shown or hidden
        // =========================================================================
    public:
        /** Forces the cursor shown or hidden, whatever Cursor.config's policy says, until ReleaseVisible. */
        void SetVisible(bool bInVisible);

        /** Gives the cursor's visibility back to Cursor.config's policy. */
        void ReleaseVisible();

        /** Whether the cursor shows this frame. */
        bool IsVisible() const noexcept { return m_bVisible; }

        /** Whether the cursor is kept in the window this frame (Cursor.config's bConfineInFullscreen). */
        bool IsConfined() const noexcept { return m_bConfined; }

        /** Whether a call forces it shown or hidden. */
        bool IsVisibilityForced() const noexcept { return m_ForcedVisible.has_value(); }

        /** Whether the cursor reaches a window: false in the editor and without a window. */
        bool IsApplied() const noexcept { return m_Controller.IsApplying(); }

        // =========================================================================
        // Override
        // =========================================================================
    public:
        //~Begin Subsystem interface
        /** Before the UI routes the pointer (100). */
        Int32 GetTickOrder() const override { return 90; }

        bool Startup() override;
        void Update(double InDeltaTime) override;
        void Shutdown() override;
        //~End Subsystem interface

        // =========================================================================
        // Internal
        // =========================================================================
    private:
        /** The cursor to show: the widget's under the pointer, else the game's, else the default. */
        CursorInUse ChooseCursor() const;

        /** InChoice's picture (loaded once and kept), or null when it names none or it did not load. */
        const UICursor* LoadPicture(const CursorChoice& InChoice);

        /** The UI's reference height, for the picture's size. */
        float ReferenceHeight() const;

        /** Whether the cursor shows this frame: forced, else Cursor.config's policy. */
        bool UpdateVisible(float InDeltaSeconds);

        /** Whether a menu's cursor is hidden because the player uses a gamepad. */
        bool IsHiddenByGamepad() const;

        // =========================================================================
        // Members
        // =========================================================================
    private:
        Config_Cursor*   m_Config = nullptr;   // resolved in Startup
        UISubsystem*     m_UI     = nullptr;   // resolved in Startup; may be null
        Window*          m_Window = nullptr;   // the game's window, resolved in Startup; null in the editor

        // Resolved in Startup; may be null.
        InputDeviceSubsystem*  m_Device  = nullptr;
        InputMappingSubsystem* m_Mapping = nullptr;

        CursorController m_Controller;

        CursorChoice m_GameCursor;
        CursorInUse  m_InUse;

        // Shown or hidden: forced by a call, else the policy's, with what it remembers.
        TOptional<bool> m_ForcedVisible;
        bool            m_bVisible      = true;
        bool            m_bConfined     = false;
        bool            m_bShownByMove  = false;
        float           m_IdleSeconds   = 0.f;

        // The click that brings the cursor back.
        PointerWake m_Wake;
        bool        m_bHiddenByGamepad = false;

        // Pictures loaded, by asset path: kept so each loads once.
        TUnorderedMap<OpaaxString, TAssetHandle<UICursor>> m_Pictures;
    };
}
