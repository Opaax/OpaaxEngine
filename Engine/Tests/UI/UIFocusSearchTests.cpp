// Suite: UIFocusSearch (UI/Navigation/UIFocusSearch.h) — which rect a direction goes to: the ones in
// line first, then the nearest, then the best centred. Pure.
#include <doctest.h>

#include "UI/Navigation/UIFocusSearch.h"

using namespace Opaax;

namespace
{
    constexpr EUINavAction DIRECTIONS[] = { EUINavAction::Up, EUINavAction::Down, EUINavAction::Left, EUINavAction::Right };

    Bounds2D Box(const float InX, const float InY, const float InWidth = 100.f, const float InHeight = 40.f)
    {
        return Bounds2D::FromCenterSize({ InX, InY }, { InWidth, InHeight });
    }
}

TEST_CASE("UIFocusSearch: a column goes to the next one up and down, and nowhere sideways")
{
    const Bounds2D            lFrom   = Box(0.f, 0.f);
    const TDynArray<Bounds2D> lOthers = { Box(0.f, 100.f), Box(0.f, 50.f), Box(0.f, -50.f), Box(0.f, -100.f) };

    CHECK(UIFocusSearch::FindNearest(lFrom, lOthers, EUINavAction::Up) == TOptional<Uint64>(1u));
    CHECK(UIFocusSearch::FindNearest(lFrom, lOthers, EUINavAction::Down) == TOptional<Uint64>(2u));
    CHECK_FALSE(UIFocusSearch::FindNearest(lFrom, lOthers, EUINavAction::Left).has_value());
    CHECK_FALSE(UIFocusSearch::FindNearest(lFrom, lOthers, EUINavAction::Right).has_value());
}

TEST_CASE("UIFocusSearch: one in line wins over a nearer one that is not")
{
    const TDynArray<Bounds2D> lOthers = { Box(110.f, -50.f), Box(0.f, -200.f) };
    CHECK(UIFocusSearch::FindNearest(Box(0.f, 0.f), lOthers, EUINavAction::Down) == TOptional<Uint64>(1u));
}

TEST_CASE("UIFocusSearch: with nothing in line, the nearest that way")
{
    const TDynArray<Bounds2D> lOthers = { Box(400.f, -60.f), Box(150.f, -60.f), Box(-150.f, 60.f) };
    CHECK(UIFocusSearch::FindNearest(Box(0.f, 0.f), lOthers, EUINavAction::Down) == TOptional<Uint64>(1u));
}

TEST_CASE("UIFocusSearch: from a wide one, the best centred of a row")
{
    const TDynArray<Bounds2D> lRow = { Box(-150.f, -60.f), Box(10.f, -60.f), Box(150.f, -60.f) };
    CHECK(UIFocusSearch::FindNearest(Box(0.f, 0.f, 500.f), lRow, EUINavAction::Down) == TOptional<Uint64>(1u));
}

TEST_CASE("UIFocusSearch: two of a row that are not quite level are beside each other, not below")
{
    const TDynArray<Bounds2D> lBeside = { Box(120.f, -6.f) };
    CHECK_FALSE(UIFocusSearch::FindNearest(Box(0.f, 0.f), lBeside, EUINavAction::Down).has_value());
    CHECK(UIFocusSearch::FindNearest(Box(0.f, 0.f), lBeside, EUINavAction::Right) == TOptional<Uint64>(0u));
}

TEST_CASE("UIFocusSearch: nothing to go to, and one at the same place")
{
    for (const EUINavAction lDirection : DIRECTIONS)
    {
        CAPTURE(ToString(lDirection));
        CHECK_FALSE(UIFocusSearch::FindNearest(Box(0.f, 0.f), {}, lDirection).has_value());
        CHECK_FALSE(UIFocusSearch::FindNearest(Box(0.f, 0.f), { Box(0.f, 0.f) }, lDirection).has_value());
    }
}
