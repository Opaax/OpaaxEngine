// Suite: world sprites drawn sliced or tiled (SpriteComponent's DrawMode, Border, BorderScale).
#include <doctest.h>

#include "Renderer/Components/SpriteComponent.h"

using namespace Opaax;

// =============================================================================
// Saved fields
// =============================================================================

TEST_CASE("SpriteComponent: a save without the slice fields loads Simple, scale 1, no border")
{
    const nlohmann::json lSaved = nlohmann::json::parse(R"({ "Size": { "x": 64.0, "y": 32.0 }, "Frame": 2 })");

    const SpriteComponent lSprite = lSaved.get<SpriteComponent>();

    CHECK(lSprite.DrawMode == ESpriteDrawMode::Simple);
    CHECK(lSprite.BorderScale == doctest::Approx(1.f));
    CHECK(lSprite.Border.IsZero());
    CHECK(lSprite.Size.x == doctest::Approx(64.f));
    CHECK(lSprite.Frame == 2);
}

TEST_CASE("SpriteComponent: a Sliced sprite is saved by its label and loads back")
{
    SpriteComponent lSprite;
    lSprite.DrawMode    = ESpriteDrawMode::Sliced;
    lSprite.BorderScale = 2.f;
    lSprite.Border      = Margin{ 8.f, 8.f, 4.f, 4.f };

    const nlohmann::json lSaved = lSprite;
    CHECK(lSaved.at("DrawMode") == "Sliced");

    const SpriteComponent lLoaded = lSaved.get<SpriteComponent>();
    CHECK(lLoaded.DrawMode == ESpriteDrawMode::Sliced);
    CHECK(lLoaded.BorderScale == doctest::Approx(2.f));
    CHECK(lLoaded.Border.Left == doctest::Approx(8.f));
    CHECK(lLoaded.Border.Top == doctest::Approx(4.f));
}
