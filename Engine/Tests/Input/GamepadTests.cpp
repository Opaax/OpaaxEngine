// Suite: gamepads — key indices, state merged over several pads, dead zones, a pad's changes sent as
//   events, its type, and pad bindings through the action evaluator. No pad is needed.
#include <doctest.h>

#include "Core/Maths/Maths.h"
#include "Core/String/OpaaxStringID.hpp"
#include "Input/Gamepad/GamepadTypes.h"
#include "Input/InputEvents.h"
#include "Input/InputKeyNames.h"
#include "Input/InputManager.h"
#include "Input/Mapping/InputActionEvaluator.h"
#include "Input/Mapping/InputTypes.h"

using namespace Opaax;

namespace
{
    /** What SendGamepadChanges sent, in order. */
    struct Sent
    {
        TDynArray<EKeyCode>         Pressed;
        TDynArray<EKeyCode>         Released;
        TDynArray<GamepadAxisMoved> Axes;

        void Compare(const GamepadSnapshot& InBefore, const GamepadSnapshot& InNow)
        {
            SendGamepadChanges(2, InBefore, InNow, [this](Event& InEvent)
            {
                CHECK(InEvent.IsInCategory(EEventCategory::Input));
                CHECK(InEvent.IsInCategory(EEventCategory::Gamepad));
                CHECK_FALSE(InEvent.IsInCategory(EEventCategory::Keyboard));

                EventDispatcher lDispatcher(InEvent);
                lDispatcher.Dispatch<GamepadButtonPressedEvent>([this](GamepadButtonPressedEvent& InButton)
                {
                    CHECK(InButton.GetPayload().Pad == 2u);
                    Pressed.emplace_back(InButton.GetPayload().Button);
                    return false;
                });
                lDispatcher.Dispatch<GamepadButtonReleasedEvent>([this](GamepadButtonReleasedEvent& InButton)
                {
                    Released.emplace_back(InButton.GetPayload().Button);
                    return false;
                });
                lDispatcher.Dispatch<GamepadAxisMovedEvent>([this](GamepadAxisMovedEvent& InAxis)
                {
                    Axes.emplace_back(InAxis.GetPayload());
                    return false;
                });
            });
        }
    };

    /** An evaluator with Move (Axis2D) and Jump (Bool). */
    struct Actions
    {
        InputActionEvaluator Eval;
        InputManager         Input;

        Actions()
        {
            InputAction lMove;
            lMove.Name      = OPAAX_ID("Move");
            lMove.ValueType = EInputValueType::Axis2D;
            Eval.RegisterAction(lMove);

            InputAction lJump;
            lJump.Name      = OPAAX_ID("Jump");
            lJump.ValueType = EInputValueType::Bool;
            Eval.RegisterAction(lJump);
        }

        void AddContext(const char* InName, const Int32 InPriority, const OpaaxStringID InAction, const TDynArray<EKeyCode>& InKeys)
        {
            InputMappingContext lContext;
            lContext.Name     = OpaaxStringID(OpaaxString(InName));
            lContext.Priority = InPriority;
            for (const EKeyCode lKey : InKeys)
            {
                InputKeyBinding lBinding;
                lBinding.Action = InAction;
                lBinding.Key    = lKey;
                lContext.Bindings.emplace_back(lBinding);
            }
            REQUIRE(Eval.AddContext(lContext));
        }

        void Step(const InputKeyMask* InMask = nullptr)
        {
            Eval.Evaluate(Input, 1.0 / 60.0, InMask);
            Input.EndFrame();
        }
    };
}

// =============================================================================
// Key indices
// =============================================================================
TEST_CASE("gamepad: every named key has an index of its own that gives it back")
{
    TFixedArray<bool, INPUT_KEY_COUNT> lTaken{};
    for (const EKeyCode lKey : TEnumValues<EKeyCode>::Values)
    {
        const Uint16 lIndex = KeyIndex(lKey);
        REQUIRE(lIndex < INPUT_KEY_COUNT);
        CHECK_FALSE(lTaken[lIndex]);
        lTaken[lIndex] = true;
        CHECK(KeyFromIndex(lIndex) == lKey);
    }

    // A code nobody has.
    CHECK(KeyIndex(static_cast<EKeyCode>(600)) == INPUT_KEY_COUNT);
    CHECK(KeyIndex(static_cast<EKeyCode>(65535)) == INPUT_KEY_COUNT);
}

TEST_CASE("gamepad: its codes are bindable and read back from their names")
{
    EKeyCode lKey = EKeyCode::None;
    REQUIRE(KeyFromName("Gamepad_Left2D", lKey));
    CHECK(lKey == EKeyCode::Gamepad_Left2D);
    CHECK(IsKeyCodeBindable(EKeyCode::Gamepad_Left2D));
    CHECK(IsKeyCodeBindable(EKeyCode::Gamepad_FaceButton_Bottom));
    CHECK_FALSE(IsKeyCodeBindable(EKeyCode::AnyKey));
}

// =============================================================================
// State
// =============================================================================
TEST_CASE("gamepad: a button is down while any gamepad holds it")
{
    InputManager lInput;

    lInput.OnGamepadButtonPressed(0, EKeyCode::Gamepad_FaceButton_Bottom);
    CHECK(lInput.WasPressedThisFrame(EKeyCode::Gamepad_FaceButton_Bottom));
    CHECK(lInput.WasGamepadPressedThisFrame());
    CHECK_FALSE(lInput.WasKeyboardPressedThisFrame());
    lInput.EndFrame();
    CHECK_FALSE(lInput.WasGamepadPressedThisFrame());

    // Another pad takes it over: no second press, no release when the first lets go.
    lInput.OnGamepadButtonPressed(1, EKeyCode::Gamepad_FaceButton_Bottom);
    CHECK_FALSE(lInput.WasPressedThisFrame(EKeyCode::Gamepad_FaceButton_Bottom));
    lInput.OnGamepadButtonReleased(0, EKeyCode::Gamepad_FaceButton_Bottom);
    CHECK(lInput.IsKeyDown(EKeyCode::Gamepad_FaceButton_Bottom));
    CHECK_FALSE(lInput.WasReleasedThisFrame(EKeyCode::Gamepad_FaceButton_Bottom));

    lInput.OnGamepadButtonReleased(1, EKeyCode::Gamepad_FaceButton_Bottom);
    CHECK_FALSE(lInput.IsKeyDown(EKeyCode::Gamepad_FaceButton_Bottom));
    CHECK(lInput.WasReleasedThisFrame(EKeyCode::Gamepad_FaceButton_Bottom));
}

TEST_CASE("gamepad: a stick reads 0 in its round dead zone and 1 before its edge")
{
    InputManager lInput;   // dead zone 0.2, full at 0.95

    lInput.OnGamepadAxis(0, EKeyCode::Gamepad_LeftX, 0.13f);
    lInput.OnGamepadAxis(0, EKeyCode::Gamepad_LeftY, 0.13f);
    CHECK(lInput.GetKeyValue2D(EKeyCode::Gamepad_Left2D).x == 0.f);
    CHECK(lInput.GetKeyValue2D(EKeyCode::Gamepad_Left2D).y == 0.f);

    // Past the zone, a small part on one axis counts: the zone is the stick's, not each axis's.
    lInput.OnGamepadAxis(0, EKeyCode::Gamepad_LeftX, 0.96f);
    lInput.OnGamepadAxis(0, EKeyCode::Gamepad_LeftY, 0.1f);
    const Vector2F lStick = lInput.GetKeyValue2D(EKeyCode::Gamepad_Left2D);
    CHECK(lStick.x > 0.99f);
    CHECK(lStick.y > 0.09f);
    CHECK(lInput.GetKeyValue(EKeyCode::Gamepad_LeftX) == lStick.x);
    CHECK(lInput.GetKeyValue(EKeyCode::Gamepad_Left2D) == doctest::Approx(1.f));
    CHECK(lInput.GetKeyValue2D(EKeyCode::Gamepad_Right2D).x == 0.f);

    // Halfway through what is left.
    lInput.OnGamepadAxis(0, EKeyCode::Gamepad_LeftX, 0.575f);
    lInput.OnGamepadAxis(0, EKeyCode::Gamepad_LeftY, 0.f);
    CHECK(lInput.GetKeyValue(EKeyCode::Gamepad_LeftX) == doctest::Approx(0.5f));
}

TEST_CASE("gamepad: the stick moved the most is the one read")
{
    InputManager lInput;
    lInput.OnGamepadAxis(0, EKeyCode::Gamepad_LeftX, 0.4f);
    lInput.OnGamepadAxis(1, EKeyCode::Gamepad_LeftX, -1.f);
    CHECK(lInput.GetKeyValue(EKeyCode::Gamepad_LeftX) == doctest::Approx(-1.f));

    lInput.OnGamepadAxis(1, EKeyCode::Gamepad_LeftX, 0.f);
    CHECK(lInput.GetKeyValue(EKeyCode::Gamepad_LeftX) > 0.f);
}

TEST_CASE("gamepad: a trigger is a value and a button, pressed and released at two values")
{
    InputManager    lInput;
    GamepadSettings lSettings;
    lSettings.TriggerDeadZone = 0.f;   // the value read is the one given
    lInput.SetGamepadSettings(lSettings);

    lInput.OnGamepadAxis(0, EKeyCode::Gamepad_RightTriggerAxis, 0.45f);
    CHECK(lInput.GetKeyValue(EKeyCode::Gamepad_RightTriggerAxis) == doctest::Approx(0.45f));
    CHECK_FALSE(lInput.IsKeyDown(EKeyCode::Gamepad_RightTrigger));

    lInput.OnGamepadAxis(0, EKeyCode::Gamepad_RightTriggerAxis, 0.55f);
    CHECK(lInput.WasPressedThisFrame(EKeyCode::Gamepad_RightTrigger));
    lInput.EndFrame();

    // Between the two: still held, and no flicker.
    lInput.OnGamepadAxis(0, EKeyCode::Gamepad_RightTriggerAxis, 0.45f);
    CHECK(lInput.IsKeyDown(EKeyCode::Gamepad_RightTrigger));

    lInput.OnGamepadAxis(0, EKeyCode::Gamepad_RightTriggerAxis, 0.3f);
    CHECK(lInput.WasReleasedThisFrame(EKeyCode::Gamepad_RightTrigger));
    CHECK_FALSE(lInput.IsKeyDown(EKeyCode::Gamepad_LeftTrigger));
}

TEST_CASE("gamepad: a stick's directions are buttons, up being positive")
{
    InputManager lInput;
    lInput.OnGamepadAxis(0, EKeyCode::Gamepad_LeftY, 1.f);
    CHECK(lInput.IsKeyDown(EKeyCode::Gamepad_LeftStick_Up));
    CHECK_FALSE(lInput.IsKeyDown(EKeyCode::Gamepad_LeftStick_Down));

    lInput.OnGamepadAxis(0, EKeyCode::Gamepad_LeftY, -1.f);
    CHECK_FALSE(lInput.IsKeyDown(EKeyCode::Gamepad_LeftStick_Up));
    CHECK(lInput.IsKeyDown(EKeyCode::Gamepad_LeftStick_Down));

    lInput.OnGamepadAxis(0, EKeyCode::Gamepad_RightX, -1.f);
    CHECK(lInput.IsKeyDown(EKeyCode::Gamepad_RightStick_Left));
}

TEST_CASE("gamepad: unplugged, it releases what it held")
{
    InputManager lInput;
    lInput.OnGamepadConnected(0, EGamepadType::PlayStation, "Pad");
    CHECK(lInput.IsGamepadConnected(0));
    CHECK(lInput.GetGamepadType(0) == EGamepadType::PlayStation);
    CHECK_FALSE(lInput.IsGamepadConnected(1));

    lInput.OnGamepadButtonPressed(0, EKeyCode::Gamepad_DPad_Left);
    lInput.OnGamepadAxis(0, EKeyCode::Gamepad_LeftX, 1.f);
    lInput.EndFrame();

    lInput.OnGamepadDisconnected(0);
    CHECK_FALSE(lInput.IsGamepadConnected(0));
    CHECK(lInput.WasReleasedThisFrame(EKeyCode::Gamepad_DPad_Left));
    CHECK(lInput.WasReleasedThisFrame(EKeyCode::Gamepad_LeftStick_Right));
    CHECK(lInput.GetKeyValue(EKeyCode::Gamepad_LeftX) == 0.f);
    CHECK(lInput.GetKeysDown().empty());
}

TEST_CASE("gamepad: a reset forgets what is held, not that it is connected")
{
    InputManager lInput;
    lInput.OnGamepadConnected(0, EGamepadType::Xbox, "Pad");
    lInput.OnGamepadAxis(0, EKeyCode::Gamepad_LeftX, 1.f);
    lInput.ResetState();
    CHECK(lInput.GetKeyValue(EKeyCode::Gamepad_LeftX) == 0.f);
    CHECK(lInput.GetKeysDown().empty());
    CHECK(lInput.IsGamepadConnected(0));

    // The stick is still pushed: the next poll says so again.
    lInput.OnGamepadAxis(0, EKeyCode::Gamepad_LeftX, 1.f);
    CHECK(lInput.IsKeyDown(EKeyCode::Gamepad_LeftStick_Right));
}

TEST_CASE("gamepad: the settings say how many are read, one by default")
{
    GamepadSettings lSettings;
    CHECK(lSettings.GetReadCount() == 1u);

    for (const Int32 lNone : { 0, -1, -20 })
    {
        lSettings.MaxGamepads = lNone;
        CHECK(lSettings.GetReadCount() == 0u);
    }

    lSettings.MaxGamepads = 3;
    CHECK(lSettings.GetReadCount() == 3u);
    lSettings.MaxGamepads = 20;   // a file written by hand
    CHECK(lSettings.GetReadCount() == MAX_GAMEPADS);
}

TEST_CASE("gamepad: a pad past the last, and an axis pressed like a button, are ignored")
{
    InputManager lInput;
    lInput.OnGamepadConnected(MAX_GAMEPADS, EGamepadType::Xbox, "Pad");
    lInput.OnGamepadButtonPressed(MAX_GAMEPADS, EKeyCode::Gamepad_FaceButton_Bottom);
    lInput.OnGamepadAxis(MAX_GAMEPADS, EKeyCode::Gamepad_LeftX, 1.f);
    lInput.OnGamepadButtonPressed(0, EKeyCode::Gamepad_LeftX);
    lInput.OnGamepadButtonPressed(0, EKeyCode::Space);
    CHECK_FALSE(lInput.IsGamepadConnected(MAX_GAMEPADS));
    CHECK(lInput.GetKeysDown().empty());
}

// =============================================================================
// What changed between two polls
// =============================================================================
TEST_CASE("gamepad: the changes between two polls are sent, and an axis for as long as it is moved")
{
    GamepadSnapshot lRest;
    lRest.bConnected = true;

    GamepadSnapshot lHeld = lRest;
    lHeld.Buttons[0] = true;                                    // FaceButton_Bottom
    lHeld.Buttons[13] = true;                                   // DPad_Left
    lHeld.Axes[GamepadAxisIndex(EKeyCode::Gamepad_LeftY)] = 0.7f;

    Sent lFirst;
    lFirst.Compare(lRest, lHeld);
    REQUIRE(lFirst.Pressed.size() == 2u);
    CHECK(lFirst.Pressed[0] == EKeyCode::Gamepad_FaceButton_Bottom);
    CHECK(lFirst.Pressed[1] == EKeyCode::Gamepad_DPad_Left);
    REQUIRE(lFirst.Axes.size() == 1u);
    CHECK(lFirst.Axes[0].Axis == EKeyCode::Gamepad_LeftY);
    CHECK(lFirst.Axes[0].Value == 0.7f);

    // Nothing moved: the buttons say nothing, the stick is said again.
    Sent lSame;
    lSame.Compare(lHeld, lHeld);
    CHECK(lSame.Pressed.empty());
    CHECK(lSame.Released.empty());
    CHECK(lSame.Axes.size() == 1u);

    // Back at rest: once.
    Sent lBack;
    lBack.Compare(lHeld, lRest);
    CHECK(lBack.Released.size() == 2u);
    REQUIRE(lBack.Axes.size() == 1u);
    CHECK(lBack.Axes[0].Value == 0.f);

    Sent lStill;
    lStill.Compare(lRest, lRest);
    CHECK(lStill.Axes.empty());

    // A pad that is gone says nothing.
    Sent lGone;
    lGone.Compare(lHeld, GamepadSnapshot{});
    CHECK(lGone.Released.empty());
    CHECK(lGone.Axes.empty());
}

TEST_CASE("gamepad: the events sent for a gamepad drive the input manager")
{
    InputManager lInput;
    const auto   lFeed = [&lInput](Event& InEvent) { lInput.OnGamepadEvent(InEvent); };

    GamepadSnapshot lRest;
    lRest.bConnected = true;
    GamepadSnapshot lMoved = lRest;
    lMoved.Buttons[GamepadKeyIndex(EKeyCode::Gamepad_FaceButton_Bottom)] = true;
    lMoved.Axes[GamepadAxisIndex(EKeyCode::Gamepad_RightX)]              = -1.f;

    SendGamepadChanges(0, lRest, lMoved, lFeed);
    CHECK(lInput.IsKeyDown(EKeyCode::Gamepad_FaceButton_Bottom));
    CHECK(lInput.IsKeyDown(EKeyCode::Gamepad_RightStick_Left));
    CHECK_FALSE(lInput.IsKeyDown(EKeyCode::Gamepad_LeftStick_Left));
    CHECK(lInput.GetKeyValue2D(EKeyCode::Gamepad_Right2D).x == doctest::Approx(-1.f));

    SendGamepadChanges(0, lMoved, lRest, lFeed);
    CHECK_FALSE(lInput.IsKeyDown(EKeyCode::Gamepad_FaceButton_Bottom));
    CHECK_FALSE(lInput.IsKeyDown(EKeyCode::Gamepad_RightStick_Left));

    KeyPressedEvent lKey(EKeyCode::Space, false);
    lInput.OnGamepadEvent(lKey);
    CHECK_FALSE(lInput.IsKeyDown(EKeyCode::Space));
}

TEST_CASE("gamepad: the one in use pressed last, else is the first one connected")
{
    InputManager lInput;
    CHECK_FALSE(lInput.FindGamepadInUse().has_value());

    lInput.OnGamepadConnected(1, EGamepadType::Xbox, "One");
    lInput.OnGamepadConnected(2, EGamepadType::Switch, "Two");
    CHECK(lInput.FindGamepadInUse() == TOptional<Uint32>(1u));

    lInput.OnGamepadButtonPressed(2, EKeyCode::Gamepad_FaceButton_Bottom);
    CHECK(lInput.FindGamepadInUse() == TOptional<Uint32>(2u));

    lInput.OnGamepadDisconnected(2);
    CHECK(lInput.FindGamepadInUse() == TOptional<Uint32>(1u));

    lInput.OnGamepadDisconnected(1);
    CHECK_FALSE(lInput.FindGamepadInUse().has_value());
}

TEST_CASE("gamepad: its type comes from the maker's id, else from its name")
{
    CHECK(GamepadTypeOf("030000005e040000ea02000001030000", "") == EGamepadType::Xbox);
    CHECK(GamepadTypeOf("050000004C050000E60C000000810000", "") == EGamepadType::PlayStation);
    CHECK(GamepadTypeOf("050000007e0500000920000001800000", "Pro Controller") == EGamepadType::Switch);
    CHECK(GamepadTypeOf("78696e70757401000000000000000000", "") == EGamepadType::Xbox);

    CHECK(GamepadTypeOf("", "DualSense Wireless Controller") == EGamepadType::PlayStation);
    CHECK(GamepadTypeOf("03000000c82d00000060000000000000", "8BitDo Pro 2") == EGamepadType::Generic);
    CHECK(GamepadTypeOf("", "") == EGamepadType::Generic);

    // A maker not known, or a GUID cut short: the name says it.
    CHECK(GamepadTypeOf("03000000c82d00000060000000000000", "Switch Pro clone") == EGamepadType::Switch);
    CHECK(GamepadTypeOf("0300000", "Xbox pad") == EGamepadType::Xbox);
}

// =============================================================================
// Through the actions
// =============================================================================
TEST_CASE("gamepad: one action takes the keyboard and the gamepad")
{
    Actions lGame;
    lGame.AddContext("Game", 0, OPAAX_ID("Jump"), { EKeyCode::Space, EKeyCode::Gamepad_FaceButton_Bottom });

    lGame.Input.OnGamepadButtonPressed(0, EKeyCode::Gamepad_FaceButton_Bottom);
    lGame.Step();
    CHECK(lGame.Eval.FindState(OPAAX_ID("Jump"))->bStarted);

    lGame.Input.OnGamepadButtonReleased(0, EKeyCode::Gamepad_FaceButton_Bottom);
    lGame.Step();
    CHECK(lGame.Eval.FindState(OPAAX_ID("Jump"))->bCompleted);

    lGame.Input.OnKeyPressed(EKeyCode::Space, false);
    lGame.Step();
    CHECK(lGame.Eval.FindState(OPAAX_ID("Jump"))->bStarted);
}

TEST_CASE("gamepad: one mapping gives an action a whole stick")
{
    Actions lGame;
    lGame.AddContext("Game", 0, OPAAX_ID("Move"), { EKeyCode::Gamepad_Left2D });

    lGame.Input.OnGamepadAxis(0, EKeyCode::Gamepad_LeftX, -0.6f);
    lGame.Input.OnGamepadAxis(0, EKeyCode::Gamepad_LeftY, 0.8f);
    lGame.Step();

    const Vector2F lMove = lGame.Eval.GetValue(OPAAX_ID("Move")).AsAxis2D();
    CHECK(lMove.x == doctest::Approx(-0.6f));
    CHECK(lMove.y == doctest::Approx(0.8f));

    // Straight up only: the action is on, though x is 0.
    lGame.Input.OnGamepadAxis(0, EKeyCode::Gamepad_LeftX, 0.f);
    lGame.Input.OnGamepadAxis(0, EKeyCode::Gamepad_LeftY, 1.f);
    lGame.Step();
    CHECK(lGame.Eval.FindState(OPAAX_ID("Move"))->bTriggered);
}

TEST_CASE("gamepad: a stick used by the context above is not left to the one below under another code")
{
    Actions lGame;
    lGame.AddContext("Game", 0, OPAAX_ID("Move"), { EKeyCode::Gamepad_Left2D });
    lGame.AddContext("Menu", 10, OPAAX_ID("Jump"), { EKeyCode::Gamepad_LeftStick_Up });

    lGame.Input.OnGamepadAxis(0, EKeyCode::Gamepad_LeftY, 1.f);
    lGame.Step();
    CHECK(lGame.Eval.FindState(OPAAX_ID("Jump"))->bTriggered);
    CHECK_FALSE(lGame.Eval.FindState(OPAAX_ID("Move"))->bTriggered);
}

TEST_CASE("gamepad: consuming a key takes every code of its stick or trigger, and no other")
{
    InputKeyMask lMask{};
    ConsumeKey(lMask, EKeyCode::Gamepad_LeftStick_Up);
    CHECK(lMask[KeyIndex(EKeyCode::Gamepad_LeftStick_Up)]);
    CHECK(lMask[KeyIndex(EKeyCode::Gamepad_LeftStick_Down)]);
    CHECK(lMask[KeyIndex(EKeyCode::Gamepad_LeftY)]);
    CHECK(lMask[KeyIndex(EKeyCode::Gamepad_Left2D)]);
    CHECK_FALSE(lMask[KeyIndex(EKeyCode::Gamepad_LeftX)]);
    CHECK_FALSE(lMask[KeyIndex(EKeyCode::Gamepad_Right2D)]);

    // The stick pressed down is a button of its own.
    CHECK_FALSE(lMask[KeyIndex(EKeyCode::Gamepad_LeftStick)]);

    InputKeyMask lButton{};
    ConsumeKey(lButton, EKeyCode::Gamepad_FaceButton_Bottom);
    ConsumeKey(lButton, static_cast<EKeyCode>(65535));   // no key: ignored
    Uint32 lCount = 0;
    for (const bool bTaken : lButton) { if (bTaken) { ++lCount; } }
    CHECK(lCount == 1u);
}
