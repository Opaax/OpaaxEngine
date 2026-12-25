// Suite: input prompts (Input/Prompts) — a key's label on each device and keyboard layout, which of an
// action's keys a prompt shows and how it reads, and the icon set of each device.
#include <doctest.h>

#include "Input/InputManager.h"   // every key: KEY_STATE_COUNT
#include "Input/Prompts/InputIconSet.h"
#include "Input/Prompts/InputKeyLabel.h"
#include "Input/Prompts/InputPrompt.h"

using namespace Opaax;

namespace
{
    constexpr EKeyCode BOTTOM = EKeyCode::Gamepad_FaceButton_Bottom;

    constexpr InputPromptDevice KEYBOARD{};
    constexpr InputPromptDevice XBOX{ EInputDevice::Gamepad, EGamepadType::Xbox };
    constexpr InputPromptDevice PLAYSTATION{ EInputDevice::Gamepad, EGamepadType::PlayStation };
    constexpr InputPromptDevice SWITCH{ EInputDevice::Gamepad, EGamepadType::Switch };

    /** What a French keyboard prints: Q and A, W and Z exchanged, and signs under the digits. */
    OpaaxString PrintAzerty(const EKeyCode InKey)
    {
        switch (InKey)
        {
        case EKeyCode::Q:         return OpaaxString("a");
        case EKeyCode::A:         return OpaaxString("q");
        case EKeyCode::W:         return OpaaxString("z");
        case EKeyCode::Z:         return OpaaxString("w");
        case EKeyCode::S:         return OpaaxString("s");
        case EKeyCode::D:         return OpaaxString("d");
        case EKeyCode::Two:       return OpaaxString("\xC3\xA9");   // é
        case EKeyCode::Semicolon: return OpaaxString("m");
        case EKeyCode::Slash:     return OpaaxString("!");
        default:                  return OpaaxString();
        }
    }

    /** A Russian keyboard: ц on W. */
    OpaaxString PrintCyrillic(const EKeyCode InKey)
    {
        return InKey == EKeyCode::W ? OpaaxString("\xD1\x86") : OpaaxString();
    }

    OpaaxString TextOf(const EKeyCode InKey, const EGamepadType InType = EGamepadType::Generic)
    {
        return LabelOf(InKey, InType, nullptr).Text;
    }

    InputModifierData Modifier(const EInputModifier InType)
    {
        InputModifierData lModifier;
        lModifier.Type = InType;
        return lModifier;
    }

    /** An action "Test" and its mappings. */
    struct ActionFixture
    {
        InputAction                Action;
        TDynArray<InputKeyBinding> Bindings;

        explicit ActionFixture(const EInputValueType InType = EInputValueType::Bool)
        {
            Action.Name      = OPAAX_ID("Test");
            Action.ValueType = InType;
        }

        ActionFixture& Bind(const EKeyCode InKey, const TInitArray<EInputModifier> InModifiers = {})
        {
            InputKeyBinding& lBinding = Bindings.emplace_back();
            lBinding.Action = Action.Name;
            lBinding.Key    = InKey;
            for (const EInputModifier lType : InModifiers) { lBinding.Modifiers.push_back(Modifier(lType)); }
            return *this;
        }

        /** Right, left, up, down, as a WASD context lists them. */
        ActionFixture& BindWays(const EKeyCode InRight, const EKeyCode InLeft, const EKeyCode InUp, const EKeyCode InDown)
        {
            return Bind(InRight)
                  .Bind(InLeft, { EInputModifier::Negate })
                  .Bind(InUp, { EInputModifier::Swizzle })
                  .Bind(InDown, { EInputModifier::Negate, EInputModifier::Swizzle });
        }

        InputPrompt On(const InputPromptDevice& InDevice, const FKeyLayoutName& InLayout = nullptr) const
        {
            return MakeInputPrompt(Action, Bindings, InDevice, InLayout);
        }
    };
}

// =============================================================================
// Labels
// =============================================================================
TEST_CASE("LabelOf: a gamepad's button is named as its maker prints it")
{
    CHECK(TextOf(BOTTOM, EGamepadType::Xbox) == "A");
    CHECK(TextOf(BOTTOM, EGamepadType::PlayStation) == "Cross");
    CHECK(TextOf(BOTTOM, EGamepadType::Switch) == "B");
    CHECK(TextOf(BOTTOM, EGamepadType::Generic) == "A");
    CHECK(TextOf(EKeyCode::Gamepad_RightTrigger, EGamepadType::Switch) == "ZR");
    CHECK(TextOf(EKeyCode::Gamepad_DPad_Up, EGamepadType::PlayStation) == "D-pad Up");
}

TEST_CASE("LabelOf: every key has a label of its own")
{
    // A code left out of the tables would show its C++ name, "Gamepad_...", to the player.
    for (Uint32 lIndex = 0; lIndex < InputManager::KEY_STATE_COUNT; ++lIndex)
    {
        const EKeyCode lKey = KeyFromIndex(lIndex);
        if (!IsGamepadKey(lKey)) { continue; }
        CAPTURE(lIndex);
        for (const EGamepadType lType : { EGamepadType::Generic, EGamepadType::Xbox, EGamepadType::PlayStation, EGamepadType::Switch })
        {
            const OpaaxString lText = TextOf(lKey, lType);
            CHECK_FALSE(lText.IsEmpty());
            CHECK(lText.Find("Gamepad") < 0);
        }
    }
}

TEST_CASE("LabelOf: the keyboard and the mouse")
{
    CHECK(TextOf(EKeyCode::Space) == "Space");
    CHECK(TextOf(EKeyCode::Mouse_Left) == "Left Click");
    CHECK(TextOf(EKeyCode::F5) == "F5");
    CHECK(TextOf(EKeyCode::Three) == "3");
    CHECK(TextOf(EKeyCode::W) == "W");
    CHECK(LabelOf(EKeyCode::Space, EGamepadType::Generic, nullptr).Picture == EKeyCode::Space);
}

TEST_CASE("LabelOf: a letter is the one printed on the player's keyboard, its picture too")
{
    const InputKeyLabel lW = LabelOf(EKeyCode::W, EGamepadType::Generic, PrintAzerty);
    CHECK(lW.Text == "Z");
    CHECK(lW.Picture == EKeyCode::Z);

    const InputKeyLabel lSemicolon = LabelOf(EKeyCode::Semicolon, EGamepadType::Generic, PrintAzerty);
    CHECK(lSemicolon.Text == "M");
    CHECK(lSemicolon.Picture == EKeyCode::M);

    // A sign no key code stands for has no picture; a digit's key is its digit; a silent layout is the US one.
    const InputKeyLabel lSlash = LabelOf(EKeyCode::Slash, EGamepadType::Generic, PrintAzerty);
    CHECK(lSlash.Text == "!");
    CHECK(lSlash.Picture == EKeyCode::None);
    CHECK(LabelOf(EKeyCode::Two, EGamepadType::Generic, PrintAzerty).Text == "2");
    CHECK(LabelOf(EKeyCode::P, EGamepadType::Generic, PrintAzerty).Text == "P");
}

TEST_CASE("LabelOf: a letter out of the Latin alphabet is the US one, a font may not have it")
{
    const InputKeyLabel lW = LabelOf(EKeyCode::W, EGamepadType::Generic, PrintCyrillic);
    CHECK(lW.Text == "W");
    CHECK(lW.Picture == EKeyCode::W);
}

// =============================================================================
// Prompts
// =============================================================================
TEST_CASE("MakeInputPrompt: a button shows its first key on the device in use")
{
    ActionFixture lJump;
    lJump.Bind(EKeyCode::Space).Bind(EKeyCode::Up).Bind(BOTTOM).Bind(EKeyCode::Gamepad_RightTrigger);

    CHECK(lJump.On(KEYBOARD).Text == "Space");
    CHECK(lJump.On(XBOX).Text == "A");
    CHECK(lJump.On(PLAYSTATION).Text == "Cross");
    CHECK(lJump.On(SWITCH).Text == "B");
    REQUIRE(lJump.On(XBOX).Keys.size() == 1);
    CHECK(lJump.On(XBOX).Keys[0].Picture == BOTTOM);
}

TEST_CASE("MakeInputPrompt: no key on the device, a key taken away, and another action's keys")
{
    ActionFixture lUse;
    lUse.Bind(EKeyCode::None).Bind(EKeyCode::E);
    CHECK(lUse.On(KEYBOARD).Text == "E");
    CHECK(lUse.On(XBOX).Keys.empty());
    CHECK(lUse.On(XBOX).Text.IsEmpty());

    lUse.Bindings.back().Action = OPAAX_ID("Other");
    CHECK(lUse.On(KEYBOARD).Keys.empty());
}

TEST_CASE("MakeInputPrompt: an axis shows one key a way, up first, on the player's layout")
{
    ActionFixture lMove(EInputValueType::Axis2D);
    lMove.BindWays(EKeyCode::D, EKeyCode::A, EKeyCode::W, EKeyCode::S)
         .BindWays(EKeyCode::Right, EKeyCode::Left, EKeyCode::Up, EKeyCode::Down);

    CHECK(lMove.On(KEYBOARD).Text == "WASD");
    CHECK(lMove.On(KEYBOARD, PrintAzerty).Text == "ZQSD");
    CHECK(lMove.On(KEYBOARD).Keys.size() == 4);
}

TEST_CASE("MakeInputPrompt: keys with longer names, and an axis of two ways")
{
    ActionFixture lMove(EInputValueType::Axis2D);
    lMove.BindWays(EKeyCode::Right, EKeyCode::Left, EKeyCode::Up, EKeyCode::Down);
    CHECK(lMove.On(KEYBOARD).Text == "Up/Left/Down/Right");

    ActionFixture lWalk(EInputValueType::Axis1D);
    lWalk.Bind(EKeyCode::D).Bind(EKeyCode::A, { EInputModifier::Negate });
    CHECK(lWalk.On(KEYBOARD).Text == "A/D");
}

TEST_CASE("MakeInputPrompt: a whole stick comes first; the d-pad is read as one")
{
    ActionFixture lMove(EInputValueType::Axis2D);
    lMove.BindWays(EKeyCode::Gamepad_DPad_Right, EKeyCode::Gamepad_DPad_Left, EKeyCode::Gamepad_DPad_Up, EKeyCode::Gamepad_DPad_Down);
    CHECK(lMove.On(XBOX).Text == "D-pad");
    CHECK(lMove.On(XBOX).Keys.size() == 4);   // a picture each

    lMove.Bind(EKeyCode::Gamepad_Left2D);
    CHECK(lMove.On(XBOX).Text == "Left Stick");
    CHECK(lMove.On(XBOX).Keys.size() == 1);
}

TEST_CASE("MakeInputPrompt: a stick's line goes both ways and shows once")
{
    ActionFixture lWalk(EInputValueType::Axis1D);
    lWalk.Bind(EKeyCode::Gamepad_LeftX);
    CHECK(lWalk.On(XBOX).Text == "Left Stick");
    CHECK(lWalk.On(XBOX).Keys.size() == 1);
}

// =============================================================================
// Icons
// =============================================================================
TEST_CASE("InputIconSet: a key's frame, none for a key it does not list")
{
    InputIconSet lSet;
    lSet.Icons = { { EKeyCode::Space, OPAAX_ID("KeySpace") }, { EKeyCode::None, OPAAX_ID("Wrong") } };

    CHECK(lSet.FindFrame(EKeyCode::Space) == OPAAX_ID("KeySpace"));
    CHECK_FALSE(lSet.FindFrame(EKeyCode::E).IsValid());
    CHECK_FALSE(lSet.FindFrame(EKeyCode::None).IsValid());   // a label without a picture
}

TEST_CASE("InputIconSets: a set each device, a gamepad of no known type shows Xbox's")
{
    InputIconSets lSets;
    lSets.KeyboardMouse.Path = "Keyboard";
    lSets.Xbox.Path          = "Xbox";
    lSets.PlayStation.Path   = "PlayStation";
    lSets.Switch.Path        = "Switch";

    CHECK(lSets.For(KEYBOARD).Path == "Keyboard");
    CHECK(lSets.For(XBOX).Path == "Xbox");
    CHECK(lSets.For(PLAYSTATION).Path == "PlayStation");
    CHECK(lSets.For(SWITCH).Path == "Switch");
    CHECK(lSets.For({ EInputDevice::Gamepad, EGamepadType::Generic }).Path == "Xbox");
    // The keyboard is in use, whatever gamepad is plugged in.
    CHECK(lSets.For({ EInputDevice::KeyboardMouse, EGamepadType::Switch }).Path == "Keyboard");
}
