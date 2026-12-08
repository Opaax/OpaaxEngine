// Suite: the cursor — a UICursor's picture decoded top row first, its size on screen, the asset's file,
// and the controller that puts a cursor on a window (a FakeWindow recording the calls).
#include <doctest.h>

#include "../Platform/FakeWindow.h"
#include "../TestTempDir.h"

#include "Application/Services/IPaths.h"
#include "Core/IO/FileIO.h"
#include "Core/Image/ImageResize.h"
#include "Core/Image/PngWriter.h"
#include "Object/ObjectClassRegistry.h"
#include "Renderer/Textures/ImageDecode.h"
#include "Resources/Asset/AssetFile.h"
#include "UI/Cursor/CursorController.h"
#include "UI/Cursor/CursorImageBuild.h"
#include "UI/Cursor/UICursor.h"
#include "UI/Cursor/WidgetCursor.h"
#include "UI/UICanvasFile.h"
#include "UI/Widgets/UIButton.h"
#include "UI/Widgets/UIPanel.h"

using namespace Opaax;

namespace
{
    struct CursorClasses final : ObjectClassRegistry
    {
        CursorClasses() { Register<UICursor>(); }
    };

    /** Asset paths under one folder: the only answer a cursor's picture needs. */
    class FolderPaths final : public IPaths
    {
    public:
        explicit FolderPaths(OpaaxString InAssets) : m_Assets(Move(InAssets)) {}

        OpaaxString AssetToAbsolute(const OpaaxString& InRel) const override
        {
            return OpaaxString::Format("{}/{}", m_Assets.CStr(), InRel.CStr());
        }

        void        LogPaths() const override {}
        OpaaxString WorkspaceRoot() const override { return OpaaxString(); }
        OpaaxString EngineRoot() const override { return OpaaxString(); }
        OpaaxString ProjectRoot() const override { return OpaaxString(); }
        OpaaxString ProjectFile() const override { return OpaaxString(); }
        OpaaxString AssetsDir() const override { return m_Assets; }
        OpaaxString ConfigsDir() const override { return OpaaxString(); }
        OpaaxString SourceDir() const override { return OpaaxString(); }
        OpaaxString SaveDir() const override { return OpaaxString(); }
        OpaaxString TempDir() const override { return OpaaxString(); }
        OpaaxString EngineToAbsolute(const OpaaxString&) const override { return OpaaxString(); }
        OpaaxString ProjectToAbsolute(const OpaaxString&) const override { return OpaaxString(); }
        OpaaxString AbsoluteToAsset(const OpaaxString&) const override { return OpaaxString(); }

    private:
        OpaaxString m_Assets;
    };

    /** A 2x2 picture, top row red then green, bottom row blue then white, all opaque. */
    TDynArray<Uint8> TwoByTwo()
    {
        return { 255, 0, 0, 255,  0, 255, 0, 255,
                 0, 0, 255, 255,  255, 255, 255, 255 };
    }

    /** A solid opaque picture of InWidth x InHeight. */
    DecodedImage Solid(const Uint32 InWidth, const Uint32 InHeight)
    {
        DecodedImage lImage;
        lImage.Width  = InWidth;
        lImage.Height = InHeight;
        lImage.Rgba.assign(static_cast<size_t>(InWidth) * InHeight * 4u, 200u);
        return lImage;
    }
}

// =============================================================================
// Pixels
// =============================================================================
TEST_CASE("Cursor: a picture decodes to RGBA, top row first")
{
    const TDynArray<Uint8> lPixels = TwoByTwo();
    const TDynArray<Uint8> lPng    = PngWriter::Encode(2u, 2u, 4u, lPixels.data());
    REQUIRE_FALSE(lPng.empty());

    DecodedImage lImage;
    REQUIRE(DecodeImageRgba(lPng, lImage));
    CHECK(lImage.Width == 2u);
    CHECK(lImage.Height == 2u);
    CHECK(lImage.Rgba == lPixels);   // red first: the top row, as GLFW wants it

    // RGB files come out with an opaque alpha.
    const TDynArray<Uint8> lRgb    = { 10, 20, 30 };
    const TDynArray<Uint8> lRgbPng = PngWriter::Encode(1u, 1u, 3u, lRgb.data());
    REQUIRE(DecodeImageRgba(lRgbPng, lImage));
    CHECK(lImage.Rgba == TDynArray<Uint8>{ 10, 20, 30, 255 });

    CHECK_FALSE(DecodeImageRgba(TDynArray<Uint8>{ 1, 2, 3 }, lImage));
    CHECK(lImage.IsEmpty());
}

TEST_CASE("Cursor: resizing keeps the rows' order and never bleeds a transparent colour")
{
    // Twice as big: each texel becomes a 2x2 block at the corners.
    const TDynArray<Uint8> lBig = ResizeRgba(TwoByTwo(), 2u, 2u, 4u, 4u);
    REQUIRE(lBig.size() == 4u * 4u * 4u);
    CHECK(lBig[0] == 255);                     // top-left still red
    CHECK(lBig[1] == 0);
    CHECK(lBig[(3u * 4u + 3u) * 4u] == 255);   // bottom-right still white
    CHECK(lBig[(3u * 4u + 0u) * 4u + 2u] == 255);   // bottom-left still blue

    // Half a red-opaque, transparent-green pair: red at half alpha, no green.
    const TDynArray<Uint8> lPair  = { 255, 0, 0, 255,  0, 255, 0, 0 };
    const TDynArray<Uint8> lSmall = ResizeRgba(lPair, 2u, 1u, 1u, 1u);
    REQUIRE(lSmall.size() == 4u);
    CHECK(lSmall[0] == 255);
    CHECK(lSmall[1] == 0);
    CHECK(lSmall[3] == 128);

    CHECK(ResizeRgba(lPair, 3u, 1u, 1u, 1u).empty());   // the pixels do not fill 3x1
}

TEST_CASE("Cursor: its height on screen follows the window's height over the UI's")
{
    CHECK(CursorPixelHeight(32.f, 1080u, 1080.f) == 32);
    CHECK(CursorPixelHeight(32.f, 2160u, 1080.f) == 64);   // 4K: not tiny
    CHECK(CursorPixelHeight(32.f, 720u, 1080.f) == 21);
    CHECK(CursorPixelHeight(32.f, 0u, 1080.f) == 32);      // a minimized window
    CHECK(CursorPixelHeight(1000.f, 2160u, 1080.f) == MAX_CURSOR_PIXELS);
    CHECK(CursorPixelHeight(0.f, 1080u, 1080.f) == 1);
}

TEST_CASE("Cursor: the picture is scaled with its hot spot, and each size is its own key")
{
    const DecodedImage lPixels = Solid(16u, 32u);

    // The hot spot is a fraction of the picture: a quarter across, a quarter down.
    const CursorImage lAt1080 = BuildCursorImage(lPixels, { 0.25f, 0.25f }, 32.f, 1080u, 1080.f, 7u);
    CHECK(lAt1080.IsValid());
    CHECK(lAt1080.Width == 16);
    CHECK(lAt1080.Height == 32);
    CHECK(lAt1080.HotX == 4);
    CHECK(lAt1080.HotY == 8);

    const CursorImage lAt2160 = BuildCursorImage(lPixels, { 0.25f, 0.25f }, 32.f, 2160u, 1080.f, 7u);
    CHECK(lAt2160.Width == 32);
    CHECK(lAt2160.Height == 64);
    CHECK(lAt2160.HotX == 8);
    CHECK(lAt2160.HotY == 16);
    CHECK(lAt2160.Key != lAt1080.Key);

    // The centre, and the far corner kept on the last texel.
    const CursorImage lCentre = BuildCursorImage(lPixels, { 0.5f, 0.5f }, 32.f, 1080u, 1080.f, 7u);
    CHECK(lCentre.HotX == 8);
    CHECK(lCentre.HotY == 16);
    const CursorImage lCorner = BuildCursorImage(lPixels, { 1.f, 1.f }, 32.f, 1080u, 1080.f, 7u);
    CHECK(lCorner.HotX == 15);
    CHECK(lCorner.HotY == 31);

    CHECK_FALSE(BuildCursorImage(DecodedImage{}, { 0.f, 0.f }, 32.f, 1080u, 1080.f, 7u).IsValid());
}

// =============================================================================
// The asset
// =============================================================================
TEST_CASE("Cursor: the asset round-trips; a file missing keys keeps the defaults")
{
    const TestTempDir   lDir("cursorRoundTrip");
    const CursorClasses lClasses;
    const OpaaxString   lPath = lDir.Sub("Chalk.opaaxasset");

    UICursor lSaved;
    lSaved.Image.Path = OpaaxString("Cursors/Chalk.png");
    lSaved.HotSpot    = { 0.1f, 0.9f };
    lSaved.Size       = 40.f;
    REQUIRE(AssetFile::Save(lPath, lSaved));

    const TStrongObjectPtr<Asset> lAsset  = AssetFile::LoadAsset(lPath, lClasses);
    const UICursor*               lLoaded = Cast<UICursor>(lAsset.Get());
    REQUIRE(lLoaded != nullptr);
    CHECK(lLoaded->Image.Path == "Cursors/Chalk.png");
    CHECK(lLoaded->HotSpot.y == doctest::Approx(0.9f));
    CHECK(lLoaded->Size == doctest::Approx(40.f));
    CHECK(AssetFile::Serialize(*lLoaded) == AssetFile::Serialize(lSaved));

    const OpaaxString lPartial = lDir.Sub("Partial.opaaxasset");
    REQUIRE(FileIO::WriteAllText(lPartial, OpaaxString(R"({ "Class": "UICursor", "Properties": { "Size": 24.0 } })")));
    const TStrongObjectPtr<Asset> lPartialAsset = AssetFile::LoadAsset(lPartial, lClasses);
    const UICursor*               lPartialCursor = Cast<UICursor>(lPartialAsset.Get());
    REQUIRE(lPartialCursor != nullptr);
    CHECK(lPartialCursor->Image.IsEmpty());
    CHECK(lPartialCursor->HotSpot.x == doctest::Approx(0.f));
    CHECK(lPartialCursor->Size == doctest::Approx(24.f));
}

TEST_CASE("Cursor: the asset keeps its own pixels, read again when the picture changes")
{
    const TestTempDir lDir("cursorPixels");
    const FolderPaths lPaths(lDir.Path());

    const TDynArray<Uint8> lPixels = TwoByTwo();
    REQUIRE(PngWriter::Write(lDir.Sub("A.png"), 2u, 2u, 4u, lPixels.data()));

    UICursor lCursor;
    CHECK(lCursor.GetPixels(lPaths) == nullptr);   // no picture

    lCursor.Image.Path = OpaaxString("A.png");
    const DecodedImage* lRead = lCursor.GetPixels(lPaths);
    REQUIRE(lRead != nullptr);
    CHECK(lRead->Rgba == lPixels);
    CHECK(lCursor.GetPixels(lPaths) == lRead);   // kept

    lCursor.Image.Path = OpaaxString("Missing.png");
    CHECK(lCursor.GetPixels(lPaths) == nullptr);

    lCursor.Size    = 0.f;
    lCursor.HotSpot = { -2.f, 5.f };
    lCursor.PostEditChange();
    CHECK(lCursor.Size == doctest::Approx(1.f));
    CHECK(lCursor.HotSpot.x == doctest::Approx(0.f));
    CHECK(lCursor.HotSpot.y == doctest::Approx(1.f));
}

TEST_CASE("Cursor: a choice is set by a shape or an asset")
{
    CursorChoice lChoice;
    CHECK_FALSE(lChoice.IsSet());

    lChoice.Shape = ECursorShape::Hand;
    CHECK(lChoice.IsSet());

    lChoice = CursorChoice{};
    lChoice.Asset.Path = OpaaxString("Cursors/Chalk.opaaxasset");
    CHECK(lChoice.IsSet());

    // Saved by name, read back; a missing key keeps the default.
    const nlohmann::json lJson   = lChoice;
    const CursorChoice   lLoaded = nlohmann::json::parse(R"({ "Shape": "Crosshair" })").get<CursorChoice>();
    CHECK(lJson.at("Asset") == "Cursors/Chalk.opaaxasset");
    CHECK(lLoaded.Shape == ECursorShape::Crosshair);
    CHECK(lLoaded.Asset.IsEmpty());
}

// =============================================================================
// The controller
// =============================================================================
TEST_CASE("Cursor: the controller puts a picture on the window and reads it back")
{
    Tests::FakeWindow lWindow;
    CursorController  lController;
    lController.Attach(&lWindow, true);

    const DecodedImage lPixels = Solid(16u, 32u);
    CursorWish         lWish;
    lWish.Pixels    = &lPixels;
    lWish.PictureId = 1u;
    lWish.HotSpot   = { 0.125f, 0.125f };
    lWish.Size      = 32.f;

    lController.Apply(lWish, 1080.f);
    REQUIRE(lWindow.bImage);
    CHECK(lWindow.LastImage.Height == 32);
    CHECK(lWindow.LastImage.HotY == 4);
    CHECK(lWindow.CursorCalls == 1);

    // Nothing changed: nothing asked.
    lController.Apply(lWish, 1080.f);
    CHECK(lWindow.TotalCalls() == 1);

    // A taller window: made again at its size.
    lWindow.Height = 2160u;
    lController.Apply(lWish, 1080.f);
    CHECK(lWindow.CursorCalls == 2);
    CHECK(lWindow.LastImage.Height == 64);
    CHECK(lWindow.LastImage.HotY == 8);
}

TEST_CASE("Cursor: the controller shows an OS shape, then goes back to the default")
{
    Tests::FakeWindow lWindow;
    CursorController  lController;
    lController.Attach(&lWindow, true);

    // The default on a fresh window: nothing to ask.
    lController.Apply(CursorWish{}, 1080.f);
    CHECK(lWindow.TotalCalls() == 0);

    CursorWish lHand;
    lHand.Shape = ECursorShape::Hand;
    lController.Apply(lHand, 1080.f);
    CHECK(lWindow.Shape == ECursorShape::Hand);
    CHECK_FALSE(lWindow.bImage);

    const DecodedImage lPixels = Solid(8u, 8u);
    CursorWish         lPicture;
    lPicture.Pixels    = &lPixels;
    lPicture.PictureId = 2u;
    lController.Apply(lPicture, 1080.f);
    CHECK(lWindow.bImage);

    lController.Apply(CursorWish{}, 1080.f);
    CHECK_FALSE(lWindow.bImage);
    CHECK(lWindow.Shape == ECursorShape::None);
    CHECK(lWindow.CursorCalls == 3);
}

TEST_CASE("Cursor: a controller that does not apply never calls its window")
{
    Tests::FakeWindow lWindow;
    CursorController  lController;
    lController.Attach(&lWindow, false);   // the editor's window

    CursorWish lWish;
    lWish.Shape     = ECursorShape::Crosshair;
    lWish.bVisible  = false;
    lWish.bConfined = true;
    lController.Apply(lWish, 1080.f);
    lController.Release();

    CHECK_FALSE(lController.IsApplying());
    CHECK(lWindow.TotalCalls() == 0);
}

TEST_CASE("Cursor: released, the window is given back as it was")
{
    Tests::FakeWindow lWindow;
    CursorController  lController;
    lController.Attach(&lWindow, true);

    CursorWish lWish;
    lWish.Shape     = ECursorShape::Text;
    lWish.bVisible  = false;
    lWish.bConfined = true;
    lController.Apply(lWish, 1080.f);
    CHECK_FALSE(lWindow.bVisible);
    CHECK(lWindow.bConfined);

    lController.Release();
    CHECK(lWindow.Shape == ECursorShape::None);
    CHECK(lWindow.bVisible);
    CHECK_FALSE(lWindow.bConfined);
}

// =============================================================================
// A cursor per widget
// =============================================================================
TEST_CASE("Cursor: a widget's cursor over it, its parent's over an unset child, none elsewhere")
{
    auto       lRoot  = NewObject<UIPanel>();
    UIWidget*  lMenu  = lRoot->AddChild(NewObject<UIPanel>());
    UIWidget*  lChalk = lMenu->AddChild(NewObject<UIButton>());
    UIWidget*  lLabel = lChalk->AddChild(NewObject<UIPanel>());
    UIWidget*  lOther = lRoot->AddChild(NewObject<UIPanel>());

    lMenu->Cursor.Shape        = ECursorShape::Hand;
    lChalk->Cursor.Asset.Path  = OpaaxString("Cursors/Chalk.opaaxasset");

    // Its own.
    const CursorChoice* lOver = ResolveWidgetCursor(nullptr, lChalk);
    REQUIRE(lOver != nullptr);
    CHECK(lOver->Asset.Path == "Cursors/Chalk.opaaxasset");

    // An unset child: the nearest parent that sets one.
    CHECK(ResolveWidgetCursor(nullptr, lLabel) == &lChalk->Cursor);

    lChalk->Cursor = CursorChoice{};
    CHECK(ResolveWidgetCursor(nullptr, lLabel) == &lMenu->Cursor);

    // Nothing sets one: the game's cursor shows.
    CHECK(ResolveWidgetCursor(nullptr, lOther) == nullptr);
    CHECK(ResolveWidgetCursor(nullptr, nullptr) == nullptr);

    // A pressed widget keeps its cursor while the pointer is over another (a drag).
    CHECK(ResolveWidgetCursor(lLabel, lOther) == &lMenu->Cursor);
}

TEST_CASE("Cursor: a widget's cursor is saved in its canvas; an older canvas loads unset")
{
    struct Classes final : ObjectClassRegistry
    {
        Classes() { Register<UIWidget>(); Register<UIPanel>(); }
    };
    const Classes lClasses;

    UICanvasFile::UICanvasDoc lDoc;
    lDoc.Root = NewObject<UIPanel>();
    UIWidget* const lPanel = lDoc.Root->AddChild(NewObject<UIPanel>());
    lPanel->Cursor.Shape = ECursorShape::Crosshair;

    UICanvasFile::UICanvasDoc lBack;
    REQUIRE(UICanvasFile::Deserialize(UICanvasFile::Serialize(lDoc), lClasses, lBack));
    REQUIRE(lBack.Root->GetChildren().size() == 1u);
    CHECK(lBack.Root->GetChildren()[0]->Cursor.Shape == ECursorShape::Crosshair);
    CHECK_FALSE(lBack.Root->Cursor.IsSet());

    UICanvasFile::UICanvasDoc lOld;
    REQUIRE(UICanvasFile::Deserialize(OpaaxString(R"({ "ReferenceHeight": 1080.0,
        "Root": { "Type": "UIPanel", "Children": [ { "Type": "UIPanel", "Name": "Old" } ] } })"), lClasses, lOld));
    REQUIRE(lOld.Root->GetChildren().size() == 1u);
    CHECK_FALSE(lOld.Root->GetChildren()[0]->Cursor.IsSet());
}