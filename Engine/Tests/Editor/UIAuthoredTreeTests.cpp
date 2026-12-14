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

using namespace Opaax;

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

    /** What the editor did when it opened a file: the root's children moved under the canvas's root. */
    void MountAsOpened(UICanvas& InCanvas, TStrongObjectPtr<UIWidget> InFileRoot)
    {
        while (!InFileRoot->GetChildren().empty())
        {
            UIWidget& lChild = *InFileRoot->GetChildren().front();
            InCanvas.Root().AddChild(InFileRoot->RemoveChild(lChild));
        }
    }

    OpaaxString WrittenBack(const UICanvas& InCanvas)
    {
        return UICanvasFile::Serialize(InCanvas.Root(), InCanvas.GetReferenceHeight());
    }

    OpaaxString OpenThenSave(const OpaaxString& InText)
    {
        const TreeClasses lClasses;
        UICanvasFile::UICanvasDoc lDoc;
        REQUIRE(UICanvasFile::Deserialize(InText, lClasses, lDoc));

        UICanvas lCanvas(lDoc.ReferenceHeight);
        MountAsOpened(lCanvas, Move(lDoc.Root));
        return WrittenBack(lCanvas);
    }
}

TEST_CASE("UIAuthoredTree: a row prefab opened then saved with no edit is the same text")
{
    const OpaaxString lFile = RowFileText();
    CHECK(OpenThenSave(lFile) == lFile);
}
