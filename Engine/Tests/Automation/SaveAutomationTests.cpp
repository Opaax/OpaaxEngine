// Suite: the save slot commands (save.list, save.get, save.set, save.clear, save.decode) as functions of a save
// storage in a temp directory, with a game's save class registered.
#include <doctest.h>

#include "../TestTempDir.h"
#include "Application/Services/ISaveStorage.h"
#include "Automation/SaveAutomationCommands.h"
#include "Core/IO/FileIO.h"
#include "Object/ObjectClassRegistry.h"
#include "Save/ProtectedSaveStorage.h"
#include "Save/SaveGame.h"

using namespace Opaax;

namespace SaveAutomationTestTypes
{
    class TestScoreSave final : public SaveGame
    {
        OPAAX_OBJECT(TestScoreSave, SaveGame)

    public:
        Int32       Score = 0;
        OpaaxString Name;

        OPAAX_PROPERTIES(TestScoreSave, OPAAX_PROP(Score), OPAAX_PROP(Name))
    };
}

using namespace SaveAutomationTestTypes;

namespace
{
    struct Fixture
    {
        TestTempDir         Temp{ "save_automation" };
        SaveStorage         Storage{ Temp.Sub("SaveGames") };
        ObjectClassRegistry Classes;

        Fixture()
        {
            Classes.Register<SaveGame>();
            Classes.Register<TestScoreSave>();
        }

        AutomationResult Set(const nlohmann::json& InParams) { return SaveAutomation::Set(Storage, Classes, InParams); }
    };
}

TEST_CASE("SaveAutomation: save.set writes a slot as the game writes it, and save.get reads it back")
{
    Fixture lFix;

    const AutomationResult lSet = lFix.Set({ { "slot", "Main" }, { "class", "TestScoreSave" },
                                             { "properties", { { "Score", 12 } } } });
    REQUIRE(lSet.bOk);
    CHECK(lSet.Value.at("path").get<OpaaxString>() == lFix.Storage.GetSlotPath("Main"));

    const AutomationResult lGet = SaveAutomation::Get(lFix.Storage, { { "slot", "Main" } });
    REQUIRE(lGet.bOk);
    CHECK(lGet.Value.at("slot") == "Main");
    CHECK(lGet.Value.at("class") == "TestScoreSave");
    CHECK(lGet.Value.at("classVersion") == 1);
    CHECK(lGet.Value.at("protected") == false);

    // The defaults are written with the values given.
    CHECK(lGet.Value.at("properties") == nlohmann::json{ { "Name", "" }, { "Score", 12 } });
}

TEST_CASE("SaveAutomation: save.set refuses an unknown class, an unknown property and a wrong type, writing nothing")
{
    Fixture lFix;

    CHECK_FALSE(lFix.Set({ { "slot", "Main" }, { "class", "NoSuchSave" } }).bOk);
    CHECK_FALSE(lFix.Set({ { "slot", "Main" }, { "class", "SaveGame" } }).bOk);
    CHECK_FALSE(lFix.Set({ { "slot", "Main" } }).bOk);
    CHECK_FALSE(lFix.Set({ { "slot", "../Main" }, { "class", "TestScoreSave" } }).bOk);

    // A misspelt property is named, with the ones the class has.
    const AutomationResult lTypo = lFix.Set({ { "slot", "Main" }, { "class", "TestScoreSave" },
                                              { "properties", { { "Scroe", 1 } } } });
    CHECK_FALSE(lTypo.bOk);
    CHECK(lTypo.Error.Contains("Scroe"));
    CHECK(lTypo.Error.Contains("Score"));

    CHECK_FALSE(lFix.Set({ { "slot", "Main" }, { "class", "TestScoreSave" },
                           { "properties", { { "Score", "many" } } } }).bOk);

    CHECK_FALSE(lFix.Storage.Exists("Main"));
}

TEST_CASE("SaveAutomation: save.set writes text as given, and save.get says when it is not a save")
{
    Fixture lFix;

    const OpaaxString lBroken("{ \"Class\": \"TestScoreSave\", \"Pro");
    REQUIRE(lFix.Set({ { "slot", "Broken" }, { "text", lBroken } }).bOk);

    OpaaxString lText;
    REQUIRE(lFix.Storage.Read("Broken", lText) == ESaveResult::Ok);
    CHECK(lText == lBroken);

    const AutomationResult lGet = SaveAutomation::Get(lFix.Storage, { { "slot", "Broken" } });
    CHECK_FALSE(lGet.bOk);
    CHECK(lGet.Error.Contains("does not hold a save"));

    CHECK_FALSE(SaveAutomation::Get(lFix.Storage, { { "slot", "Missing" } }).bOk);
    CHECK_FALSE(SaveAutomation::Get(lFix.Storage, nlohmann::json::object()).bOk);
}

TEST_CASE("SaveAutomation: save.list lists the slots and their folder; save.clear deletes one or all")
{
    Fixture lFix;
    REQUIRE(lFix.Storage.Write("B", "b") == ESaveResult::Ok);
    REQUIRE(lFix.Storage.Write("A", "a") == ESaveResult::Ok);
    REQUIRE(lFix.Storage.Write("C", "c") == ESaveResult::Ok);

    const AutomationResult lList = SaveAutomation::List(lFix.Storage);
    REQUIRE(lList.bOk);
    CHECK(lList.Value.at("folder").get<OpaaxString>() == lFix.Storage.GetSaveDirectory());
    CHECK(lList.Value.at("slots") == nlohmann::json{ "A", "B", "C" });

    // A slot without a save is no failure: a test clears its slots before it starts.
    CHECK(SaveAutomation::Clear(lFix.Storage, { { "slot", "B" } }).Value.at("deleted") == nlohmann::json{ "B" });
    CHECK(SaveAutomation::Clear(lFix.Storage, { { "slot", "B" } }).Value.at("deleted") == nlohmann::json::array());
    CHECK_FALSE(SaveAutomation::Clear(lFix.Storage, nlohmann::json::object()).bOk);

    CHECK(SaveAutomation::Clear(lFix.Storage, { { "all", true } }).Value.at("deleted") == nlohmann::json{ "A", "C" });
    CHECK(SaveAutomation::List(lFix.Storage).Value.at("slots") == nlohmann::json::array());
}

TEST_CASE("SaveAutomation: save.decode gives a protected file's JSON, the player's or a script's")
{
    const Fixture                           lFix;
    const TOptional<SaveProtection::GameKey> lKey = SaveProtection::GameKey{ 5, 6, 7 };
    const OpaaxString                       lPath = lFix.Temp.Sub("FromPlayer.opaaxsave");

    for (const SaveProtection::EWriter lWriter : { SaveProtection::EWriter::Player, SaveProtection::EWriter::Script })
    {
        REQUIRE(FileIO::WriteAllText(lPath, SaveProtection::Protect("{ \"Class\": \"TestScoreSave\" }",
                                                                    SaveProtection::DeriveKeys(*lKey, lWriter),
                                                                    SaveProtection::NewNonce())));

        const AutomationResult lShown = SaveAutomation::Decode(lKey, { { "path", lPath } });
        REQUIRE(lShown.bOk);
        CHECK(lShown.Value.at("save") == nlohmann::json{ { "Class", "TestScoreSave" } });
    }

    const OpaaxString lOut = lFix.Temp.Sub("Decoded/FromPlayer.json");
    CHECK(SaveAutomation::Decode(lKey, { { "path", lPath }, { "out", lOut } }).bOk);
    CHECK(FileIO::ReadAllText(lOut) == "{\n    \"Class\": \"TestScoreSave\"\n}");

    // Never over the save, and never without the key it was written with.
    CHECK_FALSE(SaveAutomation::Decode(lKey, { { "path", lPath }, { "out", lPath } }).bOk);
    CHECK_FALSE(SaveAutomation::Decode(NullOpt, { { "path", lPath } }).bOk);
    CHECK_FALSE(SaveAutomation::Decode(SaveProtection::GameKey{ 1 }, { { "path", lPath } }).bOk);
    CHECK_FALSE(SaveAutomation::Decode(lKey, { { "path", lFix.Temp.Sub("None.opaaxsave") } }).bOk);
    CHECK_FALSE(SaveAutomation::Decode(lKey, nlohmann::json::object()).bOk);
}

TEST_CASE("SaveAutomation: save.set writes a protected save compact, and save.decode shows it indented")
{
    Fixture                                  lFix;
    const SaveProtection::GameKey            lGameKey{ 5, 6, 7 };
    const TOptional<SaveProtection::GameKey> lKey = lGameKey;

    // A ship build's storage, as a script's run has it.
    ProtectedSaveStorage::Settings lSettings;
    lSettings.Keys = SaveProtection::DeriveKeys(lGameKey, SaveProtection::EWriter::Script);
    ProtectedSaveStorage lStorage(MakeUnique<SaveStorage>(lFix.Temp.Sub("SaveGames")), lSettings);

    REQUIRE(SaveAutomation::Set(lStorage, lFix.Classes, { { "slot", "Main" }, { "class", "TestScoreSave" },
                                                         { "properties", { { "Score", 12 }, { "Name", "Ana" } } } }).bOk);

    const OpaaxString lPath = lStorage.GetSlotPath("Main");
    OpaaxString       lFile;
    OpaaxString       lStored;
    REQUIRE(lFix.Storage.Read("Main", lFile) == ESaveResult::Ok);
    REQUIRE(SaveProtection::Unprotect(lFile, lSettings.Keys, lStored) == ESaveResult::Ok);
    CHECK(lStored == "{\"Class\":\"TestScoreSave\",\"ClassVersion\":1,\"Properties\":{\"Name\":\"Ana\",\"Score\":12},"
                     "\"Version\":1}");

    const nlohmann::json lProperties = { { "Name", "Ana" }, { "Score", 12 } };

    const AutomationResult lShown = SaveAutomation::Decode(lKey, { { "path", lPath } });
    REQUIRE(lShown.bOk);
    CHECK(lShown.Value.at("save").at("Properties") == lProperties);

    const OpaaxString lOut = lFix.Temp.Sub("Decoded/Main.json");
    REQUIRE(SaveAutomation::Decode(lKey, { { "path", lPath }, { "out", lOut } }).bOk);
    CHECK(FileIO::ReadAllText(lOut) == "{\n"
                                       "    \"Class\": \"TestScoreSave\",\n"
                                       "    \"ClassVersion\": 1,\n"
                                       "    \"Properties\": {\n"
                                       "        \"Name\": \"Ana\",\n"
                                       "        \"Score\": 12\n"
                                       "    },\n"
                                       "    \"Version\": 1\n"
                                       "}");

    const AutomationResult lGet = SaveAutomation::Get(lStorage, { { "slot", "Main" } });
    REQUIRE(lGet.bOk);
    CHECK(lGet.Value.at("protected") == true);
    CHECK(lGet.Value.at("properties") == lProperties);
}

TEST_CASE("SaveAutomation: save.decode gives a plain save as it is, with no key")
{
    const Fixture     lFix;
    const OpaaxString lPath = lFix.Temp.Sub("Dev.opaaxsave");
    REQUIRE(FileIO::WriteAllText(lPath, "{ \"Class\": \"TestScoreSave\" }"));

    const AutomationResult lShown = SaveAutomation::Decode(NullOpt, { { "path", lPath } });
    REQUIRE(lShown.bOk);
    CHECK(lShown.Value.at("save").at("Class") == "TestScoreSave");
}
