// Suite: ClipboardPayload — the editor's clipboard text, an envelope naming what it holds.
#include <doctest.h>

#include "Editor/Clipboard/ClipboardPayload.hpp"
#include "Editor/Clipboard/FileClipboard.hpp"

using namespace Opaax;
using namespace Opaax::Editor;

TEST_CASE("ClipboardPayload: what Make writes, Parse reads back")
{
    const nlohmann::json lData = { { "entities", nlohmann::json::array({ 1, 2 }) } };
    const OpaaxString    lText = ClipboardPayload::Make(EClipboardKind::Entities, lData);

    nlohmann::json lRead;
    OpaaxString    lError;
    REQUIRE(ClipboardPayload::Parse(lText, EClipboardKind::Entities, lRead, lError));
    CHECK(lRead == lData);

    // Readable: indented, and says what it holds.
    CHECK(lText.Find("\"opaaxClipboard\": \"Entities\"") >= 0);
}

TEST_CASE("ClipboardPayload: another kind is refused, naming both")
{
    const OpaaxString lText = ClipboardPayload::Make(EClipboardKind::UIWidget, nlohmann::json::object());

    nlohmann::json lRead;
    OpaaxString    lError;
    CHECK_FALSE(ClipboardPayload::Parse(lText, EClipboardKind::Entities, lRead, lError));
    CHECK(lError.Find("UIWidget") >= 0);
    CHECK(lError.Find("Entities") >= 0);
}

TEST_CASE("ClipboardPayload: text from elsewhere is refused without throwing")
{
    nlohmann::json lRead;
    OpaaxString    lError;

    for (const char* lText : { "", "hello", "{", "[1, 2]", "{\"opaaxClipboard\": 3, \"data\": 1}",
                               "{\"opaaxClipboard\": \"Entities\"}", "{\"opaaxClipboard\": \"Nope\", \"data\": 1}" })
    {
        CAPTURE(lText);
        CHECK_FALSE(ClipboardPayload::Parse(OpaaxString(lText), EClipboardKind::Entities, lRead, lError));
        CHECK_FALSE(lError.IsEmpty());
    }
}

TEST_CASE("ClipboardPayload: a newer version is refused")
{
    const OpaaxString lText("{\"opaaxClipboard\": \"Entities\", \"version\": 99, \"data\": {}}");

    nlohmann::json lRead;
    OpaaxString    lError;
    CHECK_FALSE(ClipboardPayload::Parse(lText, EClipboardKind::Entities, lRead, lError));
    CHECK(lError.Find("99") >= 0);
}

TEST_CASE("FileClipboard: copied or cut files go through the clipboard and back")
{
    const TDynArray<OpaaxString> lPaths{ OpaaxString("C:/Game/Assets/UI/Hud.opaaxui"), OpaaxString("C:/Game/Assets/A b.png") };

    const OpaaxString lText = ClipboardPayload::Make(EClipboardKind::Files, FileClipboard::Make(lPaths, /*bInCut*/ true));

    nlohmann::json lData;
    OpaaxString    lError;
    REQUIRE(ClipboardPayload::Parse(lText, EClipboardKind::Files, lData, lError));

    TDynArray<OpaaxString> lRead;
    bool                   bCut = false;
    REQUIRE(FileClipboard::Read(lData, lRead, bCut));
    CHECK(lRead == lPaths);
    CHECK(bCut);

    // Entities on the clipboard are not files.
    CHECK_FALSE(ClipboardPayload::Parse(lText, EClipboardKind::Entities, lData, lError));
}

TEST_CASE("FileClipboard: data with no path is refused; a missing cut is a copy")
{
    TDynArray<OpaaxString> lRead;
    bool                   bCut = true;

    CHECK_FALSE(FileClipboard::Read(nlohmann::json::object(), lRead, bCut));
    CHECK_FALSE(FileClipboard::Read(nlohmann::json{ { "paths", nlohmann::json::array() } }, lRead, bCut));
    CHECK_FALSE(FileClipboard::Read(nlohmann::json{ { "paths", "C:/x.png" } }, lRead, bCut));

    REQUIRE(FileClipboard::Read(nlohmann::json{ { "paths", { "C:/x.png" } } }, lRead, bCut));
    CHECK_FALSE(bCut);
}
