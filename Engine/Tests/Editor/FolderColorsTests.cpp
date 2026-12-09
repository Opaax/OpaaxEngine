// Suite: the Resource Browser's folder colours (Editor/Resources/FolderColors.hpp).
//
// Saved as { "<asset path>": "#RRGGBB" }: what is written reads back, a bad value is skipped, setting
// a colour again replaces it and clearing removes it.
#include <doctest.h>

#include "Editor/Resources/FolderColors.hpp"

using namespace Opaax;
using namespace Opaax::Editor;

TEST_CASE("FolderColors: hex colours both ways")
{
    CHECK(FolderColors::ToHex(0xD9822B) == OpaaxString("#D9822B"));
    CHECK(FolderColors::ToHex(0x00000A) == OpaaxString("#00000A"));

    Uint32 lRgb = 0;
    REQUIRE(FolderColors::FromHex(OpaaxStringView("#d9822b"), lRgb));
    CHECK(lRgb == 0xD9822B);

    CHECK_FALSE(FolderColors::FromHex(OpaaxStringView("D9822B"), lRgb));
    CHECK_FALSE(FolderColors::FromHex(OpaaxStringView("#D9822"), lRgb));
    CHECK_FALSE(FolderColors::FromHex(OpaaxStringView("#GG822B"), lRgb));
}

TEST_CASE("FolderColors: set, replace, clear, and the file's text round trip")
{
    TDynArray<FolderColors::Entry> lEntries;
    FolderColors::Set(lEntries, OpaaxString("Levels"), 0x4A90D9, false);
    FolderColors::Set(lEntries, OpaaxString("UI/Menus"), 0xD9534F, false);
    FolderColors::Set(lEntries, OpaaxString("Levels"), 0x5CB85C, false);   // replaces
    REQUIRE(lEntries.size() == 2);

    const OpaaxString lText = FolderColors::ToText(lEntries);
    CHECK(lText.Find("\"Levels\": \"#5CB85C\"") >= 0);

    const TDynArray<FolderColors::Entry> lRead = FolderColors::FromText(lText);
    REQUIRE(lRead.size() == 2);
    REQUIRE(FolderColors::Find(lRead, OpaaxString("UI/Menus")) != nullptr);
    CHECK(FolderColors::Find(lRead, OpaaxString("UI/Menus"))->Rgb == 0xD9534F);

    FolderColors::Set(lEntries, OpaaxString("Levels"), 0, true);
    CHECK(lEntries.size() == 1);
    CHECK(FolderColors::Find(lEntries, OpaaxString("Levels")) == nullptr);
}

TEST_CASE("FolderColors: a file written by hand reads what it can")
{
    const TDynArray<FolderColors::Entry> lRead =
        FolderColors::FromText(OpaaxString(R"({ "A": "#112233", "B": "blue", "C": 3 })"));
    REQUIRE(lRead.size() == 1);
    CHECK(lRead[0].AssetPath == OpaaxString("A"));

    CHECK(FolderColors::FromText(OpaaxString("not json")).empty());
}
