// Suite: world sprites drawn sliced or tiled (SpriteComponent's DrawMode, Border, BorderScale).
#include "Core/Maths/Maths.h"

#include <doctest.h>

#include "Animation/Assets/AnimationClip.h"
#include "Renderer/Components/SpriteComponent.h"
#include "Renderer/SpriteSlicing.h"
#include "Renderer/Textures/SpriteSheet.h"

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

// =============================================================================
// Pieces in the sprite's space
// =============================================================================

namespace
{
    Margin Uniform(const float InAll) { return Margin{ InAll, InAll, InAll, InAll }; }

    SpriteComponent SlicedSprite(const Vector2F& InSize, const float InBorderScale)
    {
        SpriteComponent lSprite;
        lSprite.DrawMode    = ESpriteDrawMode::Sliced;
        lSprite.Size        = InSize;
        lSprite.BorderScale = InBorderScale;
        return lSprite;
    }

    void CheckPoint(const Vector2F& InA, const Vector2F& InB)
    {
        CHECK(InA.x == doctest::Approx(InB.x));
        CHECK(InA.y == doctest::Approx(InB.y));
    }

    bool SamePoint(const Vector2F& InA, const Vector2F& InB) { return InA.x == InB.x && InA.y == InB.y; }
}

TEST_CASE("SpriteSlicing: a Sliced sprite is nine pieces centred on 0, corners border x BorderScale")
{
    const SpriteComponent lSprite = SlicedSprite({ 200.f, 100.f }, 2.f);

    TDynArray<SliceQuad> lPieces;
    const SpritePiecesInfo lInfo = BuildSpritePieces(lSprite, { 48.f, 48.f }, Uniform(16.f), lPieces);

    CHECK(lInfo.Mode == ESpriteDrawMode::Sliced);
    CHECK(lInfo.BorderSource == ESpriteBorderSource::Frame);
    CHECK(lInfo.Pieces == 9);
    CHECK_FALSE(lInfo.bStretched);
    REQUIRE(lPieces.size() == 9);

    // Rows bottom to top, columns left to right.
    CheckPoint(lPieces[0].Min, { -100.f, -50.f });
    CheckPoint(lPieces[0].Max, { -68.f, -18.f });
    CheckPoint(lPieces[8].Min, { 68.f, 18.f });
    CheckPoint(lPieces[8].Max, { 100.f, 50.f });
    CheckPoint(lPieces[4].UVMin, { 1.f / 3.f, 1.f / 3.f });
}

TEST_CASE("SpriteSlicing: the sprite's own Border wins over the frame's")
{
    SpriteComponent lSprite = SlicedSprite({ 200.f, 100.f }, 1.f);
    lSprite.Border          = Uniform(8.f);

    TDynArray<SliceQuad> lPieces;
    const SpritePiecesInfo lInfo = BuildSpritePieces(lSprite, { 48.f, 48.f }, Uniform(16.f), lPieces);

    CHECK(lInfo.BorderSource == ESpriteBorderSource::Sprite);
    CHECK(lInfo.Border.Left == doctest::Approx(8.f));
    REQUIRE(lPieces.size() == 9);
    CheckPoint(lPieces[0].Max, { -92.f, -42.f });
}

TEST_CASE("SpriteSlicing: Simple, or Sliced without a border, is one piece over the whole sprite")
{
    TDynArray<SliceQuad> lPieces;
    const SpritePiecesInfo lNoBorder = BuildSpritePieces(SlicedSprite({ 64.f, 32.f }, 1.f), { 48.f, 48.f }, Margin{}, lPieces);

    CHECK(lNoBorder.Mode == ESpriteDrawMode::Simple);
    CHECK(lNoBorder.BorderSource == ESpriteBorderSource::None);
    REQUIRE(lPieces.size() == 1);
    CheckPoint(lPieces[0].Min, { -32.f, -16.f });
    CheckPoint(lPieces[0].UVMax, { 1.f, 1.f });

    SpriteComponent lSimple;
    lSimple.Size = { 64.f, 32.f };
    lPieces.clear();
    const SpritePiecesInfo lSimpleInfo = BuildSpritePieces(lSimple, { 48.f, 48.f }, Uniform(16.f), lPieces);

    CHECK(lSimpleInfo.Mode == ESpriteDrawMode::Simple);
    CHECK(lSimpleInfo.BorderSource == ESpriteBorderSource::Frame);   // known, not used
    CHECK(lPieces.size() == 1);
}

// =============================================================================
// Placement in the world
// =============================================================================

TEST_CASE("SpriteSlicing: a point is scaled, then rotated, then moved")
{
    const SpritePlacement lTurned = SpritePlacement::Make({ 100.f, 50.f }, Maths::DegreesToRadians(90.f), { 1.f, 1.f });
    CheckPoint(PlaceSpritePoint({ 10.f, 0.f }, lTurned), { 100.f, 60.f });

    const SpritePlacement lSquashed = SpritePlacement::Make({ 0.f, 0.f }, 0.f, { 2.f, 0.5f });
    CheckPoint(PlaceSpritePoint({ 10.f, 10.f }, lSquashed), { 20.f, 5.f });

    const SpritePlacement lMirrored = SpritePlacement::Make({ 0.f, 0.f }, 0.f, { -1.f, 1.f });
    CheckPoint(PlaceSpritePoint({ 10.f, 4.f }, lMirrored), { -10.f, 4.f });
}

TEST_CASE("SpriteSlicing: neighbouring pieces of a rotated, scaled sprite share their corners exactly")
{
    TDynArray<SliceQuad> lPieces;
    BuildSpritePieces(SlicedSprite({ 210.f, 97.f }, 1.3f), { 48.f, 48.f }, Uniform(16.f), lPieces);
    REQUIRE(lPieces.size() == 9);

    const SpritePlacement lPlacement = SpritePlacement::Make({ 13.7f, -4.1f }, Maths::DegreesToRadians(33.f), { 1.7f, -0.6f });

    for (Uint64 lRow = 0; lRow < 3; ++lRow)
    {
        for (Uint64 lColumn = 0; lColumn < 3; ++lColumn)
        {
            const QuadCorners lHere = PlaceSpritePiece(lPieces[lRow * 3 + lColumn], lPlacement);

            if (lColumn < 2)
            {
                const QuadCorners lRight = PlaceSpritePiece(lPieces[lRow * 3 + lColumn + 1], lPlacement);
                CHECK(SamePoint(lHere.BR, lRight.BL));
                CHECK(SamePoint(lHere.TR, lRight.TL));
            }

            if (lRow < 2)
            {
                const QuadCorners lAbove = PlaceSpritePiece(lPieces[(lRow + 1) * 3 + lColumn], lPlacement);
                CHECK(SamePoint(lHere.TL, lAbove.BL));
                CHECK(SamePoint(lHere.TR, lAbove.BR));
            }
        }
    }
}

TEST_CASE("SpriteSlicing: the whole sprite's corners are a plain sprite's")
{
    const Vector2F lSize{ 120.f, 40.f };
    const Vector2F lScale{ 1.5f, 2.f };
    const Vector2F lPosition{ 30.f, -20.f };
    const float    lRotation = Maths::DegreesToRadians(30.f);

    SliceQuad lWhole;
    lWhole.Min = lSize * -0.5f;
    lWhole.Max = lSize * 0.5f;
    const QuadCorners lCorners = PlaceSpritePiece(lWhole, SpritePlacement::Make(lPosition, lRotation, lScale));

    // Renderer2D's plain quad: half of Size * Scale, rotated around the centre.
    const float    lCos  = Maths::Cos(lRotation);
    const float    lSin  = Maths::Sin(lRotation);
    const Vector2F lHalf = lSize * lScale * 0.5f;
    const auto lPlain = [&](const float InX, const float InY) -> Vector2F
    {
        return { lPosition.x + lCos * InX - lSin * InY, lPosition.y + lSin * InX + lCos * InY };
    };

    CheckPoint(lCorners.BL, lPlain(-lHalf.x, -lHalf.y));
    CheckPoint(lCorners.BR, lPlain(+lHalf.x, -lHalf.y));
    CheckPoint(lCorners.TR, lPlain(+lHalf.x, +lHalf.y));
    CheckPoint(lCorners.TL, lPlain(-lHalf.x, +lHalf.y));
}

// =============================================================================
// Tiled
// =============================================================================

TEST_CASE("SpriteSlicing: a Tiled sprite repeats its edges and centre at border x BorderScale")
{
    // 48 px art, 16 px border: 16-unit tiles. 176 = 16 + 9 x 16 + 16, 80 = 16 + 3 x 16 + 16.
    SpriteComponent lSprite = SlicedSprite({ 176.f, 80.f }, 1.f);
    lSprite.DrawMode        = ESpriteDrawMode::Tiled;

    TDynArray<SliceQuad> lPieces;
    const SpritePiecesInfo lInfo = BuildSpritePieces(lSprite, { 48.f, 48.f }, Uniform(16.f), lPieces);

    CHECK(lInfo.Mode == ESpriteDrawMode::Tiled);
    CHECK(lInfo.Pieces == 55);
    CHECK_FALSE(lInfo.bStretched);
    CHECK(lPieces.size() == 55);
}

TEST_CASE("SpriteSlicing: a Tiled sprite without a border repeats the whole image, the last tiles cut")
{
    SpriteComponent lSprite = SlicedSprite({ 100.f, 50.f }, 1.f);
    lSprite.DrawMode        = ESpriteDrawMode::Tiled;

    TDynArray<SliceQuad> lPieces;
    const SpritePiecesInfo lInfo = BuildSpritePieces(lSprite, { 48.f, 48.f }, Margin{}, lPieces);

    CHECK(lInfo.Mode == ESpriteDrawMode::Tiled);
    CHECK(lInfo.BorderSource == ESpriteBorderSource::None);
    REQUIRE(lPieces.size() == 6);   // 3 columns (48, 48, 4) by 2 rows (48, 2)

    CheckPoint(lPieces[0].Max, { -2.f, 23.f });
    CheckPoint(lPieces[0].UVMax, { 1.f, 1.f });
    CheckPoint(lPieces[2].UVMax, { 4.f / 48.f, 1.f });   // cut with its UVs
}

TEST_CASE("SpriteSlicing: a Tiled sprite past 256 pieces is drawn whole and says so")
{
    SpriteComponent lSprite = SlicedSprite({ 20000.f, 80.f }, 1.f);
    lSprite.DrawMode        = ESpriteDrawMode::Tiled;

    TDynArray<SliceQuad> lPieces;
    const SpritePiecesInfo lInfo = BuildSpritePieces(lSprite, { 48.f, 48.f }, Uniform(16.f), lPieces);

    CHECK(lInfo.bStretched);
    CHECK(lInfo.Mode == ESpriteDrawMode::Simple);
    CHECK(lInfo.Pieces == 1);
    REQUIRE(lPieces.size() == 1);
    CheckPoint(lPieces[0].Min, { -10000.f, -40.f });
}

TEST_CASE("SpriteSlicing: a TileFit sprite draws whole tiles; its label round-trips")
{
    // 48 px art, 16 px border, 16-unit tiles: a 170-unit middle fits 11 tiles of 15.45.
    SpriteComponent lSprite = SlicedSprite({ 202.f, 80.f }, 1.f);
    lSprite.DrawMode        = ESpriteDrawMode::TileFit;

    TDynArray<SliceQuad> lPieces;
    const SpritePiecesInfo lInfo = BuildSpritePieces(lSprite, { 48.f, 48.f }, Uniform(16.f), lPieces);

    CHECK(lInfo.Mode == ESpriteDrawMode::TileFit);
    CHECK(lInfo.Pieces == 13 * 5);
    CHECK(lPieces[11].Max.x == 85.f);       // the last middle tile of the bottom row ends at the border
    CHECK(lPieces[11].UVMax.x == doctest::Approx(2.f / 3.f));

    const nlohmann::json lSaved = lSprite;
    CHECK(lSaved.at("DrawMode") == "TileFit");
    CHECK(lSaved.get<SpriteComponent>().DrawMode == ESpriteDrawMode::TileFit);
}

// =============================================================================
// Animated sliced sprites
// =============================================================================

namespace
{
    SpriteFrame BorderedFrame(const char* InName, const float InX, const float InBorder)
    {
        SpriteFrame lFrame;
        lFrame.Name   = OpaaxStringID(InName);
        lFrame.Offset = { InX, 0.f };
        lFrame.Size   = { 48.f, 48.f };
        lFrame.Border = Uniform(InBorder);
        return lFrame;
    }

    /** The bottom-left corner's width once the clip has played InSeconds, the frame written as the animator does. */
    float CornerAfter(SpriteComponent& InOutSprite, const SpriteSheet& InSheet, const AnimationClip& InClip, const float InSeconds)
    {
        const AnimationSample lSample = SampleClip(InClip, InSeconds);
        InOutSprite.Frame = InSheet.FindFrameIndex(InClip.Steps[lSample.Step].Frame);

        const SpriteFrame* lFrame = InSheet.FrameAt(InOutSprite.Frame);
        REQUIRE(lFrame != nullptr);

        TDynArray<SliceQuad> lPieces;
        BuildSpritePieces(InOutSprite, lFrame->Size, lFrame->Border, lPieces);
        return lPieces[0].Max.x - lPieces[0].Min.x;
    }
}

TEST_CASE("SpriteSlicing: a clip moving to a frame with another border slices with that frame's border")
{
    SpriteSheet lSheet;
    lSheet.Frames = { BorderedFrame("Thin", 0.f, 8.f), BorderedFrame("Thick", 48.f, 16.f) };

    AnimationClip lClip;
    lClip.Fps      = 1.f;
    lClip.PlayMode = EAnimPlayMode::Loop;
    lClip.Steps    = { AnimationStep{ OpaaxStringID("Thin"), {}, 1u }, AnimationStep{ OpaaxStringID("Thick"), {}, 1u } };

    SpriteComponent lSprite = SlicedSprite({ 200.f, 100.f }, 2.f);

    CHECK(CornerAfter(lSprite, lSheet, lClip, 0.5f) == doctest::Approx(16.f));
    CHECK(CornerAfter(lSprite, lSheet, lClip, 1.5f) == doctest::Approx(32.f));

    // The sprite's own border holds through every frame.
    lSprite.Border = Uniform(4.f);
    CHECK(CornerAfter(lSprite, lSheet, lClip, 0.5f) == doctest::Approx(8.f));
    CHECK(CornerAfter(lSprite, lSheet, lClip, 1.5f) == doctest::Approx(8.f));
}

// =============================================================================
// Said for a person
// =============================================================================

TEST_CASE("SpriteSlicing: DescribeSpritePieces says the mode, the border's source and the pieces")
{
    SpritePiecesInfo lInfo;
    lInfo.Mode         = ESpriteDrawMode::Sliced;
    lInfo.BorderSource = ESpriteBorderSource::Frame;
    lInfo.Border       = Uniform(16.f);
    lInfo.Pieces       = 9;
    CHECK(DescribeSpritePieces(lInfo, ESpriteDrawMode::Sliced, 3) == "Sliced: frame 3's border L16 R16 B16 T16, 9 pieces");

    lInfo.BorderSource = ESpriteBorderSource::Sprite;
    lInfo.Border       = Margin{ 8.f, 8.f, 4.f, 4.f };
    CHECK(DescribeSpritePieces(lInfo, ESpriteDrawMode::Sliced, 3) == "Sliced: own border L8 R8 B4 T4, 9 pieces");

    SpritePiecesInfo lWhole;
    CHECK(DescribeSpritePieces(lWhole, ESpriteDrawMode::Sliced, -1) == "Sliced: no border, drawn whole");
    CHECK(DescribeSpritePieces(lWhole, ESpriteDrawMode::Simple, -1) == "Simple: drawn whole");

    lWhole.bStretched = true;
    CHECK(DescribeSpritePieces(lWhole, ESpriteDrawMode::Tiled, 0) == "Tiled: past 256 tiles, drawn stretched");
}
