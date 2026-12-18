// Suite: AchievementSubsystem — made only when the project's Achievements.config names a schema; the
// stats game code reports, by their kind, unlocking achievements at their targets; the player's state
// kept in the engine's "Achievements" slot across games; and what an unreadable save does.
#include <doctest.h>

#include "../TestFolderPaths.h"
#include "../TestTempDir.h"

#include "Achievements/AchievementSubsystem.h"
#include "Achievements/Config/Config_Achievements.h"
#include "Application/Services/IConfigSystem.h"
#include "Application/Services/IOnlineServices.h"
#include "Application/Services/ISaveStorage.h"
#include "Core/IO/FileIO.h"
#include "Engine/Config/EngineConfigData.h"
#include "Engine/GameInstance/GameInstance.h"
#include "Engine/GameInstance/GameInstanceContext.h"
#include "Engine/Subsystems/EngineEventBus.h"
#include "Input/InputManager.h"
#include "Online/Fake/FakeOnlineBackend.h"
#include "Online/Null/NullOnlineBackend.h"
#include "Object/ObjectClassRegistry.h"
#include "Resources/Asset/AssetFile.h"
#include "Resources/ResourceManager.h"
#include "Save/ProtectedSaveStorage.h"
#include "Save/SaveGameFile.h"
#include "Save/SaveGameSubsystem.h"
#include "World/WorldManager.h"

using namespace Opaax;

namespace
{
    void FillSchema(AchievementSchema& OutSchema)
    {
        const auto lStat = [&OutSchema](const char* InId, const EStatAggregation InAggregation)
        {
            StatDefinition lStat;
            lStat.Id          = OpaaxString(InId);
            lStat.Aggregation = InAggregation;
            OutSchema.Stats.push_back(lStat);
        };
        lStat("NumWins", EStatAggregation::Sum);
        lStat("BestFeet", EStatAggregation::Max);
        lStat("BestTime", EStatAggregation::Min);

        const auto lAchievement = [&OutSchema](const char* InId, const char* InStat, const Int32 InTarget)
        {
            AchievementDefinition lAchievement;
            lAchievement.Id     = OpaaxString(InId);
            lAchievement.Stat   = OpaaxString(InStat);
            lAchievement.Target = InTarget;
            OutSchema.Achievements.push_back(lAchievement);
        };
        lAchievement("ACH_WIN_ONE_GAME", "NumWins", 1);
        lAchievement("ACH_WIN_100_GAMES", "NumWins", 100);
        OutSchema.Achievements.back().NoticeStep = 10;
        lAchievement("ACH_TRAVEL_FAR_SINGLE", "BestFeet", 500);
        lAchievement("DEMO_FAST", "BestTime", 30);
        lAchievement("DEMO_SECRET", "", 1);
    }

    // -------------------------------------------------------------------------
    // A project with a schema named by its Achievements.config, and the player's saves, all in a temp
    // folder; games started the way a game starts, so ShouldCreate decides.
    // -------------------------------------------------------------------------
    struct AchievementFixture
    {
        TestTempDir     Temp{ "achievement_subsystem" };
        TestFolderPaths Paths{ Temp.Path() };
        SaveStorage     Storage{ Temp.Sub("SaveGames") };

        /** What the games save through. */
        ISaveStorage* Saves = &Storage;

        ObjectClassRegistry Classes;
        WorldManager        Worlds;
        ResourceManager     Resources;
        EngineEventBus      Events;
        InputManager        Input;
        EngineConfigData    Config;

        TUniquePtr<ConfigSystem> Configs;

        /** No store until UseStore. */
        OnlineServices     Online{ MakeUnique<NullOnlineBackend>(), "test" };
        FakeOnlineBackend* Store = nullptr;

        explicit AchievementFixture(const bool bInSchema = true)
        {
            Classes.Register<SaveGame>();
            Classes.Register<AchievementSave>();
            Classes.Register<AchievementSchema>();
            Classes.Register<AchievementSubsystem>();
            Resources.SetObjectClasses(&Classes);
            REQUIRE(Resources.Startup());

            if (bInSchema)
            {
                AchievementSchema lSchema;
                FillSchema(lSchema);
                REQUIRE(AssetFile::Save(Temp.Sub("Achievements/Game.opaaxasset"), lSchema));
                REQUIRE(FileIO::WriteAllText(Temp.Sub("Achievements.config"),
                                             OpaaxString(R"({ "Schema": "Achievements/Game.opaaxasset" })")));
            }

            Configs = MakeUnique<ConfigSystem>(Paths);
            Configs->Register<Config_Achievements>();
        }

        ~AchievementFixture()
        {
            EndGame();
            Resources.Shutdown();
        }

        /** A new game: its subsystems made as a game makes them; null when it made no achievements. */
        AchievementSubsystem* StartGame()
        {
            EndGame();

            Game = NewObject<GameInstance>();
            Game->Init(GameInstanceContext{ Worlds, Resources, Paths, Events, Input, Config, IJobSystem::Null(),
                                            *Saves, IUserSettings::Null(), Online,
                                            ICommandRegistry::Null(), IFrameReader::Null(), Configs.get() });
            Game->Start(Classes);
            return Game->GetSubsystems().GetSubsystem<AchievementSubsystem>();
        }

        void EndGame()
        {
            if (Game.IsValid())
            {
                Game->End();
                Game.Reset();
            }
        }

        /** A fake store of InProfile replaces the one running, as online.use does. */
        FakeOnlineBackend& UseStore(const EFakeStoreProfile InProfile = EFakeStoreProfile::Steam)
        {
            TUniquePtr<FakeOnlineBackend> lStore = MakeUnique<FakeOnlineBackend>(InProfile);
            Store = lStore.get();
            Online.ReplaceBackend(Move(lStore), "test");
            return *Store;
        }

        /** A frame: the store answers, then the game ticks. */
        void Frame(AchievementSubsystem& InAchievements)
        {
            Online.Pump();
            InAchievements.Update(0.016);
            Online.Pump();
        }

        OpaaxString ReadSlot()
        {
            OpaaxString lText;
            Storage.Read(ISaveStorage::ACHIEVEMENTS_SLOT, lText);
            return lText;
        }

        // Last: the game ends before the services its context names.
        TStrongObjectPtr<GameInstance> Game;
    };
}

TEST_CASE("AchievementSubsystem: a project with no schema has none, and writes nothing")
{
    AchievementFixture lFixture(false);
    CHECK(lFixture.StartGame() == nullptr);
    lFixture.EndGame();
    CHECK_FALSE(lFixture.Storage.Exists(ISaveStorage::ACHIEVEMENTS_SLOT));
}

TEST_CASE("AchievementSubsystem: a Sum stat counts up and unlocks each achievement at its target, once")
{
    AchievementFixture    lFixture;
    AchievementSubsystem* lAchievements = lFixture.StartGame();
    REQUIRE(lAchievements != nullptr);
    REQUIRE(lAchievements->GetSchema() != nullptr);

    TDynArray<OpaaxString> lUnlocked;
    lAchievements->OnUnlocked().Add([&lUnlocked](const OpaaxString& InId) { lUnlocked.push_back(InId); });

    CHECK(lAchievements->ReportStat(OpaaxString("NumWins"), 1));
    CHECK(lAchievements->IsUnlocked(OpaaxString("ACH_WIN_ONE_GAME")));
    CHECK_FALSE(lAchievements->IsUnlocked(OpaaxString("ACH_WIN_100_GAMES")));

    for (Int32 lWin = 0; lWin < 99; ++lWin)
    {
        lAchievements->ReportStat(OpaaxString("NumWins"), 1);
    }
    CHECK(lAchievements->GetStat(OpaaxString("NumWins")) == 100);
    CHECK(lAchievements->IsUnlocked(OpaaxString("ACH_WIN_100_GAMES")));

    lAchievements->ReportStat(OpaaxString("NumWins"), 1);
    REQUIRE(lUnlocked.size() == 2);
    CHECK(lUnlocked[0] == "ACH_WIN_ONE_GAME");
    CHECK(lUnlocked[1] == "ACH_WIN_100_GAMES");
}

TEST_CASE("AchievementSubsystem: Max keeps the best, Min the lowest, and a one-off unlocks by its id")
{
    AchievementFixture    lFixture;
    AchievementSubsystem* lAchievements = lFixture.StartGame();
    REQUIRE(lAchievements != nullptr);

    lAchievements->ReportStat(OpaaxString("BestFeet"), 300);
    lAchievements->ReportStat(OpaaxString("BestFeet"), 120);
    CHECK(lAchievements->GetStat(OpaaxString("BestFeet")) == 300);
    CHECK_FALSE(lAchievements->IsUnlocked(OpaaxString("ACH_TRAVEL_FAR_SINGLE")));
    lAchievements->ReportStat(OpaaxString("BestFeet"), 650);
    CHECK(lAchievements->IsUnlocked(OpaaxString("ACH_TRAVEL_FAR_SINGLE")));

    lAchievements->ReportStat(OpaaxString("BestTime"), 41);
    CHECK_FALSE(lAchievements->IsUnlocked(OpaaxString("DEMO_FAST")));
    lAchievements->ReportStat(OpaaxString("BestTime"), 55);
    CHECK(lAchievements->GetStat(OpaaxString("BestTime")) == 41);
    lAchievements->ReportStat(OpaaxString("BestTime"), 29);
    CHECK(lAchievements->IsUnlocked(OpaaxString("DEMO_FAST")));

    CHECK(lAchievements->Unlock(OpaaxString("DEMO_SECRET")));
    CHECK(lAchievements->IsUnlocked(OpaaxString("DEMO_SECRET")));
}

TEST_CASE("AchievementSubsystem: unknown ids are refused, and progress reads 0 to 1")
{
    AchievementFixture    lFixture;
    AchievementSubsystem* lAchievements = lFixture.StartGame();
    REQUIRE(lAchievements != nullptr);

    CHECK_FALSE(lAchievements->ReportStat(OpaaxString("Jumps"), 1));
    CHECK_FALSE(lAchievements->Unlock(OpaaxString("ACH_NOPE")));

    lAchievements->ReportStat(OpaaxString("NumWins"), 25);
    const TDynArray<AchievementState> lAll = lAchievements->GetAll();
    REQUIRE(lAll.size() == 5);
    CHECK(lAll[0].Definition->Id == "ACH_WIN_ONE_GAME");
    CHECK(lAll[0].bUnlocked);
    CHECK(lAll[0].Progress == 1.f);
    CHECK(lAll[1].Progress == doctest::Approx(0.25f));
    CHECK_FALSE(lAll[1].bUnlocked);
    CHECK(lAll[3].Progress == 0.f);   // a Min stat never reported
}

TEST_CASE("AchievementSubsystem: the player's state is written to its slot and loads in the next game")
{
    AchievementFixture lFixture;
    {
        AchievementSubsystem* lAchievements = lFixture.StartGame();
        REQUIRE(lAchievements != nullptr);
        lAchievements->ReportStat(OpaaxString("NumWins"), 3);

        // An unlock is written at the end of its frame.
        lAchievements->Update(0.016);
        CHECK(lFixture.ReadSlot().Contains("\"ACH_WIN_ONE_GAME\""));

        // A stat alone waits for the next second, or the game's end.
        lAchievements->ReportStat(OpaaxString("BestFeet"), 80);
        lAchievements->Update(0.016);
        CHECK_FALSE(lFixture.ReadSlot().Contains("BestFeet"));
        lAchievements->Update(AchievementSubsystem::STAT_WRITE_INTERVAL);
        CHECK(lFixture.ReadSlot().Contains("BestFeet"));

        lAchievements->ReportStat(OpaaxString("BestTime"), 44);
    }
    lFixture.EndGame();

    AchievementSubsystem* lAchievements = lFixture.StartGame();
    REQUIRE(lAchievements != nullptr);
    CHECK(lAchievements->IsUnlocked(OpaaxString("ACH_WIN_ONE_GAME")));
    CHECK(lAchievements->GetStat(OpaaxString("NumWins")) == 3);
    CHECK(lAchievements->GetStat(OpaaxString("BestTime")) == 44);
    CHECK_FALSE(lAchievements->GetAll()[0].UnlockedAt.IsEmpty());

    lAchievements->ResetAll();
    lAchievements->Flush();
    CHECK_FALSE(lFixture.ReadSlot().Contains("NumWins"));
}

TEST_CASE("AchievementSubsystem: an unreadable save is kept as it is, and a game's save cannot take the slot")
{
    AchievementFixture lFixture;
    REQUIRE(lFixture.Storage.Write(ISaveStorage::ACHIEVEMENTS_SLOT, OpaaxString("{ \"Class\": \"Achievem")) == ESaveResult::Ok);

    AchievementSubsystem* lAchievements = lFixture.StartGame();
    REQUIRE(lAchievements != nullptr);
    lAchievements->ReportStat(OpaaxString("NumWins"), 1);
    CHECK(lAchievements->IsUnlocked(OpaaxString("ACH_WIN_ONE_GAME")));
    lAchievements->Flush();
    CHECK(lFixture.ReadSlot() == "{ \"Class\": \"Achievem");

    CHECK(ISaveStorage::IsEngineSlot("achievements"));
    CHECK(ISaveStorage::IsEngineSlot("Settings"));
    CHECK_FALSE(ISaveStorage::IsEngineSlot("Main"));
}

TEST_CASE("AchievementSubsystem: a protected save edited outside the game unlocks nothing, and is kept as it is")
{
    AchievementFixture   lFixture;
    ProtectedSaveStorage lProtected(MakeUnique<SaveStorage>(lFixture.Temp.Sub("SaveGames")), {});
    lFixture.Saves = &lProtected;

    AchievementSubsystem* lAchievements = lFixture.StartGame();
    REQUIRE(lAchievements != nullptr);
    lAchievements->ReportStat(OpaaxString("NumWins"), 1);
    lFixture.EndGame();

    // Signed, it loads.
    lAchievements = lFixture.StartGame();
    REQUIRE(lAchievements != nullptr);
    CHECK(lAchievements->IsUnlocked(OpaaxString("ACH_WIN_ONE_GAME")));
    lFixture.EndGame();

    // Replaced by text that names the achievement: refused.
    const OpaaxString lForged(R"({ "Class": "AchievementSave", "Properties": { "Achievements": [
                                   { "Id": "ACH_WIN_ONE_GAME", "bUnlocked": true } ] } })");
    REQUIRE(lFixture.Storage.Write(ISaveStorage::ACHIEVEMENTS_SLOT, lForged) == ESaveResult::Ok);

    lAchievements = lFixture.StartGame();
    REQUIRE(lAchievements != nullptr);
    CHECK_FALSE(lAchievements->IsUnlocked(OpaaxString("ACH_WIN_ONE_GAME")));
    lAchievements->ReportStat(OpaaxString("NumWins"), 1);
    lFixture.EndGame();
    CHECK(lFixture.ReadSlot() == lForged);
}

// =============================================================================
// The store mirror
// =============================================================================

TEST_CASE("AchievementSubsystem: what was unlocked without a store is sent when one comes")
{
    AchievementFixture    lFixture;
    AchievementSubsystem* lAchievements = lFixture.StartGame();
    REQUIRE(lAchievements != nullptr);

    lAchievements->ReportStat(OpaaxString("NumWins"), 1);
    CHECK(lAchievements->IsUnlocked(OpaaxString("ACH_WIN_ONE_GAME")));
    CHECK_FALSE(lAchievements->GetSave().Achievements[0].bPushed);

    FakeOnlineBackend& lStore = lFixture.UseStore();
    lFixture.Frame(*lAchievements);
    lFixture.Frame(*lAchievements);
    CHECK(lStore.IsAchievementUnlocked(OpaaxString("ACH_WIN_ONE_GAME")));
    CHECK(lAchievements->GetSave().Achievements[0].bPushed);

    // Later unlocks go at once.
    lAchievements->Unlock(OpaaxString("DEMO_SECRET"));
    lFixture.Frame(*lAchievements);
    CHECK(lStore.IsAchievementUnlocked(OpaaxString("DEMO_SECRET")));
}

TEST_CASE("AchievementSubsystem: the store's unlocks are taken without a toast; its names come from StoreNames")
{
    AchievementFixture lFixture;
    FakeOnlineBackend& lStore = lFixture.UseStore();
    lStore.Unlock(OpaaxString("ACH_TRAVEL_FAR_SINGLE"), [](EOnlineResult) {});

    AchievementSubsystem* lAchievements = lFixture.StartGame();
    REQUIRE(lAchievements != nullptr);
    Int32 lToasts = 0;
    lAchievements->OnUnlocked().Add([&lToasts](const OpaaxString&) { ++lToasts; });

    lFixture.Frame(*lAchievements);
    CHECK(lAchievements->IsUnlocked(OpaaxString("ACH_TRAVEL_FAR_SINGLE")));
    CHECK(lToasts == 0);
    lAchievements->Update(0.016);
    CHECK(lFixture.ReadSlot().Contains("ACH_TRAVEL_FAR_SINGLE"));
}

TEST_CASE("AchievementSubsystem: a progress notice as a stat passes a step, on a store that shows them")
{
    AchievementFixture    lFixture;
    FakeOnlineBackend&    lStore        = lFixture.UseStore(EFakeStoreProfile::Steam);
    AchievementSubsystem* lAchievements = lFixture.StartGame();
    REQUIRE(lAchievements != nullptr);

    lAchievements->ReportStat(OpaaxString("NumWins"), 5);    // no step passed
    lAchievements->ReportStat(OpaaxString("NumWins"), 20);   // 25: past 10 and 20, one notice
    lAchievements->ReportStat(OpaaxString("NumWins"), 75);   // 100: the unlock, no notice
    lFixture.Frame(*lAchievements);

    const TDynArray<FakeProgressNotice>& lNotices = lStore.GetProgressNotices();
    REQUIRE(lNotices.size() == 1);
    CHECK(lNotices[0].Name == "ACH_WIN_100_GAMES");
    CHECK(lNotices[0].Current == 25);
    CHECK(lNotices[0].Max == 100);
    CHECK(lStore.IsAchievementUnlocked(OpaaxString("ACH_WIN_100_GAMES")));
}

TEST_CASE("AchievementSubsystem: Epic and GOG show no notice; a push cut by the game's end goes at the next start")
{
    AchievementFixture lFixture;
    FakeOnlineBackend& lStore = lFixture.UseStore(EFakeStoreProfile::Epic);
    CHECK_FALSE(lFixture.Online.GetCapabilities().bProgressNotice);
    lStore.SetLatency(5);

    {
        AchievementSubsystem* lAchievements = lFixture.StartGame();
        REQUIRE(lAchievements != nullptr);
        lAchievements->ReportStat(OpaaxString("NumWins"), 25);
        CHECK(lAchievements->GetPendingStoreRequests() >= 1);
    }
    lFixture.EndGame();
    CHECK(lStore.GetProgressNotices().empty());

    // The game ended before the store answered: the save still says it was not sent.
    CHECK(lFixture.ReadSlot().Contains("\"bPushed\": false"));

    lStore.SetLatency(0);
    AchievementSubsystem* lAchievements = lFixture.StartGame();
    REQUIRE(lAchievements != nullptr);
    lFixture.Frame(*lAchievements);
    lFixture.Frame(*lAchievements);
    CHECK(lStore.IsAchievementUnlocked(OpaaxString("ACH_WIN_ONE_GAME")));
    REQUIRE(lAchievements->GetSave().Achievements.size() == 1);
    CHECK(lAchievements->GetSave().Achievements[0].bPushed);
}

// =============================================================================
// Stats on the store
// =============================================================================

TEST_CASE("AchievementSubsystem: stats go to the store with an unlock, then every few seconds")
{
    AchievementFixture    lFixture;
    FakeOnlineBackend&    lStore        = lFixture.UseStore(EFakeStoreProfile::Steam);
    AchievementSubsystem* lAchievements = lFixture.StartGame();
    REQUIRE(lAchievements != nullptr);
    lFixture.Frame(*lAchievements);

    lAchievements->ReportStat(OpaaxString("NumWins"), 1);    // unlocks ACH_WIN_ONE_GAME: sent at once
    lFixture.Frame(*lAchievements);
    CHECK(lStore.GetStatValue(OpaaxString("NumWins")) == 1);

    lAchievements->ReportStat(OpaaxString("NumWins"), 4);
    lFixture.Frame(*lAchievements);
    CHECK(lStore.GetStatValue(OpaaxString("NumWins")) == 1);

    lAchievements->Update(AchievementSubsystem::STAT_PUSH_INTERVAL);
    lFixture.Frame(*lAchievements);
    CHECK(lStore.GetStatValue(OpaaxString("NumWins")) == 5);
}

TEST_CASE("AchievementSubsystem: another store of the same type gets the player's stats and unlocks too")
{
    AchievementFixture lFixture;
    lFixture.UseStore(EFakeStoreProfile::Steam);
    AchievementSubsystem* lAchievements = lFixture.StartGame();
    REQUIRE(lAchievements != nullptr);
    lFixture.Frame(*lAchievements);
    lAchievements->ReportStat(OpaaxString("NumWins"), 30);
    lFixture.Frame(*lAchievements);

    // Both are the Fake backend, and this one is empty.
    FakeOnlineBackend& lEpic = lFixture.UseStore(EFakeStoreProfile::Epic);
    lFixture.Frame(*lAchievements);
    lFixture.Frame(*lAchievements);
    CHECK(lEpic.GetStatValue(OpaaxString("NumWins")) == 30);
    CHECK(lEpic.IsAchievementUnlocked(OpaaxString("ACH_WIN_ONE_GAME")));

    // Then only what is new: Epic adds it.
    lAchievements->ReportStat(OpaaxString("NumWins"), 10);
    lAchievements->Update(AchievementSubsystem::STAT_PUSH_INTERVAL);
    lFixture.Frame(*lAchievements);
    CHECK(lEpic.GetStatValue(OpaaxString("NumWins")) == 40);
    CHECK(lAchievements->GetStat(OpaaxString("NumWins")) == 40);
}

TEST_CASE("AchievementSubsystem: a count made offline adds to one made on another computer")
{
    AchievementFixture lFixture;

    // This computer sent 50 wins, then counted 10 more offline.
    const TStrongObjectPtr<AchievementSave> lSave = NewObject<AchievementSave>();
    lSave->Stats.push_back(AchievementStatRecord{ OpaaxString("NumWins"), 60, true, 50, true });
    REQUIRE(lFixture.Storage.Write(ISaveStorage::ACHIEVEMENTS_SLOT, SaveGameFile::Serialize(*lSave)) == ESaveResult::Ok);

    // Another computer brought the store to 80. Epic adds what it is given: a count's delta.
    FakeOnlineBackend& lStore = lFixture.UseStore(EFakeStoreProfile::Epic);
    lStore.WriteStats({ OnlineStatWrite{ OpaaxString("NumWins"), 80, 80, true } }, [](EOnlineResult) {});

    AchievementSubsystem* lAchievements = lFixture.StartGame();
    REQUIRE(lAchievements != nullptr);
    lFixture.Frame(*lAchievements);
    lFixture.Frame(*lAchievements);

    CHECK(lAchievements->GetStat(OpaaxString("NumWins")) == 90);
    CHECK(lStore.GetStatValue(OpaaxString("NumWins")) == 90);

    // Nothing new since: nothing more is added.
    lAchievements->Update(AchievementSubsystem::STAT_PUSH_INTERVAL);
    lFixture.Frame(*lAchievements);
    CHECK(lStore.GetStatValue(OpaaxString("NumWins")) == 90);
}
