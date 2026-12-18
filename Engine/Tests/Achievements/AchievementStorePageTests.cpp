// Suite: the store page text — each field of Steam's achievement and stat forms as the editor copies
// it (store names, the progress stat only for a stat Steam can follow), and the whole checklist.
#include <doctest.h>

#include "Achievements/AchievementStorePage.h"

using namespace Opaax;
using namespace Opaax::AchievementStorePage;

namespace
{
    TDynArray<StatDefinition> MakeStats()
    {
        StatDefinition lWins;
        lWins.Id = OpaaxString("NumWins");

        StatDefinition lTime;
        lTime.Id          = OpaaxString("BestTime");
        lTime.Aggregation = EStatAggregation::Min;

        return { lWins, lTime };
    }

    AchievementDefinition MakeChampion()
    {
        AchievementDefinition lChampion;
        lChampion.Id          = OpaaxString("Champion");
        lChampion.Name        = OpaaxString("Champion");
        lChampion.Description = OpaaxString("Win 100 games.");
        lChampion.Stat        = OpaaxString("NumWins");
        lChampion.Target      = 100;
        lChampion.StoreNames.push_back(StoreNameOverride{ EOnlineBackend::Steam, OpaaxString("ACH_WIN_100_GAMES") });
        return lChampion;
    }
}

TEST_CASE("AchievementStorePage: each field is what the store's form asks for, under the store's names")
{
    const TDynArray<StatDefinition> lStats    = MakeStats();
    const AchievementDefinition     lChampion = MakeChampion();

    CHECK(AchievementFieldText(lChampion, lStats, EOnlineBackend::Steam, EAchievementField::ApiName) == "ACH_WIN_100_GAMES");
    CHECK(AchievementFieldText(lChampion, lStats, EOnlineBackend::Steam, EAchievementField::DisplayName) == "Champion");
    CHECK(AchievementFieldText(lChampion, lStats, EOnlineBackend::Steam, EAchievementField::Description) == "Win 100 games.");
    CHECK(AchievementFieldText(lChampion, lStats, EOnlineBackend::Steam, EAchievementField::ProgressStat) == "NumWins");

    // A Min stat goes down: no store can follow it, so the game unlocks it and the form names no stat.
    AchievementDefinition lFast;
    lFast.Id   = OpaaxString("DEMO_FAST");
    lFast.Stat = OpaaxString("BestTime");
    CHECK(AchievementFieldText(lFast, lStats, EOnlineBackend::Steam, EAchievementField::ProgressStat).IsEmpty());
    CHECK(ProgressStat(lFast, lStats) == nullptr);

    CHECK(IsIncrementOnly(EStatAggregation::Sum));
    CHECK_FALSE(IsIncrementOnly(EStatAggregation::Min));
}

TEST_CASE("AchievementStorePage: a field's name reads back, case ignored")
{
    EAchievementField lField = EAchievementField::ApiName;
    CHECK(ParseAchievementField(OpaaxString("description"), lField));
    CHECK(lField == EAchievementField::Description);
    CHECK(ParseAchievementField(OpaaxString("ProgressStat"), lField));
    CHECK(lField == EAchievementField::ProgressStat);
    CHECK_FALSE(ParseAchievementField(OpaaxString("Icon"), lField));
    CHECK(HasPortal(EOnlineBackend::Steam));
    CHECK_FALSE(HasPortal(EOnlineBackend::Fake));
}

TEST_CASE("AchievementStorePage: the checklist has a row per stat and achievement, cells kept on one line")
{
    TDynArray<AchievementDefinition> lAchievements = { MakeChampion() };

    AchievementDefinition lSecret;
    lSecret.Id          = OpaaxString("DEMO_SECRET");
    lSecret.Name        = OpaaxString("Secret | found");
    lSecret.Description = OpaaxString("Two\nlines");
    lSecret.bHidden     = true;
    lAchievements.push_back(lSecret);

    const OpaaxString lText = Checklist(MakeStats(), lAchievements, EOnlineBackend::Steam);
    CHECK(lText.Contains("# Steam: stats and achievements"));
    CHECK(lText.Contains("| NumWins | INT | Client | Yes | 0 |"));
    CHECK(lText.Contains("| BestTime | INT | Client | No | 0 |"));
    CHECK(lText.Contains("| ACH_WIN_100_GAMES | Champion | Win 100 games. | Client | No | NumWins | 0 | 100 |"));
    CHECK(lText.Contains("| DEMO_SECRET | Secret \\| found | Two lines | Client | Yes | - | - | - |"));
    CHECK(lText.Contains("Generate the unachieved one"));
}
