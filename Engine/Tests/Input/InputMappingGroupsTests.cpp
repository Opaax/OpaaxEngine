// Suite: InputMappingGroups — a mapping context seen by action and device, as the editor's window shows
// it, over the plain list the asset keeps.
#include <doctest.h>

#include "Editor/Assets/Editors/InputMappingGroups.h"

using namespace Opaax;
using namespace Opaax::Editor;

namespace
{
    InputMappingEntry Entry(const char* InAction, const EKeyCode InKey)
    {
        InputMappingEntry lEntry;
        lEntry.Action.Path = InAction;
        lEntry.Key         = InKey;
        return lEntry;
    }

    // Jump and Move, keyboard and gamepad mixed, as a file written by hand has them.
    TDynArray<InputMappingEntry> Mixed()
    {
        return { Entry("Jump", EKeyCode::Space), Entry("Move", EKeyCode::W), Entry("Jump", EKeyCode::Gamepad_FaceButton_Bottom),
                 Entry("Move", EKeyCode::Gamepad_Left2D), Entry("Move", EKeyCode::S), Entry("", EKeyCode::None) };
    }
}

TEST_CASE("input mapping groups: by action where it first appears, then by device")
{
    const TDynArray<InputMappingGroup> lGroups = GroupMappings(Mixed());
    REQUIRE(lGroups.size() == 3);

    CHECK(lGroups[0].Action == "Jump");
    CHECK(lGroups[0].KeyboardMouse == TDynArray<Uint32>{ 0 });
    CHECK(lGroups[0].Gamepad == TDynArray<Uint32>{ 2 });

    CHECK(lGroups[1].Action == "Move");
    CHECK(lGroups[1].KeyboardMouse == TDynArray<Uint32>{ 1, 4 });
    CHECK(lGroups[1].Gamepad == TDynArray<Uint32>{ 3 });

    // Added and not filled in yet.
    CHECK(lGroups[2].Action.IsEmpty());
    CHECK(lGroups[2].KeyboardMouse == TDynArray<Uint32>{ 5 });
}

TEST_CASE("input mapping groups: a new mapping goes after its action's on the same device")
{
    TDynArray<InputMappingEntry> lMappings = Mixed();
    CHECK(InsertMappings(lMappings, { Entry("Jump", EKeyCode::J) }) == 1);
    CHECK(lMappings[1].Key == EKeyCode::J);

    // No key of its device yet: after the action's last.
    lMappings = { Entry("Jump", EKeyCode::Space), Entry("Use", EKeyCode::E) };
    CHECK(InsertMappings(lMappings, { Entry("Jump", EKeyCode::Gamepad_DPad_Up), Entry("Jump", EKeyCode::Gamepad_DPad_Down) }) == 1);
    REQUIRE(lMappings.size() == 4);
    CHECK(lMappings[2].Key == EKeyCode::Gamepad_DPad_Down);
    CHECK(lMappings[3].Key == EKeyCode::E);

    // An action the context does not have: at the end. Nothing to add: nothing changes.
    CHECK(InsertMappings(lMappings, { Entry("Dash", EKeyCode::LeftShift) }) == 4);
    CHECK(InsertMappings(lMappings, {}) == 5);
    CHECK(lMappings.size() == 5);
}

TEST_CASE("input mapping groups: up and down move a mapping among its action's, on its device")
{
    TDynArray<InputMappingEntry> lMappings = Mixed();

    // S goes over W, past the gamepad's rows between them.
    CHECK(MoveInGroup(lMappings, 4, true) == 1);
    CHECK(lMappings[1].Key == EKeyCode::S);
    CHECK(lMappings[4].Key == EKeyCode::W);
    CHECK(lMappings[3].Key == EKeyCode::Gamepad_Left2D);

    // First and last of their group stay.
    CHECK(MoveInGroup(lMappings, 1, true) == 1);
    CHECK(MoveInGroup(lMappings, 4, false) == 4);
    CHECK(MoveInGroup(lMappings, 0, false) == 0);
    CHECK(MoveInGroup(lMappings, 42, true) == 42);
}
