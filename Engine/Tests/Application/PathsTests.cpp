// Suite: IPaths robustness. The resolution is a PURE function (ResolveProjectLayout)
// driven with controlled inputs — both the editor (source-workspace) and release
// (exe-dir) branches — with zero dependency on build-time defines. The Paths ctor is
// then smoke-tested with an absolute --project (workspace-independent, so deterministic
// regardless of the suite's own OPAAX_WORKSPACE_DIR and OPAAX_ENGINE_DIR).
// Fixture paths are built with Abs(): "W:/repo" is absolute on Windows only.
#include <doctest.h>

#include "../TestTempDir.h"
#include "Core/IO/FileSystem.h"
#include "Core/OpaaxTypes.h"

#include "Application/Services/IPaths.h"
#include "Platform/CommandLine.h"
#include "Platform/IPlatform.h"
#include "Platform/IFileSystem.h"   // StubPlatform hands out the null one
#include "Platform/NativePlatform.h"
#include "Core/String/OpaaxPathString.h"
#include "Application/Services/AppServiceLocator.h"

using namespace Opaax;

namespace
{
    class StubPlatform final : public IPlatform
    {
    public:
        explicit StubPlatform(OpaaxString InExe, OpaaxString InUserData = OpaaxString())
            : m_Exe(Move(InExe)), m_UserData(Move(InUserData)) {}
        Uint32      GetLogicalCoreCount() const override { return 4; }
        double      GetTimeSeconds()      const override { return 0.0; }
        OpaaxString GetExecutablePath()   const override { return m_Exe; }
        OpaaxString GetPlatformName()     const override { return OpaaxString("Stub"); }
        const IFileSystem& GetFileSystem() const override { return IFileSystem::Null(); }  // unused here
        OpaaxString GetUserDataDirectory() const override { return m_UserData; }
        bool        MoveToTrash(const OpaaxString&) const override { return false; }
        void        ShowErrorMessage(const OpaaxString&, const OpaaxString&) const override {}
    private:
        OpaaxString m_Exe;
        OpaaxString m_UserData;
    };

    /** An absolute path on this platform: "<InDrive>:/<InRest>" on Windows, "/<InRest>" elsewhere. */
    OpaaxString Abs(const char* InRest, [[maybe_unused]] const char InDrive = 'W')
    {
#ifdef OPAAX_PLATFORM_WINDOWS
        return OpaaxString::Format("{}:/{}", InDrive, InRest);
#else
        return OpaaxString::Format("/{}", InRest);
#endif
    }
}

// =============================================================================
// Pure resolver — robustness
// =============================================================================
TEST_CASE("ResolveProjectLayout: editor build resolves to the SOURCE workspace, not the binary")
{
    // Editor: workspace dir is baked (source tree); the binary lives in a build output dir.
    const ProjectLayout lLayout = ResolveProjectLayout(
        Abs("repo/build/bin/Debug/Game.exe"),
        Abs("repo"),              // OPAAX_WORKSPACE_DIR
        OpaaxString(),            // no OPAAX_ENGINE_DIR: <workspace>/Engine
        OpaaxString());           // no --project

    CHECK(lLayout.WorkspaceRoot == Abs("repo"));
    CHECK(lLayout.EngineRoot    == Abs("repo/Engine"));
    CHECK(lLayout.ProjectRoot   == Abs("repo/Game"));          // SOURCE folder, not .../build/bin/Debug
    CHECK(lLayout.ProjectFile   == Abs("repo/Game/Game.opaaxproj"));
    CHECK(lLayout.AssetsDir     == Abs("repo/Game/Assets"));
    CHECK(lLayout.ConfigsDir    == Abs("repo/Game/Configs"));
    CHECK(lLayout.SaveDir       == Abs("repo/Game/Save"));
}

TEST_CASE("ResolveProjectLayout: release build (no workspace) anchors on the executable dir")
{
    const ProjectLayout lLayout = ResolveProjectLayout(
        Abs("deploy/bin/Game.exe"),
        OpaaxString(),            // release -> empty
        OpaaxString(),            // release -> empty: the engine's content is deployed beside the exe
        OpaaxString());

    CHECK(lLayout.WorkspaceRoot == Abs("deploy/bin"));
    CHECK(lLayout.EngineRoot    == Abs("deploy/bin/Engine"));
    CHECK(lLayout.ProjectRoot   == Abs("deploy/bin/Game_Data"));
    CHECK(lLayout.ProjectFile   == Abs("deploy/bin/Game_Data/Game.opaaxproj"));
    CHECK(lLayout.AssetsDir     == Abs("deploy/bin/Game_Data/Assets"));
}

TEST_CASE("ResolveProjectLayout: a shipped executable without extension does not share its project folder's name")
{
    // Linux and macOS: the executable "Game" and a folder "Game" cannot sit in the same directory.
    const ProjectLayout lLayout = ResolveProjectLayout(
        Abs("deploy/bin/Game"),
        OpaaxString(),
        OpaaxString(),
        OpaaxString());

    CHECK(lLayout.ProjectRoot == Abs("deploy/bin/Game_Data"));
    CHECK(lLayout.ProjectFile == Abs("deploy/bin/Game_Data/Game.opaaxproj"));
}

TEST_CASE("ResolveProjectLayout: AppName tracks the executable stem")
{
    const ProjectLayout lLayout = ResolveProjectLayout(
        Abs("repo/build/bin/Debug/Sandbox.exe"),
        Abs("repo"),
        OpaaxString(),
        OpaaxString());

    CHECK(lLayout.ProjectRoot == Abs("repo/Sandbox"));
    CHECK(lLayout.ProjectFile == Abs("repo/Sandbox/Sandbox.opaaxproj"));
}

TEST_CASE("ResolveProjectLayout: relative --project resolves under the workspace root")
{
    const ProjectLayout lLayout = ResolveProjectLayout(
        Abs("repo/build/bin/Debug/Game.exe"),
        Abs("repo"),
        OpaaxString(),
        OpaaxString("Sandbox/Sandbox.opaaxproj")); // workspace-relative

    CHECK(lLayout.ProjectRoot == Abs("repo/Sandbox"));
    CHECK(lLayout.ProjectFile == Abs("repo/Sandbox/Sandbox.opaaxproj"));
    CHECK(lLayout.AssetsDir   == Abs("repo/Sandbox/Assets"));
}

TEST_CASE("ResolveProjectLayout: absolute --project overrides the workspace")
{
    const ProjectLayout lLayout = ResolveProjectLayout(
        Abs("repo/build/bin/Debug/Game.exe"),
        Abs("repo"),
        OpaaxString(),
        Abs("external/Cool/Cool.opaaxproj", 'D')); // absolute -> wins

    CHECK(lLayout.ProjectRoot == Abs("external/Cool", 'D'));
    CHECK(lLayout.ProjectFile == Abs("external/Cool/Cool.opaaxproj", 'D'));
    CHECK(lLayout.SaveDir     == Abs("external/Cool/Save", 'D'));
}

TEST_CASE("ResolveProjectLayout: a game repository's workspace does not hold the engine")
{
    // The game repository is the top-level project and keeps the engine in a submodule: the games
    // resolve under the workspace, the engine's content in the submodule.
    const ProjectLayout lLayout = ResolveProjectLayout(
        Abs("game/build/bin/Debug/Game.exe"),
        Abs("game"),                               // OPAAX_WORKSPACE_DIR
        Abs("game/External/OpaaxEngine/Engine"),   // OPAAX_ENGINE_DIR
        OpaaxString());

    CHECK(lLayout.WorkspaceRoot == Abs("game"));
    CHECK(lLayout.EngineRoot    == Abs("game/External/OpaaxEngine/Engine"));
    CHECK(lLayout.ProjectRoot   == Abs("game/Game"));
    CHECK(lLayout.ProjectFile   == Abs("game/Game/Game.opaaxproj"));
    CHECK(lLayout.AssetsDir     == Abs("game/Game/Assets"));

    SUBCASE("the engine may sit anywhere: a checkout beside the workspace, on another drive")
    {
        const ProjectLayout lApart = ResolveProjectLayout(
            Abs("game/build/bin/Debug/Game.exe"),
            Abs("game"),
            Abs("engines/OpaaxEngine/Engine", 'D'),
            OpaaxString());

        CHECK(lApart.EngineRoot  == Abs("engines/OpaaxEngine/Engine", 'D'));
        CHECK(lApart.ProjectRoot == Abs("game/Game"));
    }

#ifdef OPAAX_PLATFORM_WINDOWS
    SUBCASE("a native engine folder comes out with forward slashes, like every other path")
    {
        const ProjectLayout lNative = ResolveProjectLayout(
            Abs("game/build/bin/Debug/Game.exe"),
            Abs("game"),
            OpaaxString("W:\\game\\External\\OpaaxEngine\\Engine"),
            OpaaxString());

        CHECK(lNative.EngineRoot == Abs("game/External/OpaaxEngine/Engine"));
    }
#endif
}

// =============================================================================
// User folder — where the player's saves go
// =============================================================================
TEST_CASE("ResolveUserDir: a ship build uses the OS user folder, named after the project")
{
    const ProjectLayout lLayout = ResolveProjectLayout(Abs("Games/Bhop.exe"), OpaaxString(), OpaaxString(), OpaaxString());

    CHECK(ResolveUserDir(lLayout, Abs("Users/Zo\xC3\xA9/AppData/Roaming"), false, OpaaxString())
          == Abs("Users/Zo\xC3\xA9/AppData/Roaming/Bhop"));

    // Never the install folder, which the player may not be able to write to.
    CHECK_FALSE(ResolveUserDir(lLayout, Abs("Users/A/AppData/Roaming"), false, OpaaxString()).StartsWith(Abs("Games")));
}

TEST_CASE("ResolveUserDir: a dev build, or an OS without a user folder, keeps <ProjectRoot>/Save")
{
    const ProjectLayout lLayout = ResolveProjectLayout(Abs("repo/build/bin/Debug/Bhop.exe"), Abs("repo"),
                                                       OpaaxString(), OpaaxString());

    CHECK(ResolveUserDir(lLayout, Abs("Users/A/AppData/Roaming"), true, OpaaxString()) == Abs("repo/Bhop/Save"));
    CHECK(ResolveUserDir(lLayout, OpaaxString(), false, OpaaxString()) == Abs("repo/Bhop/Save"));
    CHECK(lLayout.UserDir == lLayout.SaveDir);
}

TEST_CASE("ResolveUserDir: --user-dir wins, relative to the workspace")
{
    const ProjectLayout lLayout = ResolveProjectLayout(Abs("repo/build/bin/Debug/Bhop.exe"), Abs("repo"),
                                                       OpaaxString(), OpaaxString());

    CHECK(ResolveUserDir(lLayout, Abs("Users/A/AppData/Roaming"), false, OpaaxString("build/Results/User"))
          == Abs("repo/build/Results/User"));
    CHECK(ResolveUserDir(lLayout, Abs("Users/A/AppData/Roaming"), true, Abs("tmp/Saves", 'T')) == Abs("tmp/Saves", 'T'));
}

TEST_CASE("ResolvePosixUserDataDirectory: XDG first on Linux, Application Support on macOS")
{
    CHECK(ResolvePosixUserDataDirectory(OpaaxString("/data/xdg"), OpaaxString("/home/zoe"), false) == "/data/xdg");
    CHECK(ResolvePosixUserDataDirectory(OpaaxString(), OpaaxString("/home/zoe"), false) == "/home/zoe/.local/share");
    // A relative XDG value is ignored, as the spec says.
    CHECK(ResolvePosixUserDataDirectory(OpaaxString("data"), OpaaxString("/home/zoe"), false) == "/home/zoe/.local/share");
    CHECK(ResolvePosixUserDataDirectory(OpaaxString("/data/xdg"), OpaaxString("/Users/zoe"), true)
          == "/Users/zoe/Library/Application Support");
    CHECK(ResolvePosixUserDataDirectory(OpaaxString(), OpaaxString(), false).IsEmpty());
}

TEST_CASE("FreedesktopTrashInfo: the original path, URL-escaped, and the time it was trashed")
{
    CHECK(FreedesktopTrashInfo(OpaaxString("/home/zoe/Game/Assets/My Hud.opaaxui"), 2026, 12, 8, 9, 5, 3)
          == "[Trash Info]\nPath=/home/zoe/Game/Assets/My%20Hud.opaaxui\nDeletionDate=2026-12-08T09:05:03\n");

    // Every byte of a UTF-8 character is escaped.
    CHECK(FreedesktopTrashInfo(OpaaxString("/a/\xC3\xA9.png"), 2026, 1, 2, 3, 4, 5)
          == "[Trash Info]\nPath=/a/%C3%A9.png\nDeletionDate=2026-01-02T03:04:05\n");
}

TEST_CASE("NativePlatform: the OS gives an absolute user data folder")
{
    // The real OS call: %APPDATA% on Windows, $XDG_DATA_HOME or $HOME on Linux and macOS (CI sets HOME).
    const NativePlatform lPlatform;
    const OpaaxString    lDir = lPlatform.GetUserDataDirectory();

    REQUIRE_FALSE(lDir.IsEmpty());
    CHECK(PathString::IsAbsolute(lDir));
    CHECK_FALSE(lDir.Contains("\\"));
}

TEST_CASE("Paths: --user-dir reaches UserDir")
{
    StubPlatform      lPlatform(Abs("deploy/bin/Game.exe"), Abs("Users/A/AppData/Roaming"));
    const CommandLine lCommandLine({ "Game.exe", "--project", Abs("proj/MyGame/MyGame.opaaxproj"),
                                     "--user-dir", Abs("results/User") });

    const Paths lPaths(lPlatform, lCommandLine);

    CHECK(lPaths.UserDir() == Abs("results/User"));
}

// =============================================================================
// Paths ctor + resolvers — deterministic via absolute --project
// =============================================================================
TEST_CASE("Paths: ctor + resolvers (absolute --project is workspace-independent)")
{
    StubPlatform      lPlatform(Abs("deploy/bin/Game.exe"));
    const CommandLine lCommandLine({ "Game.exe", "--project", Abs("proj/MyGame/MyGame.opaaxproj") });

    const Paths lPaths(lPlatform, lCommandLine);

    CHECK(lPaths.ProjectRoot() == Abs("proj/MyGame"));
    CHECK(lPaths.AssetsDir()   == Abs("proj/MyGame/Assets"));
    CHECK(lPaths.AssetToAbsolute(OpaaxString("Scenes/Main.opaaxscene"))
          == Abs("proj/MyGame/Assets/Scenes/Main.opaaxscene"));
    CHECK(lPaths.ProjectToAbsolute(OpaaxString("Source/Player.cpp"))
          == Abs("proj/MyGame/Source/Player.cpp"));

    // EngineRoot is the suite's own engine folder (a dev build's define) — assert shape only.
    const OpaaxString lEngineRel = lPaths.EngineToAbsolute(OpaaxString("Assets/Shaders"));
    CHECK(lEngineRel.Contains("/Engine/Assets/Shaders"));
}

TEST_CASE("Paths: a non-ASCII --project reaches every path whole")
{
    // An accented folder name in UTF-8, as CommandLine hands it over on every platform.
    StubPlatform      lPlatform(Abs("deploy/bin/Game.exe"));
    const CommandLine lCommandLine({ "Game.exe", "--project", Abs("Zo\xC3\xA9/MyGame/MyGame.opaaxproj") });

    const Paths lPaths(lPlatform, lCommandLine);

    CHECK(lPaths.ProjectRoot() == Abs("Zo\xC3\xA9/MyGame"));
    CHECK(lPaths.AssetsDir()   == Abs("Zo\xC3\xA9/MyGame/Assets"));
    CHECK(lPaths.ProjectFile() == Abs("Zo\xC3\xA9/MyGame/MyGame.opaaxproj"));
}

TEST_CASE("Paths: AbsoluteToAsset is the inverse of AssetToAbsolute")
{
    // Against a REAL directory: AbsoluteToAsset canonicalises BOTH sides, so a fabricated path
    // would be testing how something that does not exist canonicalises rather than the rule itself.
    const TestTempDir lRoot("PathsAsset");
    FileSystem::CreateDirectories(lRoot.Sub("Assets/Maps"));

    StubPlatform      lPlatform(Abs("deploy/bin/Game.exe"));
    const CommandLine lCommandLine({ "Game.exe", "--project", lRoot.Sub("MyGame.opaaxproj") });

    const Paths lPaths(lPlatform, lCommandLine);

    const OpaaxString lAbs = lPaths.AssetToAbsolute(OpaaxString("Maps/Main.opaaxmap"));
    CHECK(lPaths.AbsoluteToAsset(lAbs) == OpaaxString("Maps/Main.opaaxmap"));

#ifdef OPAAX_PLATFORM_WINDOWS
    SUBCASE("a NATIVE path with backslashes lands on the same answer")
    {
        // The case the function exists for: a file dialog answers `C:\...\Maps\Main.opaaxmap`
        // while AssetsDir was built with forward slashes.
        OpaaxString lNative = lAbs;
        lNative.ReplaceCharInline('/', '\\');

        CHECK(lPaths.AbsoluteToAsset(lNative) == OpaaxString("Maps/Main.opaaxmap"));
    }
#endif

    SUBCASE("a file outside the assets dir has NO asset name")
    {
        // Empty is the real answer, not a failure: such a file cannot be named by a manifest.
        const OpaaxString lOutside = lRoot.Sub("Elsewhere.opaaxmap");
        CHECK(lPaths.AbsoluteToAsset(lOutside).IsEmpty());
    }

    SUBCASE("an empty path is refused rather than resolving to the assets dir itself")
    {
        CHECK(lPaths.AbsoluteToAsset(OpaaxString()).IsEmpty());
    }
}

// =============================================================================
// The /Engine/ mount — engine-shipped content is referenceable, project content is not rewritten
// =============================================================================
TEST_CASE("Paths: ENGINE_MOUNT resolves against the engine's assets, not the project's")
{
    StubPlatform      lPlatform(Abs("deploy/bin/Game.exe"));
    const CommandLine lCommandLine({ "Game.exe", "--project", Abs("proj/MyGame/MyGame.opaaxproj") });

    const Paths lPaths(lPlatform, lCommandLine);

    // EngineRoot is the suite's own engine folder (a dev build's define), so assert the SHAPE — the
    // claim under test is "which root", not "which machine".
    const OpaaxString lMounted = lPaths.AssetToAbsolute(OpaaxString("/Engine/Textures/T_Checker_64.png"));
    CHECK(lMounted.Contains("/Engine/Assets/Textures/T_Checker_64.png"));
    CHECK_FALSE(lMounted.Contains("/MyGame/Assets"));

    CHECK(lPaths.EngineAssetsDir() == lPaths.EngineToAbsolute(OpaaxString("Assets")));

    SUBCASE("an UNPREFIXED path is untouched — every existing .opaaxmap stays valid")
    {
        CHECK(lPaths.AssetToAbsolute(OpaaxString("Textures/Hero.png"))
              == Abs("proj/MyGame/Assets/Textures/Hero.png"));
    }

    SUBCASE("a path merely CONTAINING the mount word is project content")
    {
        // The discriminator is the leading '/', not the word: a project folder may be called Engine.
        CHECK(lPaths.AssetToAbsolute(OpaaxString("Engine/Notes.png"))
              == Abs("proj/MyGame/Assets/Engine/Notes.png"));
    }
}

TEST_CASE("Paths: AbsoluteToAsset names engine content by its mount")
{
    // A real project root under temp, as the inverse test above does. The ENGINE root is NOT
    // fabricated: the ctor bakes it from the suite's own engine folder, so the test takes
    // EngineAssetsDir() as given and asserts the ROUND TRIP, which is the rule under test.
    const TestTempDir lRoot("PathsMount");
    FileSystem::CreateDirectories(lRoot.Sub("Assets/Textures"));

    StubPlatform      lPlatform(Abs("deploy/bin/Game.exe"));
    const CommandLine lCommandLine({ "Game.exe", "--project", lRoot.Sub("MyGame.opaaxproj") });

    const Paths lPaths(lPlatform, lCommandLine);

    SUBCASE("an engine file round-trips through its mount")
    {
        const OpaaxString lAbs = lPaths.AssetToAbsolute(OpaaxString("/Engine/Textures/T_Checker_64.png"));
        CHECK(lPaths.AbsoluteToAsset(lAbs) == OpaaxString("/Engine/Textures/T_Checker_64.png"));
    }

    SUBCASE("a project file still round-trips UNPREFIXED — the project is tried first")
    {
        const OpaaxString lAbs = lPaths.AssetToAbsolute(OpaaxString("Textures/Hero.png"));
        CHECK(lPaths.AbsoluteToAsset(lAbs) == OpaaxString("Textures/Hero.png"));
    }

    SUBCASE("a file under NEITHER root still has no asset name")
    {
        const OpaaxString lOutside = lRoot.Sub("Elsewhere.png");
        CHECK(lPaths.AbsoluteToAsset(lOutside).IsEmpty());
    }
}

TEST_CASE("Paths: a runtime path has no file and is its own key")
{
    CHECK(IsRuntimePath(OpaaxStringView("/Runtime/Fog")));
    CHECK_FALSE(IsRuntimePath(OpaaxStringView("/Runtime/")));          // no name
    CHECK_FALSE(IsRuntimePath(OpaaxStringView("Runtime/Fog")));        // project content
    CHECK_FALSE(IsRuntimePath(OpaaxStringView("/Engine/Runtime/Fog")));

    StubPlatform      lPlatform(Abs("deploy/bin/Game.exe"));
    const CommandLine lCommandLine({ "Game.exe", "--project", Abs("proj/MyGame/MyGame.opaaxproj") });
    const Paths       lPaths(lPlatform, lCommandLine);

    CHECK(lPaths.AssetToAbsolute(OpaaxString("/Runtime/Fog")) == OpaaxString("/Runtime/Fog"));
    CHECK(lPaths.AbsoluteToAsset(OpaaxString("/Runtime/Fog")) == OpaaxString("/Runtime/Fog"));
    CHECK(lPaths.AssetToAbsolute(OpaaxString("Runtime/Fog")) == Abs("proj/MyGame/Assets/Runtime/Fog"));
}

TEST_CASE("Paths: in a workspace that does not hold the engine, the mount points at the engine's folder")
{
    // Two unrelated real folders, as a game repository and an engine checkout beside it:
    // AbsoluteToAsset canonicalises both sides, so the folders must exist.
    const TestTempDir lWorkspace("PathsGameRepo");
    const TestTempDir lEngine("PathsEngine");
    FileSystem::CreateDirectories(lWorkspace.Sub("Game/Assets/Maps"));
    FileSystem::CreateDirectories(lEngine.Sub("Assets/Textures"));

    const Paths lPaths(ResolveProjectLayout(lWorkspace.Sub("build/bin/Game.exe"), lWorkspace.Path(),
                                            lEngine.Path(), OpaaxString()));

    CHECK(lPaths.EngineAssetsDir() == lEngine.Sub("Assets"));
    CHECK(lPaths.AssetToAbsolute(OpaaxString("/Engine/Textures/T_Checker_64.png"))
          == lEngine.Sub("Assets/Textures/T_Checker_64.png"));
    CHECK(lPaths.AssetToAbsolute(OpaaxString("Maps/Main.opaaxmap"))
          == lWorkspace.Sub("Game/Assets/Maps/Main.opaaxmap"));

    SUBCASE("each file is named back from its own root")
    {
        CHECK(lPaths.AbsoluteToAsset(lEngine.Sub("Assets/Textures/T_Checker_64.png"))
              == OpaaxString("/Engine/Textures/T_Checker_64.png"));
        CHECK(lPaths.AbsoluteToAsset(lWorkspace.Sub("Game/Assets/Maps/Main.opaaxmap"))
              == OpaaxString("Maps/Main.opaaxmap"));
    }

    SUBCASE("an Engine folder of the workspace is not the engine's")
    {
        CHECK(lPaths.AbsoluteToAsset(lWorkspace.Sub("Engine/Assets/Textures/T_Checker_64.png")).IsEmpty());
    }
}

#if defined(OPAAX_WORKSPACE_DIR)
TEST_CASE("Paths: a dev build finds the engine's content in the folder CMake gave it")
{
    // The default layout of this build: the engine's folder is the one Engine/CMakeLists.txt bakes.
    StubPlatform      lPlatform(Abs("deploy/bin/Game.exe"));
    const CommandLine lCommandLine({ "Game.exe" });

    const Paths lPaths(lPlatform, lCommandLine);

    CHECK(FileSystem::MakeCanonical(lPaths.EngineAssetsDir())
          == FileSystem::MakeCanonical(OpaaxString(OPAAX_TEST_ENGINE_ASSETS)));
}
#endif

// =============================================================================
// Null object
// =============================================================================
TEST_CASE("IPaths: the null object is empty and safe via the locator")
{
    AppServiceLocator lLocator;
    IPaths& lPaths = lLocator.Get<IPaths>(); // never provided

    CHECK(lPaths.IsNull());
    CHECK(lPaths.WorkspaceRoot().IsEmpty());
    CHECK(lPaths.EngineRoot().IsEmpty());
    CHECK(lPaths.ProjectRoot().IsEmpty());
    CHECK(lPaths.AssetToAbsolute(OpaaxString("x")).IsEmpty());
    CHECK(lPaths.EngineToAbsolute(OpaaxString("x")).IsEmpty());
    CHECK(&lPaths == &IPaths::Null());
}
