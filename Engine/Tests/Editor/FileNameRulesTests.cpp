// Suite: the names the Resource Browser accepts, and how it compares paths
// (Editor/Operation/FileNameRules.hpp).
//
// A typed name is refused when Windows could not hold it (the strictest platform a project is shared
// on): empty, '.', a forbidden character, a trailing dot or space, a device name. Paths compare
// ignoring case; a folder holds the paths under it, not those that only start like it.
#include <doctest.h>

#include "Editor/Operation/FileNameRules.hpp"

using namespace Opaax;
using namespace Opaax::Editor;

TEST_CASE("FileNameRules: ordinary names pass")
{
    CHECK(FileNameRules::Check(OpaaxStringView("Grunt")).IsEmpty());
    CHECK(FileNameRules::Check(OpaaxStringView("Grunt 2.opaaxasset")).IsEmpty());
    CHECK(FileNameRules::Check(OpaaxStringView("T_Hero-Run_01")).IsEmpty());
    CHECK(FileNameRules::Check(OpaaxStringView("Console")).IsEmpty());   // only the exact device names
}

TEST_CASE("FileNameRules: names Windows cannot hold are refused, with the reason")
{
    CHECK_FALSE(FileNameRules::Check(OpaaxStringView("")).IsEmpty());
    CHECK_FALSE(FileNameRules::Check(OpaaxStringView("   ")).IsEmpty());
    CHECK_FALSE(FileNameRules::Check(OpaaxStringView("..")).IsEmpty());
    CHECK_FALSE(FileNameRules::Check(OpaaxStringView("Levels/Main")).IsEmpty());
    CHECK_FALSE(FileNameRules::Check(OpaaxStringView("What?")).IsEmpty());
    CHECK_FALSE(FileNameRules::Check(OpaaxStringView("Trailing.")).IsEmpty());
    CHECK_FALSE(FileNameRules::Check(OpaaxStringView("Trailing ")).IsEmpty());
    CHECK_FALSE(FileNameRules::Check(OpaaxStringView("con")).IsEmpty());
    CHECK_FALSE(FileNameRules::Check(OpaaxStringView("LPT1.png")).IsEmpty());

    CHECK(FileNameRules::Check(OpaaxStringView("a:b")).Contains("':'"));
}

TEST_CASE("FileNameRules: a folder holds the paths under it, case ignored")
{
    CHECK(FileNameRules::IsInside(OpaaxStringView("C:/Game/Assets/UI/Hud.opaaxui"), OpaaxStringView("C:/Game/Assets/UI")));
    CHECK(FileNameRules::IsInside(OpaaxStringView("c:/game/assets/ui"), OpaaxStringView("C:/Game/Assets/UI")));
    CHECK_FALSE(FileNameRules::IsInside(OpaaxStringView("C:/Game/Assets/UIKit/A.png"), OpaaxStringView("C:/Game/Assets/UI")));
    CHECK_FALSE(FileNameRules::IsInside(OpaaxStringView("C:/Game/Assets"), OpaaxStringView("C:/Game/Assets/UI")));

    CHECK(FileNameRules::EqualsIgnoreCase(OpaaxStringView("Hud.opaaxui"), OpaaxStringView("HUD.OPAAXUI")));
}
