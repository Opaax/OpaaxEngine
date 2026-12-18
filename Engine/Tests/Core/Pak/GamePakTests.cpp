// Suite: GamePak — which files of a game and of the engine go in its pak, under which names, and what stops
// the packing: no project, or configs an older engine wrote.
#include <doctest.h>

#include "../../TestTempDir.h"
#include "Core/Algo/Algo.h"
#include "Core/IO/FileIO.h"
#include "Resources/Pak/GamePak.h"

using namespace Opaax;

namespace
{
    struct GameFolder
    {
        TestTempDir                Dir{ "GamePak" };
        OpaaxString                Game   = Dir.Sub("MyGame");
        OpaaxString                Engine = Dir.Sub("Engine/Assets");
        TDynArray<Pak::SourceFile> Files;
        OpaaxString                Error;

        GameFolder()
        {
            Add("MyGame/MyGame.opaaxproj");
            Add("MyGame/Save.key");
            Add("MyGame/CMakeLists.txt");
            Add("MyGame/Source/MyGame/Game.cpp");
            Add("MyGame/Assets/.gitkeep");
            Add("MyGame/Assets/Maps/Main.opaaxmap");
            Add("MyGame/Configs/Engine.config", R"({"Window":{"Width":900}})");
            Add("MyGame/Configs/EditorImgui.config");
            Add("Engine/Assets/Shaders/Sprite.glsl");
        }

        void Add(const char* InPath, const char* InText = "x") { REQUIRE(FileIO::WriteAllText(Dir.Sub(InPath), OpaaxString(InText))); }

        bool Collect()
        {
            Files.clear();
            return GamePak::CollectFiles(Game, Engine, { "Configs/EditorImgui.config" }, Files, Error);
        }
    };
}

TEST_CASE("GamePak: the project file, the assets and the configs, then the engine's assets; nothing else")
{
    GameFolder lGame;
    REQUIRE_MESSAGE(lGame.Collect(), lGame.Error);

    TDynArray<OpaaxString> lPaths;
    for (const Pak::SourceFile& lFile : lGame.Files) { lPaths.push_back(lFile.Path); }
    Algo::Sort(lPaths);

    const TDynArray<OpaaxString> lExpected{ "Engine/Assets/Shaders/Sprite.glsl", "Project/Assets/Maps/Main.opaaxmap",
                                            "Project/Configs/Engine.config", "Project/MyGame.opaaxproj" };
    CHECK(lPaths == lExpected);
}

TEST_CASE("GamePak: a folder with no project, no engine content, or configs of an older engine, is refused")
{
    GameFolder lGame;

    const OpaaxString lEngine = lGame.Engine;
    lGame.Engine = lGame.Dir.Sub("Nowhere");
    CHECK_FALSE(lGame.Collect());
    lGame.Engine = lEngine;

    // A shipped game would not read it, and cannot rewrite it.
    const char* lOld = R"({"Window":{"bVSync":false}})";
    lGame.Add("MyGame/Configs/Engine.config", lOld);
    CHECK_FALSE(lGame.Collect());
    CHECK(lGame.Error.Contains("dev build"));
    CHECK(FileIO::ReadAllText(lGame.Dir.Sub("MyGame/Configs/Engine.config")) == lOld);

    lGame.Game = lGame.Dir.Sub("Engine");
    CHECK_FALSE(lGame.Collect());
    CHECK(lGame.Error.Contains("no .opaaxproj"));
}
