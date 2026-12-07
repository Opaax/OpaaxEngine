// Suite: UIInputRouter — one frame of UI input, per mode. Uses a real InputManager and a
// canvas with a button under the pointer; what matters is which keys the game still gets.
#include <doctest.h>

#include "Input/InputCodes.h"
#include "Input/InputManager.h"
#include "Input/Mapping/InputActionEvaluator.h"
#include "Input/Mapping/InputTypes.h"
#include "UI/UIInputRouter.h"
#include "UI/UICanvas.h"
#include "UI/Widgets/UIButton.h"

using namespace Opaax;

namespace
{
    constexpr Uint16 Idx(const EKeyCode InKey) { return static_cast<Uint16>(InKey); }

    /** Takes any key it is asked while focused. */
    class KeyEater final : public UIWidget
    {
        OPAAX_OBJECT(KeyEater, UIWidget)

    public:
        Uint32 Keys = 0;
        EUIReply OnKeyEvent(const UIKeyEvent&) override { ++Keys; return EUIReply::Handled; }
    };

    /** Takes the wheel, and adds up its notches. */
    class WheelTaker final : public UIWidget
    {
        OPAAX_OBJECT(WheelTaker, UIWidget)

    public:
        float Notches = 0.f;

        EUIReply OnPointerEvent(const UIPointerEvent& InEvent) override
        {
            if (InEvent.Type != EUIPointerEventType::Scroll) { return EUIReply::Unhandled; }
            Notches += InEvent.Scroll.y;
            return EUIReply::Handled;
        }
    };

    struct Fixture
    {
        InputManager Input;
        UICanvas     Canvas{ 1080.f };
        UIButton*    Button = nullptr;   // 200x80 at the canvas origin = pixel (960, 540)
        KeyEater*    Eater  = nullptr;
        Uint32       Clicks = 0;
        InputKeyMask Consumed{};

        Fixture()
        {
            Canvas.SetTargetSize(1920, 1080);
            Button = static_cast<UIButton*>(Canvas.Root().AddChild(NewObject<UIButton>()));
            UIRect lRect;
            lRect.SizeDelta = { 200.f, 80.f };
            Button->SetRect(lRect);
            Button->OnClick.Add([this]() { ++Clicks; });
            Eater = static_cast<KeyEater*>(Canvas.Root().AddChild(NewObject<KeyEater>()));
            Eater->bHitTestable = false;   // a key sink only — it sits over the button and must not shadow it
            Canvas.Update();
        }

        void Frame(const EUIInputMode InMode, const UIInputRouter::RouteOptions& InOptions = {})
        {
            UIInputRouter::Route(Input, Canvas, InMode, Consumed, InOptions);
            Input.EndFrame();
        }

        Uint32 ConsumedCount() const
        {
            Uint32 lCount = 0;
            for (const bool lFlag : Consumed) { if (lFlag) { ++lCount; } }
            return lCount;
        }
    };
}

TEST_CASE("UIInputRouter: GameOnly routes nothing and consumes nothing, even with a button under a press")
{
    Fixture lF;
    lF.Input.OnMouseMoved(960.f, 540.f);
    lF.Input.OnMouseButtonPressed(EKeyCode::Mouse_Left);

    lF.Frame(EUIInputMode::GameOnly);
    CHECK(lF.ConsumedCount() == 0);
    CHECK(lF.Canvas.GetHovered() == nullptr);
    CHECK(lF.Canvas.GetPressed() == nullptr);
}

TEST_CASE("UIInputRouter: GameAndUI consumes the button the widget took — on press, while held, on release — and never Space")
{
    Fixture lF;
    lF.Input.OnMouseMoved(960.f, 540.f);
    lF.Input.OnMouseButtonPressed(EKeyCode::Mouse_Left);
    lF.Input.OnKeyPressed(EKeyCode::Space, false);

    lF.Frame(EUIInputMode::GameAndUI);
    CHECK(lF.Consumed[Idx(EKeyCode::Mouse_Left)]);
    CHECK_FALSE(lF.Consumed[Idx(EKeyCode::Space)]);   // nothing has focus; Space is the game's
    CHECK(lF.Canvas.GetPressed() == lF.Button);

    // Held: still spoken for, so a drag off the button never leaks mid-gesture.
    lF.Frame(EUIInputMode::GameAndUI);
    CHECK(lF.Consumed[Idx(EKeyCode::Mouse_Left)]);

    lF.Input.OnMouseButtonReleased(EKeyCode::Mouse_Left);
    lF.Frame(EUIInputMode::GameAndUI);
    CHECK(lF.Consumed[Idx(EKeyCode::Mouse_Left)]);
    CHECK(lF.Clicks == 1);

    // Nothing pressed, nothing under the pointer: a clean frame consumes nothing.
    lF.Input.OnMouseMoved(0.f, 0.f);
    lF.Frame(EUIInputMode::GameAndUI);
    CHECK(lF.ConsumedCount() == 0);
}

TEST_CASE("UIInputRouter: a notch over a widget that takes the wheel reaches it once, and the game gets no wheel code")
{
    Fixture lF;
    auto* const lTaker = static_cast<WheelTaker*>(lF.Canvas.Root().AddChild(NewObject<WheelTaker>()));
    UIRect lRect;
    lRect.AnchoredPosition = { 400.f, 0.f };   // pixel (1360, 540)
    lRect.SizeDelta        = { 200.f, 200.f };
    lTaker->SetRect(lRect);
    lF.Canvas.Update();

    lF.Input.OnMouseMoved(1360.f, 540.f);
    lF.Input.OnMouseScrolled(0.f, -1.f);
    lF.Frame(EUIInputMode::GameAndUI);
    CHECK(lTaker->Notches == doctest::Approx(-1.f));
    CHECK(lF.Consumed[Idx(EKeyCode::Mouse_WheelDown)]);
    CHECK(lF.Consumed[Idx(EKeyCode::Mouse_WheelUp)]);
    CHECK(lF.Consumed[Idx(EKeyCode::Mouse_WheelAxis)]);

    // Once: the next frame has no notch.
    lF.Frame(EUIInputMode::GameAndUI);
    CHECK(lTaker->Notches == doctest::Approx(-1.f));
    CHECK(lF.ConsumedCount() == 0);

    // Over the button, which does not take the wheel: the game gets it.
    lF.Input.OnMouseMoved(960.f, 540.f);
    lF.Input.OnMouseScrolled(0.f, 1.f);
    lF.Frame(EUIInputMode::GameAndUI);
    CHECK(lTaker->Notches == doctest::Approx(-1.f));
    CHECK(lF.ConsumedCount() == 0);
}

TEST_CASE("UIInputRouter: GameAndUI with the press OFF every widget consumes nothing")
{
    Fixture lF;
    lF.Input.OnMouseMoved(10.f, 10.f);   // top-left corner, far from the button
    lF.Input.OnMouseButtonPressed(EKeyCode::Mouse_Left);

    lF.Frame(EUIInputMode::GameAndUI);
    CHECK(lF.ConsumedCount() == 0);
    CHECK(lF.Canvas.GetPressed() == nullptr);
}

TEST_CASE("UIInputRouter: UIOnly still routes (the click lands) and mutes the game whole")
{
    Fixture lF;
    lF.Input.OnMouseMoved(960.f, 540.f);
    lF.Input.OnMouseButtonPressed(EKeyCode::Mouse_Left);

    lF.Frame(EUIInputMode::UIOnly);
    CHECK(lF.ConsumedCount() == InputManager::KEY_STATE_COUNT);
    CHECK(lF.Canvas.GetPressed() == lF.Button);

    lF.Input.OnMouseButtonReleased(EKeyCode::Mouse_Left);
    lF.Frame(EUIInputMode::UIOnly);
    CHECK(lF.Clicks == 1);
    CHECK(lF.ConsumedCount() == InputManager::KEY_STATE_COUNT);   // an idle UIOnly frame too
}

TEST_CASE("UIInputRouter: a key edge reaches the focused widget and is consumed only when handled")
{
    Fixture lF;

    lF.Input.OnKeyPressed(EKeyCode::Escape, false);
    lF.Frame(EUIInputMode::GameAndUI);
    CHECK(lF.Eater->Keys == 0);   // no focus
    CHECK_FALSE(lF.Consumed[Idx(EKeyCode::Escape)]);

    lF.Canvas.SetFocus(lF.Eater);
    lF.Input.OnKeyReleased(EKeyCode::Escape);
    lF.Frame(EUIInputMode::GameAndUI);
    CHECK(lF.Eater->Keys == 1);   // the release edge
    CHECK(lF.Consumed[Idx(EKeyCode::Escape)]);

    // A held key with no edge is not an event.
    lF.Input.OnKeyPressed(EKeyCode::Escape, false);
    lF.Frame(EUIInputMode::GameAndUI);
    lF.Frame(EUIInputMode::GameAndUI);
    CHECK(lF.Eater->Keys == 2);
}

TEST_CASE("UIInputRouter: the pointer is the canvas's, so the same pixel hits at any target size")
{
    Fixture lF;
    lF.Canvas.SetTargetSize(1280, 720);
    lF.Canvas.Update();

    lF.Input.OnMouseMoved(640.f, 360.f);   // this target's centre
    lF.Input.OnMouseButtonPressed(EKeyCode::Mouse_Left);
    lF.Frame(EUIInputMode::GameAndUI);
    CHECK(lF.Canvas.GetPressed() == lF.Button);
}

// =============================================================================
// The pointer off
// =============================================================================
namespace
{
    UIInputRouter::RouteOptions PointerOff()
    {
        UIInputRouter::RouteOptions lOptions;
        lOptions.bPointerEnabled = false;
        return lOptions;
    }
}

TEST_CASE("UIInputRouter: with the pointer off, no hover, no click, no scroll")
{
    Fixture lF;
    auto* const lTaker = static_cast<WheelTaker*>(lF.Canvas.Root().AddChild(NewObject<WheelTaker>()));
    UIRect lRect;
    lRect.AnchoredPosition = { 400.f, 0.f };   // pixel (1360, 540)
    lRect.SizeDelta        = { 200.f, 200.f };
    lTaker->SetRect(lRect);
    lF.Canvas.Update();

    lF.Input.OnMouseMoved(960.f, 540.f);
    lF.Input.OnMouseButtonPressed(EKeyCode::Mouse_Left);
    lF.Frame(EUIInputMode::GameAndUI, PointerOff());
    CHECK(lF.Canvas.GetHovered() == nullptr);
    CHECK(lF.Canvas.GetPressed() == nullptr);
    CHECK_FALSE(lF.Consumed[Idx(EKeyCode::Mouse_Left)]);

    lF.Input.OnMouseButtonReleased(EKeyCode::Mouse_Left);
    lF.Frame(EUIInputMode::GameAndUI, PointerOff());
    CHECK(lF.Clicks == 0);

    lF.Input.OnMouseMoved(1360.f, 540.f);
    lF.Input.OnMouseScrolled(0.f, -1.f);
    lF.Frame(EUIInputMode::GameAndUI, PointerOff());
    CHECK(lTaker->Notches == doctest::Approx(0.f));
    CHECK(lF.ConsumedCount() == 0);
}

TEST_CASE("UIInputRouter: turning the pointer off lets go of the hovered and pressed widget")
{
    Fixture lF;
    lF.Input.OnMouseMoved(960.f, 540.f);
    lF.Input.OnMouseButtonPressed(EKeyCode::Mouse_Left);
    lF.Frame(EUIInputMode::GameAndUI);
    REQUIRE(lF.Canvas.GetPressed() == lF.Button);

    lF.Frame(EUIInputMode::GameAndUI, PointerOff());
    CHECK(lF.Canvas.GetHovered() == nullptr);
    CHECK(lF.Canvas.GetPressed() == nullptr);

    // The release, pointer off: no click.
    lF.Input.OnMouseButtonReleased(EKeyCode::Mouse_Left);
    lF.Frame(EUIInputMode::GameAndUI, PointerOff());
    CHECK(lF.Clicks == 0);
}

TEST_CASE("UIInputRouter: with the pointer off, the keys still reach the focused widget")
{
    Fixture lF;
    lF.Canvas.SetFocus(lF.Eater);

    lF.Input.OnKeyPressed(EKeyCode::Enter, false);
    lF.Frame(EUIInputMode::GameAndUI, PointerOff());
    CHECK(lF.Eater->Keys == 1);
    CHECK(lF.Consumed[Idx(EKeyCode::Enter)]);

    // UIOnly still mutes the game's keys, but the mouse is the game's.
    lF.Input.OnMouseButtonPressed(EKeyCode::Mouse_Left);
    lF.Frame(EUIInputMode::UIOnly, PointerOff());
    CHECK(lF.Consumed[Idx(EKeyCode::Space)]);
    CHECK_FALSE(lF.Consumed[Idx(EKeyCode::Mouse_Left)]);
    CHECK_FALSE(lF.Consumed[Idx(EKeyCode::Mouse_WheelUp)]);
}

TEST_CASE("UIInputRouter: with the pointer off, a jump bound to the left button still jumps over a button")
{
    Fixture lF;

    InputActionEvaluator lMapping;
    InputAction          lJump;
    lJump.Name      = OPAAX_ID("Jump");
    lJump.ValueType = EInputValueType::Bool;
    lMapping.RegisterAction(lJump);

    InputMappingContext lContext;
    lContext.Name = OPAAX_ID("Gameplay");
    InputKeyBinding lBinding;
    lBinding.Action = OPAAX_ID("Jump");
    lBinding.Key    = EKeyCode::Mouse_Left;
    lContext.Bindings.emplace_back(lBinding);
    REQUIRE(lMapping.AddContext(lContext));

    // The pointer on: the button under it takes the press, the jump does not fire.
    lF.Input.OnMouseMoved(960.f, 540.f);
    lF.Input.OnMouseButtonPressed(EKeyCode::Mouse_Left);
    UIInputRouter::Route(lF.Input, lF.Canvas, EUIInputMode::GameAndUI, lF.Consumed);
    lMapping.Evaluate(lF.Input, 1.0 / 60.0, &lF.Consumed);
    CHECK_FALSE(lMapping.GetValue(OPAAX_ID("Jump")).AsBool());
    lF.Input.OnMouseButtonReleased(EKeyCode::Mouse_Left);
    lF.Frame(EUIInputMode::GameAndUI);
    lMapping.Evaluate(lF.Input, 1.0 / 60.0, &lF.Consumed);

    // The pointer off: the same press jumps.
    lF.Input.OnMouseButtonPressed(EKeyCode::Mouse_Left);
    UIInputRouter::Route(lF.Input, lF.Canvas, EUIInputMode::GameAndUI, lF.Consumed, PointerOff());
    lMapping.Evaluate(lF.Input, 1.0 / 60.0, &lF.Consumed);
    CHECK(lMapping.GetValue(OPAAX_ID("Jump")).AsBool());
    CHECK(lF.Clicks == 0);
}

TEST_CASE("UIInputRouter: the pointer on again, the widget under it is hovered at the next move")
{
    Fixture lF;
    lF.Input.OnMouseMoved(960.f, 540.f);
    lF.Frame(EUIInputMode::GameAndUI, PointerOff());
    CHECK(lF.Canvas.GetHovered() == nullptr);

    lF.Input.OnMouseMoved(961.f, 540.f);
    lF.Frame(EUIInputMode::GameAndUI);
    CHECK(lF.Canvas.GetHovered() == lF.Button);
}
// =============================================================================
// A Move only on a move
// =============================================================================
namespace
{
    UIInputRouter::RouteOptions MoveOnMotion()
    {
        UIInputRouter::RouteOptions lOptions;
        lOptions.bMoveOnMotion = true;
        return lOptions;
    }

    /** Puts the button at InOffset from the canvas centre and lays the canvas out, as a slide-in does. */
    void Slide(Fixture& InF, const Vector2F InOffset)
    {
        UIRect lRect;
        lRect.AnchoredPosition = InOffset;
        lRect.SizeDelta        = { 200.f, 80.f };
        InF.Button->SetRect(lRect);
        InF.Canvas.Update();
    }
}

TEST_CASE("UIInputRouter: a button sliding under a still pointer is not hovered until the mouse moves")
{
    Fixture lF;
    Slide(lF, { -600.f, 0.f });   // off to the left, not under the pointer
    lF.Input.OnMouseMoved(960.f, 540.f);
    lF.Frame(EUIInputMode::GameAndUI, MoveOnMotion());
    REQUIRE(lF.Canvas.GetHovered() == nullptr);

    // The menu slides in under the still pointer: no hover (no hover sound), frame after frame.
    Slide(lF, { 0.f, 0.f });
    lF.Frame(EUIInputMode::GameAndUI, MoveOnMotion());
    lF.Frame(EUIInputMode::GameAndUI, MoveOnMotion());
    CHECK(lF.Canvas.GetHovered() == nullptr);

    // The player moves the mouse: hovered.
    lF.Input.OnMouseMoved(962.f, 541.f);
    lF.Frame(EUIInputMode::GameAndUI, MoveOnMotion());
    CHECK(lF.Canvas.GetHovered() == lF.Button);
}

TEST_CASE("UIInputRouter: a still pointer still clicks, and a hovered button sliding away is left at once")
{
    Fixture lF;
    lF.Input.OnMouseMoved(960.f, 540.f);
    lF.Frame(EUIInputMode::GameAndUI, MoveOnMotion());
    REQUIRE(lF.Canvas.GetHovered() == lF.Button);

    // A press without a move: the Move is routed first, so it lands.
    lF.Input.OnMouseButtonPressed(EKeyCode::Mouse_Left);
    lF.Frame(EUIInputMode::GameAndUI, MoveOnMotion());
    lF.Input.OnMouseButtonReleased(EKeyCode::Mouse_Left);
    lF.Frame(EUIInputMode::GameAndUI, MoveOnMotion());
    CHECK(lF.Clicks == 1);

    Slide(lF, { 600.f, 0.f });
    lF.Frame(EUIInputMode::GameAndUI, MoveOnMotion());
    CHECK(lF.Canvas.GetHovered() == nullptr);
}

TEST_CASE("UIInputRouter: a script's forced move hovers under a still pointer")
{
    Fixture lF;
    Slide(lF, { -600.f, 0.f });
    lF.Input.OnMouseMoved(960.f, 540.f);
    lF.Frame(EUIInputMode::GameAndUI, MoveOnMotion());
    Slide(lF, { 0.f, 0.f });

    UIInputRouter::RouteOptions lForced = MoveOnMotion();
    lForced.bForceMove = true;
    lF.Frame(EUIInputMode::GameAndUI, lForced);
    CHECK(lF.Canvas.GetHovered() == lF.Button);
}

TEST_CASE("UIInputRouter: with the option off, a Move every frame hovers a sliding button at once")
{
    Fixture lF;
    Slide(lF, { -600.f, 0.f });
    lF.Input.OnMouseMoved(960.f, 540.f);
    lF.Frame(EUIInputMode::GameAndUI);

    Slide(lF, { 0.f, 0.f });
    lF.Frame(EUIInputMode::GameAndUI);
    CHECK(lF.Canvas.GetHovered() == lF.Button);
}