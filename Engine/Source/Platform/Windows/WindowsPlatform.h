#pragma once

#include "Core/EngineAPI.h"
#include "Platform/IPlatform.h"
#include "Platform/NativeFileSystem.h"

#ifdef OPAAX_PLATFORM_WINDOWS

namespace Opaax
{
    // =============================================================================
    // WindowsPlatform — IPlatform using Win32.
    // =============================================================================
    class WindowsPlatform final : public IPlatform
    {
        // =============================================================================
        // Override
        // =============================================================================
        //~Begin IPlatform interface
    public:
        Uint32                              GetLogicalCoreCount()   const override;
        double                              GetTimeSeconds()        const override;
        void                                SleepPrecise(double InSeconds) const override;
        OpaaxString                         GetExecutablePath()     const override;
        OpaaxString                         GetPlatformName()       const override { return OpaaxString("Windows"); }
        [[nodiscard]] const IFileSystem&    GetFileSystem()         const override { return m_FileSystem; }
        OpaaxString                         GetUserDataDirectory()  const override;
        bool                                MoveToTrash(const OpaaxString& InAbsPath) const override;
        void                                ShowErrorMessage(const OpaaxString& InTitle, const OpaaxString& InText) const override;
        //~End IPlatform interface
        
        // =============================================================================
        // Members
        // =============================================================================
    private:
        NativeFileSystem m_FileSystem;
    };
}

#endif // OPAAX_PLATFORM_WINDOWS
