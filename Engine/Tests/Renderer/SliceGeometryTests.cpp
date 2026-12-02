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

TEST_CASE("SliceGeometry: TileFit fits the nearest whole number of tiles, each showing its whole source")
{
    // 64 px image, 16 px border: 32-unit middle tiles. The rect's middle is its width - 32.
    const auto lColumns = [](const float InMiddle)
    {
        TDynArray<SliceQuad> lQuads;
        BuildSliceQuads(Bounds2D::FromMinMax({ 0.f, 0.f }, { InMiddle + 32.f, 64.f }), Uniform(16.f), 1.f,
                        { 64.f, 64.f }, ESliceMode::TileFit, 256, lQuads);

        TDynArray<SliceQuad> lMiddle;   // the middle row's middle tiles
        for (const SliceQuad& lQuad : lQuads)
        {
            if (lQuad.Min.y == 16.f && lQuad.Min.x >= 16.f && lQuad.Max.x <= InMiddle + 16.f)
            {
                lMiddle.push_back(lQuad);
            }
        }
        return lMiddle;
    };

    const TDynArray<SliceQuad> l100 = lColumns(100.f);
    REQUIRE(l100.size() == 3);
    CHECK(l100[0].Bounds().Size().x == doctest::Approx(100.f / 3.f));
    CHECK(l100[2].Max.x == 116.f);   // the last one ends on the edge
    for (const SliceQuad& lTile : l100)
    {
        CHECK(lTile.UVMin.x == doctest::Approx(0.25f));
        CHECK(lTile.UVMax.x == doctest::Approx(0.75f));
    }

    const TDynArray<SliceQuad> l112 = lColumns(112.f);   // 3.5 rounds up
    REQUIRE(l112.size() == 4);
    CHECK(l112[0].Bounds().Size().x == doctest::Approx(28.f));

    const TDynArray<SliceQuad> l10 = lColumns(10.f);     // never fewer than one
    REQUIRE(l10.size() == 1);
    CHECK(l10[0].Bounds().Size().x == doctest::Approx(10.f));
}

TEST_CASE("SliceGeometry: TileFit's corners are Stretch's")
{
    const Bounds2D lRect = Bounds2D::FromMinMax({ 0.f, 0.f }, { 150.f, 90.f });

    TDynArray<SliceQuad> lFit, lStretch;
    BuildSliceQuads(lRect, Uniform(16.f), 1.5f, { 64.f, 64.f }, ESliceMode::TileFit, 256, lFit);
    BuildSliceQuads(lRect, Uniform(16.f), 1.5f, { 64.f, 64.f }, ESliceMode::Stretch, 256, lStretch);

    const SliceQuad* lFitCorner     = PieceAt(lFit, { 126.f, 66.f });
    const SliceQuad* lStretchCorner = PieceAt(lStretch, { 126.f, 66.f });
    REQUIRE(lFitCorner != nullptr);
    REQUIRE(lStretchCorner != nullptr);
    CHECK(lFitCorner->Max.x == lStretchCorner->Max.x);
    CHECK(lFitCorner->UVMin.x == lStretchCorner->UVMin.x);
    CHECK(lFitCorner->UVMax.y == lStretchCorner->UVMax.y);
}
