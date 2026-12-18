// Suite: what reading a game's content from its pak costs over loose files: the same 11 MB (200 files, the
// size of a small shipped game) read whole from each, one file after the other, as a load does. The pak
// opens, reads, checks the hash of, and decrypts every file.
//
// Skipped by default. Run in Release with: build.bat bench
#include <doctest.h>

#include "../TestTempDir.h"
#include "Core/IO/FileIO.h"
#include "Core/Pak/PakFile.h"
#include "Core/Pak/PakWriter.h"

#include "PerfBench.h"

using namespace Opaax;

TEST_SUITE("perf")
{
    TEST_CASE("a game's content read from a pak and from loose files" * doctest::skip())
    {
        constexpr Uint32 FILES     = 200;
        constexpr Uint32 FILE_SIZE = 55 * 1024;

        const TestTempDir          lDir("PakPerf");
        TDynArray<Pak::SourceFile> lFiles;
        for (Uint32 lFile = 0; lFile < FILES; ++lFile)
        {
            TDynArray<Uint8> lBytes(FILE_SIZE);
            for (Uint32 lAt = 0; lAt < FILE_SIZE; ++lAt) { lBytes[lAt] = static_cast<Uint8>(lAt * 31u + lFile); }

            lFiles.push_back({ "File" + OpaaxString::FromUInt(lFile), Move(lBytes) });
            REQUIRE(FileIO::WriteAllBytes(lDir.Sub(lFiles.back().Path), lFiles.back().Bytes.data(), FILE_SIZE));
        }

        Pak::GameKey lGameKey{};
        lGameKey[0] = 1;
        const Pak::Keys lKeys = Pak::DeriveKeys(lGameKey);

        TDynArray<Uint8> lBytes;
        OpaaxString      lError;
        REQUIRE(Pak::Build(lFiles, lKeys, lBytes, lError));
        const OpaaxString lPakPath = lDir.Sub("Game.pak");
        REQUIRE(FileIO::WriteAllBytes(lPakPath, lBytes.data(), lBytes.size()));
        const TUniquePtr<Pak::PakFile> lPak = Pak::PakFile::Open(lPakPath, lKeys, lError);
        REQUIRE(lPak != nullptr);

        Uint32 lFailed = 0;
        const Perf::Result lLoose = Perf::Measure(FILES, 11, [&]
        {
            for (const Pak::SourceFile& lFile : lFiles)
            {
                if (!FileIO::ReadAllBytes(lDir.Sub(lFile.Path), lBytes)) { ++lFailed; }
            }
        });
        const Perf::Result lPacked = Perf::Measure(FILES, 11, [&]
        {
            for (const Pak::SourceFile& lFile : lFiles)
            {
                const Pak::Entry* lEntry = lPak->Find(lFile.Path);
                if (lEntry == nullptr || !lPak->Read(*lEntry, lBytes)) { ++lFailed; }
            }
        });

        CHECK(lFailed == 0);
        Perf::ReportAndGate("55 KB file, loose", lLoose, 5'000'000.0);
        Perf::ReportAndGate("55 KB file, from an encrypted pak", lPacked, 5'000'000.0);
    }
}
