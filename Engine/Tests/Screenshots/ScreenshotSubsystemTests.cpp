// Suite: ScreenshotSubsystem (Screenshots/ScreenshotSubsystem.h) — a game's screenshots, started the way a
// game starts them, over a fake store and a frame reader written here: the tags are asked when the shot is
// taken, the listeners in order and the request's own last; the library keeps the shot, a PNG is written
// when none does; the store's key is taken over, or its own shots tagged; what is unanswered when the game
// ends is dropped. Plus the subsystem's pure rules (Screenshots/ScreenshotRules.h).
#include <doctest.h>

#include "../TestTempDir.h"
#include "Application/Services/IOnlineServices.h"
#include "Application/Services/IPaths.h"
#include "Core/IO/FileSystem.h"
#include "Engine/Config/EngineConfigData.h"
#include "Engine/GameInstance/GameInstance.h"
#include "Engine/GameInstance/GameInstanceContext.h"
#include "Engine/Subsystems/EngineEventBus.h"
#include "Input/InputManager.h"
#include "Online/Fake/FakeOnlineBackend.h"
#include "Resources/ResourceManager.h"
#include "Screenshots/ScreenshotRules.h"
#include "Screenshots/ScreenshotSubsystem.h"
#include "World/WorldManager.h"

using namespace Opaax;

namespace
{
    // Keeps each read until the test draws the frame, as the renderer answers once the frame is drawn.
    class TestFrames final : public IFrameReader
    {
    public:
        void ReadFrame(CaptureSink InSink, const CapturePoint InPoint) override
        {
            Sinks.push_back(Move(InSink));
            Points.push_back(InPoint);
        }

        /** Answers every read with a 2x2 frame. */
        void Draw()
        {
            const TDynArray<Uint8> lRGBA(2 * 2 * 4, 200);
            TDynArray<CaptureSink> lSinks = Move(Sinks);
            Sinks.clear();
            for (const CaptureSink& lSink : lSinks)
            {
                lSink(lRGBA, 2, 2);
            }
        }

        TDynArray<CaptureSink>  Sinks;
        TDynArray<CapturePoint> Points;
    };

    struct ScreenshotFixture
    {
        WorldManager     Worlds;
        ResourceManager  Resources;
        EngineEventBus   Events;
        InputManager     Input;
        EngineConfigData Config;
        TestFrames       Frames;

        FakeOnlineBackend* Store = nullptr;
        OnlineServices     Online;

        explicit ScreenshotFixture(const EFakeStoreProfile InProfile)
            : Online(MakeStore(InProfile, Store), "test")
        {
        }

        ~ScreenshotFixture()
        {
            EndGame();
        }

        static TUniquePtr<IOnlineBackend> MakeStore(const EFakeStoreProfile InProfile, FakeOnlineBackend*& OutStore)
        {
            TUniquePtr<FakeOnlineBackend> lStore = MakeUnique<FakeOnlineBackend>(InProfile);
            OutStore = lStore.get();
            return lStore;
        }

        /** A new game, its ScreenshotSubsystem started and given InConfig, on. */
        ScreenshotSubsystem& StartGame(const ScreenshotsConfigData& InConfig)
        {
            EndGame();

            Game = NewObject<GameInstance>();
            Game->Init(GameInstanceContext{ Worlds, Resources, IPaths::Null(), Events, Input, Config, IJobSystem::Null(),
                                            ISaveStorage::Null(), IUserSettings::Null(), Online, ICommandRegistry::Null(),
                                            Frames });
            Game->GetSubsystems().Add<ScreenshotSubsystem>();
            Game->GetSubsystems().StartupAll();

            ScreenshotSubsystem& lShots = *Game->GetSubsystems().GetSubsystem<ScreenshotSubsystem>();
            lShots.Configure(InConfig, true);
            return lShots;
        }

        void EndGame()
        {
            if (Game.IsValid())
            {
                Game->End();
                Game.Reset();
            }
        }

        // Last: the game ends before the services its context names.
        TStrongObjectPtr<GameInstance> Game;
    };

    ScreenshotsConfigData NoFiles()
    {
        ScreenshotsConfigData lConfig;
        lConfig.LocalCopy = ELocalScreenshotCopy::Never;
        return lConfig;
    }

    OnlinePlayerId Player(const char* InValue)
    {
        return OnlinePlayerId{ EOnlineBackend::Fake, InValue };
    }
}

TEST_CASE("ScreenshotRules: the level's name, the request's tags over the listeners', the key, the files")
{
    CHECK(ScreenshotRules::LevelName("Levels/Cave.opaaxlevel") == "Cave");
    CHECK(ScreenshotRules::LevelName("Cave") == "Cave");
    CHECK(ScreenshotRules::LevelName("A\\B\\Boss.arena.opaaxlevel") == "Boss.arena");
    CHECK(ScreenshotRules::LevelName("").IsEmpty());

    ScreenshotInfo lInfo{ "Cave", { Player("1") } };
    ScreenshotRules::Override(lInfo, ScreenshotInfo{});
    CHECK(lInfo.Location == "Cave");
    CHECK(lInfo.Players.size() == 1);
    ScreenshotRules::Override(lInfo, ScreenshotInfo{ "Photo mode", { Player("2"), Player("3") } });
    CHECK(lInfo.Location == "Photo mode");
    CHECK(lInfo.Players.size() == 2);

    CHECK(ScreenshotRules::IsOwnKeyOn(true, false));
    CHECK_FALSE(ScreenshotRules::IsOwnKeyOn(true, true));
    CHECK_FALSE(ScreenshotRules::IsOwnKeyOn(false, false));

    CHECK(ScreenshotRules::WritesFileAtOnce(ELocalScreenshotCopy::Always, true));
    CHECK(ScreenshotRules::WritesFileAtOnce(ELocalScreenshotCopy::WithoutLibrary, false));
    CHECK_FALSE(ScreenshotRules::WritesFileAtOnce(ELocalScreenshotCopy::WithoutLibrary, true));
    CHECK_FALSE(ScreenshotRules::WritesFileAtOnce(ELocalScreenshotCopy::Never, false));
    CHECK(ScreenshotRules::WritesFileAfter(ELocalScreenshotCopy::WithoutLibrary, EOnlineResult::Failed));
    CHECK_FALSE(ScreenshotRules::WritesFileAfter(ELocalScreenshotCopy::WithoutLibrary, EOnlineResult::Ok));
    CHECK_FALSE(ScreenshotRules::WritesFileAfter(ELocalScreenshotCopy::Never, EOnlineResult::Failed));

    CHECK(ToCapturePoint(EScreenshotContent::WorldOnly) == CapturePoint::AfterWorld());
    CHECK(ToCapturePoint(EScreenshotContent::WithUI) == CapturePoint::BelowUILayer(UILayer::Console));
}

TEST_CASE("ScreenshotSubsystem: the tags are asked when the shot is taken, the request's own last")
{
    ScreenshotFixture    lFixture(EFakeStoreProfile::Steam);
    ScreenshotSubsystem& lShots = lFixture.StartGame(NoFiles());

    TDynArray<Int32>       lOrder;
    TDynArray<OpaaxString> lSeen;
    lShots.OnScreenshotInfo().Add([&lOrder, &lSeen](ScreenshotInfo& InOutInfo)
    {
        lOrder.push_back(1);
        lSeen.push_back(InOutInfo.Location);
        InOutInfo.Location = "Boss arena";
    });
    lShots.OnScreenshotInfo().Add([&lOrder](ScreenshotInfo& InOutInfo)
    {
        lOrder.push_back(2);
        InOutInfo.Players.push_back(Player("1"));
    });
    lShots.SetLocation("Harbour");

    ScreenshotResult lResult;
    lShots.TakeScreenshot(ScreenshotRequest{}, [&lResult](const ScreenshotResult& InResult) { lResult = InResult; });
    CHECK(lOrder == TDynArray<Int32>{ 1, 2 });
    CHECK(lSeen == TDynArray<OpaaxString>{ "Harbour" });
    REQUIRE(lFixture.Frames.Points.size() == 1);
    CHECK(lFixture.Frames.Points[0] == CapturePoint::BelowUILayer(UILayer::Console));

    // Changed between the shot and its frame: the shot keeps what it was taken with.
    lShots.SetLocation("Lighthouse");
    lFixture.Frames.Draw();
    lFixture.Online.Pump();

    CHECK(lResult.bTaken);
    CHECK(lResult.Library == EOnlineResult::Ok);
    CHECK(lResult.File.IsEmpty());
    CHECK(lResult.Info.Location == "Boss arena");
    REQUIRE(lFixture.Store->GetScreenshotLibrary().size() == 1);
    const FakeOnlineBackend::FakeScreenshot& lShot = lFixture.Store->GetScreenshotLibrary()[0];
    CHECK(lShot.Id == lResult.Id);
    CHECK(lShot.Width == 2);
    CHECK(lShot.Info.Location == "Boss arena");
    CHECK(lShot.Info.Players.size() == 1);

    // A photo button's own tags win over the listeners', and its content is read before the UI.
    lShots.TakeScreenshot(ScreenshotRequest{ EScreenshotContent::WorldOnly, ScreenshotInfo{ "Photo mode", {} } },
                          [&lResult](const ScreenshotResult& InResult) { lResult = InResult; });
    CHECK(lFixture.Frames.Points.back() == CapturePoint::AfterWorld());
    lFixture.Frames.Draw();
    lFixture.Online.Pump();
    CHECK(lResult.Info.Location == "Photo mode");
    CHECK(lResult.Info.Players.size() == 1);
}

TEST_CASE("ScreenshotSubsystem: with no library the shot is a PNG in the folder")
{
    TestTempDir           lDir("ScreenshotFiles");
    ScreenshotsConfigData lConfig;
    lConfig.Folder = lDir.Sub("Shots");

    ScreenshotFixture    lFixture(EFakeStoreProfile::Epic);
    ScreenshotSubsystem& lShots = lFixture.StartGame(lConfig);
    CHECK(lShots.GetFolder() == lConfig.Folder);
    CHECK(lShots.IsOwnKeyOn());

    TDynArray<ScreenshotResult> lResults;
    for (Int32 lShot = 0; lShot < 2; ++lShot)
    {
        lShots.TakeScreenshot(ScreenshotRequest{}, [&lResults](const ScreenshotResult& InResult) { lResults.push_back(InResult); });
    }
    lFixture.Frames.Draw();
    lFixture.Online.Pump();

    REQUIRE(lResults.size() == 2);
    for (const ScreenshotResult& lResult : lResults)
    {
        CHECK(lResult.bTaken);
        CHECK(lResult.Library == EOnlineResult::Unsupported);
        CHECK(FileSystem::Exists(lResult.File));
    }
    // Two shots in the same second get two files.
    CHECK(lResults[0].File != lResults[1].File);
    CHECK(lShots.GetPendingCount() == 0);
}

TEST_CASE("ScreenshotSubsystem: the store's key is taken over, or its own shots are tagged")
{
    ScreenshotFixture lFixture(EFakeStoreProfile::Steam);

    // Taken over: the store's key asks the game, whose own key is off (one press, one shot).
    ScreenshotSubsystem& lShots = lFixture.StartGame(NoFiles());
    CHECK(lFixture.Online.IsGameTakingScreenshots());
    CHECK_FALSE(lShots.IsOwnKeyOn());
    lShots.SetDefaultContent(EScreenshotContent::WorldOnly);
    lShots.SetLocation("Cave");

    CHECK(lFixture.Store->PressScreenshotKey());
    REQUIRE(lFixture.Frames.Points.size() == 1);
    CHECK(lFixture.Frames.Points[0] == CapturePoint::AfterWorld());
    lFixture.Frames.Draw();
    lFixture.Online.Pump();
    REQUIRE(lFixture.Store->GetScreenshotLibrary().size() == 1);
    CHECK(lFixture.Store->GetScreenshotLibrary()[0].Info.Location == "Cave");

    // Let go: the store takes its own shot, and the game tags it.
    ScreenshotsConfigData lConfig = NoFiles();
    lConfig.bHookStoreKey = false;
    lShots.Configure(lConfig, true);
    CHECK_FALSE(lFixture.Online.IsGameTakingScreenshots());

    CHECK(lFixture.Store->PressScreenshotKey());
    CHECK(lFixture.Frames.Points.size() == 1);
    lFixture.Online.Pump();
    REQUIRE(lFixture.Store->GetScreenshotLibrary().size() == 2);
    CHECK(lFixture.Store->GetScreenshotLibrary()[1].bTakenByStore);
    CHECK(lFixture.Store->GetScreenshotLibrary()[1].Info.Location == "Cave");

    // Taken over again, then the game ends: the store's key is its own again.
    lShots.Configure(NoFiles(), true);
    CHECK(lFixture.Online.IsGameTakingScreenshots());
    lFixture.EndGame();
    CHECK_FALSE(lFixture.Online.IsGameTakingScreenshots());
}

TEST_CASE("ScreenshotSubsystem: a shot unanswered when the game ends is dropped; off, nothing is taken")
{
    ScreenshotFixture    lFixture(EFakeStoreProfile::Steam);
    ScreenshotSubsystem& lShots = lFixture.StartGame(NoFiles());

    bool bAnswered = false;
    lShots.TakeScreenshot(ScreenshotRequest{}, [&bAnswered](const ScreenshotResult&) { bAnswered = true; });
    CHECK(lShots.GetPendingCount() == 1);
    lFixture.EndGame();

    lFixture.Frames.Draw();
    lFixture.Online.Pump();
    CHECK_FALSE(bAnswered);
    CHECK(lFixture.Store->GetScreenshotLibrary().empty());

    // Off (the editor): answered at once, nothing read.
    ScreenshotSubsystem& lOff = lFixture.StartGame(NoFiles());
    lOff.Configure(NoFiles(), false);
    CHECK_FALSE(lOff.IsOwnKeyOn());
    ScreenshotResult lResult;
    lResult.bTaken = true;
    lOff.TakeScreenshot(ScreenshotRequest{}, [&lResult](const ScreenshotResult& InResult) { lResult = InResult; });
    CHECK_FALSE(lResult.bTaken);
    CHECK(lFixture.Frames.Sinks.empty());
}
