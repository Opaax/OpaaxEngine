// Suite: input device — which device the player uses, from what each frame's input did
// (InputDeviceTracker); the click that only brings a hidden cursor back (PointerWake); and a key waited
// for on one device, of one kind (KeyCapture, the subsystem's capture of a slot).
#include <doctest.h>

#include "InputTestGame.h"

#include "Input/Device/InputDeviceTracker.h"
#include "Input/InputConfigData.h"
#include "Input/InputManager.h"
#include "Input/Mapping/KeyCapture.h"
#include "UI/Cursor/PointerWake.h"

using namespace Opaax;
using namespace InputTesting;

namespace
{
    struct DeviceFixture
    {
        InputManager        Input;
        InputDeviceSettings Settings;   // 10 pixels, 0.25 of a stick
        InputDeviceTracker  Tracker;

        /** One frame. @return Whether something changed */
        bool Frame(const float InSeconds = 1.f / 60.f)
        {
            const bool bChanged = Tracker.Update(Input, Settings, InSeconds);
            Input.EndFrame();
            return bChanged;
        }

        void TapPad(const EKeyCode InButton, const Uint32 InPad = 0)
        {
            Input.OnGamepadButtonPressed(InPad, InButton);
            Input.OnGamepadButtonReleased(InPad, InButton);
        }

        bool OnGamepad() const { return Tracker.GetDevice() == EInputDevice::Gamepad; }
    };
}

// =============================================================================
// Which device
// =============================================================================
TEST_CASE("input device: the keyboard until a gamepad is used, and back at a key, a click or the wheel")
{
    DeviceFixture lFix;
    CHECK_FALSE(lFix.Frame());
    CHECK_FALSE(lFix.OnGamepad());

    lFix.TapPad(EKeyCode::Gamepad_FaceButton_Bottom);
    CHECK(lFix.Frame());
    CHECK(lFix.OnGamepad());
    CHECK_FALSE(lFix.Frame());   // told once

    lFix.Input.OnKeyPressed(EKeyCode::W, false);
    CHECK(lFix.Frame());
    CHECK_FALSE(lFix.OnGamepad());

    lFix.TapPad(EKeyCode::Gamepad_DPad_Up);
    CHECK(lFix.Frame());
    lFix.Input.OnMouseButtonPressed(EKeyCode::Mouse_Right);
    CHECK(lFix.Frame());
    CHECK_FALSE(lFix.OnGamepad());

    lFix.TapPad(EKeyCode::Gamepad_DPad_Up);
    CHECK(lFix.Frame());
    lFix.Input.OnMouseScrolled(0.f, 0.3f);   // a touchpad's part of a notch
    CHECK(lFix.Frame());
    CHECK_FALSE(lFix.OnGamepad());
}

TEST_CASE("input device: the mouse switches after a real move, at 60 and 240 Hz")
{
    for (const float lHertz : { 60.f, 240.f })
    {
        CAPTURE(lHertz);
        DeviceFixture lFix;
        lFix.Input.OnMouseMoved(100.f, 100.f);
        lFix.TapPad(EKeyCode::Gamepad_FaceButton_Bottom);
        lFix.Frame(1.f / lHertz);
        REQUIRE(lFix.OnGamepad());

        // A bumped table, again and again: each time it stops, the travel starts over.
        for (int lBump = 0; lBump < 6; ++lBump)
        {
            lFix.Input.OnMouseMoved(100.f + (lBump % 2 == 0 ? 3.f : 0.f), 100.f);
            lFix.Frame(1.f / lHertz);
            for (float lStill = 0.f; lStill < 0.3f; lStill += 1.f / lHertz) { lFix.Frame(1.f / lHertz); }
        }
        CHECK(lFix.OnGamepad());

        // A slow move that goes on: 2 pixels a frame.
        lFix.Input.OnMouseMoved(100.f, 100.f);
        lFix.Frame(1.f / lHertz);
        for (int lStep = 0; lStep < 4; ++lStep)
        {
            lFix.Input.OnMouseMoved(100.f + static_cast<float>(lStep + 1) * 2.f, 100.f);
            lFix.Frame(1.f / lHertz);
        }
        CHECK(lFix.OnGamepad());   // 8 pixels
        lFix.Input.OnMouseMoved(110.f, 100.f);
        CHECK(lFix.Frame(1.f / lHertz));
        CHECK_FALSE(lFix.OnGamepad());
    }
}

TEST_CASE("input device: a stick switches when it leaves rest, not while it is held or drifts")
{
    DeviceFixture lFix;

    // In its dead zone, then a little out of it: a worn stick.
    lFix.Input.OnGamepadAxis(0, EKeyCode::Gamepad_LeftX, 0.15f);
    CHECK_FALSE(lFix.Frame());
    lFix.Input.OnGamepadAxis(0, EKeyCode::Gamepad_LeftX, 0.25f);
    CHECK_FALSE(lFix.Frame());

    lFix.Input.OnGamepadAxis(0, EKeyCode::Gamepad_LeftX, 0.45f);
    CHECK(lFix.Frame());
    CHECK(lFix.OnGamepad());

    // Held there while a key is pressed: the keyboard, and it stays.
    lFix.Input.OnKeyPressed(EKeyCode::W, false);
    CHECK(lFix.Frame());
    lFix.Input.OnGamepadAxis(0, EKeyCode::Gamepad_LeftX, 0.45f);
    CHECK_FALSE(lFix.Frame());
    CHECK_FALSE(lFix.OnGamepad());

    // Back at rest, then moved again.
    lFix.Input.OnGamepadAxis(0, EKeyCode::Gamepad_LeftX, 0.f);
    CHECK_FALSE(lFix.Frame());
    lFix.Input.OnGamepadAxis(0, EKeyCode::Gamepad_LeftX, 0.45f);
    CHECK(lFix.Frame());

    // A trigger too.
    lFix.Input.OnGamepadAxis(0, EKeyCode::Gamepad_LeftX, 0.f);
    lFix.Input.OnKeyPressed(EKeyCode::S, false);
    CHECK(lFix.Frame());
    lFix.Input.OnGamepadAxis(0, EKeyCode::Gamepad_RightTriggerAxis, 0.4f);
    CHECK(lFix.Frame());
    CHECK(lFix.OnGamepad());
}

TEST_CASE("input device: the gamepad's type is the one used last; the last one unplugged gives the keyboard back")
{
    DeviceFixture lFix;
    CHECK(lFix.Tracker.GetGamepadType() == EGamepadType::Generic);

    // Plugged in is not used: only its type is known.
    lFix.Input.OnGamepadConnected(0, EGamepadType::Xbox, "Pad A");
    lFix.Input.OnGamepadConnected(1, EGamepadType::Switch, "Pad B");
    CHECK_FALSE(lFix.Frame());
    CHECK(lFix.Tracker.GetGamepadType() == EGamepadType::Xbox);

    lFix.TapPad(EKeyCode::Gamepad_FaceButton_Bottom, 0);
    CHECK(lFix.Frame());

    // Another gamepad: the same device, other icons.
    lFix.TapPad(EKeyCode::Gamepad_FaceButton_Bottom, 1);
    CHECK(lFix.Frame());
    CHECK(lFix.Tracker.GetGamepadType() == EGamepadType::Switch);

    lFix.Input.OnGamepadDisconnected(1);
    CHECK(lFix.Frame());
    CHECK(lFix.OnGamepad());
    CHECK(lFix.Tracker.GetGamepadType() == EGamepadType::Xbox);

    lFix.Input.OnGamepadDisconnected(0);
    CHECK(lFix.Frame());
    CHECK_FALSE(lFix.OnGamepad());
    CHECK(lFix.Tracker.GetGamepadType() == EGamepadType::Xbox);
}

// =============================================================================
// The click that brings the cursor back
// =============================================================================
TEST_CASE("pointer wake: a button pressed on a hidden cursor is held back, its release included")
{
    InputManager lInput;
    PointerWake  lWake;
    const Uint16 lLeft = KeyIndex(EKeyCode::Mouse_Left);

    lInput.OnMouseButtonPressed(EKeyCode::Mouse_Left);
    lWake.Update(lInput, true);
    CHECK(lWake.IsHolding());
    CHECK(lWake.GetHeld()[lLeft]);
    CHECK_FALSE(lWake.GetHeld()[KeyIndex(EKeyCode::Mouse_Right)]);
    lInput.EndFrame();

    // The cursor shows by now.
    lWake.Update(lInput, false);
    CHECK(lWake.IsHolding());
    lInput.EndFrame();

    lInput.OnMouseButtonReleased(EKeyCode::Mouse_Left);
    lWake.Update(lInput, false);
    CHECK(lWake.IsHolding());
    lInput.EndFrame();
    lWake.Update(lInput, false);
    CHECK_FALSE(lWake.IsHolding());

    // The next click is a click.
    lInput.OnMouseButtonPressed(EKeyCode::Mouse_Left);
    lWake.Update(lInput, false);
    CHECK_FALSE(lWake.IsHolding());
}

// =============================================================================
// A key of one device, of one kind
// =============================================================================
TEST_CASE("key capture: for a button of the gamepad, no keyboard and no whole stick is taken")
{
    InputManager lInput;
    KeyCapture   lCapture;
    lCapture.Begin(lInput, EKeyCode::Gamepad_FaceButton_Bottom);

    lInput.OnKeyPressed(EKeyCode::G, false);
    lInput.OnMouseButtonPressed(EKeyCode::Mouse_Left);
    CHECK_FALSE(lCapture.Update(lInput).has_value());
    lInput.EndFrame();

    // A stick's direction is a button.
    lInput.OnGamepadAxis(0, EKeyCode::Gamepad_LeftY, 1.f);
    const TOptional<EKeyCode> lTaken = lCapture.Update(lInput);
    REQUIRE(lTaken.has_value());
    CHECK(*lTaken == EKeyCode::Gamepad_LeftStick_Up);
    CHECK(lCapture.GetHeld() == EKeyCode::Gamepad_LeftStick_Up);
}

TEST_CASE("key capture: for a whole stick, the stick pushed; for a trigger's value, the trigger")
{
    InputManager lInput;
    KeyCapture   lCapture;

    // The left stick is out when it begins: it counts once back at rest.
    lInput.OnGamepadAxis(0, EKeyCode::Gamepad_LeftX, 1.f);
    lCapture.Begin(lInput, EKeyCode::Gamepad_Left2D);
    lInput.OnGamepadButtonPressed(0, EKeyCode::Gamepad_FaceButton_Top);
    CHECK_FALSE(lCapture.Update(lInput).has_value());
    lInput.OnGamepadAxis(0, EKeyCode::Gamepad_RightX, 0.4f);   // not far enough
    CHECK_FALSE(lCapture.Update(lInput).has_value());
    lInput.OnGamepadAxis(0, EKeyCode::Gamepad_RightX, 0.9f);
    CHECK(lCapture.Update(lInput) == TOptional<EKeyCode>(EKeyCode::Gamepad_Right2D));

    // Held back until it is at rest.
    lInput.OnGamepadAxis(0, EKeyCode::Gamepad_RightX, 0.3f);
    lCapture.Update(lInput);
    CHECK(lCapture.GetHeld() == EKeyCode::Gamepad_Right2D);
    lInput.OnGamepadAxis(0, EKeyCode::Gamepad_RightX, 0.f);
    lCapture.Update(lInput);
    CHECK(lCapture.GetHeld() == EKeyCode::None);

    lInput.ResetState();
    lCapture.Begin(lInput, EKeyCode::Gamepad_LeftTriggerAxis);
    lInput.OnGamepadAxis(0, EKeyCode::Gamepad_RightTriggerAxis, 1.f);
    CHECK(lCapture.Update(lInput) == TOptional<EKeyCode>(EKeyCode::Gamepad_RightTriggerAxis));
}

TEST_CASE("key capture: Escape and the gamepad's View button cancel, whatever is waited for")
{
    for (const EKeyCode lLike : { EKeyCode::Space, EKeyCode::Gamepad_FaceButton_Bottom })
    {
        for (const EKeyCode lCancel : { EKeyCode::Escape, EKeyCode::Gamepad_Special_Left })
        {
            CAPTURE(ToString(lLike));
            CAPTURE(ToString(lCancel));
            InputManager lInput;
            KeyCapture   lCapture;
            lCapture.Begin(lInput, lLike);
            lInput.OnKeyPressed(lCancel, false);
            CHECK(lCapture.Update(lInput) == TOptional<EKeyCode>(EKeyCode::None));
            CHECK_FALSE(lCapture.IsWaiting());
            CHECK(lCapture.GetHeld() == lCancel);
        }
    }
}

TEST_CASE("input mapping: a capture for a slot, and the keys of one device")
{
    TestTempDir  lDir("inputDeviceSlots");
    InputClasses lClasses;
    REQUIRE(AssetFile::Save(lDir.Sub("Input/Jump.opaaxasset"), InputActionAsset{}));

    InputMappingContextAsset lControls;
    lControls.Mappings = { Mapping("Input/Jump.opaaxasset", EKeyCode::Space),
                           Mapping("Input/Jump.opaaxasset", EKeyCode::Gamepad_FaceButton_Bottom) };
    REQUIRE(AssetFile::Save(lDir.Sub("Input/Controls.opaaxasset"), lControls));

    ContextFixture         lGame(lDir.Path(), lClasses);
    InputMappingSubsystem& lInput = lGame.StartMapping();
    REQUIRE(lInput.AddContextAsset(OPAAX_ID("Controls"), CONTROLS_PATH));

    CHECK(lInput.GetKeyMappings(CONTROLS_PATH).size() == 2);
    const TDynArray<InputKeyMapping> lPad = lInput.GetKeyMappings(CONTROLS_PATH, EInputDevice::Gamepad);
    REQUIRE(lPad.size() == 1);
    CHECK(lPad[0].Key == EKeyCode::Gamepad_FaceButton_Bottom);
    REQUIRE(lInput.GetKeyMappings(CONTROLS_PATH, EInputDevice::KeyboardMouse).size() == 1);

    lInput.BeginKeyCapture(lPad[0].Slot);
    lGame.Press(lInput, EKeyCode::G);
    lGame.Release(lInput, EKeyCode::G);
    CHECK(lInput.IsCapturingKey());
    lGame.Press(lInput, EKeyCode::Gamepad_FaceButton_Top);
    CHECK_FALSE(lInput.IsCapturingKey());
    REQUIRE(lInput.GetLastCapturedKey() == TOptional<EKeyCode>(EKeyCode::Gamepad_FaceButton_Top));
    lGame.Release(lInput, EKeyCode::Gamepad_FaceButton_Top);

    // Rebound on the gamepad, the keyboard's key stays.
    CHECK(lInput.Rebind(lPad[0].Slot, EKeyCode::Gamepad_FaceButton_Top).IsOk());
    CHECK(lGame.Drives(lInput, EKeyCode::Gamepad_FaceButton_Top, "Jump"));
    CHECK(lGame.Drives(lInput, EKeyCode::Space, "Jump"));
    CHECK_FALSE(lGame.Drives(lInput, EKeyCode::Gamepad_FaceButton_Bottom, "Jump"));
}
