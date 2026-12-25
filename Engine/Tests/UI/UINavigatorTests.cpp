// Suite: UINavigator (UI/Navigation/UINavigator.h) through the UI's input router — keys and gamepad
// buttons to directions, Accept and Back: the repeat at 60 and 240 Hz, keys held across a menu's
// opening and closing, the Switch swap, and which keys the game still gets.
#include <doctest.h>

#include "Input/InputManager.h"
#include "Input/Mapping/InputContextContent.h"
#include "UI/Navigation/UINavigator.h"
#include "UI/UICanvas.h"
#include "UI/UIInputRouter.h"
#include "UI/Widgets/UIButton.h"
#include "UI/Widgets/UIPanel.h"

using namespace Opaax;

namespace
{
    constexpr double FRAME_60  = 1.0 / 60.0;
    constexpr double FRAME_240 = 1.0 / 240.0;

    constexpr EKeyCode BOTTOM = EKeyCode::Gamepad_FaceButton_Bottom;
    constexpr EKeyCode RIGHT_BUTTON = EKeyCode::Gamepad_FaceButton_Right;

    /** A panel that counts what no button took. */
    class NavCounter final : public UIWidget
    {
        OPAAX_OBJECT(NavCounter, UIWidget)

    public:
        TDynArray<EUINavAction> Asked;

        EUIReply OnNavEvent(const UINavEvent& InEvent) override
        {
            if (InEvent.Phase == EUINavPhase::Pressed || InEvent.Phase == EUINavPhase::Repeated)
            {
                Asked.push_back(InEvent.Action);
            }
            return EUIReply::Handled;
        }
    };

    InputContextContent MakeContext()
    {
        InputContextContent lContent;
        const auto lBind = [&lContent](const EUINavAction InAction, const TInitArray<EKeyCode> InKeys)
        {
            InputAction lAction;
            lAction.Name = UINavigator::ActionName(InAction);
            lContent.Actions.push_back(lAction);
            for (const EKeyCode lKey : InKeys)
            {
                InputKeyBinding lBinding;
                lBinding.Action = lAction.Name;
                lBinding.Key    = lKey;
                lContent.Bindings.push_back(lBinding);
            }
        };
        lBind(EUINavAction::Up, { EKeyCode::Up, EKeyCode::Gamepad_LeftStick_Up });
        lBind(EUINavAction::Down, { EKeyCode::Down, EKeyCode::Gamepad_LeftStick_Down });
        lBind(EUINavAction::Left, { EKeyCode::Left, EKeyCode::Gamepad_LeftStick_Left });
        lBind(EUINavAction::Right, { EKeyCode::Right, EKeyCode::Gamepad_LeftStick_Right });
        lBind(EUINavAction::Accept, { EKeyCode::Enter, EKeyCode::Space, BOTTOM });
        lBind(EUINavAction::Back, { EKeyCode::Escape, RIGHT_BUTTON });
        return lContent;
    }

    struct Fixture
    {
        InputManager Input;
        UICanvas     Canvas{ 1080.f };
        UINavigator  Navigator;
        NavCounter*  Screen = nullptr;
        InputKeyMask Consumed{};
        EUIInputMode Mode = EUIInputMode::GameAndUI;

        Fixture()
        {
            Canvas.SetTargetSize(1920, 1080);
            Screen = static_cast<NavCounter*>(Canvas.Root().AddChild(NewObject<NavCounter>()));
            Navigator.SetContext(MakeContext());
            Canvas.Update();
        }

        void Frame(const double InSeconds = FRAME_60)
        {
            UIInputRouter::RouteOptions lOptions;
            lOptions.Navigator = &Navigator;
            lOptions.DeltaTime = InSeconds;
            UIInputRouter::Route(Input, Canvas, Mode, Consumed, lOptions);
            Input.EndFrame();
        }

        /** Opens InTree as a game does: after the frame's input, so the next frame finds it. */
        void Open(UIWidget& InTree)
        {
            Canvas.FocusScreen(InTree);
            Frame();
        }

        void Press(const EKeyCode InKey)   { Input.OnKeyPressed(InKey, false); Frame(); }
        void Release(const EKeyCode InKey) { Input.OnKeyReleased(InKey); Frame(); }

        /** Whether the game would get InKey this frame. */
        bool GameGets(const EKeyCode InKey) const { return !Consumed[KeyIndex(InKey)]; }

        Uint64 Asked() const { return Screen->Asked.size(); }
    };
}

TEST_CASE("UINavigator: without a screen the game keeps every key")
{
    Fixture lF;
    for (const EKeyCode lKey : { EKeyCode::Up, EKeyCode::Space, EKeyCode::Escape, BOTTOM })
    {
        lF.Press(lKey);
        CHECK(lF.GameGets(lKey));
        lF.Release(lKey);
    }
    CHECK(lF.Asked() == 0);
}

TEST_CASE("UINavigator: in a screen, each key asks its action once, and the game does not get it")
{
    Fixture lF;
    lF.Open(*lF.Screen);
    for (const EKeyCode lKey : { EKeyCode::Down, EKeyCode::Right, EKeyCode::Enter, RIGHT_BUTTON })
    {
        lF.Press(lKey);
        CHECK_FALSE(lF.GameGets(lKey));
        lF.Release(lKey);
    }
    CHECK(lF.Screen->Asked == TDynArray<EUINavAction>{ EUINavAction::Down, EUINavAction::Right, EUINavAction::Accept,
                                                       EUINavAction::Back });

    lF.Press(EKeyCode::W);
    CHECK(lF.GameGets(EKeyCode::W));   // not one of the menu's
}

TEST_CASE("UINavigator: a held direction repeats after the delay, at the same pace at 60 and 240 Hz")
{
    for (const double lFrame : { FRAME_60, FRAME_240 })
    {
        CAPTURE(lFrame);
        Fixture lF;
        lF.Navigator.SetRepeat(0.4f, 0.1f);
        lF.Open(*lF.Screen);
        lF.Input.OnKeyPressed(EKeyCode::Down, false);
        lF.Frame(lFrame);

        const auto lRun = [&lF, lFrame](const double InSeconds)
        {
            const Uint32 lFrames = static_cast<Uint32>(InSeconds / lFrame + 0.5);
            for (Uint32 lIndex = 0; lIndex < lFrames; ++lIndex) { lF.Frame(lFrame); }
        };
        lRun(0.35);
        CHECK(lF.Asked() == 1);
        lRun(0.10);   // at 0.45: the one due at 0.4
        CHECK(lF.Asked() == 2);
        lRun(1.0);    // at 1.45: ten more, 0.5 to 1.4
        CHECK(lF.Asked() == 12);

        lF.Release(EKeyCode::Down);
        lRun(1.0);
        CHECK(lF.Asked() == 12);
    }
}

TEST_CASE("UINavigator: an interval of 0 does not repeat, and a long frame repeats once")
{
    Fixture lF;
    lF.Open(*lF.Screen);

    lF.Navigator.SetRepeat(0.1f, 0.f);
    lF.Press(EKeyCode::Down);
    lF.Frame(5.0);
    CHECK(lF.Asked() == 1);
    lF.Release(EKeyCode::Down);

    lF.Navigator.SetRepeat(0.1f, 0.1f);
    lF.Press(EKeyCode::Down);
    lF.Frame(5.0);
    CHECK(lF.Asked() == 3);
    lF.Frame(FRAME_60);
    CHECK(lF.Asked() == 3);
}

TEST_CASE("UINavigator: a stick turned from one direction to the next asks the next one")
{
    Fixture lF;
    lF.Open(*lF.Screen);
    lF.Press(EKeyCode::Gamepad_LeftStick_Down);
    lF.Press(EKeyCode::Gamepad_LeftStick_Right);   // both held, on the diagonal
    lF.Release(EKeyCode::Gamepad_LeftStick_Down);
    CHECK(lF.Screen->Asked == TDynArray<EUINavAction>{ EUINavAction::Down, EUINavAction::Right });
}

TEST_CASE("UINavigator: a key held when the menu opens asks nothing until pressed again")
{
    Fixture lF;
    lF.Press(EKeyCode::Escape);   // the game opens its menu with it
    lF.Open(*lF.Screen);
    for (Uint32 lIndex = 0; lIndex < 60; ++lIndex) { lF.Frame(); }
    lF.Release(EKeyCode::Escape);
    CHECK(lF.Asked() == 0);
    lF.Press(EKeyCode::Escape);
    CHECK(lF.Asked() == 1);
}

TEST_CASE("UINavigator: a key pressed in the frame the menu opens asks nothing")
{
    Fixture lF;
    lF.Input.OnKeyPressed(EKeyCode::Escape, false);
    lF.Canvas.FocusScreen(*lF.Screen);   // opened by it, before the UI's turn in the same frame
    lF.Frame();
    lF.Release(EKeyCode::Escape);
    CHECK(lF.Asked() == 0);
}

TEST_CASE("UINavigator: a key held when the menu closes stays from the game until released")
{
    Fixture lF;
    lF.Open(*lF.Screen);
    lF.Press(BOTTOM);
    lF.Canvas.ReleaseScreen(*lF.Screen);

    SUBCASE("UI and game") {}
    SUBCASE("game only")   { lF.Mode = EUIInputMode::GameOnly; }

    lF.Frame();
    CHECK_FALSE(lF.GameGets(BOTTOM));
    lF.Release(BOTTOM);
    lF.Press(BOTTOM);
    CHECK(lF.GameGets(BOTTOM));
}

TEST_CASE("UINavigator: swapped, Accept is on the right and Back at the bottom; the keyboard is as it was")
{
    Fixture lF;
    lF.Navigator.SetFaceButtonsSwapped(true);
    lF.Open(*lF.Screen);
    for (const EKeyCode lKey : { RIGHT_BUTTON, BOTTOM, EKeyCode::Enter })
    {
        lF.Press(lKey);
        CHECK_FALSE(lF.GameGets(lKey));
        lF.Release(lKey);
    }
    lF.Navigator.SetFaceButtonsSwapped(false);
    lF.Press(BOTTOM);
    CHECK(lF.Screen->Asked == TDynArray<EUINavAction>{ EUINavAction::Accept, EUINavAction::Back, EUINavAction::Accept,
                                                       EUINavAction::Accept });
}

TEST_CASE("UINavigator: a mode that gives the UI nothing cancels a press under way")
{
    Fixture lF;
    UIButton* const lButton = static_cast<UIButton*>(lF.Canvas.Root().AddChild(NewObject<UIButton>()));
    Uint32 lClicks = 0;
    lButton->OnClick.Add([&lClicks]() { ++lClicks; });
    lF.Open(*lButton);

    lF.Press(EKeyCode::Enter);
    CHECK(lF.Canvas.GetNavPressed() == lButton);
    lF.Mode = EUIInputMode::GameOnly;
    lF.Frame();
    CHECK(lF.Canvas.GetNavPressed() == nullptr);
    lF.Mode = EUIInputMode::GameAndUI;
    lF.Release(EKeyCode::Enter);
    CHECK(lClicks == 0);

    lF.Press(EKeyCode::Enter);
    lF.Release(EKeyCode::Enter);
    CHECK(lClicks == 1);
}
