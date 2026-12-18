// Suite: ContentFiles over a pak — what a shipped game reads: the pak stands for the project's and the
// engine's folders, whatever lies there on the disk; every other path is the disk's. And which content a
// game starts on (ContentFiles::Open), or why it cannot start.
#include <doctest.h>

#include "../TestTempDir.h"
#include "Application/Services/IContentFiles.h"
#include "Application/Services/IPaths.h"
#include "Core/IO/FileIO.h"
#include "Core/Pak/PakWriter.h"

using namespace Opaax;

namespace
{
    Pak::GameKey TestKey(const Uint8 InByte)
    {
        Pak::GameKey lKey{};
        lKey[0] = InByte;
        return lKey;
    }

    Pak::SourceFile File(const char* InPath, const OpaaxStringView InText)
    {
        const Uint8* lData = reinterpret_cast<const Uint8*>(InText.Data());
        return { OpaaxString(InPath), TDynArray<Uint8>(lData, lData + InText.GetLength()) };
    }

    /** A folder a game was installed in: <Dir>/MyGame.exe, its pak, and loose files beside it. */
    struct Install
    {
        TestTempDir Dir{ "Shipped" };
        Paths       GamePaths{ ResolveProjectLayout(Dir.Sub("MyGame.exe"), OpaaxString(), OpaaxString(), OpaaxString()) };
        OpaaxString PakPath = Dir.Sub("MyGame_Data/Game.pak");
        OpaaxString Error;

        void WritePak(const TOptional<Pak::GameKey>& InKey)
        {
            TDynArray<Uint8> lPak;
            REQUIRE(Pak::Build({ File("Project/MyGame.opaaxproj", "{}"), File("Project/Assets/Maps/A.opaaxmap", "one\r\ntwo\n"),
                                 File("Project/Assets/Empty.txt", ""), File("Engine/Assets/Shaders/S.glsl", "shader") },
                               Pak::DeriveKeys(InKey), lPak, Error));
            REQUIRE(FileIO::WriteAllBytes(PakPath, lPak.data(), lPak.size()));
        }

        TUniquePtr<ContentFiles> Open(const TOptional<Pak::GameKey>& InKey, const bool bInDevBuild = false)
        {
            return ContentFiles::Open(GamePaths, InKey, bInDevBuild, Error);
        }
    };
}

TEST_SUITE("ContentFiles")
{
    TEST_CASE("a pak: the files of the project and of the engine, by the paths IPaths gives")
    {
        Install lInstall;
        lInstall.WritePak(TestKey(1));
        const TUniquePtr<ContentFiles> lContent = lInstall.Open(TestKey(1));
        REQUIRE_MESSAGE(lInstall.Error.IsEmpty(), lInstall.Error);
        CHECK(lContent->GetInfo().bPak);
        CHECK(lContent->GetInfo().Files == 4);

        const OpaaxString lMap = lInstall.GamePaths.AssetToAbsolute("Maps/A.opaaxmap");
        CHECK(lContent->IsFile(lMap));
        CHECK(lContent->ReadAllText(lMap) == "one\ntwo\n");   // LF, as from the disk
        TDynArray<Uint8> lBytes;
        CHECK(lContent->ReadAllBytes(lMap, lBytes));
        CHECK(lBytes.size() == 9);

        CHECK(lContent->ReadAllText(lInstall.GamePaths.AssetToAbsolute("/Engine/Shaders/S.glsl")) == "shader");
        CHECK(lContent->ReadAllText(lInstall.GamePaths.ProjectFile()) == "{}");
        CHECK(lContent->IsFile(lInstall.GamePaths.AssetToAbsolute("Empty.txt")));
        CHECK(lContent->ReadAllBytes(lInstall.GamePaths.AssetToAbsolute("Empty.txt"), lBytes));
        CHECK(lBytes.empty());

        // Written another way, it is the same file.
        CHECK(lContent->IsFile(lInstall.GamePaths.AssetToAbsolute("Levels/../maps/a.opaaxmap")));
        CHECK_FALSE(lContent->IsFile(lInstall.GamePaths.AssetToAbsolute("Maps")));
    }

    TEST_CASE("a pak: a loose file is neither read over it nor beside it; other folders are the disk's")
    {
        Install lInstall;
        lInstall.WritePak(TestKey(1));
        REQUIRE(FileIO::WriteAllText(lInstall.GamePaths.AssetToAbsolute("Maps/A.opaaxmap"), OpaaxString("mine")));
        REQUIRE(FileIO::WriteAllText(lInstall.GamePaths.AssetToAbsolute("Maps/B.opaaxmap"), OpaaxString("mine")));
        const OpaaxString lElsewhere = lInstall.Dir.Sub("Elsewhere/C.txt");
        REQUIRE(FileIO::WriteAllText(lElsewhere, OpaaxString("the disk's")));

        const TUniquePtr<ContentFiles> lContent = lInstall.Open(TestKey(1));
        CHECK(lContent->ReadAllText(lInstall.GamePaths.AssetToAbsolute("Maps/A.opaaxmap")) == "one\ntwo\n");
        CHECK_FALSE(lContent->IsFile(lInstall.GamePaths.AssetToAbsolute("Maps/B.opaaxmap")));
        CHECK(lContent->ReadAllText(lInstall.GamePaths.AssetToAbsolute("Maps/B.opaaxmap")).IsEmpty());

        CHECK(lContent->IsFile(lElsewhere));
        CHECK(lContent->ReadAllText(lElsewhere) == "the disk's");
        CHECK_FALSE(lContent->IsFile(OpaaxString()));
    }

    TEST_CASE("a game with no key has a plain pak, and reads it")
    {
        Install lInstall;
        lInstall.WritePak(NullOpt);
        const TUniquePtr<ContentFiles> lContent = lInstall.Open(NullOpt);
        CHECK(lInstall.Error.IsEmpty());
        CHECK(lContent->GetInfo().bPak);
    }

    TEST_CASE("a pak that is another game's, damaged, or missing with everything else, stops the game")
    {
        Install lInstall;

        // Nothing at all.
        CHECK_FALSE(lInstall.Open(TestKey(1))->GetInfo().bPak);
        CHECK(lInstall.Error.Contains("missing"));

        lInstall.WritePak(TestKey(2));
        CHECK_FALSE(lInstall.Open(TestKey(1))->GetInfo().bPak);
        CHECK(lInstall.Error.Contains("signature"));
        CHECK(lInstall.Error.Contains("Game.pak"));

        REQUIRE(FileIO::WriteAllText(lInstall.PakPath, OpaaxString("OPAK, cut")));
        lInstall.Open(TestKey(1));
        CHECK_FALSE(lInstall.Error.IsEmpty());
    }

    TEST_CASE("a dev build reads loose files, a pak there or not; so does a ship build with no pak")
    {
        Install lInstall;
        REQUIRE(FileIO::WriteAllText(lInstall.GamePaths.ProjectFile(), OpaaxString("{}")));
        CHECK_FALSE(lInstall.Open(TestKey(1))->GetInfo().bPak);
        CHECK(lInstall.Error.IsEmpty());

        lInstall.WritePak(TestKey(1));
        CHECK_FALSE(lInstall.Open(TestKey(1), /*bInDevBuild*/ true)->GetInfo().bPak);
        CHECK(lInstall.Error.IsEmpty());
        CHECK(lInstall.Open(TestKey(1))->GetInfo().bPak);
    }
}
