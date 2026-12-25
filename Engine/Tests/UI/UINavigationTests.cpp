// Suite: UI navigation on a canvas (UICanvas::FocusScreen, RouteNav) — where the focus goes, when it
// shows, what gets it back when a screen closes, and buttons pressed with Accept and Back.
#include <doctest.h>

#include "Object/ObjectClassRegistry.h"
#include "UI/Modifiers/UISoundModifier.h"
#include "UI/UIAudio.h"
#include "UI/UICanvas.h"
#include "UI/UICanvasFile.h"
#include "UI/Widgets/UIButton.h"
#include "UI/Widgets/UIPanel.h"
#include "UI/Widgets/UIScrollBox.h"

using namespace Opaax;

namespace
{
    constexpr EUINavAction UP     = EUINavAction::Up;
    constexpr EUINavAction DOWN   = EUINavAction::Down;
    constexpr EUINavAction LEFT   = EUINavAction::Left;
    constexpr EUINavAction RIGHT  = EUINavAction::Right;
    constexpr EUINavAction ACCEPT = EUINavAction::Accept;
    constexpr EUINavAction BACK   = EUINavAction::Back;

    class CountingAudio final : public IUIAudio
    {
    public:
        TDynArray<OpaaxString> Played;
        void PlaySound(const OpaaxString& InPath, float) override { Played.push_back(InPath); }
    };

    /** Takes Left and Right itself, as a slider does. */
    class Slider final : public UIWidget
    {
        OPAAX_OBJECT(Slider, UIWidget)

    public:
        Slider() { Navigation.bFocusable = true; }

        Int32 Value = 0;

        EUIReply OnNavEvent(const UINavEvent& InEvent) override
        {
            if (InEvent.Action != LEFT && InEvent.Action != RIGHT) { return EUIReply::Unhandled; }
            Value += InEvent.Action == RIGHT ? 1 : -1;
            return EUIReply::Handled;
        }
    };

    template<typename T>
    T* Add(UIWidget& InParent, const char* InName, const Vector2F& InAt, const Vector2F& InSize = { 200.f, 60.f })
    {
        T* const lWidget = static_cast<T*>(InParent.AddChild(NewObject<T>()));
        lWidget->Name = InName;
        UIRect lRect;
        lRect.AnchoredPosition = InAt;
        lRect.SizeDelta        = InSize;
        lWidget->SetRect(lRect);
        return lWidget;
    }

    /** A menu of three buttons in a column, and a popup of one, hidden. */
    struct MenuFixture
    {
        UICanvas  Canvas{ 1080.f };
        UIPanel*  Menu   = nullptr;
        UIButton* First  = nullptr;
        UIButton* Second = nullptr;
        UIButton* Third  = nullptr;
        UIPanel*  Popup  = nullptr;
        UIButton* Close  = nullptr;
        Uint32    Clicks = 0;

        MenuFixture()
        {
            Canvas.SetTargetSize(1920, 1080);
            Menu   = Add<UIPanel>(Canvas.Root(), "Menu", { 0.f, 0.f }, { 800.f, 800.f });
            First  = Add<UIButton>(*Menu, "First", { 0.f, 100.f });
            Second = Add<UIButton>(*Menu, "Second", { 0.f, 0.f });
            Third  = Add<UIButton>(*Menu, "Third", { 0.f, -100.f });
            Popup  = Add<UIPanel>(Canvas.Root(), "Popup", { 0.f, 0.f }, { 400.f, 400.f });
            Close  = Add<UIButton>(*Popup, "Close", { 0.f, 0.f });
            Popup->bVisible = false;
            Second->OnClick.Add([this]() { ++Clicks; });
            Canvas.Update();
        }

        void Nav(const EUINavAction InAction, const EUINavPhase InPhase = EUINavPhase::Pressed)
        {
            Canvas.RouteNav({ InAction, InPhase });
            Canvas.UpdateScreens();
        }

        void Tap(const EUINavAction InAction)
        {
            Nav(InAction);
            Nav(InAction, EUINavPhase::Released);
        }

        void Pointer(const EUIPointerEventType InType, const Vector2F& InAt)
        {
            Canvas.RoutePointer({ InType, InAt, InType == EUIPointerEventType::Move ? EUIPointerButton::None
                                                                                    : EUIPointerButton::Primary });
        }
    };
}

// =============================================================================
// Where the focus goes
// =============================================================================
TEST_CASE("UI navigation: without a screen the directions, Accept and Back do nothing")
{
    MenuFixture lF;
    for (const EUINavAction lAction : { UP, DOWN, LEFT, RIGHT, ACCEPT, BACK })
    {
        CHECK(lF.Canvas.RouteNav({ lAction, EUINavPhase::Pressed }) == EUIReply::Unhandled);
    }
    CHECK(lF.Canvas.GetFocus() == nullptr);
    CHECK(lF.Canvas.GetActiveScreen() == nullptr);
}

TEST_CASE("UI navigation: a screen focuses its first button, or the one its DefaultFocus names")
{
    MenuFixture lF;
    lF.Canvas.FocusScreen(*lF.Menu);
    CHECK(lF.Canvas.GetActiveScreen() == lF.Menu);
    CHECK(lF.Canvas.GetFocus() == lF.First);

    MenuFixture lNamed;
    lNamed.Menu->Navigation.DefaultFocus = "Third";
    lNamed.Canvas.FocusScreen(*lNamed.Menu);
    CHECK(lNamed.Canvas.GetFocus() == lNamed.Third);

    // One that takes no focus now, or a name that is wrong: the first again.
    MenuFixture lOff;
    lOff.Menu->Navigation.DefaultFocus = "Third";
    lOff.Third->SetEnabled(false);
    lOff.Canvas.FocusScreen(*lOff.Menu);
    CHECK(lOff.Canvas.GetFocus() == lOff.First);
}

TEST_CASE("UI navigation: the directions move the focus, stop at the end and skip a disabled button")
{
    MenuFixture lF;
    lF.Canvas.FocusScreen(*lF.Menu);
    lF.Nav(DOWN);
    CHECK(lF.Canvas.GetFocus() == lF.Second);
    lF.Nav(DOWN);
    lF.Nav(DOWN);
    CHECK(lF.Canvas.GetFocus() == lF.Third);

    lF.Second->SetEnabled(false);
    lF.Nav(UP);
    CHECK(lF.Canvas.GetFocus() == lF.First);
}

TEST_CASE("UI navigation: a named neighbour wins, and is passed when it takes no focus")
{
    MenuFixture lF;
    lF.First->Navigation.Down  = "Third";
    lF.First->Navigation.Up    = "Second";
    lF.Second->Navigation.Up   = "Third";
    lF.Third->Navigation.Down  = "First";   // round again
    lF.Canvas.FocusScreen(*lF.Menu);
    lF.Nav(DOWN);
    CHECK(lF.Canvas.GetFocus() == lF.Third);
    lF.Nav(DOWN);
    CHECK(lF.Canvas.GetFocus() == lF.First);

    lF.Second->SetEnabled(false);
    lF.Nav(UP);
    CHECK(lF.Canvas.GetFocus() == lF.Third);
}

TEST_CASE("UI navigation: a widget naming itself keeps the focus")
{
    MenuFixture lF;
    lF.First->Navigation.Down = "First";
    lF.Canvas.FocusScreen(*lF.Menu);
    lF.Nav(DOWN);
    CHECK(lF.Canvas.GetFocus() == lF.First);
}

TEST_CASE("UI navigation: names that only lead to disabled widgets and back end")
{
    MenuFixture lF;
    lF.First->Navigation.Down  = "Second";
    lF.Second->Navigation.Down = "Second";
    lF.Second->SetEnabled(false);
    lF.Canvas.FocusScreen(*lF.Menu);
    lF.Nav(DOWN);
    CHECK(lF.Canvas.GetFocus() == lF.Third);   // the nearest instead
}

TEST_CASE("UI navigation: a widget takes a direction before the focus moves")
{
    MenuFixture lF;
    Slider* const lSlider = Add<Slider>(*lF.Menu, "Volume", { 0.f, -200.f });
    Add<UIButton>(*lF.Menu, "Beside", { 300.f, -200.f });
    lF.Canvas.Update();
    lF.Canvas.FocusScreen(*lF.Menu);
    lF.Canvas.SetFocus(lSlider);

    lF.Nav(RIGHT);
    lF.Nav(RIGHT, EUINavPhase::Repeated);
    CHECK(lSlider->Value == 2);
    CHECK(lF.Canvas.GetFocus() == lSlider);
    lF.Nav(UP);
    CHECK(lF.Canvas.GetFocus() == lF.Third);
}

TEST_CASE("UI navigation: a focused button that is disabled gives the focus to another")
{
    MenuFixture lF;
    lF.Canvas.FocusScreen(*lF.Menu);
    lF.Nav(DOWN);
    lF.Second->SetEnabled(false);
    lF.Canvas.UpdateScreens();
    CHECK(lF.Canvas.GetFocus() == lF.First);
}

// =============================================================================
// Screens
// =============================================================================
TEST_CASE("UI navigation: a screen over another keeps the directions; closed, the first has its focus back")
{
    MenuFixture lF;
    lF.Canvas.FocusScreen(*lF.Menu);
    lF.Nav(DOWN);

    lF.Popup->Show();
    lF.Canvas.FocusScreen(*lF.Popup);
    CHECK(lF.Canvas.GetFocus() == lF.Close);
    lF.Nav(DOWN);
    CHECK(lF.Canvas.GetFocus() == lF.Close);

    SUBCASE("hidden")
    {
        lF.Popup->Hide();
        lF.Canvas.UpdateScreens();
    }
    SUBCASE("removed")
    {
        lF.Canvas.Root().RemoveChild(*lF.Popup);
        CHECK(lF.Canvas.GetFocus() == nullptr);
        lF.Canvas.UpdateScreens();
    }
    SUBCASE("released, still showing")
    {
        lF.Canvas.ReleaseScreen(*lF.Popup);
    }
    CHECK(lF.Canvas.GetActiveScreen() == lF.Menu);
    CHECK(lF.Canvas.GetFocus() == lF.Second);
}

TEST_CASE("UI navigation: opened again, a screen has the focus it had; shown again alone, it waits")
{
    MenuFixture lF;
    lF.Canvas.FocusScreen(*lF.Menu);
    lF.Nav(DOWN);

    lF.Menu->Hide();
    lF.Canvas.UpdateScreens();
    CHECK(lF.Canvas.GetActiveScreen() == nullptr);
    CHECK(lF.Canvas.GetFocus() == nullptr);

    lF.Menu->Show();
    lF.Canvas.UpdateScreens();
    CHECK(lF.Canvas.GetActiveScreen() == nullptr);

    lF.Canvas.FocusScreen(*lF.Menu);
    CHECK(lF.Canvas.GetFocus() == lF.Second);
}

TEST_CASE("UI navigation: a hidden tree takes no focus; one without a button takes the keys itself")
{
    MenuFixture lF;
    lF.Canvas.FocusScreen(*lF.Popup);
    CHECK(lF.Canvas.GetActiveScreen() == nullptr);

    UIPanel* const lEmpty = Add<UIPanel>(lF.Canvas.Root(), "Empty", { 0.f, 0.f });
    lF.Canvas.FocusScreen(*lEmpty);
    CHECK(lF.Canvas.GetFocus() == lEmpty);
    lF.Nav(DOWN);
    CHECK(lF.Canvas.GetFocus() == lEmpty);
}

// =============================================================================
// When it shows
// =============================================================================
TEST_CASE("UI navigation: the focus goes dark with the mouse, and the first press only shows it")
{
    MenuFixture lF;
    lF.Canvas.FocusScreen(*lF.Menu);
    CHECK(lF.First->GetInteractionState() == EUIInteractionState::Focused);

    lF.Pointer(EUIPointerEventType::Move, { 0.f, -100.f });
    CHECK_FALSE(lF.Canvas.IsFocusShown());
    CHECK(lF.First->GetInteractionState() == EUIInteractionState::Normal);
    CHECK(lF.Third->GetInteractionState() == EUIInteractionState::Hovered);

    lF.Pointer(EUIPointerEventType::Move, { 0.f, 350.f });   // on no button
    CHECK(lF.Third->GetInteractionState() == EUIInteractionState::Normal);

    lF.Tap(UP);
    CHECK(lF.Canvas.GetFocus() == lF.Third);
    CHECK(lF.Third->GetInteractionState() == EUIInteractionState::Focused);

    lF.Nav(UP);
    CHECK(lF.Canvas.GetFocus() == lF.Second);
}

TEST_CASE("UI navigation: the keys go on from the button the mouse is on, at the first press")
{
    MenuFixture lF;
    lF.Canvas.FocusScreen(*lF.Menu);
    lF.Pointer(EUIPointerEventType::Move, { 0.f, 0.f });
    CHECK(lF.Canvas.GetFocus() == lF.Second);

    SUBCASE("a direction leaves it")
    {
        lF.Nav(DOWN);
        CHECK(lF.Canvas.GetFocus() == lF.Third);
        CHECK(lF.Second->GetInteractionState() == EUIInteractionState::Normal);   // one lit at a time
    }
    SUBCASE("Accept clicks it")
    {
        lF.Tap(ACCEPT);
        CHECK(lF.Clicks == 1);
    }
    SUBCASE("lit all along when a gamepad hides the cursor")
    {
        lF.Canvas.ClearPointer();
        CHECK(lF.Second->GetInteractionState() == EUIInteractionState::Focused);
        lF.Nav(UP);
        CHECK(lF.Canvas.GetFocus() == lF.First);
    }
}

TEST_CASE("UI navigation: passing over a button does not take the keys from a text field")
{
    MenuFixture lF;
    UIPanel* const lField = Add<UIPanel>(*lF.Menu, "Field", { 0.f, 300.f });   // not one the directions go to
    lF.Canvas.Update();
    lF.Canvas.FocusScreen(*lF.Menu);
    lF.Canvas.SetFocus(lField);

    lF.Pointer(EUIPointerEventType::Move, { 0.f, 0.f });
    CHECK(lF.Canvas.GetFocus() == lField);
    lF.Pointer(EUIPointerEventType::Down, { 0.f, 0.f });
    CHECK(lF.Canvas.GetFocus() == lF.Second);
}

TEST_CASE("UI navigation: a click gives the focus, dark, only to a button of the open screen")
{
    MenuFixture lF;
    lF.Pointer(EUIPointerEventType::Down, { 0.f, 0.f });
    lF.Pointer(EUIPointerEventType::Up, { 0.f, 0.f });
    CHECK(lF.Canvas.GetFocus() == nullptr);   // no screen: a HUD's button never takes the arrows

    lF.Canvas.FocusScreen(*lF.Menu);
    lF.Pointer(EUIPointerEventType::Down, { 0.f, -100.f });
    lF.Pointer(EUIPointerEventType::Up, { 0.f, -100.f });
    CHECK(lF.Canvas.GetFocus() == lF.Third);
    CHECK_FALSE(lF.Canvas.IsFocusShown());
}

TEST_CASE("UI navigation: a focus the game gives without a screen always shows")
{
    MenuFixture lF;
    lF.Pointer(EUIPointerEventType::Down, { 0.f, 0.f });
    lF.Pointer(EUIPointerEventType::Up, { 0.f, 0.f });
    lF.Canvas.SetFocus(lF.First);
    CHECK(lF.First->GetInteractionState() == EUIInteractionState::Focused);
}

// =============================================================================
// Accept and Back
// =============================================================================
TEST_CASE("UI navigation: Accept presses, and clicks once released")
{
    MenuFixture lF;
    lF.Canvas.FocusScreen(*lF.Menu);
    lF.Nav(DOWN);

    lF.Nav(ACCEPT);
    CHECK(lF.Second->GetInteractionState() == EUIInteractionState::Pressed);
    CHECK(lF.Clicks == 0);
    lF.Nav(ACCEPT, EUINavPhase::Released);
    CHECK(lF.Second->GetInteractionState() == EUIInteractionState::Focused);
    CHECK(lF.Clicks == 1);
}

TEST_CASE("UI navigation: a press ends without a click when the focus leaves it")
{
    MenuFixture lF;
    Uint32 lStops = 0;
    lF.Second->OnPressedStop.Add([&lStops]() { ++lStops; });
    lF.Canvas.FocusScreen(*lF.Menu);
    lF.Nav(DOWN);
    lF.Nav(ACCEPT);

    SUBCASE("moved away")      { lF.Nav(DOWN); }
    SUBCASE("disabled")        { lF.Second->SetEnabled(false); }
    SUBCASE("cancelled")       { lF.Canvas.CancelNavPress(); }
    SUBCASE("the menu closed") { lF.Canvas.ReleaseScreen(*lF.Menu); }

    lF.Nav(ACCEPT, EUINavPhase::Released);
    CHECK(lStops == 1);
    CHECK(lF.Clicks == 0);
    CHECK(lF.Canvas.GetNavPressed() == nullptr);
}

TEST_CASE("UI navigation: Back clicks the screen's BackButton, wherever the focus is")
{
    MenuFixture lF;
    lF.Canvas.FocusScreen(*lF.Menu);
    CHECK(lF.Canvas.RouteNav({ BACK, EUINavPhase::Pressed }) == EUIReply::Unhandled);   // none named

    lF.Menu->Navigation.BackButton = "Second";
    lF.Tap(BACK);
    CHECK(lF.Clicks == 1);
    CHECK(lF.Canvas.GetFocus() == lF.First);

    // Accept's release does not end Back's press.
    lF.Nav(BACK);
    lF.Nav(ACCEPT, EUINavPhase::Released);
    CHECK(lF.Clicks == 1);
    lF.Nav(BACK, EUINavPhase::Released);
    CHECK(lF.Clicks == 2);

    lF.Second->SetEnabled(false);
    lF.Tap(BACK);
    CHECK(lF.Clicks == 2);
}

TEST_CASE("UI navigation: a click may open another screen")
{
    MenuFixture lF;
    lF.Second->OnClick.Add([&lF]() { lF.Popup->Show(); lF.Canvas.FocusScreen(*lF.Popup); });
    lF.Canvas.FocusScreen(*lF.Menu);
    lF.Nav(DOWN);
    lF.Tap(ACCEPT);
    CHECK(lF.Clicks == 1);
    CHECK(lF.Canvas.GetFocus() == lF.Close);
}

// =============================================================================
// Art, sounds, scrolling, files
// =============================================================================
TEST_CASE("UI navigation: a Focused brush equal to Normal shows Hovered's; its own when it has one")
{
    UIStateBrushes lBrushes;
    CHECK(lBrushes.For(EUIInteractionState::Focused).Tint == lBrushes.Hovered.Tint);
    lBrushes.Focused.Tint = { 0.f, 0.f, 1.f, 1.f };
    CHECK(lBrushes.For(EUIInteractionState::Focused).Tint == lBrushes.Focused.Tint);
}

TEST_CASE("UI navigation: a direction plays the Focus sound, Hover's without one; opening a screen none")
{
    MenuFixture   lF;
    CountingAudio lAudio;
    lF.Canvas.SetAudio(&lAudio);
    UISounds& lFirst  = lF.First->AddModifier<UISoundModifier>().Sounds;
    UISounds& lSecond = lF.Second->AddModifier<UISoundModifier>().Sounds;
    lFirst.Hover = "Hover.wav";
    lSecond.Hover = "Hover.wav";
    lSecond.Focus = "Focus.wav";

    lF.Canvas.FocusScreen(*lF.Menu);
    CHECK(lAudio.Played.empty());
    lF.Nav(DOWN);
    lF.Nav(UP);
    REQUIRE(lAudio.Played.size() == 2);
    CHECK(lAudio.Played[0] == "Focus.wav");
    CHECK(lAudio.Played[1] == "Hover.wav");

    lF.Canvas.SetAudio(nullptr);
}

TEST_CASE("UI navigation: a scroll box scrolls to show the focused widget, both ways")
{
    UICanvas lCanvas{ 1080.f };
    lCanvas.SetTargetSize(1920, 1080);
    UIScrollBox* const   lBox = Add<UIScrollBox>(lCanvas.Root(), "Box", { 0.f, 0.f }, { 300.f, 200.f });
    TDynArray<UIButton*> lRows;
    for (Uint32 lIndex = 0; lIndex < 5; ++lIndex)
    {
        lRows.push_back(Add<UIButton>(*lBox, "Row", { 0.f, 0.f }, { 300.f, 60.f }));
    }
    lCanvas.Update();
    lCanvas.FocusScreen(*lBox);

    const auto lMove = [&lCanvas](const EUINavAction InDirection)
    {
        lCanvas.RouteNav({ InDirection, EUINavPhase::Pressed });
        lCanvas.Update();   // the scroll is asked for
        lCanvas.Update();   // and laid out
    };

    lMove(DOWN);
    lMove(DOWN);
    CHECK(lBox->GetScroll() == doctest::Approx(0.f));   // rows 1 to 3 show whole
    lMove(DOWN);
    CHECK(lBox->GetScroll() == doctest::Approx(40.f));  // just enough for the fourth
    lMove(DOWN);
    CHECK(lCanvas.GetFocus() == lRows[4]);
    CHECK(lBox->GetScroll() == doctest::Approx(100.f));

    for (Uint32 lIndex = 0; lIndex < 4; ++lIndex) { lMove(UP); }
    CHECK(lCanvas.GetFocus() == lRows[0]);
    CHECK(lBox->GetScroll() == doctest::Approx(0.f));
}

TEST_CASE("UI navigation: its settings are saved; a file from before them keeps its buttons focusable")
{
    ObjectClassRegistry lClasses;
    lClasses.Register<UIPanel>();
    lClasses.Register<UIButton>();

    UICanvasFile::UICanvasDoc lDoc;
    REQUIRE(UICanvasFile::Deserialize(R"({ "Version": 2, "Root": { "Type": "UIPanel", "Navigation": { "BackButton": "Ok" },
                                         "Children": [ { "Type": "UIButton", "Name": "Ok", "Navigation": { "Up": "Ok" } },
                                                       { "Type": "UIButton", "Navigation": { "bFocusable": false } } ] } })",
                                      lClasses, lDoc));
    const auto lCheck = [](const UIWidget& InRoot)
    {
        CHECK_FALSE(InRoot.Navigation.bFocusable);
        CHECK(InRoot.Navigation.BackButton == "Ok");
        CHECK(InRoot.GetChildren()[0]->Navigation.bFocusable);
        CHECK(InRoot.GetChildren()[0]->Navigation.Up == "Ok");
        CHECK_FALSE(InRoot.GetChildren()[1]->Navigation.bFocusable);
    };
    lCheck(*lDoc.Root);

    UICanvasFile::UICanvasDoc lAgain;
    REQUIRE(UICanvasFile::Deserialize(UICanvasFile::Serialize(lDoc), lClasses, lAgain));
    lCheck(*lAgain.Root);
}

// =============================================================================
// A handler that removes its own menu
// =============================================================================
TEST_CASE("UI navigation: a click may remove the menu it is in, by the mouse or by Accept")
{
    MenuFixture lF;
    lF.Canvas.FocusScreen(*lF.Menu);
    lF.Nav(DOWN);

    // The canvas was its only owner: removed, it is destroyed.
    const TWeakObjectPtr<UIWidget> lMenu = lF.Menu;
    const auto                     lRemove = [&lF, lMenu]()
    {
        if (lMenu.IsValid()) { lF.Canvas.Root().RemoveChild(*lF.Menu); }
    };
    const Vector2F lOnSecond = { 0.f, 0.f };

    SUBCASE("a click of the mouse")
    {
        lF.Second->OnClick.Add(lRemove);
        lF.Pointer(EUIPointerEventType::Move, lOnSecond);
        lF.Pointer(EUIPointerEventType::Down, lOnSecond);
        lF.Pointer(EUIPointerEventType::Up, lOnSecond);
    }
    SUBCASE("the start of a press of the mouse")
    {
        lF.Second->OnPressedStart.Add(lRemove);
        lF.Pointer(EUIPointerEventType::Move, lOnSecond);
        lF.Pointer(EUIPointerEventType::Down, lOnSecond);
        lF.Pointer(EUIPointerEventType::Up, lOnSecond);
    }
    SUBCASE("the pointer coming on it")
    {
        lF.Second->OnHoveredStart.Add(lRemove);
        lF.Pointer(EUIPointerEventType::Move, lOnSecond);
    }
    SUBCASE("the pointer leaving a button for the next")
    {
        lF.Second->OnHoveredStop.Add(lRemove);
        lF.Pointer(EUIPointerEventType::Move, lOnSecond);
        lF.Pointer(EUIPointerEventType::Move, { 0.f, 100.f });
    }
    SUBCASE("a click of Accept")
    {
        lF.Second->OnClick.Add(lRemove);
        lF.Tap(ACCEPT);
    }
    SUBCASE("the start of a press of Accept")
    {
        lF.Second->OnPressedStart.Add(lRemove);
        lF.Tap(ACCEPT);
    }
    SUBCASE("a press the next direction cancels")
    {
        lF.Second->OnPressedStop.Add(lRemove);
        lF.Nav(ACCEPT);
        lF.Nav(DOWN);
    }

    CHECK_FALSE(lMenu.IsValid());
    CHECK(lF.Canvas.GetHovered() == nullptr);
    CHECK(lF.Canvas.GetFocus() == nullptr);
    CHECK(lF.Canvas.GetNavPressed() == nullptr);
    CHECK(lF.Canvas.GetActiveScreen() == nullptr);
    CHECK(lF.Canvas.RouteNav({ ACCEPT, EUINavPhase::Pressed }) == EUIReply::Unhandled);
}

TEST_CASE("UI navigation: names that lead round through disabled buttons end at the nearest one")
{
    MenuFixture lF;
    lF.First->Navigation.Down   = "Second";
    lF.Second->Navigation.Down  = "Second";
    lF.Second->SetEnabled(false);
    lF.Canvas.FocusScreen(*lF.Menu);

    lF.Nav(DOWN);
    CHECK(lF.Canvas.GetFocus() == lF.Third);
}
