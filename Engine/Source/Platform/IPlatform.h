#pragma once
#include "Core/OpaaxTypes.h"
#include "Core/String/OpaaxString.hpp"

#include "Application/Services/IAppService.h"

namespace Opaax
{
    class IFileSystem;
    // =============================================================================
    // IPlatform — OS abstraction (cores, time, env...).
    // =============================================================================
    class IPlatform : public IAppService
    {
    public:
        OPAAX_SERVICE_TYPE(IPlatform)

        /** The end of a SleepPrecise that spins instead of sleeping, in seconds: the OS wakes late by less. */
        static constexpr double PRECISE_SLEEP_SPIN = 0.001;

        //----- contract -------------------------------------------------------
        virtual Uint32 GetLogicalCoreCount() const = 0;
        virtual double GetTimeSeconds()      const = 0;

        /**
         * Waits InSeconds of real time (the steady clock, to the nanosecond), never less and only a few
         * microseconds more: the OS sleeps to PRECISE_SLEEP_SPIN short of the end, the rest spins. What a
         * frame cap waits with.
         */
        virtual void SleepPrecise(double InSeconds) const;

        /**
         * Absolute path to the running executable (from the OS, unlike argv[0]).
         */
        virtual OpaaxString GetExecutablePath() const = 0;

        /**
         * @return The platform name (Windows, Linux, Mac)
         */
        virtual OpaaxString GetPlatformName() const = 0;

        /**
         * @return The platform file system
         */
        virtual const IFileSystem& GetFileSystem() const = 0;

        /**
         * The OS folder for each user's application data: %APPDATA% on Windows, ~/.local/share on
         * Linux, ~/Library/Application Support on macOS.
         * @return Empty when the OS does not give one
         */
        virtual OpaaxString GetUserDataDirectory() const = 0;

        /**
         * Moves a file or a folder to the OS's trash (the Recycle Bin on Windows), where the user can
         * restore it.
         * @return False when it is still where it was (no trash, a locked file, another drive's trash)
         */
        virtual bool MoveToTrash(const OpaaxString& InAbsPath) const = 0;

        /**
         * Shows an error to the player and waits until they close it: for a program that cannot start,
         * when no window of its own can say it. Written to the standard error output where the OS has no
         * message box to call.
         */
        virtual void ShowErrorMessage(const OpaaxString& InTitle, const OpaaxString& InText) const = 0;

        //----- null object ----------------------------------------------------
        static IPlatform& Null();

    protected:
        /**
         * The Clock::NowNanoseconds reading a SleepPrecise of InSeconds from now ends at: rounded up to a
         * whole nanosecond, now itself for no time or less. Whole nanoseconds, as a reading in seconds
         * since boot rounds, and could end a hair short.
         */
        static Uint64 PreciseSleepEnd(double InSeconds) noexcept;
    };

    /**
     * The user data folder on Linux and macOS, from the environment's values: macOS uses
     * <InHome>/Library/Application Support; Linux an absolute InXdgDataHome, else <InHome>/.local/share.
     * Pure, so it is tested on every platform.
     * @return Empty when InHome is empty and no XDG folder applies
     */
    OpaaxString ResolvePosixUserDataDirectory(const OpaaxString& InXdgDataHome, const OpaaxString& InHome, bool bInMacOS);

    /**
     * The .trashinfo file of a freedesktop trash (Linux): where InAbsPath was, URL-escaped, and when it
     * was trashed (local time). Pure, so it is tested on every platform.
     */
    OpaaxString FreedesktopTrashInfo(const OpaaxString& InAbsPath, Int32 InYear, Int32 InMonth, Int32 InDay,
                                     Int32 InHour, Int32 InMinute, Int32 InSecond);
}
