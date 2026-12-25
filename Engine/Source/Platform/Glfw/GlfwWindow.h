#pragma once

#include "Platform/Window/Window.h"
#include "Platform/Glfw/GlfwGamepads.h"
#include "Core/Log/Logger.h"
#include <GLFW/glfw3.h>

namespace Opaax
{
    class GlfwGLSurface;
    class IGraphicsContext;
    
    inline constexpr LogCategory LogGlfwWindow{"GlfwWindow"};

    /**
     * Window implementation with GLFW (Windows, Linux, macOS).
     */
    class GlfwWindow : public Window
    {
        // =============================================================================
        // CTOR - DTOR
        // =============================================================================
    public:
        GlfwWindow(const WindowProps& Props);
        ~GlfwWindow() override;

        // =============================================================================
        // Functions
        // =============================================================================
    private:
        void Init(const WindowProps& Props);
        void RegisterGLFWCallbacks();

        /** The window's screen: the one it is fullscreen on, else the one holding its centre, else the primary. */
        GLFWmonitor* FindScreen() const;

        /** InScreen's fullscreen modes, smallest first. */
        static TDynArray<DisplayMode> ModesOf(GLFWmonitor* InScreen);

        // =============================================================================
        // Overrides
        // =============================================================================
        
        //~Begin Window interface
    public:
        Uint32 GetWidth() const override { return m_Data.Width; }
        Uint32 GetHeight() const override { return m_Data.Height; }
        Uint32 GetRefreshRate() const override;

		virtual void PollEvents() override;
        void SetMaxGamepads(const Uint32 InCount) override { m_MaxGamepads = InCount; }
        virtual bool ShouldClose() const override;
        virtual void RequestClose() override;
        virtual void SwapBuffers() override;
        virtual void Shutdown() override;

        void* GetNativeWindow() const override { return m_Window; }

        IGraphicsContext* GetGraphicsContext() const override { return m_Context.get(); }

        void SetEventCallback(const EventCallbackFunc& Callback) override { m_Data.EventCallback = Callback; }
        
        /*-------------------------------------------------------------------------*/
        // Window Mode

        EWindowMode            GetWindowMode() const override { return m_Data.Mode; }
        void                   SetWindowMode(EWindowMode InMode, Uint32 InWidth, Uint32 InHeight) override;
        TDynArray<DisplayMode> GetDisplayModes() const override;

        OpaaxString GetKeyName(EKeyCode InKey) const override;

        // Window Mode
        /*-------------------------------------------------------------------------*/

        /*-------------------------------------------------------------------------*/
        // Decoration

        void SetDecorated(bool bInDecorated) override;
        bool IsDecorated() const override;

        // Decoration
        /*-------------------------------------------------------------------------*/

        /*-------------------------------------------------------------------------*/
        // Placement

        void GetPosition(Int32& OutX, Int32& OutY) const override;
        void SetPosition(Int32 InX, Int32 InY) override;
        void SetSize(Uint32 InWidth, Uint32 InHeight) override;

        void Minimize() override;
        void Maximize() override;
        void Restore() override;
        bool IsMaximized() const override;

        // Placement
        /*-------------------------------------------------------------------------*/

        /*-------------------------------------------------------------------------*/
        // Cursor

        void SetCursor(const CursorImage& InImage) override;
        void SetStandardCursor(ECursorShape InShape) override;
        void ResetCursor() override;
        void SetCursorVisible(bool bInVisible) override;
        bool IsCursorVisible() const override { return m_bCursorVisible; }
        void SetCursorConfined(bool bInConfined) override;
        bool IsCursorConfined() const override { return m_bCursorConfined; }
        bool IsFocused() const override;
        OpaaxString GetClipboardText() const override;
        void SetClipboardText(const OpaaxString& InText) override;

        // Cursor
        /*-------------------------------------------------------------------------*/
        //~End Window interface

    private:
        /** Sets GLFW's cursor mode and picture from the visible and confined wishes. */
        void ApplyCursor();

        /** Destroys every cursor made for this window. */
        void DestroyCursors();

        // =============================================================================
        // Members
        // =============================================================================
    private:
        GLFWwindow* m_Window;

        // What the graphics context uses of the window; declared first, so it outlives the context.
        TUniquePtr<GlfwGLSurface> m_Surface;

        // Graphics context: make-current, glad loading, vsync, present.
        TUniquePtr<IGraphicsContext> m_Context;

        struct WindowData
        {
            OpaaxString Title;

            // Where the window was last windowed. Signed: a monitor left of the primary gives a negative X.
            Int32 PosX = 0, PosY = 0;

            Uint32 Width, Height;
            EWindowMode Mode = EWindowMode::Windowed;

            // The host's preference, restored by SetWindowed (Borderless overrides it while active).
            bool bDecorated = true;

            EventCallbackFunc EventCallback;

            // The window's surface, told when the framebuffer changes size.
            GlfwGLSurface* Surface = nullptr;
        };

        WindowData  m_Data;

        // The gamepads, read at every poll: they speak through this window's callback.
        GlfwGamepads m_Gamepads;
        Uint32       m_MaxGamepads = 0;

        // Cursors made for this window, kept until Shutdown: pictures by key, OS shapes by shape.
        TUnorderedMap<Uint64, GLFWcursor*> m_ImageCursors;
        TFixedArray<GLFWcursor*, 5>        m_ShapeCursors = {};
        GLFWcursor*                        m_BlankCursor  = nullptr;

        // The picture asked for (null: the OS default); the blank one stands in while hidden and held.
        GLFWcursor* m_ChosenCursor    = nullptr;
        bool        m_bCursorVisible  = true;
        bool        m_bCursorConfined = false;

        // The size the last SetWindowMode asked for, checked against the window once the window manager
        // answered: some keep a window at another size than the one asked.
        static constexpr Uint32 SETTLE_POLLS = 30;   // half a second at 60 Hz

        Uint32 m_AskedWidth       = 0;
        Uint32 m_AskedHeight      = 0;
        Uint32 m_PollsUntilSettle = 0;   // 0: nothing to check
    };
}

