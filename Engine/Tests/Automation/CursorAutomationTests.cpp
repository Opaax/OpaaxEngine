// Suite: CursorAutomation — cursor.info's fields, cursor.set's choice, and what ui.click answers while
// the UI's pointer is off. Pure: no app, no window.
#include <doctest.h>

#include "Automation/CursorAutomationCommands.h"

using namespace Opaax;

TEST_CASE("CursorAutomation: cursor.info names the cursor, its source and its state")
{
    CursorAutomation::CursorState lState;
    lState.InUse.Choice.Shape      = ECursorShape::Hand;
    lState.InUse.Choice.Asset.Path = OpaaxString("Cursors/Chalk.opaaxasset");
    lState.InUse.Source            = ECursorSource::Widget;
    lState.bVisible                = false;
    lState.bForced                 = true;
    lState.bConfined               = true;
    lState.bPointer                = false;
    lState.bApplied                = true;

    const nlohmann::json lInfo = CursorAutomation::Describe(lState);
    CHECK(lInfo.at("cursor").at("shape") == "Hand");
    CHECK(lInfo.at("cursor").at("asset") == "Cursors/Chalk.opaaxasset");
    CHECK(lInfo.at("source") == "widget");
    CHECK(lInfo.at("visible") == false);
    CHECK(lInfo.at("forced") == true);
    CHECK(lInfo.at("confined") == true);
    CHECK(lInfo.at("pointer") == false);
    CHECK(lInfo.at("applied") == true);

    // The defaults: the OS's cursor, from the default, shown, free, the pointer on, not on a window.
    const nlohmann::json lIdle = CursorAutomation::Describe(CursorAutomation::CursorState{});
    CHECK(lIdle.at("cursor").at("shape") == "None");
    CHECK(lIdle.at("source") == "default");
    CHECK(lIdle.at("visible") == true);
    CHECK(lIdle.at("pointer") == true);
    CHECK(lIdle.at("applied") == false);
}

TEST_CASE("CursorAutomation: cursor.set reads a shape, an asset or both, and refuses the rest")
{
    CursorChoice lChoice;
    OpaaxString  lError;

    REQUIRE(CursorAutomation::ReadChoice(nlohmann::json{ { "shape", "Crosshair" } }, lChoice, lError));
    CHECK(lChoice.Shape == ECursorShape::Crosshair);
    CHECK(lChoice.Asset.IsEmpty());

    REQUIRE(CursorAutomation::ReadChoice(nlohmann::json{ { "asset", "Cursors/Eraser.opaaxasset" } }, lChoice, lError));
    CHECK(lChoice.Shape == ECursorShape::None);
    CHECK(lChoice.Asset.Path == "Cursors/Eraser.opaaxasset");

    CHECK_FALSE(CursorAutomation::ReadChoice(nlohmann::json{ { "shape", "Pointer" } }, lChoice, lError));
    CHECK(lError.Contains("Crosshair"));

    CHECK_FALSE(CursorAutomation::ReadChoice(nlohmann::json::object(), lChoice, lError));
    CHECK(lError.Contains("reset"));
}

TEST_CASE("CursorAutomation: ui.click answers an error only while the UI's pointer is off")
{
    CHECK(CursorAutomation::PointerOffError(true).IsEmpty());

    const OpaaxString lError = CursorAutomation::PointerOffError(false);
    CHECK(lError.Contains("pointer is off"));
    CHECK(lError.Contains("cursor.visible"));
}
