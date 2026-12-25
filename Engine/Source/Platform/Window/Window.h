#pragma once

#include "Core/EngineAPI.h"
#include "Core/OpaaxTypes.h"
#include "Core/Reflection/OpaaxEnum.h"   // OPAAX_ENUM_VALUES
#include "Core/String/OpaaxString.hpp"
#include "Input/InputCodes.h"
#include "Platform/Window/CursorTypes.h"
#include "Platform/Window/DisplayMode.h"

namespace Opaax
{
    class IGraphicsContext;
    // Forward-declared to keep the event headers out of Window.h.
    class Event;

    using EventCallbackFunc = TFunction<void(Event&)>;
    
    enum class EWindowMode
    {
        Windowed,
        Borderless,
        Fullscreen
    };

    /**
     * Enum to string.
     */
    inline const char* ToString(const EWindowMode InMode) noexcept
    {
        switch (InMode)
        {
        case EWindowMode::Windowed:   return "Windowed";
        case EWindowMode::Borderless: return "Borderless";
        case EWindowMode::Fullscreen: return "Fullscreen";
        }

        return "Windowed";
    }

    /**
     * Whether a window put in InMode shows the size it was asked for, once the system answered. Only a
     * windowed window is held to its size: borderless and fullscreen take the screen's.
     */
    inline bool IsShownAsAsked(const EWindowMode InMode, const Uint32 InAskedWidth, const Uint32 InAskedHeight,
                               const Uint32 InWidth, const Uint32 InHeight) noexcept
    {
        return InMode != EWindowMode::Windowed || (InWidth == InAskedWidth && InHeight == InAskedHeight);
    }
}

OPAAX_ENUM_VALUES(Opaax::EWindowMode, Windowed, Borderless, Fullscreen)

namespace Opaax
{

    /**
     * Window creation settings.
     */
    struct WindowProps
    {
        // =============================================================================
        // CTOR
        // =============================================================================

        WindowProps(const OpaaxString& Title = "Opaax Engine",
            Uint32 Width = 1280,
            Uint32 Height = 720,
            EWindowMode Mode = EWindowMode::Windowed)
            : Title(Title), Width(Width), Height(Height), Mode(Mode)
        {
        }

        // =============================================================================
        // Members
        // =============================================================================

        OpaaxString Title;
        Uint32 Width;
        Uint32 Height;
        EWindowMode Mode;
    };
    
    
    /**
     * Platform-independent window. Create with Window::Create.
     */
    class Window
    {
        // =============================================================================
        // Statics
        // =============================================================================
    public:
        static Window* Create(const WindowProps& props = WindowProps());

        // =============================================================================
        // CTOR - DTOR
        // =============================================================================
    public:
        Window() = default;
        virtual ~Window() = default;

        // Delete Copy and Move Operations
        Window(const Window&) = delete;
        Window& operator=(const Window&) = delete;
        Window(Window&&) = delete;
        Window& operator=(Window&&) = delete;

        // =============================================================================
        // Functions
        // =============================================================================
    public:
        virtual void PollEvents()           = 0;

        /** How many gamepads PollEvents reads (GamepadSettings::GetReadCount): none until it is told. */
        virtual void SetMaxGamepads(Uint32 InCount) = 0;

        virtual void SwapBuffers()          = 0;
        virtual bool ShouldClose() const    = 0;

        /**
         * Asks the window to close, like clicking its X (same path: WindowCloseEvent fires).
         */
        virtual void RequestClose()         = 0;
        virtual void Shutdown()             = 0;

        // =============================================================================
        // Get - Set
    public:
        virtual void SetEventCallback(const EventCallbackFunc& Callback)    = 0;
        
        virtual void*   GetNativeWindow()   const = 0;
        virtual Uint32  GetWidth()          const = 0;
        virtual Uint32  GetHeight()         const = 0;

        /**
         * How many times a second the window's screen refreshes, as the screen states it; 0 when unknown.
         * Its screen: the one it is fullscreen on, else the one holding its centre.
         */
        virtual Uint32  GetRefreshRate()    const = 0;
        
        /*-------------------------------------------------------------------------*/
        // Window Mode

        virtual EWindowMode GetWindowMode() const = 0;

        /**
         * Shows the window in InMode. Windowed: InWidth x InHeight, where it was last windowed.
         * Borderless: over its whole screen, at the screen's own mode, whatever the size. Fullscreen: on
         * its screen, at the screen's mode closest to InWidth x InHeight, at the highest refresh rate it
         * has there (ChooseDisplayMode).
         */
        virtual void SetWindowMode(EWindowMode InMode, Uint32 InWidth, Uint32 InHeight) = 0;

        /** The modes the window's screen can show in fullscreen, smallest first: a resolution list. */
        virtual TDynArray<DisplayMode> GetDisplayModes() const = 0;

        // Window Mode
        /*-------------------------------------------------------------------------*/

        /*-------------------------------------------------------------------------*/
        // Decoration — separate from EWindowMode: whether the OS draws a title bar and borders.
        // A window with a custom title bar is windowed but undecorated.

        virtual void SetDecorated(bool bInDecorated) = 0;
        virtual bool IsDecorated() const             = 0;

        // Decoration
        /*-------------------------------------------------------------------------*/

        /*-------------------------------------------------------------------------*/
        // Placement — used by a custom title bar to move, resize and button the window.

        /**
         * Top-left in screen coordinates. Can be negative (monitor left of the primary, maximized window).
         */
        virtual void GetPosition(Int32& OutX, Int32& OutY) const = 0;
        virtual void SetPosition(Int32 InX, Int32 InY)           = 0;

        virtual void SetSize(Uint32 InWidth, Uint32 InHeight)    = 0;

        virtual void Minimize()          = 0;
        virtual void Maximize()          = 0;
        virtual void Restore()           = 0;
        virtual bool IsMaximized() const = 0;

        // Placement
        /*-------------------------------------------------------------------------*/

        /*-------------------------------------------------------------------------*/
        // Keyboard

        /**
         * What the system's keyboard layout prints on InKey, as UTF-8 ("z" for EKeyCode::W on an AZERTY
         * keyboard). Empty for a key that prints nothing (Escape), or when the system does not say.
         */
        virtual OpaaxString GetKeyName(EKeyCode InKey) const = 0;

        // Keyboard
        /*-------------------------------------------------------------------------*/

        /*-------------------------------------------------------------------------*/
        // Cursor — the OS cursor over this window: its picture, shown or hidden, held inside or free.

        /** Shows InImage as the cursor. Made once per InImage.Key and kept until Shutdown. */
        virtual void SetCursor(const CursorImage& InImage)  = 0;

        /** Shows an OS shape as the cursor; None is the same as ResetCursor. */
        virtual void SetStandardCursor(ECursorShape InShape) = 0;

        /** Back to the OS's default cursor. */
        virtual void ResetCursor()                           = 0;

        /** Hidden: not drawn over the window. The position is still read. */
        virtual void SetCursorVisible(bool bInVisible)       = 0;
        virtual bool IsCursorVisible() const                 = 0;

        /** Confined: the cursor cannot leave the window (a second screen stays out of reach). */
        virtual void SetCursorConfined(bool bInConfined)     = 0;
        virtual bool IsCursorConfined() const                = 0;

        /** Whether the window has the keyboard focus. */
        virtual bool IsFocused() const                       = 0;

        /** The OS clipboard's text (UTF-8); empty when it holds none, or a window has no clipboard. */
        virtual OpaaxString GetClipboardText() const { return OpaaxString(); }

        /** Puts InText on the OS clipboard. */
        virtual void SetClipboardText(const OpaaxString& InText) { (void)InText; }

        // Cursor
        /*-------------------------------------------------------------------------*/

        /**
         * @return The window's graphics context
         */
        virtual IGraphicsContext* GetGraphicsContext() const = 0;
        
        // Get - Set
        // =============================================================================
    };
}
