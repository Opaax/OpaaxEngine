// =============================================================================
// OpaaxPak — the pak of a shipped game from the command line (Docs/Packaging.md):
//
//   OpaaxPak pack <Game.pak> --project <game folder> --engine <engine assets> [--key <Save.key>] [--skip a,b]
//   OpaaxPak list <Game.pak> [--key <Save.key>]
//   OpaaxPak verify <Game.pak> [--key <Save.key>]
//   OpaaxPak extract <Game.pak> <folder> [--key <Save.key>]
//
//   Exits with 0 when it did what it was asked. A key is given as its file, never as text: a command
//   line ends up in logs.
// =============================================================================
#include "Core/IO/Console.h"
#include "Core/IO/FileIO.h"
#include "Core/IO/FileSystem.h"
#include "Core/Memory/Memory.h"
#include "Core/Pak/PakFile.h"
#include "Core/Pak/PakWriter.h"
#include "Core/String/OpaaxPathString.h"
#include "Platform/CommandLine.h"
#include "Resources/Pak/GamePak.h"
#include "Save/SaveKey.h"

using namespace Opaax;

namespace
{
    constexpr int EXIT_DONE   = 0;
    constexpr int EXIT_FAILED = 1;
    constexpr int EXIT_USAGE  = 2;

    int Fail(const OpaaxString& InWhy)
    {
        Console::WriteLine("OpaaxPak: error: " + InWhy);
        return EXIT_FAILED;
    }

    int Usage()
    {
        Console::WriteLine("OpaaxPak pack <Game.pak> --project <game folder> --engine <engine assets> [--key <Save.key>] "
                           "[--skip <path,path>]\n"
                           "OpaaxPak list <Game.pak> [--key <Save.key>]\n"
                           "OpaaxPak verify <Game.pak> [--key <Save.key>]\n"
                           "OpaaxPak extract <Game.pak> <folder> [--key <Save.key>]");
        return EXIT_USAGE;
    }

    /** The keys --key names, or a plain pak's without it. */
    bool ReadKeys(const CommandLine& InCommandLine, Pak::Keys& OutKeys, OpaaxString& OutError)
    {
        TOptional<Pak::GameKey> lKey;
        if (InCommandLine.HasFlag("--key"))
        {
            const OpaaxString lFile = InCommandLine.GetValue("--key");
            lKey = SaveKey::Parse(FileIO::ReadAllText(lFile));
            if (!lKey.has_value())
            {
                OutError = "'" + lFile + "' does not hold a key: 64 hex digits on one line";
                return false;
            }
        }
        OutKeys = Pak::DeriveKeys(lKey);
        return true;
    }

    TDynArray<OpaaxString> SplitList(const OpaaxStringView InText)
    {
        TDynArray<OpaaxString> lParts;
        Uint32                 lStart = 0;
        for (Uint32 lAt = 0; lAt <= InText.GetLength(); ++lAt)
        {
            if (lAt < InText.GetLength() && InText[lAt] != ',') { continue; }
            if (lAt > lStart) { lParts.push_back(InText.SubString(lStart, lAt - lStart).ToString()); }
            lStart = lAt + 1;
        }
        return lParts;
    }

    int MakePak(const OpaaxString& InPak, const Pak::Keys& InKeys, const CommandLine& InCommandLine)
    {
        const OpaaxString lProject = InCommandLine.GetValue("--project");
        const OpaaxString lEngine  = InCommandLine.GetValue("--engine");
        if (lProject.IsEmpty() || lEngine.IsEmpty())
        {
            return Usage();
        }

        TDynArray<Pak::SourceFile> lFiles;
        OpaaxString                lError;
        if (!GamePak::CollectFiles(lProject, lEngine, SplitList(InCommandLine.GetValue("--skip")), lFiles, lError))
        {
            return Fail(lError);
        }

        const size_t     lCount = lFiles.size();
        TDynArray<Uint8> lPak;
        if (!Pak::Build(Move(lFiles), InKeys, lPak, lError))
        {
            return Fail(lError);
        }

        const char* lKind = InKeys.bEncrypts ? "encrypted" : "not encrypted: no key";

        // Run by every build: a pak that would not change is left alone.
        TDynArray<Uint8> lWas;
        if (FileIO::ReadAllBytes(InPak, lWas) && lWas == lPak)
        {
            Console::WriteLine(OpaaxString::Format("'{}' is up to date: {} files, {} bytes, {}", InPak, lCount,
                                                   lPak.size(), lKind));
            return EXIT_DONE;
        }

        if (!FileIO::WriteAllBytesAtomic(InPak, lPak.data(), lPak.size()))
        {
            return Fail("cannot write '" + InPak + "' (is the game running?)");
        }
        Console::WriteLine(OpaaxString::Format("'{}': {} files, {} bytes, {}", InPak, lCount, lPak.size(), lKind));
        return EXIT_DONE;
    }

    int List(const Pak::PakFile& InPak)
    {
        for (const Pak::Entry& lEntry : InPak.GetEntries())
        {
            Console::WriteLine(OpaaxString::Format("{:>10}  {}", lEntry.Size, lEntry.Path));
        }
        Console::WriteLine(OpaaxString::Format("{} files, {}", InPak.GetEntries().size(),
                                               InPak.IsEncrypted() ? "encrypted" : "not encrypted"));
        return EXIT_DONE;
    }

    /** Reads every file, which checks it; writes it under InFolder when there is one. */
    int ReadAll(const Pak::PakFile& InPak, const OpaaxString& InFolder)
    {
        Uint32 lBad = 0;
        for (const Pak::Entry& lEntry : InPak.GetEntries())
        {
            TDynArray<Uint8> lBytes;
            OpaaxString      lError;
            if (!InPak.Read(lEntry, lBytes, &lError))
            {
                Console::WriteLine("OpaaxPak: error: '" + lEntry.Path + "': " + lError);
                ++lBad;
                continue;
            }

            // A pak's paths never leave the folder (Pak::IsValidPath).
            if (!InFolder.IsEmpty()
                && !FileIO::WriteAllBytes(PathString::Join(InFolder, lEntry.Path), lBytes.data(), lBytes.size()))
            {
                return Fail("cannot write '" + lEntry.Path + "' in '" + InFolder + "'");
            }
        }

        if (lBad > 0)
        {
            return Fail(OpaaxString::Format("{} of {} files are damaged", lBad, InPak.GetEntries().size()));
        }
        Console::WriteLine(OpaaxString::Format("{} files {}", InPak.GetEntries().size(),
                                               InFolder.IsEmpty() ? "are whole" : "extracted"));
        return EXIT_DONE;
    }
}

int main(int InArgc, char** InArgv)
{
    const CommandLine             lCommandLine = CommandLine::FromMain(InArgc, InArgv);
    const TDynArray<OpaaxString>& lArguments   = lCommandLine.GetArguments();
    if (lArguments.size() < 3)
    {
        return Usage();
    }

    const OpaaxString& lCommand = lArguments[1];
    const OpaaxString& lPath    = lArguments[2];

    Pak::Keys   lKeys;
    OpaaxString lError;
    if (!ReadKeys(lCommandLine, lKeys, lError))
    {
        return Fail(lError);
    }

    if (lCommand == "pack")
    {
        return MakePak(lPath, lKeys, lCommandLine);
    }

    const bool bExtract = lCommand == "extract";
    if ((!bExtract && lCommand != "list" && lCommand != "verify")
        || (bExtract && (lArguments.size() < 4 || lArguments[3].StartsWith("--"))))
    {
        return Usage();
    }

    const TUniquePtr<Pak::PakFile> lPak = Pak::PakFile::Open(lPath, lKeys, lError);
    if (lPak == nullptr)
    {
        return Fail("'" + lPath + "': " + lError);
    }
    if (lCommand == "list")
    {
        return List(*lPak);
    }
    return ReadAll(*lPak, bExtract ? lArguments[3] : OpaaxString());
}
