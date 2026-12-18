// Suite: Pak — the files of a shipped game in one (Core/Pak): what is written is read back, the same files
// give the same bytes, and a pak that was cut, changed, made with another key or by a newer engine is
// refused with a reason.
#include <doctest.h>

#include "../../TestTempDir.h"
#include "Core/Algo/Algo.h"
#include "Core/IO/FileIO.h"
#include "Core/Pak/PakBytes.h"
#include "Core/Pak/PakFile.h"
#include "Core/Pak/PakWriter.h"
#include "Core/Memory/Memory.h"

using namespace Opaax;

namespace
{
    Pak::GameKey TestKey(const Uint8 InFirst)
    {
        Pak::GameKey lKey{};
        for (size_t lIndex = 0; lIndex < lKey.size(); ++lIndex)
        {
            lKey[lIndex] = static_cast<Uint8>(InFirst + lIndex);
        }
        return lKey;
    }

    Pak::SourceFile File(const char* InPath, const OpaaxStringView InText)
    {
        const Uint8* lData = reinterpret_cast<const Uint8*>(InText.Data());
        return { OpaaxString(InPath), TDynArray<Uint8>(lData, lData + InText.GetLength()) };
    }

    TDynArray<Pak::SourceFile> SomeFiles()
    {
        return { File("Project/Assets/Maps/Main.opaaxmap", "a map, readable"), File("Engine/Assets/Empty.txt", ""),
                 File("Project/Configs/Engine.config", "{}") };
    }

    TDynArray<Uint8> BuildPak(const Pak::Keys& InKeys, TDynArray<Pak::SourceFile> InFiles = SomeFiles())
    {
        TDynArray<Uint8> lPak;
        OpaaxString      lError;
        REQUIRE_MESSAGE(Pak::Build(Move(InFiles), InKeys, lPak, lError), lError);
        return lPak;
    }

    /** InPak written in a folder of its own, and opened. */
    struct Opened
    {
        TestTempDir              Dir{ "Pak" };
        OpaaxString              Path = Dir.Sub("Game.pak");
        OpaaxString              Error;
        TUniquePtr<Pak::PakFile> Pak;

        Opened(const TDynArray<Uint8>& InPak, const Pak::Keys& InKeys)
        {
            REQUIRE(FileIO::WriteAllBytes(Path, InPak.data(), InPak.size()));
            Pak = Pak::PakFile::Open(Path, InKeys, Error);
        }
    };

    OpaaxString ReadText(const Pak::PakFile& InPak, const char* InPath)
    {
        const Pak::Entry* lEntry = InPak.Find(InPath);
        REQUIRE(lEntry != nullptr);
        TDynArray<Uint8> lBytes;
        REQUIRE(InPak.Read(*lEntry, lBytes));
        return OpaaxString(reinterpret_cast<const char*>(lBytes.data()), static_cast<Uint32>(lBytes.size()));
    }

    bool Holds(const TDynArray<Uint8>& InPak, const OpaaxStringView InText)
    {
        return OpaaxStringView(reinterpret_cast<const char*>(InPak.data()), static_cast<Uint32>(InPak.size())).Contains(InText);
    }

    /** Signs the header and index again, as whoever has the key could after a change. */
    void SignAgain(TDynArray<Uint8>& InOutPak, const Pak::Keys& InKeys)
    {
        const Uint64 lIndex = Pak::ReadNumber<Uint64>(InOutPak.data() + Pak::INDEX_OFFSET_OFFSET);
        const Crypto::Sha256Digest lSignature =
            Pak::SignPak(InOutPak.data(), InOutPak.data() + lIndex, InOutPak.size() - lIndex, InKeys);
        Memory::Copy(InOutPak.data() + Pak::SIGNATURE_OFFSET, lSignature.data(), lSignature.size());
    }
}

TEST_SUITE("Pak")
{
    TEST_CASE("what is packed is read back, encrypted or not; an encrypted pak shows nothing")
    {
        for (const bool bKey : { true, false })
        {
            const Pak::Keys        lKeys = Pak::DeriveKeys(bKey ? TOptional<Pak::GameKey>(TestKey(1)) : NullOpt);
            const TDynArray<Uint8> lPak  = BuildPak(lKeys);
            const Opened           lOpened(lPak, lKeys);
            REQUIRE_MESSAGE(lOpened.Pak != nullptr, lOpened.Error);

            CHECK(lOpened.Pak->IsEncrypted() == bKey);
            REQUIRE(lOpened.Pak->GetEntries().size() == 3);
            CHECK(lOpened.Pak->GetEntries()[0].Path == "Engine/Assets/Empty.txt");   // sorted
            CHECK(ReadText(*lOpened.Pak, "Project/Assets/Maps/Main.opaaxmap") == "a map, readable");
            CHECK(ReadText(*lOpened.Pak, "Project/Configs/Engine.config") == "{}");
            CHECK(ReadText(*lOpened.Pak, "Engine/Assets/Empty.txt").IsEmpty());

            // A file's name is looked up as Windows does, in any case.
            CHECK(ReadText(*lOpened.Pak, "project/assets/maps/MAIN.opaaxmap") == "a map, readable");
            CHECK(lOpened.Pak->Find("Project/Assets/Maps/Other.opaaxmap") == nullptr);
            CHECK(lOpened.Pak->Find("") == nullptr);

            CHECK(Holds(lPak, "OPAK"));
            CHECK(Holds(lPak, "readable") != bKey);
            CHECK(Holds(lPak, "opaaxmap") != bKey);
        }
    }

    TEST_CASE("the same files give the same bytes, whatever their order; a change stays where it is")
    {
        const Pak::Keys            lKeys  = Pak::DeriveKeys(TestKey(1));
        const TDynArray<Uint8>     lPak   = BuildPak(lKeys);
        TDynArray<Pak::SourceFile> lFiles = SomeFiles();
        Algo::Reverse(lFiles);
        CHECK(BuildPak(lKeys, lFiles) == lPak);

        // Two files with the same bytes do not look the same.
        const TDynArray<Uint8> lTwins = BuildPak(lKeys, { File("A.txt", "the same bytes"), File("B.txt", "the same bytes") });
        CHECK(Memory::Compare(lTwins.data() + Pak::HEADER_SIZE, lTwins.data() + Pak::HEADER_SIZE + 14, 14) != 0);

        // An empty pak is one too.
        const Opened lEmpty(BuildPak(lKeys, {}), lKeys);
        REQUIRE(lEmpty.Pak != nullptr);
        CHECK(lEmpty.Pak->GetEntries().empty());
    }

    TEST_CASE("a change anywhere is found: the pak is refused, or the one file it is in")
    {
        const Pak::Keys        lKeys  = Pak::DeriveKeys(TestKey(1));
        const TDynArray<Uint8> lWhole = BuildPak(lKeys);
        const Uint64           lIndex = Pak::ReadNumber<Uint64>(lWhole.data() + Pak::INDEX_OFFSET_OFFSET);

        for (size_t lAt = 0; lAt < lWhole.size(); ++lAt)
        {
            TDynArray<Uint8> lChanged = lWhole;
            lChanged[lAt] ^= 0x10;
            const Opened lOpened(lChanged, lKeys);

            CAPTURE(lAt);
            if (lAt < Pak::HEADER_SIZE || lAt >= lIndex)
            {
                CHECK(lOpened.Pak == nullptr);
                CHECK_FALSE(lOpened.Error.IsEmpty());
                continue;
            }

            // In a file: that one alone does not read.
            REQUIRE(lOpened.Pak != nullptr);
            Uint32 lBad = 0;
            for (const Pak::Entry& lEntry : lOpened.Pak->GetEntries())
            {
                TDynArray<Uint8> lBytes{ 1, 2 };
                OpaaxString      lError;
                if (!lOpened.Pak->Read(lEntry, lBytes, &lError))
                {
                    ++lBad;
                    CHECK(lError.Contains("damaged"));
                    CHECK(lBytes.size() == 2);   // untouched
                }
            }
            CHECK(lBad == 1);
        }
    }

    TEST_CASE("a pak that is cut, longer, or not one is refused")
    {
        const Pak::Keys        lKeys  = Pak::DeriveKeys(TestKey(1));
        const TDynArray<Uint8> lWhole = BuildPak(lKeys);

        for (const size_t lSize : { size_t{0}, size_t{3}, size_t{Pak::HEADER_SIZE - 1}, size_t{Pak::HEADER_SIZE}, lWhole.size() - 1 })
        {
            CAPTURE(lSize);
            CHECK(Opened(TDynArray<Uint8>(lWhole.begin(), lWhole.begin() + lSize), lKeys).Pak == nullptr);
        }

        TDynArray<Uint8> lLonger = lWhole;
        lLonger.push_back(0);
        CHECK(Opened(lLonger, lKeys).Error.Contains("longer"));

        OpaaxString lError;
        CHECK(Pak::PakFile::Open("W:/nowhere/Game.pak", lKeys, lError) == nullptr);
        CHECK(lError.Contains("cannot be read"));
    }

    TEST_CASE("another key, no key, a key for a plain pak, a newer format: refused, and why")
    {
        const Pak::Keys        lKeys  = Pak::DeriveKeys(TestKey(1));
        const Pak::Keys        lNoKey = Pak::DeriveKeys(NullOpt);
        const TDynArray<Uint8> lPak   = BuildPak(lKeys);

        CHECK(Opened(lPak, Pak::DeriveKeys(TestKey(2))).Error.Contains("signature"));
        CHECK(Opened(lPak, lNoKey).Error.Contains("Save.key"));
        CHECK(Opened(BuildPak(lNoKey), lKeys).Error.Contains("not encrypted"));

        TDynArray<Uint8> lNewer = lPak;
        Pak::WriteNumber<Uint16>(lNewer.data() + Pak::VERSION_OFFSET, Pak::FORMAT_VERSION + 1);
        CHECK(Opened(lNewer, lKeys).Error.Contains("newer"));
    }

    TEST_CASE("a pak's keys are not the saves' nor each other, and come from the game's key only")
    {
        const Pak::Keys lKeys = Pak::DeriveKeys(TestKey(1));
        CHECK(lKeys.Encrypt != lKeys.Sign);
        CHECK(lKeys.Encrypt != lKeys.Nonce);
        CHECK(lKeys.Sign != lKeys.Nonce);
        CHECK(lKeys.Encrypt != TestKey(1));
        CHECK(lKeys.Encrypt == Pak::DeriveKeys(TestKey(1)).Encrypt);
        CHECK(lKeys.Encrypt != Pak::DeriveKeys(TestKey(2)).Encrypt);
    }

    TEST_CASE("paths a pak cannot hold, and two that differ only by case, are refused when packing")
    {
        for (const char* lPath : { "", "/A.txt", "A/", "A//B.txt", "../A.txt", "A/../B.txt", "A/./B.txt", "A\\B.txt", "C:/A.txt" })
        {
            CAPTURE(lPath);
            CHECK_FALSE(Pak::IsValidPath(lPath));

            TDynArray<Uint8> lPak;
            OpaaxString      lError;
            CHECK_FALSE(Pak::Build({ File(lPath, "x") }, Pak::DeriveKeys(NullOpt), lPak, lError));
            CHECK(lPak.empty());
        }
        CHECK(Pak::IsValidPath("A/..B/.c"));

        TDynArray<Uint8> lPak;
        OpaaxString      lError;
        CHECK_FALSE(Pak::Build({ File("Art/Hero.png", "x"), File("Art/hero.png", "y") }, Pak::DeriveKeys(NullOpt), lPak, lError));
        CHECK(lError.Contains("Art/Hero.png"));
        CHECK(lError.Contains("Art/hero.png"));
    }

    TEST_CASE("an index that lies, signed by whoever made it, reads nothing outside the pak")
    {
        // A pak with no key: anyone can sign one.
        const Pak::Keys        lKeys  = Pak::DeriveKeys(NullOpt);
        const TDynArray<Uint8> lWhole = BuildPak(lKeys, { File("A.txt", "abc") });
        const Uint64           lIndex = Pak::ReadNumber<Uint64>(lWhole.data() + Pak::INDEX_OFFSET_OFFSET);
        const Uint64           lFixed = lIndex + 2 + 5;   // after the path's length and "A.txt"

        const auto lWith = [&](const Uint64 InAt, const Uint64 InValue, const Uint32 InBytes)
        {
            TDynArray<Uint8> lPak = lWhole;
            Uint8            lValue[8];
            Pak::WriteNumber<Uint64>(lValue, InValue);
            Memory::Copy(lPak.data() + InAt, lValue, InBytes);
            SignAgain(lPak, lKeys);
            return Opened(lPak, lKeys).Error;
        };

        CHECK(lWith(lFixed, 0, 8).Contains("outside"));                        // in the header
        CHECK(lWith(lFixed, lIndex + 1, 8).Contains("outside"));
        CHECK(lWith(lFixed, TNumericLimits<Uint64>::max(), 8).Contains("outside"));
        CHECK(lWith(lFixed + 8, TNumericLimits<Uint64>::max(), 8).Contains("does not read"));
        CHECK(lWith(lFixed + 24, 9, 1).Contains("does not read"));             // a codec of later
        CHECK(lWith(lIndex, 60000, 2).Contains("cut short"));                  // a path longer than the index
        CHECK(lWith(lIndex + 2, '/', 1).Contains("path"));
        CHECK(lWith(Pak::COUNT_OFFSET, 2, 4).Contains("cut short"));
        CHECK(lWith(Pak::COUNT_OFFSET, 0, 4).Contains("longer"));
    }

    TEST_CASE("several threads read one pak at once")
    {
        TDynArray<Pak::SourceFile> lFiles;
        for (Uint32 lFile = 0; lFile < 16; ++lFile)
        {
            lFiles.push_back({ "F" + OpaaxString::FromUInt(lFile), TDynArray<Uint8>(20000 + lFile, static_cast<Uint8>(lFile)) });
        }
        const Pak::Keys lKeys = Pak::DeriveKeys(TestKey(1));
        const Opened    lOpened(BuildPak(lKeys, lFiles), lKeys);
        REQUIRE(lOpened.Pak != nullptr);

        TAtomic<Uint32>   lWrong{ 0 };
        TDynArray<Thread> lThreads;
        for (Uint32 lThread = 0; lThread < 4; ++lThread)
        {
            lThreads.emplace_back([&]
            {
                for (Uint32 lRound = 0; lRound < 10; ++lRound)
                {
                    for (const Pak::SourceFile& lFile : lFiles)
                    {
                        const Pak::Entry* lEntry = lOpened.Pak->Find(lFile.Path);
                        TDynArray<Uint8>  lBytes;
                        if (lEntry == nullptr || !lOpened.Pak->Read(*lEntry, lBytes) || lBytes != lFile.Bytes) { ++lWrong; }
                    }
                }
            });
        }
        for (Thread& lThread : lThreads) { lThread.join(); }
        CHECK(lWrong.load() == 0);
    }
}
