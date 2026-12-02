// Suite: slice geometry shared by UI images and world sprites (Renderer/Textures/SliceGeometry.h).
#include "Core/Maths/Maths.h"

#include <doctest.h>

#include "Renderer/Textures/SliceGeometry.h"

using namespace Opaax;

namespace
{
    Margin Uniform(const float InAll) { return Margin{ InAll, InAll, InAll, InAll }; }

    /** The piece whose min corner is InMin, or nothing. */
    const SliceQuad* PieceAt(const TDynArray<SliceQuad>& InQuads, const Vector2F& InMin)
    {
        for (const SliceQuad& lQuad : InQuads)
        {
            const Vector2F lMin = lQuad.Min;
            if (Maths::Abs(lMin.x - InMin.x) < 0.01f && Maths::Abs(lMin.y - InMin.y) < 0.01f)
            {
                return &lQuad;
            }
        }

        return nullptr;
    }
}

TEST_CASE("SliceGeometry: a 16px border makes nine pieces whose corners keep border x scale")
{
    const Bounds2D lRect = Bounds2D::FromMinMax({ -200.f, -100.f }, { 200.f, 100.f });

    TDynArray<SliceQuad> lQuads;
    CHECK(BuildSliceQuads(lRect, Uniform(16.f), 2.f, { 64.f, 64.f }, ESliceMode::Stretch, 256, lQuads));

    REQUIRE(lQuads.size() == 9);

    const SliceQuad* lBottomLeft = PieceAt(lQuads, { -200.f, -100.f });
    REQUIRE(lBottomLeft != nullptr);
    CHECK(lBottomLeft->Bounds().Size().x == doctest::Approx(32.f));
    CHECK(lBottomLeft->Bounds().Size().y == doctest::Approx(32.f));
    CHECK(lBottomLeft->UVMax.x == doctest::Approx(0.25f));

    const SliceQuad* lCentre = PieceAt(lQuads, { -168.f, -68.f });
    REQUIRE(lCentre != nullptr);
    CHECK(lCentre->Bounds().Size().x == doctest::Approx(336.f));
    CHECK(lCentre->UVMin.x == doctest::Approx(0.25f));
    CHECK(lCentre->UVMax.x == doctest::Approx(0.75f));
}

TEST_CASE("SliceGeometry: the tile cap is a parameter, counted before anything is made")
{
    // 16px border, 32px middle tiles: 672 = 32 + 20 x 32, so 22 columns and 22 rows.
    const Bounds2D lRect = Bounds2D::FromMinMax({ 0.f, 0.f }, { 672.f, 672.f });

    TDynArray<SliceQuad> lUI;
    CHECK(BuildSliceQuads(lRect, Uniform(16.f), 1.f, { 64.f, 64.f }, ESliceMode::Tile, 1024, lUI));
    CHECK(lUI.size() == 484);

    TDynArray<SliceQuad> lWorld;
    lWorld.emplace_back();
    CHECK_FALSE(BuildSliceQuads(lRect, Uniform(16.f), 1.f, { 64.f, 64.f }, ESliceMode::Tile, 256, lWorld));
    CHECK(lWorld.size() == 1);   // nothing appended

    TDynArray<SliceQuad> lStretched;
    CHECK(BuildSliceQuads(lRect, Uniform(16.f), 1.f, { 64.f, 64.f }, ESliceMode::Stretch, 4, lStretched));
    CHECK(lStretched.size() == 9);
}

TEST_CASE("SliceGeometry: MapSliceUVsInto maps the pieces into a sheet frame")
{
    TDynArray<SliceQuad> lQuads;
    BuildSliceQuads(Bounds2D::FromMinMax({ 0.f, 0.f }, { 100.f, 100.f }), Uniform(16.f), 1.f, { 64.f, 64.f },
                    ESliceMode::Stretch, 256, lQuads);
    MapSliceUVsInto(lQuads, { 0.5f, 0.f }, { 1.f, 0.5f });

    const SliceQuad* lBottomLeft = PieceAt(lQuads, { 0.f, 0.f });
    REQUIRE(lBottomLeft != nullptr);
    CHECK(lBottomLeft->UVMin.x == doctest::Approx(0.5f));
    CHECK(lBottomLeft->UVMax.x == doctest::Approx(0.625f));
    CHECK(lBottomLeft->UVMax.y == doctest::Approx(0.125f));
}

TEST_CASE("SliceGeometry: neighbouring tiles share their edge exactly")
{
    // Tiles of 16 x 1.3 = 20.8 units: sums of them round, products from Low do not drift apart.
    const Bounds2D lRect = Bounds2D::FromMinMax({ -251.3f, -40.f }, { 251.3f, 40.f });

    TDynArray<SliceQuad> lQuads;
    REQUIRE(BuildSliceQuads(lRect, Uniform(16.f), 1.3f, { 48.f, 48.f }, ESliceMode::Tile, 1024, lQuads));

    // The bottom row, left to right.
    TDynArray<const SliceQuad*> lRow;
    for (const SliceQuad& lQuad : lQuads)
    {
        if (lQuad.Min.y == lRect.Min().y)
        {
            lRow.push_back(&lQuad);
        }
    }
    REQUIRE(lRow.size() > 20);

    for (Uint64 lIndex = 0; lIndex + 1 < lRow.size(); ++lIndex)
    {
        CHECK(lRow[lIndex]->Max.x == lRow[lIndex + 1]->Min.x);
    }
    CHECK(lRow.back()->Max.x == lRect.Max().x);
}
