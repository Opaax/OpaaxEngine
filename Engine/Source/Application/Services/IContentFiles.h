#pragma once

#include "Application/Services/IAppService.h"
#include "Core/Log/Logger.h"
#include "Core/OpaaxTypes.h"
#include "Core/Pak/PakFile.h"
#include "Core/String/OpaaxString.hpp"

namespace Opaax
{
    class IPaths;

    inline constexpr LogCategory LogContent{"Content"};

    /** Where the app's content is read from (app.info). */
    struct ContentInfo
    {
        bool   bPak  = false;   // a shipped game's Game.pak; false: loose files on the disk
        Uint32 Files = 0;       // in the pak
    };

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

        virtual ContentInfo GetInfo() const { return {}; }

        //----- null object ----------------------------------------------------
        /** The files on disk: what reads with no app around it (tools, unit tests). */
        static IContentFiles& Null();
    };

    // =============================================================================
    // ContentFiles — the app's content: the files on disk, or a shipped game's pak (GamePak).
    //   The pak stands for the project's folder and the engine's: what it lacks there is missing, whatever
    //   is on the disk. Any other path is the disk's. It never changes once made.
    // =============================================================================
    class ContentFiles final : public IContentFiles
    {
    public:
        /** The files on disk. */
        ContentFiles() = default;

        /** InPak in place of the two folders. */
        ContentFiles(TUniquePtr<Pak::PakFile> InPak, const OpaaxString& InProjectRoot, const OpaaxString& InEngineRoot);

        /**
         * The content of the game InPaths points at: its pak in a ship build that has one, else the files
         * on disk. Files on disk still come back on failure, for what the app does before it stops.
         * @param InGameKey The game's key (SaveKey::Get)
         * @param OutError Why the game cannot run: its pak is damaged or not its own, or there is no
         *   content at all. Empty when it can.
         */
        static TUniquePtr<ContentFiles> Open(const IPaths& InPaths, const TOptional<Pak::GameKey>& InGameKey,
                                             bool bInDevBuild, OpaaxString& OutError);

        //~Begin IContentFiles interface
    public:
        bool        ReadAllBytes(const OpaaxString& InAbsPath, TDynArray<Uint8>& OutBytes) const override;
        OpaaxString ReadAllText(const OpaaxString& InAbsPath) const override;
        bool        IsFile(const OpaaxString& InAbsPath) const override;
        ContentInfo GetInfo() const override;
        //~End IContentFiles interface

    private:
        /**
         * InAbsPath as a path of the pak.
         * @return Empty when the pak does not stand for it
         */
        OpaaxString ToPakPath(const OpaaxString& InAbsPath) const;

    private:
        TUniquePtr<Pak::PakFile> m_Pak;
        OpaaxString              m_ProjectRoot;   // as Pak::LookupKey, with a '/' at the end
        OpaaxString              m_EngineRoot;
    };
}
