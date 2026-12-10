// Suite: CurveEditing (Editor/Properties/CurveEditing.h) — the keys of a curve or a gradient as the widgets
// edit them: added without changing the shape, kept in order, the last one never removed.
#include <doctest.h>

#include "Core/Color/ColorGradient.h"
#include "Editor/Properties/CurveEditing.h"

using namespace Opaax;
using namespace Opaax::Editor;

TEST_CASE("CurveEditing: a key is added in order, on the curve")
{
    FloatCurve lCurve{ { { 0.f, 0.f, EEase::Linear }, { 1.f, 10.f, EEase::Linear } } };

    CHECK(CurveEditing::AddKey(lCurve, 0.25f) == 1);
    CHECK(lCurve.Keys[1].Value == doctest::Approx(2.5f));
    CHECK(lCurve.Evaluate(0.6f) == doctest::Approx(6.f));

    CHECK(CurveEditing::AddKey(lCurve, 2.f) == 3);
    CHECK(lCurve.Keys[3].Time == 1.f);

    FloatCurve lEmpty;
    CHECK(CurveEditing::AddKey(lEmpty, 0.5f) == 0);
    CHECK(lEmpty.Keys[0].Value == 1.f);

    ColorGradient lGradient{ { { 0.f, LinearColor(0.f, 0.f, 0.f, 1.f), EEase::Linear }, { 1.f, LinearColor(), EEase::Linear } } };
    CHECK(CurveEditing::AddKey(lGradient, 0.5f) == 1);
    CHECK(lGradient.Keys[1].Value.r == doctest::Approx(0.5f));
}

TEST_CASE("CurveEditing: a key moves between its neighbours")
{
    FloatCurve lCurve{ { { 0.f, 0.f, EEase::Linear }, { 0.5f, 1.f, EEase::Linear }, { 0.8f, 0.f, EEase::Linear } } };

    CurveEditing::MoveKey(lCurve, 1, 0.95f);
    CHECK(lCurve.Keys[1].Time == 0.8f);
    CurveEditing::MoveKey(lCurve, 1, -1.f);
    CHECK(lCurve.Keys[1].Time == 0.f);
    CurveEditing::MoveKey(lCurve, 2, 3.f);
    CHECK(lCurve.Keys[2].Time == 1.f);
    CurveEditing::MoveKey(lCurve, 7, 0.5f);
    CurveEditing::MoveKey(lCurve, -1, 0.5f);

    // Out of order in the file: free to move.
    FloatCurve lMixed{ { { 0.9f, 0.f, EEase::Linear }, { 0.5f, 1.f, EEase::Linear }, { 0.1f, 0.f, EEase::Linear } } };
    CurveEditing::MoveKey(lMixed, 1, 0.3f);
    CHECK(lMixed.Keys[1].Time == 0.3f);
}

TEST_CASE("CurveEditing: the last key stays")
{
    FloatCurve lCurve{ { { 0.f, 0.f, EEase::Linear }, { 1.f, 1.f, EEase::Linear } } };
    CHECK_FALSE(CurveEditing::RemoveKey(lCurve, 5));
    CHECK(CurveEditing::RemoveKey(lCurve, 0));
    CHECK_FALSE(CurveEditing::RemoveKey(lCurve, 0));
    CHECK(lCurve.Keys.size() == 1);
}

TEST_CASE("CurveEditing: the picture spans 0, 1 and the curve, overshoots included")
{
    const FloatCurve               lCurve{ { { 0.f, -2.f, EEase::Linear }, { 1.f, 4.f, EEase::BackOut } } };
    const CurveEditing::ValueRange lRange = CurveEditing::MeasureRange(lCurve);
    CHECK(lRange.Min < -2.f);
    CHECK(lRange.Max > 4.f);

    const CurveEditing::ValueRange lFlat = CurveEditing::MeasureRange(FloatCurve{});
    CHECK(lFlat.Min < 0.f);
    CHECK(lFlat.Max > 1.f);
}
