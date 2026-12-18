// Suite: ConfigKeyMoves (Engine/Config/ConfigKeyMoves.h) — Backend, bInterpolation and bVSync move from
// the Engine config to the Renderer config: in an object of configs (a player's settings) and in a
// project's Configs/ files. A value the Renderer config already has wins; empty groups and configs go;
// nothing to move touches nothing.
#include <doctest.h>

#include <nlohmann/json.hpp>

#include "../TestTempDir.h"
#include "Core/IO/FileIO.h"
#include "Core/IO/FileSystem.h"
#include "Engine/Config/ConfigKeyMoves.h"

using namespace Opaax;

namespace
{
    nlohmann::json Json(const char* InText) { return nlohmann::json::parse(InText); }
}

TEST_CASE("ConfigKeyMoves: the three values move to the Renderer config, empty groups go")
{
    nlohmann::json lConfigs = Json(R"({
        "Engine": { "Render": { "Backend": "Vulkan", "bInterpolation": false },
                    "Window": { "bVSync": false, "Width": 900 } } })");

    CHECK(ConfigKeyMoves::Apply(lConfigs) == 3);
    CHECK((lConfigs == Json(R"({
        "Engine":   { "Window": { "Width": 900 } },
        "Renderer": { "Backend": "Vulkan", "bInterpolation": false, "bVSync": false } })")));

    // Done once: nothing left to move.
    CHECK(ConfigKeyMoves::Apply(lConfigs) == 0);
}

TEST_CASE("ConfigKeyMoves: the Renderer config's own value wins; an Engine config left empty goes")
{
    nlohmann::json lConfigs = Json(R"({
        "Engine":   { "Window": { "bVSync": false } },
        "Renderer": { "bVSync": true, "ClearColor": { "x": 1 } } })");

    CHECK(ConfigKeyMoves::Apply(lConfigs) == 1);
    CHECK((lConfigs == Json(R"({ "Renderer": { "bVSync": true, "ClearColor": { "x": 1 } } })")));

    nlohmann::json lNotObject = Json("[1]");
    CHECK(ConfigKeyMoves::Apply(lNotObject) == 0);
}

TEST_CASE("ConfigKeyMoves: a project's files are upgraded once; files with nothing to move are not touched")
{
    const TestTempDir lDir("ConfigKeyMoves");
    const OpaaxString lEngine   = lDir.Sub("Engine.config");
    const OpaaxString lRenderer = lDir.Sub("Renderer.config");

    REQUIRE(FileIO::WriteAllText(lEngine, OpaaxString(R"({"Render":{"Backend":"OpenGL"},"Window":{"Width":900}})")));
    CHECK_FALSE(FileSystem::Exists(lRenderer));

    // Looking changes nothing.
    const OpaaxString lBefore = FileIO::ReadAllText(lEngine);
    CHECK(ConfigKeyMoves::FindMoves(lDir.Path()) == 1);
    CHECK(FileIO::ReadAllText(lEngine) == lBefore);
    CHECK_FALSE(FileSystem::Exists(lRenderer));

    CHECK(ConfigKeyMoves::UpgradeFiles(lDir.Path()) == 1);
    CHECK(ConfigKeyMoves::FindMoves(lDir.Path()) == 0);
    CHECK((Json(FileIO::ReadAllText(lEngine).CStr()) == Json(R"({"Window":{"Width":900}})")));
    CHECK((Json(FileIO::ReadAllText(lRenderer).CStr()) == Json(R"({"Backend":"OpenGL"})")));

    // Nothing left: the files are left as they are.
    const OpaaxString lWritten = FileIO::ReadAllText(lEngine);
    CHECK(ConfigKeyMoves::UpgradeFiles(lDir.Path()) == 0);
    CHECK(FileIO::ReadAllText(lEngine) == lWritten);

    // A file that does not read is left for its config to report.
    REQUIRE(FileIO::WriteAllText(lEngine, OpaaxString("{ not json")));
    CHECK(ConfigKeyMoves::UpgradeFiles(lDir.Path()) == 0);
    CHECK(FileIO::ReadAllText(lEngine) == "{ not json");
}
