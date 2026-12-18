#include "IPlatform.h"

#include "Core/Maths/Maths.h"
#include "Core/String/OpaaxPathString.h"
#include "Core/Time/Clock.h"
#include "Platform/IFileSystem.h"

namespace Opaax
{
    namespace
    {
        class NullPlatform final : public IPlatform
        {
        public:
            bool                IsNull()                const noexcept override { return true; }
            Uint32              GetLogicalCoreCount()   const override { return 1; }
            double              GetTimeSeconds()        const override { return 0.0; }
            // A null platform's time stands still: nothing to wait for.
            void                SleepPrecise(double)    const override {}
            OpaaxString         GetExecutablePath()     const override { return OpaaxString("Null Exec Path"); }
            OpaaxString         GetPlatformName()       const override { return OpaaxString("Null Platform"); }
            // A null platform does not touch the disk.
            const IFileSystem&  GetFileSystem()         const override { return IFileSystem::Null(); }
            OpaaxString         GetUserDataDirectory()  const override { return OpaaxString(); }
            bool                MoveToTrash(const OpaaxString&) const override { return false; }
            void                ShowErrorMessage(const OpaaxString&, const OpaaxString&) const override {}
        };
    }

    OpaaxString ResolvePosixUserDataDirectory(const OpaaxString& InXdgDataHome, const OpaaxString& InHome, bool bInMacOS)
    {
        if (bInMacOS)
        {
            return InHome.IsEmpty() ? OpaaxString() : PathString::Join(InHome, "Library/Application Support");
        }

        // The XDG spec ignores a relative value. A POSIX test, not PathString::IsAbsolute: the rule is
        // the same when the tests run on Windows.
        if (InXdgDataHome.StartsWith("/"))
        {
            return InXdgDataHome;
        }

        return InHome.IsEmpty() ? OpaaxString() : PathString::Join(InHome, ".local/share");
    }

    OpaaxString FreedesktopTrashInfo(const OpaaxString& InAbsPath, const Int32 InYear, const Int32 InMonth,
                                     const Int32 InDay, const Int32 InHour, const Int32 InMinute, const Int32 InSecond)
    {
        // The path is URL-escaped (RFC 2396): every byte but the unreserved ones and '/' as %XX.
        constexpr const char* k_Hex = "0123456789ABCDEF";

        OpaaxString lEscaped;
        for (Uint32 lIndex = 0; lIndex < InAbsPath.GetLength(); ++lIndex)
        {
            const char lChar = InAbsPath[lIndex];
            const bool bKept = (lChar >= 'a' && lChar <= 'z') || (lChar >= 'A' && lChar <= 'Z')
                            || (lChar >= '0' && lChar <= '9') || lChar == '-' || lChar == '_' || lChar == '.'
                            || lChar == '~' || lChar == '/';
            if (bKept)
            {
                lEscaped += lChar;
                continue;
            }

            const Uint8 lByte = static_cast<Uint8>(lChar);
            lEscaped += '%';
            lEscaped += k_Hex[lByte >> 4];
            lEscaped += k_Hex[lByte & 0x0F];
        }

        return OpaaxString::Format("[Trash Info]\nPath={}\nDeletionDate={:04}-{:02}-{:02}T{:02}:{:02}:{:02}\n",
                                   lEscaped, InYear, InMonth, InDay, InHour, InMinute, InSecond);
    }

    void IPlatform::SleepPrecise(const double InSeconds) const
    {
        const Uint64 lEnd = PreciseSleepEnd(InSeconds);

        if (InSeconds > PRECISE_SLEEP_SPIN)
        {
            ThisThread::SleepForSeconds(InSeconds - PRECISE_SLEEP_SPIN);
        }

        while (Clock::NowNanoseconds() < lEnd)
        {
            ThisThread::YieldNow();
        }
    }

    Uint64 IPlatform::PreciseSleepEnd(const double InSeconds) noexcept
    {
        const Int64 lNanoseconds = Maths::CeilToInt64(InSeconds * 1.0e9);
        return Clock::NowNanoseconds() + (lNanoseconds > 0 ? static_cast<Uint64>(lNanoseconds) : 0u);
    }

    ServiceTypeID IPlatform::StaticTypeID() noexcept {
		static const int s_Tag = 0; return reinterpret_cast<ServiceTypeID>(&s_Tag); 
	}

    IPlatform& IPlatform::Null() 
    { 
		static NullPlatform s_Null; 
        return s_Null; 
	}   // defined here: one instance
}
