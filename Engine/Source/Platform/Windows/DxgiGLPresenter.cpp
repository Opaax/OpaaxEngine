#include "Platform/Windows/DxgiGLPresenter.h"

#include "Core/Log/Logger.h"

#ifdef OPAAX_PLATFORM_WINDOWS

#include "Platform/Windows/DxgiPresentRules.h"

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <Windows.h>
#include <d3d11.h>
#include <dxgi1_5.h>

namespace Opaax
{
    OPAAX_LOG_CATEGORY(GLPresent);

    namespace
    {
        // =============================================================================
        // The GL and WGL entry points the presenter calls, found through the context's loader: the
        //   engine's GL loader stays in RHI/OpenGL.
        // =============================================================================
        constexpr Uint32 GL_SCISSOR_TEST_ID          = 0x0C11;
        constexpr Uint32 GL_RGBA8_ID                 = 0x8058;
        constexpr Uint32 GL_COLOR_BUFFER_BIT_ID      = 0x00004000;
        constexpr Uint32 GL_NEAREST_ID               = 0x2600;
        constexpr Uint32 GL_FRAMEBUFFER_ID           = 0x8D40;
        constexpr Uint32 GL_READ_FRAMEBUFFER_ID      = 0x8CA8;
        constexpr Uint32 GL_DRAW_FRAMEBUFFER_ID      = 0x8CA9;
        constexpr Uint32 GL_READ_FRAMEBUFFER_BINDING = 0x8CAA;
        constexpr Uint32 GL_DRAW_FRAMEBUFFER_BINDING = 0x8CA6;
        constexpr Uint32 GL_RENDERBUFFER_ID          = 0x8D41;
        constexpr Uint32 GL_RENDERBUFFER_BINDING_ID  = 0x8CA7;
        constexpr Uint32 GL_COLOR_ATTACHMENT0_ID     = 0x8CE0;
        constexpr Uint32 GL_TEXTURE_2D_ID            = 0x0DE1;
        constexpr Uint32 GL_TEXTURE_BINDING_2D_ID    = 0x8069;
        constexpr Uint32 GL_FRAMEBUFFER_COMPLETE_ID  = 0x8CD5;
        constexpr Uint32 WGL_ACCESS_WRITE_DISCARD_ID = 0x0002;

        using PfnGenObjects       = void (WINAPI*)(Int32, Uint32*);
        using PfnDeleteObjects    = void (WINAPI*)(Int32, const Uint32*);
        using PfnBindObject       = void (WINAPI*)(Uint32, Uint32);
        using PfnFramebufferRb    = void (WINAPI*)(Uint32, Uint32, Uint32, Uint32);
        using PfnFramebufferTex   = void (WINAPI*)(Uint32, Uint32, Uint32, Uint32, Int32);
        using PfnCheckFramebuffer = Uint32 (WINAPI*)(Uint32);
        using PfnRenderbufferSize = void (WINAPI*)(Uint32, Uint32, Int32, Int32);
        using PfnBlitFramebuffer  = void (WINAPI*)(Int32, Int32, Int32, Int32, Int32, Int32, Int32, Int32, Uint32, Uint32);
        using PfnGetIntegerv      = void (WINAPI*)(Uint32, Int32*);
        using PfnIsEnabled        = Uint8 (WINAPI*)(Uint32);
        using PfnCapability       = void (WINAPI*)(Uint32);

        using PfnGetExtensionsString = const char* (WINAPI*)(HDC);
        using PfnDXOpenDevice        = HANDLE (WINAPI*)(void*);
        using PfnDXCloseDevice       = BOOL (WINAPI*)(HANDLE);
        using PfnDXRegisterObject    = HANDLE (WINAPI*)(HANDLE, void*, Uint32, Uint32, Uint32);
        using PfnDXUnregisterObject  = BOOL (WINAPI*)(HANDLE, HANDLE);
        using PfnDXLockObjects       = BOOL (WINAPI*)(HANDLE, Int32, HANDLE*);

        struct GLFunctions
        {
            PfnGenObjects       GenFramebuffers         = nullptr;
            PfnDeleteObjects    DeleteFramebuffers      = nullptr;
            PfnBindObject       BindFramebuffer         = nullptr;
            PfnFramebufferRb    FramebufferRenderbuffer = nullptr;
            PfnFramebufferTex   FramebufferTexture2D    = nullptr;
            PfnGenObjects       GenTextures             = nullptr;
            PfnDeleteObjects    DeleteTextures          = nullptr;
            PfnBindObject       BindTexture             = nullptr;
            PfnCheckFramebuffer CheckFramebufferStatus  = nullptr;
            PfnGenObjects       GenRenderbuffers        = nullptr;
            PfnDeleteObjects    DeleteRenderbuffers     = nullptr;
            PfnBindObject       BindRenderbuffer        = nullptr;
            PfnRenderbufferSize RenderbufferStorage     = nullptr;
            PfnBlitFramebuffer  BlitFramebuffer         = nullptr;
            PfnGetIntegerv      GetIntegerv             = nullptr;
            PfnIsEnabled        IsEnabled               = nullptr;
            PfnCapability       Enable                  = nullptr;
            PfnCapability       Disable                 = nullptr;

            PfnDXOpenDevice       DXOpenDevice       = nullptr;
            PfnDXCloseDevice      DXCloseDevice      = nullptr;
            PfnDXRegisterObject   DXRegisterObject   = nullptr;
            PfnDXUnregisterObject DXUnregisterObject = nullptr;
            PfnDXLockObjects      DXLockObjects      = nullptr;
            PfnDXLockObjects      DXUnlockObjects    = nullptr;
        };

        /** Finds InName as a function of type T; false when the driver has none. */
        template <typename T>
        bool Load(const GLProcLoader InLoader, const char* InName, T& OutFunction)
        {
            OutFunction = reinterpret_cast<T>(InLoader(InName));
            return OutFunction != nullptr;
        }

        /** Every function the presenter calls; OutMissing names the first one the driver lacks. */
        bool LoadFunctions(const GLProcLoader InLoader, GLFunctions& OutGL, const char*& OutMissing)
        {
            struct Entry { const char* Name; bool bFound; };
            const Entry lEntries[] =
            {
                { "glGenFramebuffers",         Load(InLoader, "glGenFramebuffers",         OutGL.GenFramebuffers) },
                { "glDeleteFramebuffers",      Load(InLoader, "glDeleteFramebuffers",      OutGL.DeleteFramebuffers) },
                { "glBindFramebuffer",         Load(InLoader, "glBindFramebuffer",         OutGL.BindFramebuffer) },
                { "glFramebufferRenderbuffer", Load(InLoader, "glFramebufferRenderbuffer", OutGL.FramebufferRenderbuffer) },
                { "glCheckFramebufferStatus",  Load(InLoader, "glCheckFramebufferStatus",  OutGL.CheckFramebufferStatus) },
                { "glFramebufferTexture2D",    Load(InLoader, "glFramebufferTexture2D",    OutGL.FramebufferTexture2D) },
                { "glGenTextures",             Load(InLoader, "glGenTextures",             OutGL.GenTextures) },
                { "glDeleteTextures",          Load(InLoader, "glDeleteTextures",          OutGL.DeleteTextures) },
                { "glBindTexture",             Load(InLoader, "glBindTexture",             OutGL.BindTexture) },
                { "glGenRenderbuffers",        Load(InLoader, "glGenRenderbuffers",        OutGL.GenRenderbuffers) },
                { "glDeleteRenderbuffers",     Load(InLoader, "glDeleteRenderbuffers",     OutGL.DeleteRenderbuffers) },
                { "glBindRenderbuffer",        Load(InLoader, "glBindRenderbuffer",        OutGL.BindRenderbuffer) },
                { "glRenderbufferStorage",     Load(InLoader, "glRenderbufferStorage",     OutGL.RenderbufferStorage) },
                { "glBlitFramebuffer",         Load(InLoader, "glBlitFramebuffer",         OutGL.BlitFramebuffer) },
                { "glGetIntegerv",             Load(InLoader, "glGetIntegerv",             OutGL.GetIntegerv) },
                { "glIsEnabled",               Load(InLoader, "glIsEnabled",               OutGL.IsEnabled) },
                { "glEnable",                  Load(InLoader, "glEnable",                  OutGL.Enable) },
                { "glDisable",                 Load(InLoader, "glDisable",                 OutGL.Disable) },
                { "wglDXOpenDeviceNV",         Load(InLoader, "wglDXOpenDeviceNV",         OutGL.DXOpenDevice) },
                { "wglDXCloseDeviceNV",        Load(InLoader, "wglDXCloseDeviceNV",        OutGL.DXCloseDevice) },
                { "wglDXRegisterObjectNV",     Load(InLoader, "wglDXRegisterObjectNV",     OutGL.DXRegisterObject) },
                { "wglDXUnregisterObjectNV",   Load(InLoader, "wglDXUnregisterObjectNV",   OutGL.DXUnregisterObject) },
                { "wglDXLockObjectsNV",        Load(InLoader, "wglDXLockObjectsNV",        OutGL.DXLockObjects) },
                { "wglDXUnlockObjectsNV",      Load(InLoader, "wglDXUnlockObjectsNV",      OutGL.DXUnlockObjects) },
            };

            for (const Entry& lEntry : lEntries)
            {
                if (!lEntry.bFound)
                {
                    OutMissing = lEntry.Name;
                    return false;
                }
            }
            return true;
        }

        /** Releases a COM object and clears the pointer. */
        template <typename T>
        void SafeRelease(T*& InOutObject)
        {
            if (InOutObject != nullptr)
            {
                InOutObject->Release();
                InOutObject = nullptr;
            }
        }

        /** The GPU vendor of the current GL context (GpuVendorFromGLVendor): 0 when unknown. */
        Uint32 FindGLVendor(const GLProcLoader InLoader)
        {
            using PfnGetString = const Uint8* (WINAPI*)(Uint32);
            constexpr Uint32 GL_VENDOR_ID = 0x1F00;

            PfnGetString lGetString = nullptr;
            if (!Load(InLoader, "glGetString", lGetString))
            {
                return 0;
            }
            const char* lVendor = reinterpret_cast<const char*>(lGetString(GL_VENDOR_ID));
            return lVendor != nullptr ? GpuVendorFromGLVendor(OpaaxStringView(lVendor)) : 0;
        }

        /**
         * The first hardware adapter of InVendor, held: on a laptop with two GPUs the default adapter may
         * be the one GL does not draw on, and the interop then fails. Null when none: the default adapter.
         */
        IDXGIAdapter1* FindAdapter(const Uint32 InVendor)
        {
            if (InVendor == 0)
            {
                return nullptr;
            }

            IDXGIFactory1* lFactory = nullptr;
            if (FAILED(CreateDXGIFactory1(__uuidof(IDXGIFactory1), reinterpret_cast<void**>(&lFactory))))
            {
                return nullptr;
            }

            IDXGIAdapter1* lFound = nullptr;
            IDXGIAdapter1* lAdapter = nullptr;
            for (UINT lIndex = 0; lFound == nullptr && SUCCEEDED(lFactory->EnumAdapters1(lIndex, &lAdapter)); ++lIndex)
            {
                DXGI_ADAPTER_DESC1 lDesc = {};
                const bool bMatch = SUCCEEDED(lAdapter->GetDesc1(&lDesc)) && lDesc.VendorId == InVendor
                                    && (lDesc.Flags & DXGI_ADAPTER_FLAG_SOFTWARE) == 0;
                if (bMatch)
                {
                    lFound = lAdapter;
                    lAdapter = nullptr;
                }
                else
                {
                    SafeRelease(lAdapter);
                }
            }
            SafeRelease(lFactory);
            return lFound;
        }

        constexpr DXGI_FORMAT SWAPCHAIN_FORMAT = DXGI_FORMAT_B8G8R8A8_UNORM;

        // Two buffers, one on screen and one drawn: Present then waits for the refresh. With three, a
        // window that covers the screen (flipped past the compositor) ran at twice the refresh, every
        // other frame never shown.
        constexpr UINT SWAPCHAIN_BUFFERS = 2;

        // Frames the CPU may queue ahead of the screen: one, as a GL driver's double buffering did.
        constexpr UINT MAX_FRAME_LATENCY = 1;

        // Times the Direct3D side is built again after failures while running, before giving up.
        constexpr Uint32 MAX_REBUILDS = 3;
    }

    // =============================================================================
    // Impl
    // =============================================================================
    struct DxgiGLPresenter::Impl
    {
        GLFunctions GL;

        HWND                 Window        = nullptr;
        ID3D11Device*        Device        = nullptr;
        ID3D11DeviceContext* DeviceContext = nullptr;
        IDXGISwapChain1*     SwapChain     = nullptr;
        ID3D11Texture2D*     BackBuffer    = nullptr;   // the swapchain's buffer 0, the one drawn next
        ID3D11Texture2D*     Shared        = nullptr;   // what GL writes through the interop
        UINT                 SwapFlags     = 0;
        bool                 bTearing      = false;

        // Signalled when the swapchain takes another frame: waited on after each present, it holds the game
        // to the screen's rate. Present alone does not once the window flips past the compositor.
        HANDLE FrameLatencyWait = nullptr;

        HANDLE InteropDevice = nullptr;
        HANDLE InteropObject = nullptr;   // Shared, as GL sees it

        Uint32 WindowFramebuffer  = 0;    // what the engine draws into
        Uint32 WindowRenderbuffer = 0;
        Uint32 SharedFramebuffer  = 0;    // Shared's GL side
        Uint32 SharedTexture      = 0;

        Uint32 Width  = 0;
        Uint32 Height = 0;
        bool   bDxgi  = true;

        Uint32 Vendor         = 0;       // the GL driver's GPU vendor, whose adapter the device is made on
        bool   bVendorAdapter = false;   // the device is on that vendor's adapter, not the default one
        bool   bFlipDiscard   = true;    // FLIP_DISCARD, else FLIP_SEQUENTIAL (Windows 8)
        Uint32 Rebuilds       = 0;       // times the Direct3D side was built again after a failure

        /** Gives the window's GL renderbuffer the current size. */
        void SizeWindowRenderbuffer()
        {
            Int32 lPrevious = 0;
            GL.GetIntegerv(GL_RENDERBUFFER_BINDING_ID, &lPrevious);
            GL.BindRenderbuffer(GL_RENDERBUFFER_ID, WindowRenderbuffer);
            GL.RenderbufferStorage(GL_RENDERBUFFER_ID, GL_RGBA8_ID, static_cast<Int32>(Width), static_cast<Int32>(Height));
            GL.BindRenderbuffer(GL_RENDERBUFFER_ID, static_cast<Uint32>(lPrevious));
        }

        /** Makes the framebuffer the engine draws into. */
        bool MakeWindowFramebuffer()
        {
            GL.GenRenderbuffers(1, &WindowRenderbuffer);
            SizeWindowRenderbuffer();

            Int32 lPrevious = 0;
            GL.GetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING, &lPrevious);
            GL.GenFramebuffers(1, &WindowFramebuffer);
            GL.BindFramebuffer(GL_FRAMEBUFFER_ID, WindowFramebuffer);
            GL.FramebufferRenderbuffer(GL_FRAMEBUFFER_ID, GL_COLOR_ATTACHMENT0_ID, GL_RENDERBUFFER_ID, WindowRenderbuffer);
            const bool bComplete = GL.CheckFramebufferStatus(GL_FRAMEBUFFER_ID) == GL_FRAMEBUFFER_COMPLETE_ID;
            GL.BindFramebuffer(GL_FRAMEBUFFER_ID, static_cast<Uint32>(lPrevious));
            return bComplete;
        }

        /**
         * The texture GL writes and its GL side, at the current size. Made before the swapchain: a window
         * that had a flip-model swapchain may not show GL's own frames again, so nothing that can fail
         * comes after it.
         * @return Why it failed, or null
         */
        const char* MakeSharedTexture()
        {
            D3D11_TEXTURE2D_DESC lDesc = {};
            lDesc.Width            = Width;
            lDesc.Height           = Height;
            lDesc.MipLevels        = 1;
            lDesc.ArraySize        = 1;
            lDesc.Format           = SWAPCHAIN_FORMAT;
            lDesc.SampleDesc.Count = 1;
            lDesc.Usage            = D3D11_USAGE_DEFAULT;
            lDesc.BindFlags        = D3D11_BIND_RENDER_TARGET | D3D11_BIND_SHADER_RESOURCE;
            if (FAILED(Device->CreateTexture2D(&lDesc, nullptr, &Shared)))
            {
                return "the texture shared with GL could not be made";
            }

            // A GL texture: the driver refuses a framebuffer of a Direct3D texture registered as a renderbuffer
            // (GL_FRAMEBUFFER_UNSUPPORTED). A generated name is a texture only once bound.
            Int32 lPreviousTexture = 0;
            GL.GetIntegerv(GL_TEXTURE_BINDING_2D_ID, &lPreviousTexture);
            GL.GenTextures(1, &SharedTexture);
            GL.BindTexture(GL_TEXTURE_2D_ID, SharedTexture);
            GL.BindTexture(GL_TEXTURE_2D_ID, static_cast<Uint32>(lPreviousTexture));

            InteropObject = GL.DXRegisterObject(InteropDevice, Shared, SharedTexture, GL_TEXTURE_2D_ID,
                                                WGL_ACCESS_WRITE_DISCARD_ID);
            if (InteropObject == nullptr)
            {
                return "GL refused the shared texture (wglDXRegisterObjectNV)";
            }

            Int32 lPrevious = 0;
            GL.GetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING, &lPrevious);
            if (SharedFramebuffer == 0)
            {
                GL.GenFramebuffers(1, &SharedFramebuffer);
            }
            GL.BindFramebuffer(GL_FRAMEBUFFER_ID, SharedFramebuffer);

            // The texture has storage only while locked: it is attached, and the framebuffer complete, only then.
            const bool bLocked = GL.DXLockObjects(InteropDevice, 1, &InteropObject) != FALSE;
            if (bLocked)
            {
                GL.FramebufferTexture2D(GL_FRAMEBUFFER_ID, GL_COLOR_ATTACHMENT0_ID, GL_TEXTURE_2D_ID, SharedTexture, 0);
            }
            const Uint32 lStatus = bLocked ? GL.CheckFramebufferStatus(GL_FRAMEBUFFER_ID) : 0;
            if (bLocked)
            {
                GL.DXUnlockObjects(InteropDevice, 1, &InteropObject);
            }
            GL.BindFramebuffer(GL_FRAMEBUFFER_ID, static_cast<Uint32>(lPrevious));

            if (lStatus != GL_FRAMEBUFFER_COMPLETE_ID)
            {
                OPAAX_LOG(LogGLPresent, Warn, "The shared texture's GL framebuffer: locked {}, status 0x{:04X}",
                          bLocked, lStatus);
                return "the shared texture's GL framebuffer is incomplete";
            }
            return nullptr;
        }

        /** Holds the swapchain's buffer 0: in Direct3D 11 it is always the one drawn next. */
        HRESULT GetBackBuffer()
        {
            return SwapChain->GetBuffer(0, __uuidof(ID3D11Texture2D), reinterpret_cast<void**>(&BackBuffer));
        }

        /** Releases the shared texture and the held back buffer, so the swapchain's buffers can change. */
        void ReleaseSharedTarget()
        {
            if (InteropObject != nullptr)
            {
                GL.DXUnregisterObject(InteropDevice, InteropObject);
                InteropObject = nullptr;
            }
            if (SharedTexture != 0)
            {
                GL.DeleteTextures(1, &SharedTexture);
                SharedTexture = 0;
            }
            SafeRelease(Shared);
            SafeRelease(BackBuffer);
        }

        /** Copies the window's frame into the framebuffer InTarget, upside down when bInFlip. */
        void CopyFrame(const Uint32 InTarget, const bool bInFlip)
        {
            Int32 lRead = 0;
            Int32 lDraw = 0;
            GL.GetIntegerv(GL_READ_FRAMEBUFFER_BINDING, &lRead);
            GL.GetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING, &lDraw);

            // A blit is cut by the scissor: the whole frame is copied whatever the last pass left.
            const bool bScissor = GL.IsEnabled(GL_SCISSOR_TEST_ID) != 0;
            if (bScissor)
            {
                GL.Disable(GL_SCISSOR_TEST_ID);
            }

            const Int32 lWidth  = static_cast<Int32>(Width);
            const Int32 lHeight = static_cast<Int32>(Height);
            GL.BindFramebuffer(GL_READ_FRAMEBUFFER_ID, WindowFramebuffer);
            GL.BindFramebuffer(GL_DRAW_FRAMEBUFFER_ID, InTarget);
            GL.BlitFramebuffer(0, 0, lWidth, lHeight, 0, bInFlip ? lHeight : 0, lWidth, bInFlip ? 0 : lHeight,
                               GL_COLOR_BUFFER_BIT_ID, GL_NEAREST_ID);

            if (bScissor)
            {
                GL.Enable(GL_SCISSOR_TEST_ID);
            }
            GL.BindFramebuffer(GL_READ_FRAMEBUFFER_ID, static_cast<Uint32>(lRead));
            GL.BindFramebuffer(GL_DRAW_FRAMEBUFFER_ID, static_cast<Uint32>(lDraw));
        }

        /** Releases everything Direct3D: the interop, the shared texture, the swapchain, the device. */
        void ReleaseDirect3D()
        {
            ReleaseSharedTarget();
            if (InteropDevice != nullptr)
            {
                GL.DXCloseDevice(InteropDevice);
                InteropDevice = nullptr;
            }
            if (FrameLatencyWait != nullptr)
            {
                CloseHandle(FrameLatencyWait);
                FrameLatencyWait = nullptr;
            }
            SafeRelease(SwapChain);
            if (DeviceContext != nullptr)
            {
                // The swapchain goes now, not when the context next flushes: the window is GL's again.
                DeviceContext->ClearState();
                DeviceContext->Flush();
            }
            SafeRelease(DeviceContext);
            SafeRelease(Device);
        }

        /**
         * Builds the Direct3D side on the window, at the current size: the device on GL's adapter, the
         * interop, the shared texture, then the swapchain. Everything that can fail comes before the
         * swapchain: GL's own SwapBuffers no longer reaches a window that had a flip-model swapchain.
         * @return False (with why in OutRefusal, nothing left made) when it could not
         */
        bool BuildDirect3D(DxgiPresenterRefusal& OutRefusal)
        {
            auto lRefuse = [&](const char* InWhy, const HRESULT InResult)
            {
                OutRefusal.Why = OpaaxString::Format("{} (HRESULT 0x{:08X})", InWhy, static_cast<Uint32>(InResult));
                ReleaseDirect3D();
                return false;
            };

            IDXGIAdapter1* lAdapter = FindAdapter(Vendor);
            bVendorAdapter = lAdapter != nullptr;
            HRESULT lResult = D3D11CreateDevice(lAdapter, bVendorAdapter ? D3D_DRIVER_TYPE_UNKNOWN : D3D_DRIVER_TYPE_HARDWARE,
                                                nullptr, 0, nullptr, 0, D3D11_SDK_VERSION, &Device, nullptr,
                                                &DeviceContext);
            SafeRelease(lAdapter);
            if (FAILED(lResult))
            {
                return lRefuse("no Direct3D 11 device", lResult);
            }

            IDXGIDevice1*  lDxgiDevice    = nullptr;
            IDXGIAdapter*  lDeviceAdapter = nullptr;
            IDXGIFactory2* lFactory       = nullptr;
            lResult = Device->QueryInterface(__uuidof(IDXGIDevice1), reinterpret_cast<void**>(&lDxgiDevice));
            if (SUCCEEDED(lResult))
            {
                // Read where the swapchain has no frame-latency object of its own (before Windows 8.1).
                lDxgiDevice->SetMaximumFrameLatency(MAX_FRAME_LATENCY);
                lResult = lDxgiDevice->GetAdapter(&lDeviceAdapter);
            }
            if (SUCCEEDED(lResult))
            {
                lResult = lDeviceAdapter->GetParent(__uuidof(IDXGIFactory2), reinterpret_cast<void**>(&lFactory));
            }
            SafeRelease(lDeviceAdapter);
            SafeRelease(lDxgiDevice);
            if (FAILED(lResult))
            {
                return lRefuse("no DXGI 1.2 factory", lResult);
            }

            bTearing = false;
            IDXGIFactory5* lFactory5 = nullptr;
            if (SUCCEEDED(lFactory->QueryInterface(__uuidof(IDXGIFactory5), reinterpret_cast<void**>(&lFactory5))))
            {
                BOOL bAllowed = FALSE;
                if (SUCCEEDED(lFactory5->CheckFeatureSupport(DXGI_FEATURE_PRESENT_ALLOW_TEARING, &bAllowed, sizeof(bAllowed))))
                {
                    bTearing = bAllowed == TRUE;
                }
                SafeRelease(lFactory5);
            }
            SwapFlags = DXGI_SWAP_CHAIN_FLAG_FRAME_LATENCY_WAITABLE_OBJECT | (bTearing ? DXGI_SWAP_CHAIN_FLAG_ALLOW_TEARING : 0);

            InteropDevice = GL.DXOpenDevice(Device);
            if (InteropDevice == nullptr)
            {
                SafeRelease(lFactory);
                return lRefuse("GL refused the Direct3D 11 device (wglDXOpenDeviceNV)", static_cast<HRESULT>(GetLastError()));
            }

            if (const char* lWhy = MakeSharedTexture())
            {
                SafeRelease(lFactory);
                return lRefuse(lWhy, S_OK);
            }

            DXGI_SWAP_CHAIN_DESC1 lDesc = {};
            lDesc.Width            = Width;
            lDesc.Height           = Height;
            lDesc.Format           = SWAPCHAIN_FORMAT;
            lDesc.SampleDesc.Count = 1;
            lDesc.BufferUsage      = DXGI_USAGE_RENDER_TARGET_OUTPUT;
            lDesc.BufferCount      = SWAPCHAIN_BUFFERS;
            lDesc.Scaling          = DXGI_SCALING_STRETCH;
            lDesc.SwapEffect       = DXGI_SWAP_EFFECT_FLIP_DISCARD;
            lDesc.AlphaMode        = DXGI_ALPHA_MODE_IGNORE;
            lDesc.Flags            = SwapFlags;

            lResult = lFactory->CreateSwapChainForHwnd(Device, Window, &lDesc, nullptr, nullptr, &SwapChain);
            if (FAILED(lResult) && lResult != E_ACCESSDENIED)
            {
                // Windows 8 has no FLIP_DISCARD.
                lDesc.SwapEffect = DXGI_SWAP_EFFECT_FLIP_SEQUENTIAL;
                lResult = lFactory->CreateSwapChainForHwnd(Device, Window, &lDesc, nullptr, nullptr, &SwapChain);
            }
            if (SUCCEEDED(lResult))
            {
                // The window's modes are the engine's (GlfwWindow): DXGI must not answer Alt+Enter itself.
                lFactory->MakeWindowAssociation(Window, DXGI_MWA_NO_ALT_ENTER | DXGI_MWA_NO_WINDOW_CHANGES);
            }
            SafeRelease(lFactory);
            if (lResult == E_ACCESSDENIED)
            {
                // A window takes one swapchain: the GL driver made its own when the context was made.
                OutRefusal.bExpected = true;
                return lRefuse("the GL driver already shows this window through a DXGI swapchain of its own", lResult);
            }
            if (FAILED(lResult))
            {
                return lRefuse("no flip-model swapchain for the window", lResult);
            }
            bFlipDiscard = lDesc.SwapEffect == DXGI_SWAP_EFFECT_FLIP_DISCARD;

            IDXGISwapChain2* lSwapChain2 = nullptr;
            if (SUCCEEDED(SwapChain->QueryInterface(__uuidof(IDXGISwapChain2), reinterpret_cast<void**>(&lSwapChain2))))
            {
                lSwapChain2->SetMaximumFrameLatency(MAX_FRAME_LATENCY);
                FrameLatencyWait = lSwapChain2->GetFrameLatencyWaitableObject();
                SafeRelease(lSwapChain2);
            }

            lResult = GetBackBuffer();
            if (FAILED(lResult))
            {
                return lRefuse("the swapchain's buffer could not be read", lResult);
            }
            return true;
        }

        /** The line that says the frames go through DXGI, and how. */
        void LogShown(const char* InWhen) const
        {
            OPAAX_LOG(LogGLPresent, Info,
                      "OpenGL frames shown through DXGI{}: Direct3D 11 {} swapchain on the {} adapter (vendor "
                      "0x{:04X}), {} buffers, {}x{}, tearing {} with vsync off", InWhen,
                      bFlipDiscard ? "flip-discard" : "flip-sequential", bVendorAdapter ? "GL's" : "default", Vendor,
                      SWAPCHAIN_BUFFERS, Width, Height, bTearing ? "allowed" : "not supported");
        }

        /**
         * DXGI failed while running (a lost device). GL's own SwapBuffers no longer reaches a window that
         * had a flip-model swapchain, so the Direct3D side is built again, a few times at most. Only when
         * that fails do the frames go to SwapBuffers, and the window may then stop updating (logged).
         */
        void Fail(const char* InWhy, const HRESULT InResult)
        {
            OPAAX_LOG(LogGLPresent, Warn, "Showing OpenGL frames through DXGI failed ({}, HRESULT 0x{:08X})", InWhy,
                      static_cast<Uint32>(InResult));
            ReleaseDirect3D();

            DxgiPresenterRefusal lRefusal;
            if (Rebuilds < MAX_REBUILDS)
            {
                ++Rebuilds;
                if (BuildDirect3D(lRefusal))
                {
                    LogShown(" again");
                    return;
                }
            }
            else
            {
                lRefusal.Why = "it failed too often";
            }

            bDxgi = false;
            OPAAX_LOG(LogGLPresent, Error,
                      "OpenGL frames can no longer be shown through DXGI ({}): they go to SwapBuffers, which a window "
                      "that had a DXGI swapchain may not show, so the picture may stop. Restart the game; if it "
                      "happens again, turn Renderer.config bDxgiPresent off", lRefusal.Why);
        }

        /**
         * What Present answers after Fail: true when DXGI was built again (this frame is not shown, the next
         * one is), else false with the frame copied into the context's own framebuffer for SwapBuffers.
         */
        bool AfterFailedPresent()
        {
            if (bDxgi)
            {
                return true;
            }
            CopyFrame(0, false);
            return false;
        }

        /** Releases what the presenter made. The context must be current. */
        void Release()
        {
            ReleaseDirect3D();
            if (SharedFramebuffer != 0)
            {
                GL.DeleteFramebuffers(1, &SharedFramebuffer);
                SharedFramebuffer = 0;
            }
            if (WindowFramebuffer != 0)
            {
                GL.DeleteFramebuffers(1, &WindowFramebuffer);
                WindowFramebuffer = 0;
            }
            if (WindowRenderbuffer != 0)
            {
                GL.DeleteRenderbuffers(1, &WindowRenderbuffer);
                WindowRenderbuffer = 0;
            }
        }
    };

    // =============================================================================
    // Statics
    // =============================================================================
    TUniquePtr<DxgiGLPresenter> DxgiGLPresenter::Create(void* InNativeWindow, const GLProcLoader InLoader,
                                                        const Uint32 InWidth, const Uint32 InHeight,
                                                        DxgiPresenterRefusal& OutRefusal)
    {
        const HWND lWindow = static_cast<HWND>(InNativeWindow);
        if (lWindow == nullptr || InLoader == nullptr)
        {
            OutRefusal.Why = "no window or no GL loader";
            return nullptr;
        }

        PfnGetExtensionsString lGetExtensions = nullptr;
        const char*            lExtensions    = Load(InLoader, "wglGetExtensionsStringARB", lGetExtensions)
                                                    ? lGetExtensions(wglGetCurrentDC())
                                                    : nullptr;
        if (lExtensions == nullptr || !HasExtensionName(OpaaxStringView(lExtensions), "WGL_NV_DX_interop2"))
        {
            OutRefusal.Why       = "the GL driver has no WGL_NV_DX_interop2";
            OutRefusal.bExpected = true;
            return nullptr;
        }

        TUniquePtr<DxgiGLPresenter> lPresenter = MakeUnique<DxgiGLPresenter>();
        Impl& lImpl  = *lPresenter->m_Impl;
        lImpl.Window = lWindow;
        lImpl.Width  = InWidth  > 0 ? InWidth  : 1;
        lImpl.Height = InHeight > 0 ? InHeight : 1;

        const char* lMissing = nullptr;
        if (!LoadFunctions(InLoader, lImpl.GL, lMissing))
        {
            OutRefusal.Why = OpaaxString::Format("the GL driver has no {}", lMissing);
            return nullptr;
        }

        lImpl.Vendor = FindGLVendor(InLoader);
        if (!lImpl.MakeWindowFramebuffer())
        {
            OutRefusal.Why = "the window's GL framebuffer is incomplete";
            return nullptr;
        }

        if (!lImpl.BuildDirect3D(OutRefusal))
        {
            return nullptr;
        }

        // What is drawn before the first frame begins lands in the window's framebuffer too.
        lImpl.GL.BindFramebuffer(GL_FRAMEBUFFER_ID, lImpl.WindowFramebuffer);
        lImpl.LogShown("");
        return lPresenter;
    }

    // =============================================================================
    // CTOR - DTOR
    // =============================================================================
    DxgiGLPresenter::DxgiGLPresenter()
        : m_Impl(MakeUnique<Impl>())
    {
    }

    DxgiGLPresenter::~DxgiGLPresenter()
    {
        // A presenter refused before its functions were found has nothing GL to release.
        if (m_Impl->GL.DeleteFramebuffers != nullptr)
        {
            m_Impl->Release();
        }
    }

    // =============================================================================
    // Functions
    // =============================================================================
    Uint32 DxgiGLPresenter::GetFramebuffer() const noexcept
    {
        return m_Impl->WindowFramebuffer;
    }

    bool DxgiGLPresenter::IsPresentingThroughDxgi() const noexcept
    {
        return m_Impl->bDxgi;
    }

    void DxgiGLPresenter::Resize(const Uint32 InWidth, const Uint32 InHeight)
    {
        Impl& lImpl = *m_Impl;
        if (!ShouldResizeSwapchain(lImpl.Width, lImpl.Height, InWidth, InHeight))
        {
            return;
        }

        lImpl.Width  = InWidth;
        lImpl.Height = InHeight;
        lImpl.SizeWindowRenderbuffer();

        if (!lImpl.bDxgi)
        {
            return;
        }

        // The swapchain's buffers change only when nothing holds them.
        lImpl.ReleaseSharedTarget();
        const HRESULT lResult = lImpl.SwapChain->ResizeBuffers(0, InWidth, InHeight, DXGI_FORMAT_UNKNOWN, lImpl.SwapFlags);
        if (FAILED(lResult))
        {
            lImpl.Fail("the swapchain's buffers could not change size", lResult);
            return;
        }

        if (const char* lWhy = lImpl.MakeSharedTexture())
        {
            lImpl.Fail(lWhy, S_OK);
            return;
        }

        const HRESULT lBufferResult = lImpl.GetBackBuffer();
        if (FAILED(lBufferResult))
        {
            lImpl.Fail("the swapchain's buffer could not be read", lBufferResult);
        }
    }

    bool DxgiGLPresenter::Present(const Uint32 InRefreshes)
    {
        Impl& lImpl = *m_Impl;
        if (!lImpl.bDxgi)
        {
            lImpl.CopyFrame(0, false);
            return false;
        }

        if (!lImpl.GL.DXLockObjects(lImpl.InteropDevice, 1, &lImpl.InteropObject))
        {
            lImpl.Fail("GL could not lock the shared texture", static_cast<HRESULT>(GetLastError()));
            return lImpl.AfterFailedPresent();
        }

        // GL's first row is the bottom one, Direct3D's the top one.
        lImpl.CopyFrame(lImpl.SharedFramebuffer, true);
        lImpl.GL.DXUnlockObjects(lImpl.InteropDevice, 1, &lImpl.InteropObject);

        lImpl.DeviceContext->CopyResource(lImpl.BackBuffer, lImpl.Shared);

        const DxgiPresentSync lSync  = MakeDxgiPresentSync(InRefreshes, lImpl.bTearing);
        const UINT            lFlags = lSync.bAllowTearing ? DXGI_PRESENT_ALLOW_TEARING : 0;
        const HRESULT lResult = lImpl.SwapChain->Present(lSync.SyncInterval, lFlags);

        // Occluded (minimized, locked screen) is not a failure: nothing is shown, the next frame tries again.
        if (FAILED(lResult))
        {
            lImpl.Fail("Present failed", lResult);
            return lImpl.AfterFailedPresent();
        }

        // The next frame starts once the swapchain can take it: at the screen's rate with vsync. A second
        // at most, so a stuck compositor never freezes the game.
        if (lImpl.FrameLatencyWait != nullptr)
        {
            WaitForSingleObjectEx(lImpl.FrameLatencyWait, 1000, TRUE);
        }
        return true;
    }
}

#else

namespace Opaax
{
    struct DxgiGLPresenter::Impl {};

    TUniquePtr<DxgiGLPresenter> DxgiGLPresenter::Create(void*, GLProcLoader, Uint32, Uint32,
                                                        DxgiPresenterRefusal& OutRefusal)
    {
        OutRefusal.Why = "DXGI is Windows only";
        return nullptr;
    }

    DxgiGLPresenter::DxgiGLPresenter() : m_Impl(MakeUnique<Impl>()) {}
    DxgiGLPresenter::~DxgiGLPresenter() = default;

    Uint32 DxgiGLPresenter::GetFramebuffer() const noexcept { return 0; }
    bool   DxgiGLPresenter::IsPresentingThroughDxgi() const noexcept { return false; }
    void   DxgiGLPresenter::Resize(Uint32, Uint32) {}
    bool   DxgiGLPresenter::Present(Uint32) { return false; }
}

#endif
