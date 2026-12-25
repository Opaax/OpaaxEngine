#pragma once

#include "Platform/Window/Window.h"

namespace Opaax::Tests
{
    // =============================================================================
    // FakeWindow — a Window with no OS window behind it: it records the cursor calls it gets, and
    //   answers the size, mode and focus a test sets.
    // =============================================================================
    class FakeWindow final : public Window
    {
    public:
        //~Begin Window interface
        void PollEvents() override {}
        void SetMaxGamepads(Uint32) override {}
        void SwapBuffers() override {}
        bool ShouldClose() const override { return false; }
        void RequestClose() override {}
        void Shutdown() override {}

        void SetEventCallback(const EventCallbackFunc&) override {}

        void*  GetNativeWindow() const override { return nullptr; }
        Uint32 GetWidth() const override { return Width; }
        Uint32 GetHeight() const override { return Height; }
        Uint32 GetRefreshRate() const override { return 60u; }

        EWindowMode            GetWindowMode() const override { return Mode; }
        void                   SetWindowMode(const EWindowMode InMode, Uint32, Uint32) override { Mode = InMode; }
        TDynArray<DisplayMode> GetDisplayModes() const override { return {}; }

        OpaaxString GetKeyName(EKeyCode) const override { return OpaaxString(); }

        void SetDecorated(bool) override {}
        bool IsDecorated() const override { return true; }

        void GetPosition(Int32& OutX, Int32& OutY) const override { OutX = 0; OutY = 0; }
        void SetPosition(Int32, Int32) override {}
        void SetSize(const Uint32 InWidth, const Uint32 InHeight) override { Width = InWidth; Height = InHeight; }
        void Minimize() override {}
        void Maximize() override {}
        void Restore() override {}
        bool IsMaximized() const override { return false; }

        void SetCursor(const CursorImage& InImage) override
        {
            LastImage = InImage;
            Shape     = ECursorShape::None;
            bImage    = true;
            ++CursorCalls;
        }

        void SetStandardCursor(const ECursorShape InShape) override
        {
            Shape  = InShape;
            bImage = false;
            ++CursorCalls;
        }

        void ResetCursor() override
        {
            Shape  = ECursorShape::None;
            bImage = false;
            ++CursorCalls;
        }

        void SetCursorVisible(const bool bInVisible) override { bVisible = bInVisible; ++VisibleCalls; }
        bool IsCursorVisible() const override { return bVisible; }
        void SetCursorConfined(const bool bInConfined) override { bConfined = bInConfined; ++ConfinedCalls; }
        bool IsCursorConfined() const override { return bConfined; }
        bool IsFocused() const override { return bFocused; }

        IGraphicsContext* GetGraphicsContext() const override { return nullptr; }
        //~End Window interface

        /** Whether any cursor call came in. */
        Int32 TotalCalls() const { return CursorCalls + VisibleCalls + ConfinedCalls; }

        // What the test sets.
        Uint32      Width    = 1920;
        Uint32      Height   = 1080;
        EWindowMode Mode     = EWindowMode::Windowed;
        bool        bFocused = true;

        // What the window was asked.
        CursorImage  LastImage;
        ECursorShape Shape         = ECursorShape::None;
        bool         bImage        = false;
        bool         bVisible      = true;
        bool         bConfined     = false;
        Int32        CursorCalls   = 0;
        Int32        VisibleCalls  = 0;
        Int32        ConfinedCalls = 0;
    };
}
