// Suite: the AchievementSchema asset — its lists round-trip through its file (aggregations, targets,
// icons, store names), lookups by id, its problems, and the config that names it.
#include <doctest.h>

#include "../TestTempDir.h"

#include "Achievements/Assets/AchievementSchema.h"
#include "Achievements/Config/AchievementsConfigData.h"
#include "Object/ObjectClassRegistry.h"
#include "Resources/Asset/AssetFile.h"

using namespace Opaax;

namespace
{
    struct SchemaClasses final : ObjectClassRegistry
    {
        SchemaClasses() { Register<AchievementSchema>(); }
    };

    void FillSchema(AchievementSchema& OutSchema)
    {

        StatDefinition lWins;
        lWins.Id = OpaaxString("NumWins");
        OutSchema.Stats.push_back(lWins);

        StatDefinition lTime;
        lTime.Id          = OpaaxString("BestTime");
        lTime.Aggregation = EStatAggregation::Min;
        lTime.StoreNames.push_back(StoreNameOverride{ EOnlineBackend::Steam, OpaaxString("STAT_BEST_TIME") });
        OutSchema.Stats.push_back(lTime);

        AchievementDefinition lChampion;
        lChampion.Id          = OpaaxString("ACH_WIN_100_GAMES");
        lChampion.Name        = OpaaxString("Champion");
        lChampion.Description = OpaaxString("Win 100 games.");
        lChampion.Stat        = OpaaxString("NumWins");
        lChampion.Target      = 100;
        lChampion.NoticeStep  = 10;
        lChampion.Icon.Path   = OpaaxString("Achievements/Champion.png");
        OutSchema.Achievements.push_back(lChampion);

        AchievementDefinition lSecret;
        lSecret.Id      = OpaaxString("DEMO_SECRET");
        lSecret.bHidden = true;
        OutSchema.Achievements.push_back(lSecret);
    }
}

TEST_CASE("AchievementSchema: its stats and achievements round-trip through its file")
{
    const TestTempDir   lDir("achievementSchemaFile");
    const SchemaClasses lClasses;

    AchievementSchema lSaved;
    FillSchema(lSaved);
    REQUIRE(AssetFile::Save(lDir.Sub("Achievements.opaaxasset"), lSaved));

    const TStrongObjectPtr<Asset> lLoaded = AssetFile::LoadAsset(lDir.Sub("Achievements.opaaxasset"), lClasses);
    const AchievementSchema* lBack = Cast<AchievementSchema>(lLoaded.Get());
    REQUIRE(lBack != nullptr);

    REQUIRE(lBack->Stats.size() == 2);
    CHECK(lBack->Stats[0].Aggregation == EStatAggregation::Sum);
    CHECK(lBack->Stats[1].Aggregation == EStatAggregation::Min);
    REQUIRE(lBack->Stats[1].StoreNames.size() == 1);
    CHECK(lBack->Stats[1].StoreNames[0].Store == EOnlineBackend::Steam);
    CHECK(lBack->Stats[1].StoreNames[0].Name == "STAT_BEST_TIME");

    REQUIRE(lBack->Achievements.size() == 2);
    const AchievementDefinition& lChampion = lBack->Achievements[0];
    CHECK(lChampion.Id == "ACH_WIN_100_GAMES");
    CHECK(lChampion.Name == "Champion");
    CHECK(lChampion.Description == "Win 100 games.");
    CHECK(lChampion.Stat == "NumWins");
    CHECK(lChampion.Target == 100);
    CHECK(lChampion.NoticeStep == 10);
    CHECK(lChampion.Icon.Path == "Achievements/Champion.png");
    CHECK(lChampion.LockedIcon.IsEmpty());
    CHECK(lBack->Achievements[1].bHidden);
    CHECK(lBack->Achievements[1].Target == AchievementDefinition{}.Target);
}

TEST_CASE("AchievementSchema: finds by id, reports its problems, and keeps notice steps at 0 or more")
{
    AchievementSchema lSchema;
    FillSchema(lSchema);
    CHECK(lSchema.FindStat(OpaaxString("BestTime")) == &lSchema.Stats[1]);
    CHECK(lSchema.FindStat(OpaaxString("Nope")) == nullptr);
    CHECK(lSchema.FindAchievement(OpaaxString("DEMO_SECRET")) == &lSchema.Achievements[1]);
    CHECK(lSchema.GetProblems().empty());

    lSchema.Achievements[0].Stat       = OpaaxString("NumLosses");
    lSchema.Achievements[0].NoticeStep = -5;
    lSchema.PostEditChange();
    CHECK(lSchema.Achievements[0].NoticeStep == 0);
    REQUIRE(lSchema.GetProblems().size() == 1);
    CHECK(lSchema.GetProblems()[0].Contains("no stat named 'NumLosses'"));
}

TEST_CASE("AchievementsConfigData: no schema by default, and the schema's path round-trips")
{
    CHECK(AchievementsConfigData{}.Schema.IsEmpty());

    AchievementsConfigData lData;
    lData.Schema.Path = OpaaxString("Achievements/Game.opaaxasset");

    const nlohmann::json   lJson = lData;
    const AchievementsConfigData lBack = lJson.get<AchievementsConfigData>();
    CHECK(lBack.Schema.Path == "Achievements/Game.opaaxasset");
}
