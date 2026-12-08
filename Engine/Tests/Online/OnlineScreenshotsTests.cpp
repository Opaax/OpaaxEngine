// Suite: OnlineScreenshots (Application/Services/IOnlineServices.h, Online/OnlineScreenshotRules.h), the
// store's screenshot library behind the services: Unavailable with no store, Unsupported with a store
// that keeps none, answers at the next Pump, tags cut to the store's limits.
#include <doctest.h>

#include "Application/Services/IOnlineServices.h"
#include "Online/Null/NullOnlineBackend.h"
#include "Online/OnlineScreenshotRules.h"

using namespace Opaax;

namespace
{
    // A store with a screenshot library and a key of its own. It answers inside each call: the
    // services must still wait for Pump.
    class ShotStore final : public IOnlineBackend, public IOnlineScreenshots
    {
    public:
        explicit ShotStore(const bool bInLibrary) : m_bLibrary(bInLibrary) {}

        EOnlineBackend     GetType() const noexcept override { return EOnlineBackend::Fake; }
        OnlineCapabilities GetCapabilities() const override
        {
            OnlineCapabilities lCapabilities;
            lCapabilities.bScreenshots               = m_bLibrary;
            lCapabilities.bScreenshotKey             = m_bLibrary;
            lCapabilities.MaxScreenshotPlayers       = m_bLibrary ? 2 : 0;
            lCapabilities.MaxScreenshotLocationBytes = m_bLibrary ? 8 : 0;
            return lCapabilities;
        }

        IOnlineScreenshots* GetScreenshots() override { return m_bLibrary ? this : nullptr; }

        void Add(const ScreenshotImage& InImage, const ScreenshotInfo& InInfo, FOnScreenshotAdded InDone) override
        {
            LastImage = InImage;
            LastInfo  = InInfo;
            InDone(EOnlineResult::Ok, OnlineScreenshotId{ "shot-1" });
        }

        bool SetGameTakesScreenshots(const bool bInGameTakes) override
        {
            bGameTakes = bInGameTakes;
            return true;
        }

        bool Trigger() override
        {
            if (bGameTakes)
            {
                NotifyScreenshotRequested();
            }
            else
            {
                NotifyScreenshotTakenByStore(OnlineScreenshotId{ "store-shot" });
            }
            return true;
        }

        void Tag(const OnlineScreenshotId& InId, const ScreenshotInfo& InInfo, FOnOnlineDone InDone) override
        {
            TaggedId = InId;
            LastInfo = InInfo;
            InDone(EOnlineResult::Ok);
        }

        ScreenshotImage    LastImage;
        ScreenshotInfo     LastInfo;
        OnlineScreenshotId TaggedId;
        bool               bGameTakes = false;

    private:
        bool m_bLibrary = false;
    };

    ScreenshotImage SmallImage()
    {
        ScreenshotImage lImage;
        lImage.Width  = 2;
        lImage.Height = 1;
        lImage.RGB    = { 255, 0, 0, 0, 255, 0 };
        return lImage;
    }

    OnlinePlayerId Player(const char* InValue)
    {
        return OnlinePlayerId{ EOnlineBackend::Fake, InValue };
    }
}

TEST_CASE("OnlineScreenshots: with no store, a shot answers Unavailable at the next Pump")
{
    OnlineServices lOnline(MakeUnique<NullOnlineBackend>(), "no store built in");

    CHECK_FALSE(lOnline.GetCapabilities().bScreenshots);
    CHECK_FALSE(lOnline.SetGameTakesScreenshots(true));
    CHECK_FALSE(lOnline.IsGameTakingScreenshots());
    CHECK_FALSE(lOnline.TriggerScreenshot());

    TDynArray<EOnlineResult> lAnswers;
    lOnline.AddScreenshot(SmallImage(), {}, [&lAnswers](const EOnlineResult InResult, const OnlineScreenshotId& InId)
    {
        CHECK_FALSE(InId.IsValid());
        lAnswers.push_back(InResult);
    });
    lOnline.TagScreenshot(OnlineScreenshotId{ "x" }, {}, [&lAnswers](const EOnlineResult InResult) { lAnswers.push_back(InResult); });

    CHECK(lAnswers.empty());
    lOnline.Pump();
    REQUIRE(lAnswers.size() == 2);
    CHECK(lAnswers[0] == EOnlineResult::Unavailable);
    CHECK(lAnswers[1] == EOnlineResult::Unavailable);
}

TEST_CASE("OnlineScreenshots: a store without a library answers Unsupported")
{
    OnlineServices lOnline(MakeUnique<ShotStore>(false), "test store");

    CHECK_FALSE(lOnline.SetGameTakesScreenshots(true));
    CHECK_FALSE(lOnline.TriggerScreenshot());

    EOnlineResult lAnswer = EOnlineResult::Ok;
    lOnline.AddScreenshot(SmallImage(), {}, [&lAnswer](const EOnlineResult InResult, const OnlineScreenshotId&) { lAnswer = InResult; });
    lOnline.Pump();
    CHECK(lAnswer == EOnlineResult::Unsupported);
}

TEST_CASE("OnlineScreenshots: a shot reaches the library and answers its id at the next Pump")
{
    OnlineServices lOnline(MakeUnique<ShotStore>(true), "test store");
    const ShotStore& lStore = static_cast<ShotStore&>(lOnline.GetBackendObject());

    EOnlineResult      lAnswer = EOnlineResult::Failed;
    OnlineScreenshotId lId;
    lOnline.AddScreenshot(SmallImage(), ScreenshotInfo{ "Cave", { Player("1") } },
        [&lAnswer, &lId](const EOnlineResult InResult, const OnlineScreenshotId& InId)
        {
            lAnswer = InResult;
            lId     = InId;
        });

    CHECK(lOnline.GetPendingCount() == 1);
    CHECK_FALSE(lId.IsValid());

    lOnline.Pump();
    CHECK(lAnswer == EOnlineResult::Ok);
    CHECK(lId.Value == "shot-1");
    CHECK(lStore.LastImage.Width == 2);
    CHECK(lStore.LastImage.RGB.size() == 6);
    CHECK(lStore.LastInfo.Location == "Cave");
    CHECK(lStore.LastInfo.Players.size() == 1);
}

TEST_CASE("OnlineScreenshots: the tags are cut to the store's limits")
{
    OnlineServices lOnline(MakeUnique<ShotStore>(true), "test store");
    const ShotStore& lStore = static_cast<ShotStore&>(lOnline.GetBackendObject());

    // 8 bytes at most, 2 players at most.
    lOnline.AddScreenshot(SmallImage(), ScreenshotInfo{ "Boss arena", { Player("1"), Player("2"), Player("3") } }, {});
    lOnline.Pump();
    CHECK(lStore.LastInfo.Location == "Boss are");
    REQUIRE(lStore.LastInfo.Players.size() == 2);
    CHECK(lStore.LastInfo.Players[1].Value == "2");

    lOnline.TagScreenshot(OnlineScreenshotId{ "store-shot" }, ScreenshotInfo{ "Lighthouse", {} }, {});
    lOnline.Pump();
    CHECK(lStore.TaggedId.Value == "store-shot");
    CHECK(lStore.LastInfo.Location == "Lighthou");
}

TEST_CASE("OnlineScreenshots: the store's key asks the game when it takes the shots, else reports the store's shot")
{
    OnlineServices lOnline(MakeUnique<ShotStore>(true), "test store");

    Uint32             lRequested = 0;
    OnlineScreenshotId lTaken;
    lOnline.OnScreenshotRequested().Add([&lRequested]() { ++lRequested; });
    lOnline.OnScreenshotTakenByStore().Add([&lTaken](const OnlineScreenshotId& InId) { lTaken = InId; });

    CHECK(lOnline.SetGameTakesScreenshots(true));
    CHECK(lOnline.IsGameTakingScreenshots());
    CHECK(lOnline.TriggerScreenshot());
    CHECK(lRequested == 1);
    CHECK_FALSE(lTaken.IsValid());

    CHECK(lOnline.SetGameTakesScreenshots(false));
    CHECK(lOnline.TriggerScreenshot());
    CHECK(lRequested == 1);
    CHECK(lTaken.Value == "store-shot");
}

TEST_CASE("OnlineScreenshots: the game's choice to take the shots carries over to another store")
{
    OnlineServices lOnline(MakeUnique<ShotStore>(true), "test store");
    CHECK(lOnline.SetGameTakesScreenshots(true));

    lOnline.ReplaceBackend(MakeUnique<ShotStore>(true), "another");
    CHECK(static_cast<ShotStore&>(lOnline.GetBackendObject()).bGameTakes);
    CHECK(lOnline.IsGameTakingScreenshots());
}

TEST_CASE("OnlineScreenshotRules: a location is cut on a character, never inside one")
{
    CHECK(OnlineScreenshotRules::CutUtf8("Cave", 8) == "Cave");
    CHECK(OnlineScreenshotRules::CutUtf8("Lighthouse", 5) == "Light");
    CHECK(OnlineScreenshotRules::CutUtf8("", 0).IsEmpty());

    // "Caf" then e-acute (2 bytes): 4 bytes would split it.
    const OpaaxString lCafe("Caf\xC3\xA9!");
    CHECK(OnlineScreenshotRules::CutUtf8(lCafe, 4) == "Caf");
    CHECK(OnlineScreenshotRules::CutUtf8(lCafe, 5) == OpaaxString("Caf\xC3\xA9"));

    // A 4-byte character cut anywhere inside goes whole.
    const OpaaxString lEmoji("a\xF0\x9F\x98\x80");
    CHECK(OnlineScreenshotRules::CutUtf8(lEmoji, 2) == "a");
    CHECK(OnlineScreenshotRules::CutUtf8(lEmoji, 4) == "a");
    CHECK(OnlineScreenshotRules::CutUtf8(lEmoji, 5) == lEmoji);
}

TEST_CASE("OnlineScreenshotRules: Limit says what it cut")
{
    OnlineCapabilities lCapabilities;
    lCapabilities.MaxScreenshotLocationBytes = 4;
    lCapabilities.MaxScreenshotPlayers       = 1;

    ScreenshotInfo lInfo{ "Cave", { Player("1") } };
    CHECK_FALSE(OnlineScreenshotRules::Limit(lInfo, lCapabilities).HasCut());

    lInfo = ScreenshotInfo{ "Caves", { Player("1"), Player("2"), Player("3") } };
    const OnlineScreenshotRules::LimitReport lReport = OnlineScreenshotRules::Limit(lInfo, lCapabilities);
    CHECK(lReport.bLocationCut);
    CHECK(lReport.PlayersDropped == 2);
    CHECK(lInfo.Location == "Cave");
    CHECK(lInfo.Players.size() == 1);
}
