// Suite: SplashSequence — the splash's order and timing, driven with frame times and presses.
#include <doctest.h>

#include "Engine/Config/EngineConfigData.h"
#include "Platform/CommandLine.h"
#include "UI/SplashSequence.h"

using namespace Opaax;

namespace
{
    SplashScreenEntry Entry(const char* InScreen, const float InSeconds, const bool bInSkippable = true)
    {
        SplashScreenEntry lEntry;
        lEntry.Screen     = OpaaxString(InScreen);
        lEntry.Seconds    = InSeconds;
        lEntry.bSkippable = bInSkippable;
        return lEntry;
    }

    /** Ticks at InFrameRate until an action other than None, or InMaxSeconds. */
    ESplashAction RunUntilAction(SplashSequence& InSequence, const float InFrameRate, const float InMaxSeconds,
                                 float& OutSeconds, const bool bInHideEnded = false)
    {
        const float lDelta = 1.f / InFrameRate;
        OutSeconds = 0.f;
        while (OutSeconds < InMaxSeconds)
        {
            OutSeconds += lDelta;
            const ESplashAction lAction = InSequence.Tick(lDelta, false, bInHideEnded);
            if (lAction != ESplashAction::None)
            {
                return lAction;
            }
        }
        return ESplashAction::None;
    }
}

TEST_CASE("SplashSequence: an empty list is done at once")
{
    SplashSequence lSequence;
    CHECK_FALSE(lSequence.Start({}));
    CHECK(lSequence.GetPhase() == ESplashPhase::Done);
    CHECK_FALSE(lSequence.IsUp());
    CHECK(lSequence.GetCurrent() == nullptr);
    CHECK(lSequence.Tick(0.1f, true, true) == ESplashAction::None);
}

TEST_CASE("SplashSequence: screens play in order, each for its seconds, at 60 and 240 Hz")
{
    for (const float lRate : { 60.f, 240.f })
    {
        CAPTURE(lRate);
        SplashSequence lSequence;
        REQUIRE(lSequence.Start({ Entry("UI/A.opaaxui", 2.f), Entry("UI/B.opaaxui", 1.f) }));
        REQUIRE(lSequence.GetCurrent() != nullptr);
        CHECK(lSequence.GetCurrent()->Screen == "UI/A.opaaxui");

        // A hides after its 2 seconds, whatever the frame rate.
        float lSeconds = 0.f;
        CHECK(RunUntilAction(lSequence, lRate, 5.f, lSeconds) == ESplashAction::HideScreen);
        CHECK(lSeconds == doctest::Approx(2.f).epsilon(0.01));
        CHECK(lSequence.GetPhase() == ESplashPhase::Hiding);

        // Its hide ends: B shows.
        CHECK(lSequence.Tick(1.f / lRate, false, true) == ESplashAction::ShowScreen);
        CHECK(lSequence.GetCurrent()->Screen == "UI/B.opaaxui");
        CHECK(lSequence.GetIndex() == 1);

        CHECK(RunUntilAction(lSequence, lRate, 5.f, lSeconds) == ESplashAction::HideScreen);
        CHECK(lSeconds == doctest::Approx(1.f).epsilon(0.02));
        CHECK(lSequence.Tick(1.f / lRate, false, true) == ESplashAction::Finished);
        CHECK(lSequence.GetPhase() == ESplashPhase::Done);
        CHECK_FALSE(lSequence.WasSkipped());
    }
}

TEST_CASE("SplashSequence: a press skips the rest, but not in the first 0.3 seconds")
{
    SplashSequence lSequence;
    REQUIRE(lSequence.Start({ Entry("UI/A.opaaxui", 2.f), Entry("UI/B.opaaxui", 2.f) }));

    // A key still held from the launcher: ignored.
    CHECK(lSequence.Tick(0.1f, true, false) == ESplashAction::None);
    CHECK_FALSE(lSequence.WasSkipped());

    // After the grace: A hides at once, and B never shows.
    CHECK(lSequence.Tick(0.3f, true, false) == ESplashAction::HideScreen);
    CHECK(lSequence.WasSkipped());
    CHECK(lSequence.Tick(0.1f, false, true) == ESplashAction::Finished);
}

TEST_CASE("SplashSequence: a screen that is not skippable plays to its end, the ones after are still skipped")
{
    SplashSequence lSequence;
    REQUIRE(lSequence.Start({ Entry("UI/Legal.opaaxui", 1.f, false), Entry("UI/B.opaaxui", 2.f) }));

    CHECK(lSequence.Tick(0.5f, true, false) == ESplashAction::None);   // pressed, but it stays
    CHECK(lSequence.WasSkipped());
    CHECK(lSequence.Tick(0.6f, false, false) == ESplashAction::HideScreen);
    CHECK(lSequence.Tick(0.1f, false, true) == ESplashAction::Finished);   // B dropped
}

TEST_CASE("SplashSequence: a press while a screen hides drops the ones after it")
{
    SplashSequence lSequence;
    REQUIRE(lSequence.Start({ Entry("UI/A.opaaxui", 1.f), Entry("UI/B.opaaxui", 1.f) }));

    CHECK(lSequence.Tick(1.f, false, false) == ESplashAction::HideScreen);
    CHECK(lSequence.Tick(0.1f, true, false) == ESplashAction::None);
    CHECK(lSequence.Tick(0.1f, false, true) == ESplashAction::Finished);
}

TEST_CASE("SplashSequence: a hide that never ends is cut after 2 seconds")
{
    SplashSequence lSequence;
    REQUIRE(lSequence.Start({ Entry("UI/A.opaaxui", 1.f), Entry("UI/B.opaaxui", 1.f) }));
    CHECK(lSequence.Tick(1.f, false, false) == ESplashAction::HideScreen);

    float lSeconds = 0.f;
    CHECK(RunUntilAction(lSequence, 240.f, 5.f, lSeconds) == ESplashAction::ShowScreen);
    CHECK(lSeconds == doctest::Approx(SplashSequence::HIDE_CAP_SECONDS).epsilon(0.01));
}

TEST_CASE("ChooseSplashSkipReason: why the splash does not play, empty when it does")
{
    const CommandLine lPlain({ OpaaxString("Bhop.exe") });
    CHECK(ChooseSplashSkipReason(lPlain, true, false, false).IsEmpty());

    CHECK(ChooseSplashSkipReason(lPlain, false, false, false) == "no screens in Engine.config Splash.Screens");
    CHECK(ChooseSplashSkipReason(CommandLine({ OpaaxString("Bhop.exe"), OpaaxString("--nosplash") }), true, false, false)
          == "--nosplash");
    CHECK(ChooseSplashSkipReason(CommandLine({ OpaaxString("Bhop.exe"), OpaaxString("--novid") }), true, false, false)
          == "--novid");
    CHECK(ChooseSplashSkipReason(CommandLine({ OpaaxString("Bhop.exe"), OpaaxString("-novid") }), true, false, false)
          == "-novid");
    CHECK(ChooseSplashSkipReason(lPlain, true, true, false) == "automation");
    CHECK(ChooseSplashSkipReason(lPlain, true, false, true) == "Splash.bSkip");

    // The program's own name is not a flag.
    CHECK(ChooseSplashSkipReason(CommandLine({ OpaaxString("-novid") }), true, false, false).IsEmpty());
}

TEST_CASE("MakeSplashEntries: Engine.config's screens in order, a bad one left out and said")
{
    nlohmann::json lJson = nlohmann::json::parse(R"({"Screens": [
        {"Screen": "UI/Splash/Studio.opaaxui"},
        {"Screen": "", "Seconds": 2},
        {"Screen": "UI/Splash/Bad.opaaxui", "Seconds": 0},
        {"Screen": "/Engine/UI/Splash/OpaaxLogo.opaaxui", "Seconds": 1.5, "bSkippable": false}
    ], "bSkip": true})");
    const SplashSettings lSettings = lJson.get<SplashSettings>();
    CHECK(lSettings.bSkip);

    TDynArray<OpaaxString>             lProblems;
    const TDynArray<SplashScreenEntry> lEntries = MakeSplashEntries(lSettings.Screens, lProblems);

    REQUIRE(lEntries.size() == 2);
    CHECK(lEntries[0].Screen == "UI/Splash/Studio.opaaxui");
    CHECK(lEntries[0].Seconds == doctest::Approx(2.f));   // the default
    CHECK(lEntries[0].bSkippable);
    CHECK(lEntries[1].Screen == "/Engine/UI/Splash/OpaaxLogo.opaaxui");
    CHECK_FALSE(lEntries[1].bSkippable);
    CHECK(lProblems.size() == 2);

    // A config without the section: no screens, not skipped.
    const SplashSettings lNone = nlohmann::json::object().get<SplashSettings>();
    CHECK(lNone.Screens.empty());
    CHECK_FALSE(lNone.bSkip);
}
