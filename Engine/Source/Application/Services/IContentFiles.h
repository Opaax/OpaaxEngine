#pragma once

#include "Application/Services/IAppService.h"
#include "Core/OpaaxTypes.h"
#include "Core/String/OpaaxString.hpp"

namespace Opaax
{
    // =============================================================================
    // IContentFiles — the files a game ships: its project file, its configs, its assets and the
    //   engine's. Every read of one goes through here (ContentIO, the short way), so where the content
    //   is kept is decided in one place. Paths are the absolute ones IPaths gives. Read only, and safe
    //   from any thread: resources load on workers.
    //
    //   Not for the player's files (saves, the log, screenshots) nor what a tool writes: FileIO.
    // =============================================================================
    class IContentFiles : public IAppService
    {
    public:
        OPAAX_SERVICE_TYPE(IContentFiles)

        /**
         * Reads a whole file as raw bytes.
         * @param OutBytes Receives the contents. Untouched on failure.
         * @return False if the file is missing or unreadable
         */
        virtual bool ReadAllBytes(const OpaaxString& InAbsPath, TDynArray<Uint8>& OutBytes) const = 0;

        /** Reads a whole file as text, with LF line ends; empty if the file is missing or unreadable. */
        virtual OpaaxString ReadAllText(const OpaaxString& InAbsPath) const = 0;

        /** Whether a content file is at InAbsPath. */
        virtual bool IsFile(const OpaaxString& InAbsPath) const = 0;

        //----- null object ----------------------------------------------------
        /** The files on disk: what reads with no app around it (tools, unit tests). */
        static IContentFiles& Null();
    };

    // =============================================================================
    // ContentFiles — the app's content: the files on disk.
    // =============================================================================
    class ContentFiles final : public IContentFiles
    {
        //~Begin IContentFiles interface
    public:
        bool        ReadAllBytes(const OpaaxString& InAbsPath, TDynArray<Uint8>& OutBytes) const override;
        OpaaxString ReadAllText(const OpaaxString& InAbsPath) const override;
        bool        IsFile(const OpaaxString& InAbsPath) const override;
        //~End IContentFiles interface
    };
}
