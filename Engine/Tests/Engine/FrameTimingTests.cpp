// Suite: FrameTiming (Engine/FrameTiming.h) — the engine's frame time without a platform or a renderer:
// the Time settings reach the clock (clamped), a pacing gives the frames its time and snaps deltas to its
// rate, a list of deltas snaps to nothing, no pacing and no renderer snaps to nothing, and the frame cap
// holds nothing while paced. The screen and vsync parts need a window: TestWorld/Tests/Window.json and the
// paced TestWorld runs check them.
#include <doctest.h>

#include "Engine/Config/EngineConfigData.h"
#include "Engine/FrameTiming.h"

using namespace Opaax;

namespace
{
    FramePacing Rate(const double InRate)
    {
        FramePacing lPacing;
        lPacing.Rate = InRate;
        return lPacing;
    }
}

TEST_CASE("FrameTiming: the Time settings reach the clock, the fixed rate kept in its range")
{
    FrameTiming  lTiming(1.0 / 60.0);
    TimeSettings lTime;

    lTime.FixedRate        = 120.f;
    lTime.MaxStepsPerFrame = 3;
    lTiming.ApplySettings(lTime, 0);
    CHECK(lTiming.GetClock().GetFixedDelta() == doctest::Approx(1.0 / 120.0));
    CHECK(lTiming.GetClock().GetMaxStepsPerFrame() == 3);

    lTime.FixedRate = 1.f;   // below MIN_FIXED_RATE
    lTiming.ApplySettings(lTime, 0);
    CHECK(lTiming.GetClock().GetFixedDelta() == doctest::Approx(1.0 / TimeSettings::MIN_FIXED_RATE));
}

TEST_CASE("FrameTiming: a paced rate gives the frames its time and snaps deltas to it")
{
    FrameTiming lTiming(1.0 / 60.0);
    lTiming.ApplySettings(TimeSettings{}, 0);

    // No pacing and no renderer: no vsync to snap to.
    CHECK(lTiming.GetClock().GetRefreshInterval() == 0.0);

    lTiming.SetPacing(Rate(240.0));
    CHECK(lTiming.GetPacing().IsActive());
    CHECK(lTiming.GetClock().GetRefreshInterval() == doctest::Approx(1.0 / 240.0));

    // The first frame after a restart, then whole paced frames.
    lTiming.BeginFrame(1.0);
    CHECK(lTiming.BeginFrame(1.0) == doctest::Approx(1.0 / 240.0));
    CHECK(lTiming.BeginFrame(1.0) == doctest::Approx(1.0 / 240.0));

    // A list of deltas is no screen: nothing to snap to. Back to the clock: none either.
    FramePacing lList;
    lList.Deltas = { 1.0 / 60.0, 1.0 / 30.0 };
    lTiming.SetPacing(lList);
    CHECK(lTiming.GetClock().GetRefreshInterval() == 0.0);

    lTiming.SetPacing(FramePacing{});
    CHECK_FALSE(lTiming.GetPacing().IsActive());
    CHECK(lTiming.GetClock().GetRefreshInterval() == 0.0);
}

TEST_CASE("FrameTiming: Time.bSnapToRefresh off snaps a paced rate to nothing")
{
    FrameTiming  lTiming(1.0 / 60.0);
    TimeSettings lTime;
    lTime.bSnapToRefresh = false;
    lTiming.ApplySettings(lTime, 0);

    lTiming.SetPacing(Rate(144.0));
    CHECK(lTiming.GetClock().GetRefreshInterval() == 0.0);
}

TEST_CASE("FrameTiming: a frame cap holds nothing while paced")
{
    FrameTiming lTiming(1.0 / 60.0);
    lTiming.ApplySettings(TimeSettings{}, 30);
    lTiming.SetPacing(Rate(240.0));

    lTiming.HoldFrame(true);
    CHECK(lTiming.GetLimiter().GetMaxFrameRate() == 0);
    CHECK(lTiming.GetLimiter().GetHeldRefreshes() <= 1);
}
