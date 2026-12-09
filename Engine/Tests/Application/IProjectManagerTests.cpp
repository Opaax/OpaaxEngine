// Suite: IProjectManager — identity read from the .opaaxproj. The parsing is a PURE,
// tolerant function (ParseProjectIdentity) driven with JSON strings; the service ctor's
// file read is thin glue. NullPaths gives an empty identity (no file) through the locator.
#include <doctest.h>

#include "Application/Services/IProjectManager.h"
#include "Application/Services/IPaths.h"
#include "Application/Services/AppServiceLocator.h"

using namespace Opaax;

// =============================================================================
// Pure parser
// =============================================================================
TEST_CASE("ParseProjectIdentity: full schema reads every field")
{
    const ProjectIdentity lId = ParseProjectIdentity(OpaaxString(
        R"({"name":"MyGame","id":"a1b2","engineVersion":"0.4","startupScene":"Scenes/Main.opaaxscene"})"));

    CHECK(lId.Name          == "MyGame");
    CHECK(lId.Id            == "a1b2");
    CHECK(lId.EngineVersion == "0.4");
    CHECK(lId.StartupLevel  == "Scenes/Main.opaaxscene");
}

TEST_CASE("ParseProjectIdentity: 'startupLevel' is the live key and wins over both Scene-era ones")
{
    // A project with all three keys must use the new one.
    const ProjectIdentity lId = ParseProjectIdentity(OpaaxString(
        R"({"name":"MyGame","startupLevel":"Levels/Main.opaaxlevel",)"
        R"("startupScene":"Scenes/Old.opaaxscene","defaultScene":"Scenes/Older.opaaxscene"})"));

    CHECK(lId.StartupLevel == "Levels/Main.opaaxlevel");
}

TEST_CASE("ParseProjectIdentity: 'loadingScreen' names the cover, and a project without one reads empty")
{
    const ProjectIdentity lWith = ParseProjectIdentity(OpaaxString(
        R"({"name":"MyGame","startupLevel":"Levels/Main.opaaxlevel","loadingScreen":"UI/Loading.opaaxui"})"));
    CHECK(lWith.LoadingScreen == "UI/Loading.opaaxui");

    // Every project written before the key: empty, which the UI tenant reads as "a black cover".
    const ProjectIdentity lWithout = ParseProjectIdentity(OpaaxString(R"({"name":"MyGame"})"));
    CHECK(lWithout.LoadingScreen.IsEmpty());
    CHECK(lWithout.LoadingScreenMinSeconds == 0.f);

    // The minimum cover time beside it: a number reads, a string is ignored (tolerant, like the rest).
    const ProjectIdentity lTimed = ParseProjectIdentity(OpaaxString(
        R"({"name":"MyGame","loadingScreen":"UI/Loading.opaaxui","loadingScreenMinSeconds":3})"));
    CHECK(lTimed.LoadingScreenMinSeconds == doctest::Approx(3.f));

    const ProjectIdentity lBad = ParseProjectIdentity(OpaaxString(R"({"name":"MyGame","loadingScreenMinSeconds":"3"})"));
    CHECK(lBad.LoadingScreenMinSeconds == 0.f);
}

TEST_CASE("ParseProjectIdentity: 'uiReferenceHeight' is the canvas's height, 1080 when absent, bad or zero")
{
    // The one number every HUD is authored against — the PROJECT's, not each asset's.
    const ProjectIdentity lSet = ParseProjectIdentity(OpaaxString(R"({"name":"MyGame","uiReferenceHeight":720})"));
    CHECK(lSet.UIReferenceHeight == doctest::Approx(720.f));

    CHECK(ParseProjectIdentity(OpaaxString(R"({"name":"MyGame"})")).UIReferenceHeight == doctest::Approx(1080.f));
    CHECK(ParseProjectIdentity(OpaaxString(R"({"uiReferenceHeight":"720"})")).UIReferenceHeight == doctest::Approx(1080.f));
    CHECK(ParseProjectIdentity(OpaaxString(R"({"uiReferenceHeight":0})")).UIReferenceHeight == doctest::Approx(1080.f));
}

TEST_CASE("ParseProjectIdentity: 'gameInstanceClass' names the game's class, and a project without one reads empty")
{
    const ProjectIdentity lWith = ParseProjectIdentity(OpaaxString(R"({"name":"MyGame","gameInstanceClass":"MyGame"})"));
    CHECK(lWith.GameInstanceClass == "MyGame");

    // Empty: the game runs a plain GameInstance. A value that is not a string is ignored.
    CHECK(ParseProjectIdentity(OpaaxString(R"({"name":"MyGame"})")).GameInstanceClass.IsEmpty());
    CHECK(ParseProjectIdentity(OpaaxString(R"({"gameInstanceClass":3})")).GameInstanceClass.IsEmpty());
    CHECK(IProjectManager::Null().GameInstanceClass().IsEmpty());
}

TEST_CASE("ParseProjectIdentity: 'splashScreens' reads the logos in order, skippable when not said")
{
    const ProjectIdentity lId = ParseProjectIdentity(OpaaxString(
        R"({"name":"Bhop","splashScreens":[)"
        R"({"screen":"UI/Splash/Studio.opaaxui","seconds":2},)"
        R"({"screen":"/Engine/UI/Splash/OpaaxLogo.opaaxui","seconds":1.5,"skippable":false}]})"));

    REQUIRE(lId.SplashScreens.size() == 2);
    CHECK(lId.SplashScreens[0].Screen == "UI/Splash/Studio.opaaxui");
    CHECK(lId.SplashScreens[0].Seconds == doctest::Approx(2.f));
    CHECK(lId.SplashScreens[0].bSkippable);
    CHECK(lId.SplashScreens[1].Screen == "/Engine/UI/Splash/OpaaxLogo.opaaxui");
    CHECK(lId.SplashScreens[1].Seconds == doctest::Approx(1.5f));
    CHECK_FALSE(lId.SplashScreens[1].bSkippable);
}

TEST_CASE("ParseProjectIdentity: no 'splashScreens' means no splash, and nothing to say")
{
    TDynArray<OpaaxString> lProblems;
    const ProjectIdentity lId = ParseProjectIdentity(OpaaxString(R"({"name":"MyGame"})"), &lProblems);

    CHECK(lId.SplashScreens.empty());
    CHECK(lProblems.empty());
    CHECK(IProjectManager::Null().SplashScreens().empty());
}

TEST_CASE("ParseProjectIdentity: a bad splash entry is dropped and said, the others kept")
{
    TDynArray<OpaaxString> lProblems;
    const ProjectIdentity lId = ParseProjectIdentity(OpaaxString(
        R"({"splashScreens":[)"
        R"({"seconds":2},)"                                    // no screen
        R"({"screen":"UI/A.opaaxui"},)"                         // no seconds
        R"({"screen":"UI/B.opaaxui","seconds":0},)"             // not above 0
        R"({"screen":"UI/C.opaaxui","seconds":"2"},)"           // not a number
        R"("UI/D.opaaxui",)"                                    // not an object
        R"({"screen":"UI/E.opaaxui","seconds":2,"skippable":"no"}]})"),   // a bad flag keeps the default
        &lProblems);

    REQUIRE(lId.SplashScreens.size() == 1);
    CHECK(lId.SplashScreens[0].Screen == "UI/E.opaaxui");
    CHECK(lId.SplashScreens[0].bSkippable);
    CHECK(lProblems.size() == 5);

    // Not a list at all: no splash, said once.
    lProblems.clear();
    CHECK(ParseProjectIdentity(OpaaxString(R"({"splashScreens":"UI/A.opaaxui"})"), &lProblems).SplashScreens.empty());
    CHECK(lProblems.size() == 1);
}

TEST_CASE("ParseProjectIdentity: 'startupScene' still feeds StartupLevel when the live key is absent")
{
    const ProjectIdentity lId = ParseProjectIdentity(OpaaxString(
        R"({"name":"MyGame","startupScene":"Scenes/Main.opaaxscene","defaultScene":"Scenes/Older.opaaxscene"})"));

    // Two fallbacks deep: an existing project keeps opening without being rewritten.
    CHECK(lId.StartupLevel == "Scenes/Main.opaaxscene");
}

TEST_CASE("ParseProjectIdentity: legacy 'defaultScene' feeds StartupLevel")
{
    const ProjectIdentity lId = ParseProjectIdentity(OpaaxString(
        R"({"name":"Sandbox","defaultScene":"Scenes/Boot.opaaxscene"})"));

    CHECK(lId.Name         == "Sandbox");
    CHECK(lId.StartupLevel == "Scenes/Boot.opaaxscene");
    CHECK(lId.Id.IsEmpty());
    CHECK(lId.EngineVersion.IsEmpty());
}

TEST_CASE("ParseProjectIdentity: missing fields default to empty")
{
    const ProjectIdentity lId = ParseProjectIdentity(OpaaxString(R"({"name":"X"})"));

    CHECK(lId.Name == "X");
    CHECK(lId.Id.IsEmpty());
    CHECK(lId.EngineVersion.IsEmpty());
    CHECK(lId.StartupLevel.IsEmpty());
}

TEST_CASE("ParseProjectIdentity: malformed JSON yields an empty identity (no throw)")
{
    const ProjectIdentity lId = ParseProjectIdentity(OpaaxString("{ this is not json"));

    CHECK(lId.Name.IsEmpty());
    CHECK(lId.StartupLevel.IsEmpty());
}

// =============================================================================
// Service / null object
// =============================================================================
TEST_CASE("IProjectManager: unprovided resolves to the null object")
{
    AppServiceLocator lLocator;
    IProjectManager& lResolved = lLocator.Get<IProjectManager>();

    CHECK(lResolved.IsNull());
    CHECK(lResolved.Name().IsEmpty());
    CHECK(&lResolved == &IProjectManager::Null());
}

TEST_CASE("IProjectManager: provided ProjectManager constructs (empty identity over NullPaths)")
{
    AppServiceLocator lLocator;
    // NullPaths.ProjectFile() == "" -> no file -> empty identity, but a real (non-null) service.
    IProjectManager& lPm = lLocator.Provide<IProjectManager, ProjectManager>(IPaths::Null());

    CHECK_FALSE(lPm.IsNull());
    CHECK(lPm.Name().IsEmpty());
}
