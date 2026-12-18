// Suite: achievement rules — the schema's problems, how a report changes a stat of each kind, when a
// target is reached and a store's progress notice is due, a store's name for an id, and how the
// player's stat merges with a store's copy.
#include <doctest.h>

#include "Achievements/AchievementRules.h"

using namespace Opaax;

namespace
{
    StatDefinition MakeStat(const char* InId, const EStatAggregation InAggregation)
    {
        StatDefinition lStat;
        lStat.Id          = OpaaxString(InId);
        lStat.Aggregation = InAggregation;
        return lStat;
    }

    AchievementDefinition MakeAchievement(const char* InId, const char* InStat = "", const Int32 InTarget = 1)
    {
        AchievementDefinition lAchievement;
        lAchievement.Id     = OpaaxString(InId);
        lAchievement.Stat   = OpaaxString(InStat);
        lAchievement.Target = InTarget;
        return lAchievement;
    }

    OpaaxString Repeated(const char InChar, const Uint32 InCount)
    {
        OpaaxString lText;
        for (Uint32 lIndex = 0; lIndex < InCount; ++lIndex)
        {
            lText.Append(InChar);
        }
        return lText;
    }

    bool HasProblemWith(const TDynArray<OpaaxString>& InProblems, const char* InText)
    {
        return Algo::AnyOf(InProblems, [InText](const OpaaxString& InProblem) { return InProblem.Contains(InText); });
    }
}

TEST_CASE("AchievementRules: a sound schema has no problem")
{
    const TDynArray<StatDefinition>        lStats        = { MakeStat("NumWins", EStatAggregation::Sum) };
    const TDynArray<AchievementDefinition> lAchievements = { MakeAchievement("ACH_WIN_ONE_GAME", "NumWins"),
                                                             MakeAchievement("DEMO_SECRET") };
    CHECK(AchievementRules::CheckSchema(lStats, lAchievements).empty());
}

TEST_CASE("AchievementRules: empty and repeated ids, unknown stats and names Steam refuses are reported")
{
    TDynArray<StatDefinition> lStats = { MakeStat("NumWins", EStatAggregation::Sum),
                                         MakeStat("NumWins", EStatAggregation::Max),
                                         MakeStat("", EStatAggregation::Sum),
                                         MakeStat("Last", EStatAggregation::Latest) };
    TDynArray<AchievementDefinition> lAchievements = { MakeAchievement("ACH_A", "Missing"),
                                                       MakeAchievement("ACH_A"),
                                                       MakeAchievement("Has space"),
                                                       MakeAchievement("ACH_LAST", "Last"),
                                                       MakeAchievement("") };

    const TDynArray<OpaaxString> lProblems = AchievementRules::CheckSchema(lStats, lAchievements);
    CHECK(HasProblemWith(lProblems, "Stat 'NumWins' is listed twice"));
    CHECK(HasProblemWith(lProblems, "Stat 2 has no id"));
    CHECK(HasProblemWith(lProblems, "no stat named 'Missing'"));
    CHECK(HasProblemWith(lProblems, "Achievement 'ACH_A' is listed twice"));
    CHECK(HasProblemWith(lProblems, "Steam refuses the name 'Has space'"));
    CHECK(HasProblemWith(lProblems, "its stat 'Last' is Latest"));
    CHECK(HasProblemWith(lProblems, "Achievement 4 has no id"));
}

TEST_CASE("AchievementRules: a Steam override is the name checked, and the one a store gets")
{
    AchievementDefinition lAchievement = MakeAchievement("Win one game");
    CHECK_FALSE(AchievementRules::CheckSchema({}, { lAchievement }).empty());

    lAchievement.StoreNames.push_back(StoreNameOverride{ EOnlineBackend::Steam, OpaaxString("ACH_WIN_ONE_GAME") });
    CHECK(AchievementRules::CheckSchema({}, { lAchievement }).empty());
    CHECK(AchievementRules::StoreName(lAchievement.Id, lAchievement.StoreNames, EOnlineBackend::Steam) == "ACH_WIN_ONE_GAME");
    CHECK(AchievementRules::StoreName(lAchievement.Id, lAchievement.StoreNames, EOnlineBackend::Fake) == "Win one game");
}

TEST_CASE("AchievementRules: Steam names are letters, digits and _, under 128 characters")
{
    CHECK(AchievementRules::IsValidSteamName(OpaaxString("ACH_WIN_100_GAMES")));
    CHECK_FALSE(AchievementRules::IsValidSteamName(OpaaxString()));
    CHECK_FALSE(AchievementRules::IsValidSteamName(OpaaxString("ACH-WIN")));
    CHECK_FALSE(AchievementRules::IsValidSteamName(Repeated('A', 128)));
    CHECK(AchievementRules::IsValidSteamName(Repeated('A', 127)));
    CHECK(AchievementRules::IsValidStoreName(EOnlineBackend::Fake, OpaaxString("any name")));
}

TEST_CASE("AchievementRules: a report adds, keeps the best or the last, by the stat's kind")
{
    using enum EStatAggregation;

    // A stat never set takes the first report as it is.
    CHECK(AchievementRules::Aggregate(Min, false, 0, 42) == 42);
    CHECK(AchievementRules::Aggregate(Sum, false, 0, 3) == 3);

    CHECK(AchievementRules::Aggregate(Sum, true, 10, 3) == 13);
    CHECK(AchievementRules::Aggregate(Max, true, 10, 3) == 10);
    CHECK(AchievementRules::Aggregate(Max, true, 10, 30) == 30);
    CHECK(AchievementRules::Aggregate(Min, true, 10, 3) == 3);
    CHECK(AchievementRules::Aggregate(Min, true, 10, 30) == 10);
    CHECK(AchievementRules::Aggregate(Latest, true, 10, 3) == 3);

    // A count saturates rather than wraps.
    CHECK(AchievementRules::Aggregate(Sum, true, TNumericLimits<Int32>::max() - 1, 5) == TNumericLimits<Int32>::max());
}

TEST_CASE("AchievementRules: a target is reached at or over it, at or under it for a Min stat, never unset")
{
    using enum EStatAggregation;

    CHECK(AchievementRules::IsTargetReached(Sum, true, 100, 100));
    CHECK_FALSE(AchievementRules::IsTargetReached(Sum, true, 99, 100));
    CHECK(AchievementRules::IsTargetReached(Max, true, 150, 100));
    CHECK(AchievementRules::IsTargetReached(Min, true, 30, 30));
    CHECK(AchievementRules::IsTargetReached(Min, true, 12, 30));
    CHECK_FALSE(AchievementRules::IsTargetReached(Min, true, 31, 30));
    CHECK_FALSE(AchievementRules::IsTargetReached(Min, false, 0, 30));

    CHECK(AchievementRules::CanStoreTrackProgress(Sum));
    CHECK(AchievementRules::CanStoreTrackProgress(Max));
    CHECK_FALSE(AchievementRules::CanStoreTrackProgress(Min));
    CHECK_FALSE(AchievementRules::CanStoreTrackProgress(Latest));
}

TEST_CASE("AchievementRules: a notice is due each step passed, never at the target nor without a step")
{
    CHECK(AchievementRules::IsNoticeDue(9, 10, 10, 100));
    CHECK(AchievementRules::IsNoticeDue(5, 25, 10, 100));
    CHECK_FALSE(AchievementRules::IsNoticeDue(10, 15, 10, 100));
    CHECK_FALSE(AchievementRules::IsNoticeDue(90, 100, 10, 100));
    CHECK_FALSE(AchievementRules::IsNoticeDue(0, 5, 10, 100));
    CHECK_FALSE(AchievementRules::IsNoticeDue(0, 50, 0, 100));
    CHECK_FALSE(AchievementRules::IsNoticeDue(20, 10, 10, 100));
}

TEST_CASE("AchievementRules: a stat is reconciled with a store's copy by its kind, no count lost")
{
    using enum EStatAggregation;

    // One side with no value gives the other's.
    CHECK(AchievementRules::ReconcileStat(Sum, false, 0, false, 0, true, 7) == 7);
    CHECK(AchievementRules::ReconcileStat(Sum, true, 12, false, 0, false, 0) == 12);

    // Sent 50, counted 10 more here offline; another computer brought the store to 80: 90.
    CHECK(AchievementRules::ReconcileStat(Sum, true, 60, true, 50, true, 80) == 90);
    // Never sent from here: all of it is new.
    CHECK(AchievementRules::ReconcileStat(Sum, true, 10, false, 0, true, 50) == 60);
    // Nothing new here: the store's.
    CHECK(AchievementRules::ReconcileStat(Sum, true, 50, true, 50, true, 80) == 80);

    CHECK(AchievementRules::ReconcileStat(Max, true, 3, true, 3, true, 7) == 7);
    CHECK(AchievementRules::ReconcileStat(Min, true, 30, true, 30, true, 25) == 25);
    CHECK(AchievementRules::ReconcileStat(Latest, true, 30, true, 20, true, 25) == 30);
    CHECK(AchievementRules::ReconcileStat(Latest, true, 20, true, 20, true, 25) == 25);
}
