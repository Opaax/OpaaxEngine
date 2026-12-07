// Suite: CursorTypes. The window's cursor mode for each wish, and the picture's checks.
#include <doctest.h>

#include "Core/String/OpaaxString.hpp"
#include "Platform/Window/CursorTypes.h"
#include "FakeWindow.h"

using namespace Opaax;

TEST_CASE("CursorTypes: one GLFW-like mode for each pair of wishes")
{
    CHECK(ResolveCursorMode(true, false) == CursorModeChoice{ ECursorMode::Normal, false });
    CHECK(ResolveCursorMode(false, false) == CursorModeChoice{ ECursorMode::Hidden, false });
    CHECK(ResolveCursorMode(true, true) == CursorModeChoice{ ECursorMode::Captured, false });

    // Hidden and held: held, with a blank picture.
    CHECK(ResolveCursorMode(false, true) == CursorModeChoice{ ECursorMode::Captured, true });
}

TEST_CASE("CursorTypes: a picture is valid when its pixels fill its size")
{
    CursorImage lImage;
    CHECK_FALSE(lImage.IsValid());

    lImage.Width  = 2;
    lImage.Height = 3;
    lImage.Rgba.resize(2u * 3u * 4u);
    CHECK(lImage.IsValid());

    lImage.Rgba.pop_back();
    CHECK_FALSE(lImage.IsValid());
}

TEST_CASE("FakeWindow: records the cursor calls it gets")
{
    Tests::FakeWindow lWindow;
    Window&           lAsWindow = lWindow;

    lAsWindow.SetStandardCursor(ECursorShape::Hand);
    lAsWindow.SetCursorVisible(false);
    lAsWindow.SetCursorConfined(true);

    CHECK(lWindow.Shape == ECursorShape::Hand);
    CHECK_FALSE(lAsWindow.IsCursorVisible());
    CHECK(lAsWindow.IsCursorConfined());
    CHECK(lWindow.TotalCalls() == 3);

    lAsWindow.ResetCursor();
    CHECK(lWindow.Shape == ECursorShape::None);
}

TEST_CASE("CursorTypes: shape names")
{
    CHECK(OpaaxString(ToString(ECursorShape::None)) == "None");
    CHECK(OpaaxString(ToString(ECursorShape::Hand)) == "Hand");
    CHECK(OpaaxString(ToString(ECursorShape::Crosshair)) == "Crosshair");
}
