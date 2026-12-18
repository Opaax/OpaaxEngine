#include "Resources/Pak/GamePak.h"

#include "Core/Algo/Algo.h"
#include "Core/IO/FileIO.h"
#include "Core/IO/FileSystem.h"
#include "Core/String/OpaaxPathString.h"
#include "Engine/Config/ConfigKeyMoves.h"

namespace Opaax::GamePak
{
    namespace
    {
        bool AddFile(const OpaaxString& InFile, const OpaaxString& InPakPath, TDynArray<Pak::SourceFile>& OutFiles,
                     OpaaxString& OutError)
        {
            Pak::SourceFile lFile;
            lFile.Path = InPakPath;
            if (!FileIO::ReadAllBytes(InFile, lFile.Bytes))
            {
                OutError = "cannot read '" + InFile + "'";
                return false;
            }
            OutFiles.push_back(Move(lFile));
            return true;
        }

        /** Every file under InDir, at InPakDir in the pak. InSkipped holds paths in the pak. */
        bool AddFolder(const OpaaxString& InDir, const OpaaxString& InPakDir, const TDynArray<OpaaxString>& InSkipped,
                       TDynArray<Pak::SourceFile>& OutFiles, OpaaxString& OutError)
        {
            TDynArray<FileSystem::Entry> lEntries;
            if (!FileSystem::ListDirectory(InDir, lEntries))
            {
                OutError = "cannot list '" + InDir + "'";
                return false;
            }

            for (const FileSystem::Entry& lEntry : lEntries)
            {
                const OpaaxString lPakPath = InPakDir + "/" + lEntry.Name;
                if (lEntry.Name.StartsWith(".") || Algo::Contains(InSkipped, lPakPath))
                {
                    continue;
                }

                const bool bAdded = lEntry.bIsDirectory
                                        ? AddFolder(lEntry.AbsPath, lPakPath, InSkipped, OutFiles, OutError)
                                        : AddFile(lEntry.AbsPath, lPakPath, OutFiles, OutError);
                if (!bAdded)
                {
                    return false;
                }
            }
            return true;
        }
    }

    bool CollectFiles(const OpaaxString& InProjectDir, const OpaaxString& InEngineAssetsDir,
                      const TDynArray<OpaaxString>& InSkipped, TDynArray<Pak::SourceFile>& OutFiles, OpaaxString& OutError)
    {
        const OpaaxString lProject = OpaaxString(PROJECT_FOLDER);

        TDynArray<FileSystem::Entry> lEntries;
        FileSystem::ListDirectory(InProjectDir, lEntries);

        Uint32 lProjects = 0;
        for (const FileSystem::Entry& lEntry : lEntries)
        {
            if (lEntry.bIsDirectory || PathString::Extension(lEntry.Name) != ".opaaxproj")
            {
                continue;
            }
            ++lProjects;
            if (!AddFile(lEntry.AbsPath, lProject + "/" + lEntry.Name, OutFiles, OutError))
            {
                return false;
            }
        }
        if (lProjects != 1)
        {
            OutError = "'" + InProjectDir + "' is not a game's folder: it has "
                       + (lProjects == 0 ? "no .opaaxproj" : "several .opaaxproj");
            return false;
        }

        const OpaaxString lConfigs = PathString::Join(InProjectDir, "Configs");
        if (ConfigKeyMoves::FindMoves(lConfigs) > 0)
        {
            OutError = "'" + lConfigs + "' holds values that moved to another config, which a shipped game does not "
                       "read: start a dev build of the game once (it rewrites the files), and commit them";
            return false;
        }

        TDynArray<OpaaxString> lSkipped;
        for (const OpaaxString& lPath : InSkipped)
        {
            lSkipped.push_back(lProject + "/" + lPath);
        }

        // An empty folder is not in git, so a game may lack one.
        for (const char* lFolder : { "Assets", "Configs" })
        {
            const OpaaxString lDir = PathString::Join(InProjectDir, lFolder);
            if (FileSystem::IsDirectory(lDir)
                && !AddFolder(lDir, lProject + "/" + lFolder, lSkipped, OutFiles, OutError))
            {
                return false;
            }
        }

        return AddFolder(InEngineAssetsDir, OpaaxString(ENGINE_FOLDER) + "/Assets", {}, OutFiles, OutError);
    }
}
