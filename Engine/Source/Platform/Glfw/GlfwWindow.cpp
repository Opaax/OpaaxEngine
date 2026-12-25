#include "GlfwWindow.h"

#include <GLFW/glfw3.h>

#include "Core/EngineAPI.h"   // OPAAX_PLATFORM_*
#include "Application/OpaaxApplication.h"
#include "Application/Services/IConfigSystem.h"
#include "Application/Services/IWindowManager.h"
#include "Platform/Window/WindowEvents.h"
#include "Renderer/Config/Config_Renderer.h"

#include "Input/InputTypesFwd.hpp"
#include "Platform/Glfw/GlfwGLSurface.h"

#include "RHI/RHIBackend.h"
#include "RHI/IGraphicsContext.h"

namespace Opaax
{
    // =============================================================================
    // Factory method
    // =============================================================================
    Opaax::Window* Opaax::Window::Create(const WindowProps& props)
    {
        return new GlfwWindow(props);
    }

    // =============================================================================
	// GlfwWindow Implementation
	// =============================================================================

	static bool s_GLFWInitialized = false;

	static void GLFWErrorCallback(int error, const char* description)
	{
		OPAAX_LOG(LogGlfwWindow, Error, "GLFW Error: {}: {}", error, description);
	}
	
	GlfwWindow::GlfwWindow(const WindowProps& Props)
	{
		Init(Props);
	}

	GlfwWindow::~GlfwWindow()
	{
		Shutdown();
	}

	void GlfwWindow::Init(const WindowProps& Props)
	{
		m_Data.Title  		= Props.Title;
		m_Data.Width  		= Props.Width;
		m_Data.Height 		= Props.Height;

		// Made windowed, where the OS puts it: SetWindowMode keeps that place for when it comes back.
		m_Data.Mode			= EWindowMode::Windowed;

		if (!s_GLFWInitialized)
		{
			int bSuccess = glfwInit();
			OPAAX_CORE_ASSERT(bSuccess)
			glfwSetErrorCallback(GLFWErrorCallback);
			s_GLFWInitialized = true;
		}
		
		const RendererConfigData& lRenderer = OpaaxApplication::GetAppService<IConfigSystem>().Get<Config_Renderer>().GetData();

		// Backend from the renderer config: drives window hints and context creation.
		const EBackend lBackend = ResolveSupportedBackend(lRenderer.Backend);

		// What the context asks of the window (version, profile, debug), before the window is made.
		GlfwGLSurface::ApplyHints(IGraphicsContext::DescribeSurface(lBackend));

		m_Window = glfwCreateWindow(
			static_cast<int>(Props.Width),
			static_cast<int>(Props.Height),
			m_Data.Title.CStr(),
			nullptr, nullptr
		);

		// A null window is unrecoverable: crash.
		OPAAX_CORE_ASSERT(m_Window)

		SetWindowMode(Props.Mode, Props.Width, Props.Height);

		// Borderless and fullscreen take the screen's size; the resize callback is not there yet to say so.
		int lWidth  = 0;
		int lHeight = 0;
		glfwGetWindowSize(m_Window, &lWidth, &lHeight);
		m_Data.Width  = static_cast<Uint32>(lWidth);
		m_Data.Height = static_cast<Uint32>(lHeight);

		// The graphics context does make-current, glad loading and vsync, through the window's surface.
		m_Surface = MakeUnique<GlfwGLSurface>(m_Window, lRenderer.bDxgiPresent);
		m_Context = IGraphicsContext::Create(lBackend, *m_Surface);
		OPAAX_CORE_ASSERT(m_Context)
		if (!m_Context->Init())
		{
			OPAAX_LOG(LogGlfwWindow, Error, "GlfwWindow: graphics context failed to initialize.");
		}

		// User pointer, so GLFW callbacks can reach WindowData.
		m_Data.Surface = m_Surface.get();
		glfwSetWindowUserPointer(m_Window, &m_Data);

		RegisterGLFWCallbacks();
	}

	void GlfwWindow::RegisterGLFWCallbacks()
	{
		// ---- Framebuffer resize: the surface's swapchain follows, before anything draws at the new size.
        glfwSetFramebufferSizeCallback(m_Window, [](GLFWwindow* InWindow, int /*InWidth*/, int /*InHeight*/)
        {
            WindowData& lData = *static_cast<WindowData*>(glfwGetWindowUserPointer(InWindow));
            if (lData.Surface) { lData.Surface->OnFramebufferResized(); }
        });

		// ---- Window resize -------------------------------------------------------
        glfwSetWindowSizeCallback(m_Window, [](GLFWwindow* InWindow, int InWidth, int InHeight)
        {
            WindowData& lData = *static_cast<WindowData*>(glfwGetWindowUserPointer(InWindow));
            lData.Width  = static_cast<Uint32>(InWidth);
            lData.Height = static_cast<Uint32>(InHeight);
 
            WindowResizeEvent lEvent(lData.Width, lData.Height);
            if (lData.EventCallback) { lData.EventCallback(lEvent); }
        });
 
        // ---- Window close --------------------------------------------------------
        glfwSetWindowCloseCallback(m_Window, [](GLFWwindow* InWindow)
        {
            WindowData& lData = *static_cast<WindowData*>(glfwGetWindowUserPointer(InWindow));
            WindowCloseEvent lEvent;
            if (lData.EventCallback) { lData.EventCallback(lEvent); }
        });
 
        // ---- Window focus --------------------------------------------------------
        glfwSetWindowFocusCallback(m_Window, [](GLFWwindow* InWindow, int InFocused)
        {
            WindowData& lData = *static_cast<WindowData*>(glfwGetWindowUserPointer(InWindow));
            if (InFocused)
            {
                WindowFocusEvent lEvent;
                if (lData.EventCallback) { lData.EventCallback(lEvent); }
            }
            else
            {
                WindowLostFocusEvent lEvent;
                if (lData.EventCallback) { lData.EventCallback(lEvent); }
            }
        });
 
        // ---- Window moved --------------------------------------------------------
        glfwSetWindowPosCallback(m_Window, [](GLFWwindow* InWindow, int InX, int InY)
        {
            WindowData& lData = *static_cast<WindowData*>(glfwGetWindowUserPointer(InWindow));
            WindowMovedEvent lEvent(InX, InY);
            if (lData.EventCallback) { lData.EventCallback(lEvent); }
        });
 
        // ---- Key events ----------------------------------------------------------
        glfwSetKeyCallback(m_Window, [](GLFWwindow* InWindow, int InKey, int /*Scancode*/, int InAction, int /*Mods*/)
        {
            WindowData& lData = *static_cast<WindowData*>(glfwGetWindowUserPointer(InWindow));
            if (!lData.EventCallback) { return; }
 
            const auto lKeyCode = static_cast<EKeyCode>(InKey);
 
            switch (InAction)
            {
            case GLFW_PRESS:
            {
                KeyPressedEvent lEvent(lKeyCode, false);
                lData.EventCallback(lEvent);
                break;
            }
            case GLFW_REPEAT:
            {
                KeyPressedEvent lEvent(lKeyCode, true);
                lData.EventCallback(lEvent);
                break;
            }
            case GLFW_RELEASE:
            {
                KeyReleasedEvent lEvent(lKeyCode);
                lData.EventCallback(lEvent);
                break;
            }
            default: break;
            }
        });
 
        // ---- Char / text input ---------------------------------------------------
        // For text fields and consoles, not for gameplay input.
        glfwSetCharCallback(m_Window, [](GLFWwindow* InWindow, unsigned int InCodepoint)
        {
            WindowData& lData = *static_cast<WindowData*>(glfwGetWindowUserPointer(InWindow));
            KeyTypedEvent lEvent(InCodepoint);
            if (lData.EventCallback) { lData.EventCallback(lEvent); }
        });
 
        // ---- Mouse button --------------------------------------------------------
        glfwSetMouseButtonCallback(m_Window, [](GLFWwindow* InWindow, int InButton, int InAction, int Mods)
        {
            WindowData& lData = *static_cast<WindowData*>(glfwGetWindowUserPointer(InWindow));
            if (!lData.EventCallback)
            {
	            return;
            }

        	EKeyCode lButton = EKeyCode::None;

            switch (InButton)
            {
            case GLFW_MOUSE_BUTTON_LEFT:
            	lButton = EKeyCode::Mouse_Left;
	            break;
            case GLFW_MOUSE_BUTTON_RIGHT:
            	lButton = EKeyCode::Mouse_Right;
	            break;
            case GLFW_MOUSE_BUTTON_MIDDLE:
            	lButton = EKeyCode::Mouse_Middle;
	            break;
            case GLFW_MOUSE_BUTTON_4:
            	lButton = EKeyCode::Mouse_Button4;
	            break;
            case GLFW_MOUSE_BUTTON_5:
            	lButton = EKeyCode::Mouse_Button5;
	            break;
            case GLFW_MOUSE_BUTTON_6:
            	lButton = EKeyCode::Mouse_Button6;
	            break;
            case GLFW_MOUSE_BUTTON_7:
            	lButton = EKeyCode::Mouse_Button7;
	            break;
            case GLFW_MOUSE_BUTTON_8:
            	lButton = EKeyCode::Mouse_Button8;
	            break;
            default: ;
            }

        	if (lButton == EKeyCode::None)
        	{
        		OPAAX_LOG(LogGlfwWindow, Error, "Receive Mouse button pressed, but no conversion to Opaax Type is found");
        		return;
        	}
        	
            switch (InAction)
            {
            case GLFW_PRESS:
            {
                MouseButtonPressedEvent lEvent(lButton);
                lData.EventCallback(lEvent);
                break;
            }
            case GLFW_RELEASE:
            {
                MouseButtonReleasedEvent lEvent(lButton);
                lData.EventCallback(lEvent);
                break;
            }
            default: break;
            }
        });
 
        // ---- Mouse scroll --------------------------------------------------------
        glfwSetScrollCallback(m_Window, [](GLFWwindow* InWindow, double InXOffset, double InYOffset)
        {
            WindowData& lData = *static_cast<WindowData*>(glfwGetWindowUserPointer(InWindow));
            MouseScrolledEvent lEvent(static_cast<float>(InXOffset), static_cast<float>(InYOffset));
            if (lData.EventCallback) { lData.EventCallback(lEvent); }
        });
 
        // ---- Mouse position ------------------------------------------------------
        glfwSetCursorPosCallback(m_Window, [](GLFWwindow* InWindow, double InX, double InY)
        {
            WindowData& lData = *static_cast<WindowData*>(glfwGetWindowUserPointer(InWindow));
            MouseMovedEvent lEvent(static_cast<float>(InX), static_cast<float>(InY));
            if (lData.EventCallback) { lData.EventCallback(lEvent); }
        });
    }

	void GlfwWindow::PollEvents()
    {
    	glfwPollEvents();

		if (m_Data.EventCallback)
		{
			m_Gamepads.Poll(IsFocused(), m_MaxGamepads, m_Data.EventCallback);
		}

		if (m_PollsUntilSettle == 0 || --m_PollsUntilSettle > 0 || m_Window == nullptr)
		{
			return;
		}

		// The size got next to the size asked, once the window manager answered.
		int lWidth  = 0;
		int lHeight = 0;
		glfwGetWindowSize(m_Window, &lWidth, &lHeight);
		const Uint32 lGotWidth  = static_cast<Uint32>(lWidth);
		const Uint32 lGotHeight = static_cast<Uint32>(lHeight);

		if (IsShownAsAsked(m_Data.Mode, m_AskedWidth, m_AskedHeight, lGotWidth, lGotHeight))
		{
			OPAAX_LOG(LogGlfwWindow, Info, "Window settled: {}, {}x{} ({}x{} asked)", ToString(m_Data.Mode),
			          lGotWidth, lGotHeight, m_AskedWidth, m_AskedHeight);
		}
		else
		{
			OPAAX_LOG(LogGlfwWindow, Warn, "Window settled: {}, {}x{} but {}x{} asked: the window manager kept "
			          "another size", ToString(m_Data.Mode), lGotWidth, lGotHeight, m_AskedWidth, m_AskedHeight);
		}
    }

	bool GlfwWindow::ShouldClose() const
	{
		return m_Window && glfwWindowShouldClose(m_Window);
	}

	void GlfwWindow::RequestClose()
	{
		// Sets the flag ShouldClose reads: same path as clicking the X (WindowCloseEvent fires).
		if (m_Window)
		{
			glfwSetWindowShouldClose(m_Window, GLFW_TRUE);
		}
	}

	void GlfwWindow::SwapBuffers()
    {
	    m_Context->SwapBuffers();
    }

	void GlfwWindow::Shutdown()
	{
		if (!m_Window)
		{
			return;
		}
		
		DestroyCursors();

		glfwMakeContextCurrent(nullptr);
		m_Context.reset();         // before its surface and its window
		m_Data.Surface = nullptr;
		m_Surface.reset();
		glfwDestroyWindow(m_Window);
		m_Window = nullptr;        // cannot be destroyed twice
	}

	void GlfwWindow::SetWindowMode(const EWindowMode InMode, const Uint32 InWidth, const Uint32 InHeight)
	{
		if (m_Window == nullptr)
		{
			return;
		}

		// Leaving a window: where it was, to come back to.
		if (m_Data.Mode == EWindowMode::Windowed && glfwGetWindowMonitor(m_Window) == nullptr)
		{
			int lPosX = 0;
			int lPosY = 0;
			glfwGetWindowPos(m_Window, &lPosX, &lPosY);
			m_Data.PosX = lPosX;
			m_Data.PosY = lPosY;
		}

		// Found first: fullscreen, the window is on its screen; once it left, the centre decides.
		GLFWmonitor* const lScreen = FindScreen();

		// Out of fullscreen first, so the screen is back at its own mode before it is read. Borderless that
		// stays borderless (on Linux it holds the screen too) is already at the screen's own mode.
		const bool bStaysBorderless = InMode == EWindowMode::Borderless && m_Data.Mode == EWindowMode::Borderless;
		if (InMode != EWindowMode::Fullscreen && !bStaysBorderless && glfwGetWindowMonitor(m_Window) != nullptr)
		{
			glfwSetWindowMonitor(m_Window, nullptr, m_Data.PosX, m_Data.PosY, static_cast<int>(InWidth),
			                     static_cast<int>(InHeight), GLFW_DONT_CARE);
		}

		switch (InMode)
		{
		case EWindowMode::Windowed:
		{
			// A window manager may have maximized a screen-sized window on its own: undo it, or it keeps the
			// window at the screen's size.
			if (glfwGetWindowAttrib(m_Window, GLFW_MAXIMIZED) == GLFW_TRUE)
			{
				glfwRestoreWindow(m_Window);
			}

			// The host's flag, not GLFW_TRUE: a window with a custom title bar is windowed and undecorated.
			glfwSetWindowAttrib(m_Window, GLFW_DECORATED, m_Data.bDecorated ? GLFW_TRUE : GLFW_FALSE);
			glfwSetWindowMonitor(m_Window, nullptr, m_Data.PosX, m_Data.PosY, static_cast<int>(InWidth),
			                     static_cast<int>(InHeight), GLFW_DONT_CARE);
			break;
		}

		case EWindowMode::Borderless:
		{
			// A window over the whole screen, not the screen's own: no mode change, and switching to
			// another program leaves it where it is.
			const GLFWvidmode* const lDesktop = (lScreen != nullptr) ? glfwGetVideoMode(lScreen) : nullptr;
			if (lDesktop == nullptr)
			{
				return;
			}

#if defined(OPAAX_PLATFORM_WINDOWS)
			// A plain window: GLFW's full screen form would make it always on top.
			int lScreenX = 0;
			int lScreenY = 0;
			glfwGetMonitorPos(lScreen, &lScreenX, &lScreenY);

			glfwSetWindowAttrib(m_Window, GLFW_DECORATED, GLFW_FALSE);
			glfwSetWindowMonitor(m_Window, nullptr, lScreenX, lScreenY, lDesktop->width, lDesktop->height,
			                     GLFW_DONT_CARE);
#else
			// GLFW's windowed full screen, at the screen's own mode: GLFW asks the window manager for full
			// screen and takes it back on the way out. A plain screen-sized window is taken for full screen
			// by some X11 window managers, which then keep it at that size.
			glfwSetWindowAttrib(m_Window, GLFW_AUTO_ICONIFY, GLFW_FALSE);
			glfwSetWindowMonitor(m_Window, lScreen, 0, 0, lDesktop->width, lDesktop->height,
			                     lDesktop->refreshRate > 0 ? lDesktop->refreshRate : GLFW_DONT_CARE);
#endif
			break;
		}

		case EWindowMode::Fullscreen:
		{
			if (lScreen == nullptr)
			{
				return;
			}

#if !defined(OPAAX_PLATFORM_WINDOWS)
			// Borderless turned it off; full screen at another mode minimizes when it loses the focus.
			glfwSetWindowAttrib(m_Window, GLFW_AUTO_ICONIFY, GLFW_TRUE);
#endif

			const DisplayMode lMode = ChooseDisplayMode(ModesOf(lScreen), InWidth, InHeight);
			glfwSetWindowMonitor(m_Window, lScreen, 0, 0, static_cast<int>(lMode.Width), static_cast<int>(lMode.Height),
			                     lMode.RefreshRate > 0 ? static_cast<int>(lMode.RefreshRate) : GLFW_DONT_CARE);

			OPAAX_LOG(LogGlfwWindow, Info, "Fullscreen at {}x{}, {} Hz ({}x{} asked)", lMode.Width, lMode.Height,
			          lMode.RefreshRate, InWidth, InHeight);
			break;
		}
		}

		m_Data.Mode = InMode;

		// The window manager answers a few frames later: the size is checked then (PollEvents).
		m_AskedWidth       = InWidth;
		m_AskedHeight      = InHeight;
		m_PollsUntilSettle = SETTLE_POLLS;
	}

	TDynArray<DisplayMode> GlfwWindow::GetDisplayModes() const
	{
		return ModesOf(FindScreen());
	}

	Uint32 GlfwWindow::GetRefreshRate() const
	{
		GLFWmonitor* const lScreen = FindScreen();
		const GLFWvidmode* lMode   = (lScreen != nullptr) ? glfwGetVideoMode(lScreen) : nullptr;
		return (lMode != nullptr && lMode->refreshRate > 0) ? static_cast<Uint32>(lMode->refreshRate) : 0u;
	}

	GLFWmonitor* GlfwWindow::FindScreen() const
	{
		if (m_Window == nullptr)
		{
			return glfwGetPrimaryMonitor();
		}

		if (GLFWmonitor* const lOwn = glfwGetWindowMonitor(m_Window))
		{
			return lOwn;
		}

		int                 lCount    = 0;
		GLFWmonitor** const lMonitors = glfwGetMonitors(&lCount);

		TDynArray<ScreenArea> lAreas;
		for (int lIndex = 0; lIndex < lCount; ++lIndex)
		{
			int lX = 0;
			int lY = 0;
			glfwGetMonitorPos(lMonitors[lIndex], &lX, &lY);

			const GLFWvidmode* const lMode = glfwGetVideoMode(lMonitors[lIndex]);
			lAreas.push_back(ScreenArea{ lX, lY, lMode != nullptr ? static_cast<Uint32>(lMode->width) : 0u,
			                             lMode != nullptr ? static_cast<Uint32>(lMode->height) : 0u });
		}

		int lPosX   = 0;
		int lPosY   = 0;
		int lWidth  = 0;
		int lHeight = 0;
		glfwGetWindowPos(m_Window, &lPosX, &lPosY);
		glfwGetWindowSize(m_Window, &lWidth, &lHeight);

		const Int32 lFound = FindScreenAt(lAreas, lPosX + lWidth / 2, lPosY + lHeight / 2);
		return lFound >= 0 ? lMonitors[lFound] : glfwGetPrimaryMonitor();
	}

	TDynArray<DisplayMode> GlfwWindow::ModesOf(GLFWmonitor* const InScreen)
	{
		TDynArray<DisplayMode> lModes;

		int                      lCount = 0;
		const GLFWvidmode* const lRaw   = (InScreen != nullptr) ? glfwGetVideoModes(InScreen, &lCount) : nullptr;
		for (int lIndex = 0; lRaw != nullptr && lIndex < lCount; ++lIndex)
		{
			lModes.push_back(DisplayMode{ static_cast<Uint32>(lRaw[lIndex].width), static_cast<Uint32>(lRaw[lIndex].height),
			                              lRaw[lIndex].refreshRate > 0 ? static_cast<Uint32>(lRaw[lIndex].refreshRate) : 0u });
		}

		return SortDisplayModes(Move(lModes));
	}

	// =============================================================================
	// Keyboard
	// =============================================================================

	OpaaxString GlfwWindow::GetKeyName(const EKeyCode InKey) const
	{
		// The keyboard's codes are GLFW's own; with a code given, the scancode is not read.
		constexpr int NO_SCANCODE = 0;

		const bool        bKeyboard = InKey >= EKeyCode::Space && InKey <= EKeyCode::RightSuper;
		const char* const lName     = bKeyboard ? glfwGetKeyName(static_cast<int>(InKey), NO_SCANCODE) : nullptr;
		return lName != nullptr ? OpaaxString(lName) : OpaaxString();
	}

	// =============================================================================
	// Decoration
	// =============================================================================

	void GlfwWindow::SetDecorated(const bool bInDecorated)
	{
		m_Data.bDecorated = bInDecorated;

		// Borderless and fullscreen have none: the preference waits for the next windowed mode.
		if (m_Window == nullptr || m_Data.Mode != EWindowMode::Windowed) { return; }

		glfwSetWindowAttrib(m_Window, GLFW_DECORATED, bInDecorated ? GLFW_TRUE : GLFW_FALSE);

		// Read back from GLFW, so the log shows what actually happened.
		OPAAX_LOG(LogGlfwWindow, Trace, "Window decoration requested {} — GLFW reports {}",
		          bInDecorated ? "on" : "off", IsDecorated() ? "on" : "off");
	}

	bool GlfwWindow::IsDecorated() const
	{
		// Borderless never shows a title bar; on Linux the window manager hides it, so GLFW's flag stays on.
		if (m_Data.Mode == EWindowMode::Borderless) { return false; }

		// Otherwise ask GLFW.
		return m_Window != nullptr && glfwGetWindowAttrib(m_Window, GLFW_DECORATED) == GLFW_TRUE;
	}

	// =============================================================================
	// Placement
	// =============================================================================

	void GlfwWindow::GetPosition(Int32& OutX, Int32& OutY) const
	{
		OutX = 0;
		OutY = 0;

		if (m_Window == nullptr) { return; }

		int lPosX = 0;
		int lPosY = 0;
		glfwGetWindowPos(m_Window, &lPosX, &lPosY);

		OutX = static_cast<Int32>(lPosX);
		OutY = static_cast<Int32>(lPosY);
	}

	void GlfwWindow::SetPosition(const Int32 InX, const Int32 InY)
	{
		if (m_Window == nullptr) { return; }

		glfwSetWindowPos(m_Window, static_cast<int>(InX), static_cast<int>(InY));
	}

	void GlfwWindow::SetSize(const Uint32 InWidth, const Uint32 InHeight)
	{
		if (m_Window == nullptr) { return; }

		glfwSetWindowSize(m_Window, static_cast<int>(InWidth), static_cast<int>(InHeight));
	}

	void GlfwWindow::Minimize()
	{
		if (m_Window != nullptr) { glfwIconifyWindow(m_Window); }
	}

	void GlfwWindow::Maximize()
	{
		if (m_Window != nullptr) { glfwMaximizeWindow(m_Window); }
	}

	void GlfwWindow::Restore()
	{
		if (m_Window != nullptr) { glfwRestoreWindow(m_Window); }
	}

	bool GlfwWindow::IsMaximized() const
	{
		return m_Window != nullptr && glfwGetWindowAttrib(m_Window, GLFW_MAXIMIZED) == GLFW_TRUE;
	}

    // =============================================================================
    // Cursor
    // =============================================================================

    namespace
    {
        int ToGlfwShape(const ECursorShape InShape)
        {
            switch (InShape)
            {
            case ECursorShape::Hand:      return GLFW_POINTING_HAND_CURSOR;
            case ECursorShape::Text:      return GLFW_IBEAM_CURSOR;
            case ECursorShape::Crosshair: return GLFW_CROSSHAIR_CURSOR;
            case ECursorShape::Arrow:
            case ECursorShape::None:      break;
            }
            return GLFW_ARROW_CURSOR;
        }

        int ToGlfwMode(const ECursorMode InMode)
        {
            switch (InMode)
            {
            case ECursorMode::Hidden:   return GLFW_CURSOR_HIDDEN;
            case ECursorMode::Captured: return GLFW_CURSOR_CAPTURED;
            case ECursorMode::Normal:   break;
            }
            return GLFW_CURSOR_NORMAL;
        }
    }

    void GlfwWindow::SetCursor(const CursorImage& InImage)
    {
        if (m_Window == nullptr) { return; }

        if (!InImage.IsValid())
        {
            OPAAX_LOG(LogGlfwWindow, Warn, "SetCursor: the picture is empty or its pixels do not match {}x{}",
                      InImage.Width, InImage.Height);
            return;
        }

        GLFWcursor*& lCursor = m_ImageCursors[InImage.Key];
        if (lCursor == nullptr)
        {
            // GLFW copies the pixels: the image can go once the cursor is made.
            GLFWimage lImage;
            lImage.width  = InImage.Width;
            lImage.height = InImage.Height;
            lImage.pixels = const_cast<unsigned char*>(InImage.Rgba.data());
            lCursor       = glfwCreateCursor(&lImage, InImage.HotX, InImage.HotY);
        }

        if (lCursor == nullptr)
        {
            m_ImageCursors.erase(InImage.Key);
            OPAAX_LOG(LogGlfwWindow, Warn, "SetCursor: the OS refused a {}x{} cursor", InImage.Width, InImage.Height);
            return;
        }

        m_ChosenCursor = lCursor;
        ApplyCursor();
    }

    void GlfwWindow::SetStandardCursor(const ECursorShape InShape)
    {
        if (m_Window == nullptr) { return; }

        if (InShape == ECursorShape::None)
        {
            ResetCursor();
            return;
        }

        GLFWcursor*& lCursor = m_ShapeCursors[static_cast<size_t>(InShape)];
        if (lCursor == nullptr)
        {
            lCursor = glfwCreateStandardCursor(ToGlfwShape(InShape));
        }

        // A shape the OS lacks falls back to its default cursor.
        m_ChosenCursor = lCursor;
        ApplyCursor();
    }

    void GlfwWindow::ResetCursor()
    {
        m_ChosenCursor = nullptr;
        ApplyCursor();
    }

    void GlfwWindow::SetCursorVisible(const bool bInVisible)
    {
        m_bCursorVisible = bInVisible;
        ApplyCursor();
    }

    void GlfwWindow::SetCursorConfined(const bool bInConfined)
    {
        m_bCursorConfined = bInConfined;
        ApplyCursor();
    }

    bool GlfwWindow::IsFocused() const
    {
        return m_Window != nullptr && glfwGetWindowAttrib(m_Window, GLFW_FOCUSED) == GLFW_TRUE;
    }

    OpaaxString GlfwWindow::GetClipboardText() const
    {
        // GLFW keeps the string until the next clipboard call: copied at once.
        const char* const lText = m_Window != nullptr ? glfwGetClipboardString(m_Window) : nullptr;
        return lText != nullptr ? OpaaxString(lText) : OpaaxString();
    }

    void GlfwWindow::SetClipboardText(const OpaaxString& InText)
    {
        if (m_Window != nullptr) { glfwSetClipboardString(m_Window, InText.CStr()); }
    }

    void GlfwWindow::ApplyCursor()
    {
        if (m_Window == nullptr) { return; }

        const CursorModeChoice lChoice = ResolveCursorMode(m_bCursorVisible, m_bCursorConfined);

        // GLFW has one cursor mode: hidden and held is the held mode showing a blank picture.
        if (lChoice.bBlank && m_BlankCursor == nullptr)
        {
            unsigned char lPixel[4] = { 0, 0, 0, 0 };
            GLFWimage     lImage;
            lImage.width  = 1;
            lImage.height = 1;
            lImage.pixels = lPixel;
            m_BlankCursor = glfwCreateCursor(&lImage, 0, 0);
        }

        glfwSetCursor(m_Window, lChoice.bBlank ? m_BlankCursor : m_ChosenCursor);
        glfwSetInputMode(m_Window, GLFW_CURSOR, ToGlfwMode(lChoice.Mode));
    }

    void GlfwWindow::DestroyCursors()
    {
        if (m_Window != nullptr)
        {
            glfwSetCursor(m_Window, nullptr);
        }

        for (const auto& lEntry : m_ImageCursors)
        {
            glfwDestroyCursor(lEntry.second);
        }
        m_ImageCursors.clear();

        for (GLFWcursor*& lCursor : m_ShapeCursors)
        {
            if (lCursor != nullptr)
            {
                glfwDestroyCursor(lCursor);
                lCursor = nullptr;
            }
        }

        if (m_BlankCursor != nullptr)
        {
            glfwDestroyCursor(m_BlankCursor);
            m_BlankCursor = nullptr;
        }
        m_ChosenCursor = nullptr;
    }
}
