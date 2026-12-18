#include "Platform/Posix/PosixPlatform.h"

#ifdef OPAAX_PLATFORM_POSIX

#include <climits>
#include <cstdio>
#include <cstdlib>
#include <string>

#include "Core/IO/FileIO.h"
#include "Core/IO/FileSystem.h"
#include "Core/OpaaxTypes.h"
#include "Core/String/OpaaxPathString.h"
#include "Core/Time/Clock.h"
#include "Core/Time/DateTime.h"

#include <unistd.h>

#if defined(OPAAX_PLATFORM_MACOS)
#include <mach-o/dyld.h>
#endif

namespace Opaax
{
    Uint32 PosixPlatform::GetLogicalCoreCount() const
    {
        const unsigned int lCount = Thread::hardware_concurrency();
        return lCount == 0u ? 1u : static_cast<Uint32>(lCount);
    }

    double PosixPlatform::GetTimeSeconds() const
    {
        return Clock::NowSeconds();
    }

    OpaaxString PosixPlatform::GetExecutablePath() const
    {
#if defined(OPAAX_PLATFORM_LINUX)
        // The link target of /proc/self/exe; grow the buffer until it fits.
        std::string lPath(PATH_MAX, '\0');
        for (;;)
        {
            const ssize_t lLen = readlink("/proc/self/exe", lPath.data(), lPath.size());
            if (lLen < 0)                                    { return OpaaxString(); }
            if (static_cast<size_t>(lLen) < lPath.size())    { lPath.resize(static_cast<size_t>(lLen)); break; }
            lPath.resize(lPath.size() * 2);
        }
        return OpaaxString(lPath.c_str());
#elif defined(OPAAX_PLATFORM_MACOS)
        uint32_t lSize = 0;
        _NSGetExecutablePath(nullptr, &lSize);

        std::string lRaw(lSize, '\0');
        if (_NSGetExecutablePath(lRaw.data(), &lSize) != 0)
        {
            return OpaaxString();
        }

        // Resolve symlinks and "..": the raw path is whatever the process was launched with.
        char lResolved[PATH_MAX];
        if (realpath(lRaw.c_str(), lResolved) == nullptr)
        {
            return OpaaxString(lRaw.c_str());
        }
        return OpaaxString(lResolved);
#endif
    }

    OpaaxString PosixPlatform::GetPlatformName() const
    {
#if defined(OPAAX_PLATFORM_LINUX)
        return OpaaxString("Linux");
#else
        return OpaaxString("macOS");
#endif
    }

    OpaaxString PosixPlatform::GetUserDataDirectory() const
    {
        const char* lXdg  = std::getenv("XDG_DATA_HOME");
        const char* lHome = std::getenv("HOME");

#if defined(OPAAX_PLATFORM_MACOS)
        constexpr bool bMacOS = true;
#else
        constexpr bool bMacOS = false;
#endif
        return ResolvePosixUserDataDirectory(OpaaxString(lXdg ? lXdg : ""), OpaaxString(lHome ? lHome : ""), bMacOS);
    }

    void PosixPlatform::ShowErrorMessage(const OpaaxString& InTitle, const OpaaxString& InText) const
    {
        std::fprintf(stderr, "%s: %s\n", InTitle.CStr(), InText.CStr());
    }

    bool PosixPlatform::MoveToTrash(const OpaaxString& InAbsPath) const
    {
        const char* lHome = std::getenv("HOME");
        if (lHome == nullptr || !FileSystem::Exists(InAbsPath))
        {
            return false;
        }

#if defined(OPAAX_PLATFORM_MACOS)
        // The Finder's trash: the file moves in, under a free name.
        const OpaaxString lFiles = PathString::Join(OpaaxString(lHome), ".Trash");
        const OpaaxString lInfo;
#else
        // The freedesktop trash: the file under files/, where it was under info/<name>.trashinfo.
        const OpaaxString lTrash = PathString::Join(GetUserDataDirectory(), "Trash");
        const OpaaxString lFiles = PathString::Join(lTrash, "files");
        const OpaaxString lInfo  = PathString::Join(lTrash, "info");
        if (!FileSystem::CreateDirectories(lInfo))
        {
            return false;
        }
#endif
        if (!FileSystem::CreateDirectories(lFiles))
        {
            return false;
        }

        const OpaaxString lName = PathString::FileName(InAbsPath).ToString();
        OpaaxString       lFree = lName;
        for (Uint32 lNumber = 2; FileSystem::Exists(PathString::Join(lFiles, lFree)); ++lNumber)
        {
            lFree = lName + " " + OpaaxString::FromUInt(lNumber);
        }

        if (!lInfo.IsEmpty())
        {
            const DateTime    lNow     = DateTime::Now();
            const OpaaxString lInfoAbs = PathString::Join(lInfo, lFree + ".trashinfo");
            if (!FileIO::WriteAllText(lInfoAbs, FreedesktopTrashInfo(InAbsPath, lNow.Year, lNow.Month, lNow.Day,
                                                                     lNow.Hour, lNow.Minute, lNow.Second)))
            {
                return false;
            }

            if (!FileSystem::Rename(InAbsPath, PathString::Join(lFiles, lFree)))
            {
                FileSystem::Remove(lInfoAbs);   // another drive: the trash cannot take it
                return false;
            }
            return true;
        }

        return FileSystem::Rename(InAbsPath, PathString::Join(lFiles, lFree));
    }
}

#endif // OPAAX_PLATFORM_POSIX
