// Suite: a canvas file open in the UI editor. The file's root is a widget like the others: it is
// mounted under the preview's screen as the game mounts it, and written back as loaded.
#include <doctest.h>

#include "Object/ObjectClassRegistry.h"
#include "UI/Modifiers/UIOutlineModifier.h"
#include "UI/Modifiers/UIShadowModifier.h"
#include "UI/UICanvas.h"
#include "UI/UICanvasFile.h"
#include "UI/Widgets/UIButton.h"
#include "UI/Widgets/UIImage.h"
#include "UI/Widgets/UIPanel.h"
#include "UI/Widgets/UIText.h"

#include "Editor/UI/UIAuthoredTree.hpp"

using namespace Opaax;
using namespace Opaax::Editor;

namespace
{
    struct TreeClasses final : ObjectClassRegistry
    {
        TreeClasses()
        {
            Register<UIWidget>();
            Register<UIPanel>();
            Register<UIImage>();
            Register<UIText>();
            Register<UIButton>();
            Register<UIModifier>();
            Register<UIShadowModifier>();
            Register<UIOutlineModifier>();
        }
    };

    /** A row prefab: a 920x54 button anchored top-left, two modifiers, not hit-testable, two children. */
    OpaaxString RowFileText()
    {
        TStrongObjectPtr<UIButton> lRow = NewObject<UIButton>();
        lRow->Name           = "Row";
        lRow->Rect.AnchorMin = lRow->Rect.AnchorMax = lRow->Rect.Pivot = { 0.f, 1.f };
        lRow->Rect.SizeDelta = { 920.f, 54.f };
        lRow->bHitTestable   = false;
        lRow->Brushes.Normal.Tint = LinearColor(0.1f, 0.6f, 0.2f, 1.f);

        lRow->AddModifier<UIShadowModifier>().Offset = { 3.f, -3.f };
        lRow->AddModifier<UIOutlineModifier>().Distance = 2.f;

        UIWidget* const lLabel = lRow->AddChild(NewObject<UIText>());
        lLabel->Name = "Label";
        UIWidget* const lIcon = lRow->AddChild(NewObject<UIImage>());
        lIcon->Name = "Icon";

        return UICanvasFile::Serialize(*lRow, 1080.f);
    }

    OpaaxString WrittenBack(const UIWidget& InEnvironment, const float InHeight)
    {
        return UICanvasFile::Serialize(*UIAuthoredTree::FileRoot(InEnvironment), InHeight);
    }

    /** Opens InText as the editor does: its root mounted under InCanvas's own root. */
    void Open(UICanvas& InCanvas, const OpaaxString& InText)
    {
        const TreeClasses lClasses;
        UICanvasFile::UICanvasDoc lDoc;
        REQUIRE(UICanvasFile::Deserialize(InText, lClasses, lDoc));

        InCanvas.SetReferenceHeight(lDoc.ReferenceHeight);
        UIAuthoredTree::Mount(InCanvas.Root(), Move(lDoc.Root));
    }

    OpaaxString OpenThenSave(const OpaaxString& InText)
    {
        UICanvas lCanvas;
        Open(lCanvas, InText);
        return WrittenBack(lCanvas.Root(), lCanvas.GetReferenceHeight());
    }

    void CheckVec(const Vector2F& InA, const Vector2F& InB)
    {
        CHECK(InA.x == doctest::Approx(InB.x));
        CHECK(InA.y == doctest::Approx(InB.y));
    }
}

TEST_CASE("UIAuthoredTree: a row prefab opened then saved with no edit is the same text")
{
    const OpaaxString lFile = RowFileText();
    CHECK(OpenThenSave(lFile) == lFile);
}

TEST_CASE("UIAuthoredTree: a new canvas's stretched Root panel round-trips too")
{
    const OpaaxString lFile = UICanvasFile::Serialize(UICanvasFile::MakeEmpty(1080.f));
    CHECK(OpenThenSave(lFile) == lFile);
}

TEST_CASE("UIAuthoredTree: the root is mounted as the screen's only child, and a restore replaces it")
{
    const OpaaxString lFile = RowFileText();

    UICanvas lCanvas;
    Open(lCanvas, lFile);
    Open(lCanvas, lFile);   // undo and redo mount the whole tree again

    REQUIRE(lCanvas.Root().GetChildren().size() == 1u);
    const UIWidget* const lRoot = UIAuthoredTree::FileRoot(lCanvas.Root());
    REQUIRE(lRoot != nullptr);
    CHECK(lRoot->IsA<UIButton>());
    CHECK(lRoot->Name == "Row");
    CHECK(lRoot->GetModifiers().size() == 2u);
    CHECK(WrittenBack(lCanvas.Root(), lCanvas.GetReferenceHeight()) == lFile);

    UIAuthoredTree::Clear(lCanvas.Root());
    CHECK(UIAuthoredTree::FileRoot(lCanvas.Root()) == nullptr);
}

TEST_CASE("UIAuthoredTree: an edit to a child keeps the root as loaded")
{
    UICanvas lCanvas;
    Open(lCanvas, RowFileText());

    UIWidget& lRoot = *UIAuthoredTree::FileRoot(lCanvas.Root());
    UIWidget* const lIcon = UIAuthoredTree::Resolve(lRoot, UIWidgetPath{ 1 });
    REQUIRE(lIcon != nullptr);
    lIcon->Rect.SizeDelta = { 40.f, 40.f };

    const TreeClasses lClasses;
    UICanvasFile::UICanvasDoc lBack;
    REQUIRE(UICanvasFile::Deserialize(WrittenBack(lCanvas.Root(), 1080.f), lClasses, lBack));

    const UIButton* const lRow = Cast<UIButton>(lBack.Root.Get());
    REQUIRE(lRow != nullptr);
    CHECK(lRow->Name == "Row");
    CheckVec(lRow->Rect.SizeDelta, { 920.f, 54.f });
    CheckVec(lRow->Rect.AnchorMin, { 0.f, 1.f });
    CHECK_FALSE(lRow->bHitTestable);
    CHECK(lRow->Brushes.Normal.Tint.y == doctest::Approx(0.6f));
    CHECK(lRow->GetModifiers().size() == 2u);
    REQUIRE(lRow->GetChildren().size() == 2u);
    CheckVec(lRow->GetChildren()[1]->Rect.SizeDelta, { 40.f, 40.f });
}

TEST_CASE("UIAuthoredTree: paths start at the file root; the screen around it has none")
{
    UICanvas lCanvas;
    Open(lCanvas, RowFileText());

    UIWidget& lRoot = *UIAuthoredTree::FileRoot(lCanvas.Root());
    CHECK(UIAuthoredTree::Resolve(lRoot, UIWidgetPath{}) == &lRoot);
    CHECK(UIAuthoredTree::Resolve(lRoot, UIWidgetPath{ 0 })->Name == "Label");
    CHECK(UIAuthoredTree::Resolve(lRoot, UIWidgetPath{ 5 }) == nullptr);

    REQUIRE(UIAuthoredTree::PathOf(lRoot, lRoot).has_value());
    CHECK(UIAuthoredTree::PathOf(lRoot, lRoot)->empty());
    CHECK(*UIAuthoredTree::PathOf(lRoot, *lRoot.GetChildren()[1]) == UIWidgetPath{ 1 });
    CHECK_FALSE(UIAuthoredTree::PathOf(lRoot, lCanvas.Root()).has_value());
}

TEST_CASE("UIAuthoredTree: a click picks inside the root, the root itself included, and nothing outside it")
{
    UICanvas lCanvas;
    lCanvas.SetTargetSize(1920, 1080);
    Open(lCanvas, RowFileText());

    UIWidget& lRoot = *UIAuthoredTree::FileRoot(lCanvas.Root());
    UIAuthoredTree::Resolve(lRoot, UIWidgetPath{ 0 })->bVisible = false;   // the label
    UIAuthoredTree::Resolve(lRoot, UIWidgetPath{ 1 })->bVisible = false;   // the icon
    lCanvas.Update();

    // The row is 920x54 at the top-left corner of a 1920x1080 screen centred on the origin.
    const TOptional<UIWidgetPath> lOnRow = UIAuthoredTree::PickAt(lRoot, { -960.f + 10.f, 540.f - 10.f });
    REQUIRE(lOnRow.has_value());
    CHECK(UIAuthoredTree::IsRoot(*lOnRow));

    CHECK_FALSE(UIAuthoredTree::PickAt(lRoot, { 0.f, 0.f }).has_value());
}

TEST_CASE("UIAuthoredTree: the root has no siblings: it is not moved, duplicated or reparented")
{
    CHECK(UIAuthoredTree::IsRoot(UIWidgetPath{}));
    CHECK_FALSE(UIAuthoredTree::CanMove(UIWidgetPath{}));
    CHECK(UIAuthoredTree::CanMove(UIWidgetPath{ 0 }));

    CHECK_FALSE(UIAuthoredTree::CanReparent(UIWidgetPath{}, UIWidgetPath{ 0 }));
    CHECK(UIAuthoredTree::CanReparent(UIWidgetPath{ 1 }, UIWidgetPath{}));       // back under the root
    CHECK(UIAuthoredTree::CanReparent(UIWidgetPath{ 1 }, UIWidgetPath{ 0 }));
    CHECK_FALSE(UIAuthoredTree::CanReparent(UIWidgetPath{ 1 }, UIWidgetPath{ 1, 0 }));   // into itself
}

TEST_CASE("UIAuthoredTree: an empty canvas (its root deleted) is written without a root and read back empty")
{
    UICanvasFile::UICanvasDoc lEmpty;
    lEmpty.ReferenceHeight = 720.f;
    const OpaaxString lText = UICanvasFile::Serialize(lEmpty);
    CHECK(lText.Find("\"Root\"") < 0);

    const TreeClasses lClasses;
    UICanvasFile::UICanvasDoc lBack;
    REQUIRE(UICanvasFile::Deserialize(lText, lClasses, lBack));
    CHECK_FALSE(lBack.Root);
    CHECK(lBack.ReferenceHeight == doctest::Approx(720.f));

    // Mounted, nothing: the screen is empty and there is no file root; a new root fills it again.
    UICanvas lCanvas;
    Open(lCanvas, RowFileText());
    CHECK(UIAuthoredTree::Mount(lCanvas.Root(), Move(lBack.Root)) == nullptr);
    CHECK(lCanvas.Root().GetChildren().empty());
    CHECK(UIAuthoredTree::FileRoot(lCanvas.Root()) == nullptr);

    UIWidget* const lNewRoot = UIAuthoredTree::Mount(lCanvas.Root(), NewObject<UIButton>());
    REQUIRE(lNewRoot != nullptr);
    CHECK(UIAuthoredTree::FileRoot(lCanvas.Root()) == lNewRoot);
}

TEST_CASE("UIAuthoredTree: a root that does not read is still refused, unlike no root at all")
{
    const TreeClasses lClasses;
    UICanvasFile::UICanvasDoc lDoc;
    CHECK_FALSE(UICanvasFile::Deserialize(OpaaxString(R"({"Version": 2, "Root": {"Type": "Nope"}})"), lClasses, lDoc));
    CHECK(UICanvasFile::Deserialize(OpaaxString(R"({"Version": 2, "ReferenceHeight": 1080.0})"), lClasses, lDoc));
    CHECK_FALSE(lDoc.Root);
}
