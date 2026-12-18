// Suite: ProtectedSaveStorage — save slots encrypted and signed over real files: what a ship build and
// a dev build write and accept, and what a script's run may not pass for the player's.
#include <doctest.h>

#include "../TestTempDir.h"
#include "Core/IO/FileIO.h"
#include "Core/IO/FileSystem.h"
#include "Platform/CommandLine.h"
#include "Save/ProtectedSaveStorage.h"

using namespace Opaax;

namespace
{
    constexpr SaveProtection::GameKey GAME_KEY{ 7, 3, 9 };

    const char* const SAVE_TEXT = "{ \"Class\": \"RunSave\" }";

    /** A run's storage over one save folder. */
    ProtectedSaveStorage MakeStorage(const TestTempDir& InTemp, const bool bInDevBuild,
                                     TDynArray<OpaaxString> InArguments = {})
    {
        InArguments.insert(InArguments.begin(), OpaaxString("Game.exe"));
        return ProtectedSaveStorage(MakeUnique<SaveStorage>(InTemp.Sub("SaveGames")),
                                    ProtectedSaveStorage::MakeSettings(GAME_KEY, bInDevBuild,
                                                                       CommandLine(Move(InArguments))));
    }

    /** What the slot's file holds, as it is on the disk. */
    OpaaxString FileOf(const TestTempDir& InTemp, const OpaaxStringView InSlot)
    {
        OpaaxString lText;
        SaveStorage(InTemp.Sub("SaveGames")).Read(InSlot, lText);
        return lText;
    }
}

TEST_CASE("ProtectedSaveStorage: a ship build writes protected saves and reads them back")
{
    const TestTempDir    lTemp("protected_saves_ship");
    ProtectedSaveStorage lStorage = MakeStorage(lTemp, false);

    OpaaxString lText;
    CHECK(lStorage.Read("Main", lText) == ESaveResult::Missing);
    CHECK(lStorage.Write("../Main", SAVE_TEXT) == ESaveResult::InvalidSlot);

    REQUIRE(lStorage.Write("Main", SAVE_TEXT) == ESaveResult::Ok);
    CHECK(SaveProtection::IsProtected(FileOf(lTemp, "Main")));

    REQUIRE(lStorage.Read("Main", lText) == ESaveResult::Ok);
    CHECK(lText == SAVE_TEXT);

    // The rest is the files' own.
    CHECK(lStorage.Exists("Main"));
    CHECK(lStorage.ListSlots() == TDynArray<OpaaxString>{ OpaaxString("Main") });
    CHECK(lStorage.GetSaveDirectory() == lTemp.Sub("SaveGames"));
    CHECK(lStorage.Delete("Main") == ESaveResult::Ok);
    CHECK_FALSE(lStorage.Exists("Main"));
}

TEST_CASE("ProtectedSaveStorage: a ship build refuses a plain save and keeps its file")
{
    const TestTempDir lTemp("protected_saves_plain");
    REQUIRE(SaveStorage(lTemp.Sub("SaveGames")).Write("Main", SAVE_TEXT) == ESaveResult::Ok);

    OpaaxString lText("before");
    CHECK(MakeStorage(lTemp, false).Read("Main", lText) == ESaveResult::Corrupt);
    CHECK(lText == "before");
    CHECK(FileOf(lTemp, "Main") == SAVE_TEXT);
}

TEST_CASE("ProtectedSaveStorage: a dev build writes plain text, and reads a ship build's save too")
{
    const TestTempDir    lTemp("protected_saves_dev");
    ProtectedSaveStorage lDev = MakeStorage(lTemp, true);

    OpaaxString lText;
    REQUIRE(lDev.Write("Dev", SAVE_TEXT) == ESaveResult::Ok);
    CHECK(FileOf(lTemp, "Dev") == SAVE_TEXT);
    CHECK(lDev.Read("Dev", lText) == ESaveResult::Ok);
    CHECK(lText == SAVE_TEXT);

    REQUIRE(MakeStorage(lTemp, false).Write("Ship", SAVE_TEXT) == ESaveResult::Ok);
    lText = OpaaxString();
    CHECK(lDev.Read("Ship", lText) == ESaveResult::Ok);
    CHECK(lText == SAVE_TEXT);

    // Asked for, it writes what a ship build does.
    REQUIRE(MakeStorage(lTemp, true, { OpaaxString("--protect-saves") }).Write("Dev", SAVE_TEXT) == ESaveResult::Ok);
    CHECK(SaveProtection::IsProtected(FileOf(lTemp, "Dev")));
    CHECK(MakeStorage(lTemp, false).Read("Dev", lText) == ESaveResult::Ok);
}

TEST_CASE("ProtectedSaveStorage: the player's settings stay text they can edit")
{
    const TestTempDir    lTemp("protected_saves_settings");
    ProtectedSaveStorage lStorage = MakeStorage(lTemp, false);

    for (const char* lSlot : { "Settings", "settings" })
    {
        REQUIRE(lStorage.Write(lSlot, SAVE_TEXT) == ESaveResult::Ok);
        CHECK(FileOf(lTemp, lSlot) == SAVE_TEXT);

        OpaaxString lText;
        CHECK(lStorage.Read(lSlot, lText) == ESaveResult::Ok);
        CHECK(lText == SAVE_TEXT);
    }

    CHECK_FALSE(ISaveStorage::IsPlayerEditable("Achievements"));
    CHECK_FALSE(ISaveStorage::IsPlayerEditable("Main"));
}

TEST_CASE("ProtectedSaveStorage: what a script's run writes is not the player's")
{
    const TestTempDir lTemp("protected_saves_script");

    for (const char* lFlag : { "--exec", "--automation" })
    {
        ProtectedSaveStorage lScript = MakeStorage(lTemp, false, { OpaaxString(lFlag), OpaaxString("cheat.json") });
        REQUIRE(lScript.Write("Main", SAVE_TEXT) == ESaveResult::Ok);

        // The script reads its own saves: a test writes one and checks it.
        OpaaxString lText;
        CHECK(lScript.Read("Main", lText) == ESaveResult::Ok);
        CHECK(MakeStorage(lTemp, false).Read("Main", lText) == ESaveResult::Corrupt);
    }
}

TEST_CASE("ProtectedSaveStorage: a write the disk refuses keeps the last save")
{
    const TestTempDir    lTemp("protected_saves_refused");
    ProtectedSaveStorage lStorage = MakeStorage(lTemp, false);
    REQUIRE(lStorage.Write("Main", "good") == ESaveResult::Ok);

    // A folder where the write's temporary file goes: the write cannot happen.
    REQUIRE(FileSystem::CreateDirectories(FileIO::AtomicTempPath(lStorage.GetSlotPath("Main"))));
    CHECK(lStorage.Write("Main", "next") == ESaveResult::IoError);

    OpaaxString lText;
    REQUIRE(lStorage.Read("Main", lText) == ESaveResult::Ok);
    CHECK(lText == "good");
}
