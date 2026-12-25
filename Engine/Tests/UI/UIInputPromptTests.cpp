// Suite: prompts in the UI (UI/Prompts, UIInputTextModifier, UIActionIcon) — an action's keys in a text
// and as pictures, built again when the device or the keys change; and the game's own prompts, from its
// mapping and the menus' keys.
#include <doctest.h>

#include "../Input/InputTestGame.h"

#include "Core/String/CString.h"
#include "Input/Config_Input.h"
#include "Input/Mapping/InputContextContent.h"
#include "Input/Prompts/InputIconSet.h"
#include "RHI/Texture.h"
#include "UI/Modifiers/UIInputTextModifier.h"
#include "UI/Navigation/UINavigator.h"
#include "UI/Prompts/GameInputPrompts.h"
#include "UI/UIAssetProvider.h"
#include "UI/UICanvas.h"
#include "UI/Widgets/UIActionIcon.h"
#include "UI/Widgets/UIText.h"

using namespace Opaax;
using namespace InputTesting;

namespace
{
    constexpr const char* ICONS_PATH = "UI/Icons.opaaxasset";
    constexpr const char* SHEET_PATH = "UI/IconSheet.opaaxasset";

    /** Prompts set by the test: Jump is known, with the keys given. */
    class StubPrompts final : public IUIInputPrompts
    {
    public:
        InputPrompt Jump{ { { OpaaxString("Space"), EKeyCode::Space } }, OpaaxString("Space") };
        OpaaxString IconSet;
        Uint64      Revision = 1;

        TOptional<InputPrompt> FindPrompt(const OpaaxStringID InAction) const override
        {
            return InAction == OPAAX_ID("Jump") ? TOptional<InputPrompt>(Jump) : NullOpt;
        }
        OpaaxString GetIconSetPath() const override { return IconSet; }
        Uint64      GetRevision() override { return Revision; }
    };

    class FakeTexture final : public ITexture2D
    {
    public:
        void   Bind(Uint32) const override {}
        void   Unbind()     const override {}
        Uint32 GetWidth()      const noexcept override { return 256u; }
        Uint32 GetHeight()     const noexcept override { return 64u; }
        Uint32 GetRendererID() const noexcept override { return 7u; }
        bool   IsLoaded()      const noexcept override { return true; }
    };

    /** An icon set with a picture for Space (128 x 64) and for E (64 x 64), and its sheet. */
    class StubAssets final : public IUIAssetProvider
    {
    public:
        FakeTexture  Atlas;
        InputIconSet Icons;
        SpriteSheet  Sheet;
        bool         bSheetReady = true;

        StubAssets()
        {
            Sheet.Frames.resize(2);
            Sheet.Frames[0].Name = OPAAX_ID("Space");
            Sheet.Frames[0].Size = { 128.f, 64.f };
            Sheet.Frames[1].Name = OPAAX_ID("E");
            Sheet.Frames[1].Size = { 64.f, 64.f };

            Icons.Sheet.Path = SHEET_PATH;
            Icons.Icons      = { { EKeyCode::Space, OPAAX_ID("Space") }, { EKeyCode::E, OPAAX_ID("E") },
                                 { EKeyCode::F, OPAAX_ID("NotInTheSheet") } };
        }

        FontFaceView ResolveFace(const char*) override { return FontFaceView{}; }
        ITexture2D*  ResolveTexture(const char*) override { return nullptr; }

        UISheetFrameView ResolveSheetFrame(const char*, const Int32 InFrame) override
        {
            UISheetFrameView lView;
            if (bSheetReady && InFrame >= 0 && InFrame < static_cast<Int32>(Sheet.Frames.size()))
            {
                lView.Texture = &Atlas;
                lView.SizePx  = Sheet.Frames[static_cast<Uint64>(InFrame)].Size;
            }
            return lView;
        }

        const Asset* ResolveAsset(const char* InPath) override
        {
            if (CString::Equals(InPath, ICONS_PATH)) { return &Icons; }
            return CString::Equals(InPath, SHEET_PATH) ? &Sheet : nullptr;
        }
    };

    struct PromptFixture
    {
        StubPrompts Prompts;
        StubAssets  Assets;
        UICanvas    Canvas{ 1080.f };

        PromptFixture()
        {
            Canvas.SetTargetSize(1920, 1080);
            Canvas.SetInputPrompts(&Prompts);
            Update();
        }

        UICanvasStats Update() { return Canvas.Update(UIBuildContext{ &Assets }); }

        UIText& AddText(const char* InText)
        {
            auto lOwned = NewObject<UIText>();
            lOwned->Text = InText;
            UIText& lText = static_cast<UIText&>(*Canvas.Root().AddChild(Move(lOwned)));
            lText.AddModifier<UIInputTextModifier>();
            return lText;
        }

        UIActionIcon& AddIcon(const char* InAction)
        {
            auto lOwned = NewObject<UIActionIcon>();
            lOwned->Action = OpaaxStringID(InAction);
            lOwned->Rect.SizeDelta = { 400.f, 64.f };
            return static_cast<UIActionIcon&>(*Canvas.Root().AddChild(Move(lOwned)));
        }

        void SetJump(const EKeyCode InKey, const char* InText)
        {
            Prompts.Jump = { { { OpaaxString(InText), InKey } }, OpaaxString(InText) };
            ++Prompts.Revision;
        }
    };
}

// =============================================================================
// The text
// =============================================================================
TEST_CASE("UIInputTextModifier: an action in braces shows its key, and the text is not changed")
{
    PromptFixture lF;
    UIText& lText = lF.AddText("Press {Jump}, {{not}} {Fly}");
    lF.Update();

    CHECK(lText.GetDisplayText() == "Press Space, {not} {Fly}");
    CHECK(lText.Text == "Press {Jump}, {{not}} {Fly}");   // what a save writes
    CHECK(lText.DescribeText() == OpaaxString("Press Space, {not} {Fly}"));
}

TEST_CASE("UIInputTextModifier: another key or device is written once, an idle prompt builds nothing")
{
    PromptFixture lF;
    UIText& lText = lF.AddText("Press {Jump}");
    lF.Update();
    CHECK(lF.Update().Rebuilds == 0);

    lF.SetJump(EKeyCode::Gamepad_FaceButton_Bottom, "Cross");
    CHECK(lF.Update().Rebuilds > 0);
    CHECK(lText.GetDisplayText() == "Press Cross");
    CHECK(lF.Update().Rebuilds == 0);
}

TEST_CASE("UIInputTextModifier: an action with no key on the device shows Unbound")
{
    PromptFixture lF;
    UIText& lText = lF.AddText("{Jump}");
    lF.Prompts.Jump = {};
    lF.Update();
    CHECK(lText.GetDisplayText() == "---");

    auto* const lModifier = lText.FindModifier<UIInputTextModifier>();
    REQUIRE(lModifier != nullptr);
    lModifier->Unbound = "no key";
    lModifier->PostEditChange();
    lF.Update();
    CHECK(lText.GetDisplayText() == "no key");
}

TEST_CASE("UIInputTextModifier: without prompts the text is as written")
{
    PromptFixture lF;
    UIText& lText = lF.AddText("Press {Jump}");
    lF.Update();
    REQUIRE(lText.GetDisplayText() == "Press Space");

    lF.Canvas.SetInputPrompts(nullptr);
    lF.Update();
    CHECK(lText.GetDisplayText() == "Press {Jump}");
}

// =============================================================================
// The pictures
// =============================================================================
TEST_CASE("LayoutPictureRow: as tall as the rect, each at its proportions, placed by the alignment")
{
    const Bounds2D            lRect  = Bounds2D::FromCenterSize({ 0.f, 0.f }, { 400.f, 50.f });
    const TDynArray<Vector2F> lSizes = { { 128.f, 64.f }, { 64.f, 64.f } };   // 100 and 50 wide at this height

    const TDynArray<Bounds2D> lLeft = LayoutPictureRow(lRect, lSizes, 10.f, ETextAlign::Left);
    REQUIRE(lLeft.size() == 2);
    CHECK(lLeft[0].Min().x == doctest::Approx(-200.f));
    CHECK(lLeft[0].Size().x == doctest::Approx(100.f));
    CHECK(lLeft[0].Size().y == doctest::Approx(50.f));
    CHECK(lLeft[1].Min().x == doctest::Approx(-90.f));   // 100 and the gap

    const TDynArray<Bounds2D> lCenter = LayoutPictureRow(lRect, lSizes, 10.f, ETextAlign::Center);
    CHECK(lCenter[0].Min().x == doctest::Approx(-80.f));
    CHECK(lCenter[1].Max().x == doctest::Approx(80.f));

    const TDynArray<Bounds2D> lRight = LayoutPictureRow(lRect, lSizes, 10.f, ETextAlign::Right);
    CHECK(lRight[1].Max().x == doctest::Approx(200.f));
}

TEST_CASE("LayoutPictureRow: a row too wide is smaller, and one that cannot fit is empty")
{
    const TDynArray<Vector2F> lSizes = { { 64.f, 64.f }, { 64.f, 64.f } };
    const Bounds2D            lNarrow = Bounds2D::FromCenterSize({ 0.f, 0.f }, { 70.f, 50.f });

    const TDynArray<Bounds2D> lRow = LayoutPictureRow(lNarrow, lSizes, 10.f, ETextAlign::Center);
    REQUIRE(lRow.size() == 2);
    CHECK(lRow[0].Size().y == doctest::Approx(30.f));
    CHECK(lRow[0].Min().x == doctest::Approx(-35.f));
    CHECK(lRow[1].Max().x == doctest::Approx(35.f));

    CHECK(LayoutPictureRow(lNarrow, lSizes, 70.f, ETextAlign::Center).empty());      // the gap takes it all
    CHECK(LayoutPictureRow(lNarrow, {}, 10.f, ETextAlign::Center).empty());
    CHECK(LayoutPictureRow(lNarrow, { { 0.f, 0.f } }, 10.f, ETextAlign::Center).empty());
}

TEST_CASE("UIActionIcon: the key's picture from the device's set")
{
    PromptFixture lF;
    lF.Prompts.IconSet = ICONS_PATH;
    UIActionIcon& lIcon = lF.AddIcon("Jump");
    lF.Update();

    CHECK(lIcon.DescribeBrush() == "UI/IconSheet.opaaxasset#0");
    CHECK_FALSE(lIcon.DescribeText().has_value());

    lF.SetJump(EKeyCode::E, "E");
    lF.Update();
    CHECK(lIcon.DescribeBrush() == "UI/IconSheet.opaaxasset#1");
}

TEST_CASE("UIActionIcon: a key without a picture is written, a whole row with it")
{
    PromptFixture lF;
    UIActionIcon& lIcon = lF.AddIcon("Jump");
    lF.Update();
    CHECK(lIcon.DescribeText() == OpaaxString("Space"));   // no set for the device
    CHECK(lIcon.DescribeBrush().IsEmpty());

    lF.Prompts.IconSet = ICONS_PATH;
    lF.SetJump(EKeyCode::G, "G");
    lF.Update();
    CHECK(lIcon.DescribeText() == OpaaxString("G"));       // not in the set

    lF.SetJump(EKeyCode::F, "F");
    lF.Update();
    CHECK(lIcon.DescribeText() == OpaaxString("F"));       // in the set, its frame not in the sheet

    lF.Prompts.Jump = { { { OpaaxString("E"), EKeyCode::E }, { OpaaxString("G"), EKeyCode::G } }, OpaaxString("E/G") };
    ++lF.Prompts.Revision;
    lF.Update();
    CHECK(lIcon.DescribeText() == OpaaxString("E/G"));
}

TEST_CASE("UIActionIcon: an unknown action shows its name")
{
    PromptFixture lF;
    UIActionIcon& lIcon = lF.AddIcon("Fly");
    lF.Update();
    CHECK(lIcon.DescribeText() == OpaaxString("Fly"));

    lIcon.SetAction(OPAAX_ID("Jump"));
    lF.Update();
    CHECK(lIcon.DescribeText() == OpaaxString("Space"));
}

TEST_CASE("UIActionIcon: a sheet still uploading is tried each frame, then drawn once")
{
    PromptFixture lF;
    lF.Prompts.IconSet    = ICONS_PATH;
    lF.Assets.bSheetReady = false;
    lF.AddIcon("Jump");
    lF.Update();
    CHECK(lF.Update().Rebuilds == 1);

    lF.Assets.bSheetReady = true;
    CHECK(lF.Update().Rebuilds == 1);
    CHECK(lF.Update().Rebuilds == 0);
}

// =============================================================================
// The game's prompts
// =============================================================================
TEST_CASE("GameInputPrompts: the player's keys, of the contexts in use first, then of the known ones")
{
    TestTempDir lDir("UIPromptGame");
    WriteControls(lDir);
    InputClasses           lClasses;
    ContextFixture         lGame(lDir.Path(), lClasses);
    InputMappingSubsystem& lMapping = lGame.StartMapping();

    Config_Input     lConfig;
    UINavigator      lNavigator;
    GameInputPrompts lPrompts({ &lMapping, nullptr, lNavigator, lConfig, nullptr });

    const auto lTextOf = [&lPrompts](const char* InAction)
    {
        const TOptional<InputPrompt> lPrompt = lPrompts.FindPrompt(OpaaxStringID(InAction));
        return lPrompt.has_value() ? lPrompt->Text : OpaaxString("unknown");
    };

    CHECK(lTextOf("Jump") == "unknown");

    // Known, not in use: a controls menu, or a HUD built before the context is added.
    Uint64 lRevision = lPrompts.GetRevision();
    REQUIRE(lMapping.RegisterContextAsset(CONTROLS_PATH));
    CHECK(lPrompts.GetRevision() != lRevision);
    CHECK(lTextOf("Jump") == "Space");

    lRevision = lPrompts.GetRevision();
    REQUIRE(lMapping.AddContextAsset(OPAAX_ID("Controls"), CONTROLS_PATH));
    CHECK(lPrompts.GetRevision() != lRevision);

    lRevision = lPrompts.GetRevision();
    CHECK(lPrompts.GetRevision() == lRevision);   // nothing changed: nothing is written again
    REQUIRE(lMapping.Rebind(JumpSlot(), EKeyCode::F5).Result == ERebindResult::Rebound);
    CHECK(lPrompts.GetRevision() != lRevision);
    CHECK(lTextOf("Jump") == "F5");
}

TEST_CASE("GameInputPrompts: a menu's own action, on the button it is on once swapped")
{
    InputContextContent lMenu;
    lMenu.Actions.emplace_back().Name = OPAAX_ID("UI.Accept");
    InputKeyBinding& lBinding = lMenu.Bindings.emplace_back();
    lBinding.Action = OPAAX_ID("UI.Accept");
    lBinding.Key    = EKeyCode::Enter;

    Config_Input     lConfig;
    UINavigator      lNavigator;
    GameInputPrompts lPrompts({ nullptr, nullptr, lNavigator, lConfig, nullptr });
    const Uint64     lBefore = lPrompts.GetRevision();

    lNavigator.SetContext(lMenu);
    CHECK(lPrompts.GetRevision() != lBefore);
    REQUIRE(lPrompts.FindPrompt(OPAAX_ID("UI.Accept")).has_value());
    CHECK(lPrompts.FindPrompt(OPAAX_ID("UI.Accept"))->Text == "Enter");
    CHECK_FALSE(lPrompts.FindPrompt(OPAAX_ID("Jump")).has_value());

    const Uint64 lUnswapped = lPrompts.GetRevision();
    lNavigator.SetFaceButtonsSwapped(true);
    CHECK(lPrompts.GetRevision() != lUnswapped);
}

TEST_CASE("GameInputPrompts: the config's icon set for the device")
{
    Config_Input     lConfig;
    UINavigator      lNavigator;
    GameInputPrompts lPrompts({ nullptr, nullptr, lNavigator, lConfig, nullptr });
    const Uint64     lBefore = lPrompts.GetRevision();

    OpaaxString lError;
    REQUIRE(lConfig.MergeText(OpaaxString::Format(R"({{"Icons": {{"KeyboardMouse": "{}"}}}})", ICONS_PATH), lError));
    CHECK(lPrompts.GetRevision() != lBefore);
    CHECK(lPrompts.GetIconSetPath() == ICONS_PATH);
}
