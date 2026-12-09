// Suite: asset references in files' text (Resources/Asset/AssetReferences.h).
//
// What the editor runs when a file or a folder is renamed or moved: every JSON string naming the old
// path, value or key, is rewritten; a folder's move carries every path under it; a longer name that
// only starts like the old one is left alone; case is ignored; only JSON files are touched.
#include <doctest.h>

#include "Core/IO/FileIO.h"
#include "Core/IO/FileSystem.h"
#include "Core/String/OpaaxPathString.h"
#include "Resources/Asset/AssetReferences.h"

#include "../TestTempDir.h"

using namespace Opaax;
using namespace Opaax::AssetReferences;

namespace
{
    PathMove FileMove(const char* InFrom, const char* InTo)   { return PathMove{ OpaaxString(InFrom), OpaaxString(InTo), false }; }
    PathMove FolderMove(const char* InFrom, const char* InTo) { return PathMove{ OpaaxString(InFrom), OpaaxString(InTo), true }; }

    /** InText with InMoves applied, as RewriteReferences does to a file. */
    OpaaxString Rewritten(const char* InText, const TDynArray<PathMove>& InMoves, Uint32* OutCount = nullptr)
    {
        OpaaxString  lText(InText);
        const Uint32 lCount = RewriteStrings(lText, [&InMoves](const OpaaxStringView InValue)
        {
            return MovedPath(InValue, InMoves);
        });
        if (OutCount != nullptr) { *OutCount = lCount; }
        return lText;
    }

    void Write(const OpaaxString& InPath, const char* InText)
    {
        FileSystem::CreateDirectories(PathString::Parent(InPath));
        REQUIRE(FileIO::WriteAllText(InPath, OpaaxString(InText)));
    }
}

TEST_CASE("AssetReferences: a file's path is rewritten wherever a string names it, keys included")
{
    const TDynArray<PathMove> lMoves{ FileMove("Input/Gameplay.opaaxasset", "Input/Player.opaaxasset") };

    Uint32 lCount = 0;
    const OpaaxString lText = Rewritten(
        R"({ "GameplayInput": "Input/Gameplay.opaaxasset", "Input/Gameplay.opaaxasset": 1, "Other": "Input/Gameplay" })",
        lMoves, &lCount);

    CHECK(lCount == 2);
    CHECK(lText == OpaaxString(
        R"({ "GameplayInput": "Input/Player.opaaxasset", "Input/Player.opaaxasset": 1, "Other": "Input/Gameplay" })"));
}

TEST_CASE("AssetReferences: a name that only starts like the moved one is left alone")
{
    const TDynArray<PathMove> lMoves{ FileMove("Data/Grunt.opaaxasset", "Data/Brute.opaaxasset") };

    CHECK(Rewritten(R"(["Data/Grunt.opaaxasset2", "Data/Grunt.opaaxasset/x", "OldData/Grunt.opaaxasset"])", lMoves)
          == OpaaxString(R"(["Data/Grunt.opaaxasset2", "Data/Grunt.opaaxasset/x", "OldData/Grunt.opaaxasset"])"));
}

TEST_CASE("AssetReferences: a folder's move carries every path under it, and only those")
{
    const TDynArray<PathMove> lMoves{ FolderMove("Levels/Old", "Levels/New") };

    CHECK(Rewritten(R"(["Levels/Old/A.opaaxmap", "Levels/Old/Sub/B.opaaxmap", "Levels/Old", "Levels/Older/C.opaaxmap"])", lMoves)
          == OpaaxString(R"(["Levels/New/A.opaaxmap", "Levels/New/Sub/B.opaaxmap", "Levels/New", "Levels/Older/C.opaaxmap"])"));
}

TEST_CASE("AssetReferences: case is ignored, and the rest of a path is kept as written")
{
    CHECK(Names(OpaaxStringView("ui/hud.OPAAXUI"), OpaaxStringView("UI/Hud.opaaxui"), false));
    CHECK(MovedPath(OpaaxStringView("levels/old/Sub/B.opaaxmap"), { FolderMove("Levels/Old", "Levels/New") })
          == OpaaxString("Levels/New/Sub/B.opaaxmap"));

    // A rename that only changes case still rewrites the strings.
    CHECK(Rewritten(R"(["UI/hud.opaaxui"])", { FileMove("UI/hud.opaaxui", "UI/Hud.opaaxui") })
          == OpaaxString(R"(["UI/Hud.opaaxui"])"));
}

TEST_CASE("AssetReferences: escaped quotes do not end a string; an unterminated one ends the walk")
{
    const TDynArray<PathMove> lMoves{ FileMove("A.png", "B.png") };

    // Outside the macros: MSVC's preprocessor misreads a raw string holding \" in a macro argument.
    const char*       lEscaped         = R"({ "Note": "say \"A.png\"", "Tex": "A.png" })";
    const OpaaxString lEscapedExpected = OpaaxString(R"({ "Note": "say \"A.png\"", "Tex": "B.png" })");
    CHECK(Rewritten(lEscaped, lMoves) == lEscapedExpected);

    const char*       lUnterminated         = R"({ "Tex": "A.png", "Broken": "A.png)";
    const OpaaxString lUnterminatedExpected = OpaaxString(R"({ "Tex": "B.png", "Broken": "A.png)");
    CHECK(Rewritten(lUnterminated, lMoves) == lUnterminatedExpected);
}

TEST_CASE("AssetReferences: the files of a project are found and rewritten, JSON files only")
{
    TestTempDir lDir("AssetReferences");

    Write(lDir.Sub("Assets/Levels/Main.opaaxlevel"), R"({ "Maps": ["Maps/Main.opaaxmap"] })");
    Write(lDir.Sub("Assets/Maps/Main.opaaxmap"),     R"({ "Hud": "UI/Hud.opaaxui" })");
    Write(lDir.Sub("Assets/UI/Hud.opaaxui"),         R"({ "Root": {} })");
    Write(lDir.Sub("Assets/Notes.txt"),              R"("UI/Hud.opaaxui")");
    Write(lDir.Sub("Configs/Game.config"),           R"({ "HudCanvas": "UI/Hud.opaaxui" })");
    Write(lDir.Sub("Game.opaaxproj"),                R"({ "startupLevel": "Levels/Main.opaaxlevel" })");

    const TDynArray<OpaaxString> lPlaces{ lDir.Sub("Assets"), lDir.Sub("Configs"), lDir.Sub("Game.opaaxproj") };

    const TDynArray<OpaaxString> lUsers = FindReferencers(lPlaces, OpaaxStringView("UI/Hud.opaaxui"), false);
    REQUIRE(lUsers.size() == 2);
    CHECK(lUsers[0] == lDir.Sub("Assets/Maps/Main.opaaxmap"));
    CHECK(lUsers[1] == lDir.Sub("Configs/Game.config"));

    CHECK(FindReferencers(lPlaces, OpaaxStringView("Levels"), true).size() == 1);   // the project file

    const Report lReport = RewriteReferences(lPlaces, { FileMove("UI/Hud.opaaxui", "UI/Overlay/Hud.opaaxui") });
    CHECK(lReport.Rewritten.size() == 2);
    CHECK(lReport.PathCount == 2);
    CHECK(lReport.Errors.empty());

    CHECK(FileIO::ReadAllText(lDir.Sub("Configs/Game.config")) == OpaaxString(R"({ "HudCanvas": "UI/Overlay/Hud.opaaxui" })"));
    CHECK(FileIO::ReadAllText(lDir.Sub("Assets/Notes.txt")) == OpaaxString(R"("UI/Hud.opaaxui")"));   // not JSON: untouched
}
