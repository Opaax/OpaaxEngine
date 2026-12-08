#include "Screenshots/ScreenshotSubsystem.h"

#include "Application/OpaaxApplication.h"
#include "Application/Services/IConfigSystem.h"
#include "Application/Services/IPaths.h"
#include "Application/Services/IWindowManager.h"
#include "Core/Algo/Algo.h"
#include "Core/IO/FileSystem.h"
#include "Core/Image/ImageConvert.h"
#include "Core/Image/PngWriter.h"
#include "Core/String/OpaaxPathString.h"
#include "Core/String/OpaaxStringJson.h"
#include "Core/Time/Clock.h"
#include "Core/Time/DateTime.h"
#include "Engine/GameInstance/GameInstanceContext.h"
#include "Input/InputManager.h"
#include "Online/OnlineScreenshotRules.h"
#include "Screenshots/Config/Config_Screenshots.h"
#include "Screenshots/ScreenshotFileName.h"
#include "Screenshots/ScreenshotRules.h"
#include "World/World.h"
#include "World/WorldManager.h"

namespace Opaax
{
    // =========================================================================
    // A shot from its request to its answer. Shared with the frame read and the jobs, which check
    //   bCancelled (the game ended) before touching the subsystem.
    // =========================================================================
    struct ScreenshotSubsystem::PendingShot
    {
        EScreenshotContent Content = EScreenshotContent::WithUI;
        FOnScreenshotTaken Done;
        ScreenshotResult   Result;

        /** Converted off the main thread; kept until the library answered, for a late file. */
        TDynArray<Uint8> RGB;

        OnlineRequestId Request    = INVALID_ONLINE_REQUEST;
        bool            bCancelled = false;
    };

    namespace
    {
        /** How long screenshot.take waits for its shot, in real time. */
        constexpr double TAKE_TIMEOUT_SECONDS = 10.0;

        nlohmann::json ResultJson(const ScreenshotResult& InResult)
        {
            nlohmann::json lPlayers = nlohmann::json::array();
            for (const OnlinePlayerId& lPlayer : InResult.Info.Players)
            {
                lPlayers.push_back(lPlayer.Value);
            }
            return nlohmann::json{
                { "taken",    InResult.bTaken },
                { "library",  ToString(InResult.Library) },
                { "id",       InResult.Id.Value },
                { "file",     InResult.File },
                { "width",    InResult.Width },
                { "height",   InResult.Height },
                { "location", InResult.Info.Location },
                { "players",  lPlayers } };
        }
    }

    // =========================================================================
    // Lifetime
    // =========================================================================
    bool ScreenshotSubsystem::Startup()
    {
        RegisterCommands();

        // Only a game's own window: the editor's Play takes none.
        Configure(OpaaxApplication::GetAppService<IConfigSystem>().Get<Config_Screenshots>().GetData(),
                  OpaaxApplication::GetAppService<IWindowManager>().IsFollowingEngineConfig());
        return true;
    }

    void ScreenshotSubsystem::Configure(const ScreenshotsConfigData& InConfig, const bool bInEnabled)
    {
        Unhook();
        m_Config   = InConfig;
        m_bEnabled = bInEnabled;

        if (!m_bEnabled)
        {
            OPAAX_LOG(LogScreenshots, Trace, "Screenshots: off (not a game's own window)");
            return;
        }

        IOnlineServices& lOnline = GetContext().Online;
        m_RequestedHandle = lOnline.OnScreenshotRequested().Add([this]()
        {
            TakeScreenshot(ScreenshotRequest{ m_DefaultContent, {} });
        });
        m_TakenHandle = lOnline.OnScreenshotTakenByStore().Add([this](const OnlineScreenshotId& InId) { OnStoreShot(InId); });

        if (m_Config.bHookStoreKey)
        {
            m_bHookedStore = true;
            lOnline.SetGameTakesScreenshots(true);
        }

        OPAAX_LOG(LogScreenshots, Info, "Screenshots: key {}{}, store key {}, local copy {}, folder '{}'",
                  ToString(m_Config.Key), IsOwnKeyOn() ? "" : " (off)",
                  lOnline.IsGameTakingScreenshots() ? "taken over" : "the store's own",
                  ToString(m_Config.LocalCopy), GetFolder().CStr());
    }

    void ScreenshotSubsystem::Unhook()
    {
        IOnlineServices& lOnline = GetContext().Online;
        lOnline.OnScreenshotRequested().Remove(m_RequestedHandle);
        lOnline.OnScreenshotTakenByStore().Remove(m_TakenHandle);
        m_RequestedHandle = {};
        m_TakenHandle     = {};
        if (m_bHookedStore)
        {
            lOnline.SetGameTakesScreenshots(false);
            m_bHookedStore = false;
        }
    }

    void ScreenshotSubsystem::Shutdown()
    {
        IOnlineServices& lOnline = GetContext().Online;
        for (const TSharedPtr<PendingShot>& lShot : m_Pending)
        {
            lShot->bCancelled = true;
            lOnline.Cancel(lShot->Request);
        }
        m_Pending.clear();
        m_FilesInFlight.clear();

        Unhook();
        m_Commands.clear();
    }

    void ScreenshotSubsystem::Update(double)
    {
        if (IsOwnKeyOn() && GetContext().Input.WasPressedThisFrame(m_Config.Key))
        {
            TakeScreenshot(ScreenshotRequest{ m_DefaultContent, {} });
        }
    }

    // =========================================================================
    // Get
    // =========================================================================
    OpaaxString ScreenshotSubsystem::GetFolder() const
    {
        if (PathString::IsAbsolute(m_Config.Folder.View()))
        {
            return m_Config.Folder;
        }
        return PathString::Join(GetContext().Paths.UserDir().View(), m_Config.Folder.View());
    }

    bool ScreenshotSubsystem::IsOwnKeyOn() const
    {
        return m_bEnabled && ScreenshotRules::IsOwnKeyOn(m_Config.Key != EKeyCode::None,
                                                         GetContext().Online.GetCapabilities().bScreenshotKey);
    }

    // =========================================================================
    // Shots
    // =========================================================================
    ScreenshotInfo ScreenshotSubsystem::BuildInfo(const ScreenshotInfo& InOver)
    {
        ScreenshotInfo lInfo;
        if (const World* lWorld = GetContext().Worlds.GetActiveWorld())
        {
            lInfo.Location = ScreenshotRules::LevelName(lWorld->GetName().ToString());
        }
        if (!m_Location.IsEmpty())
        {
            lInfo.Location = m_Location;
        }

        m_OnScreenshotInfo.Broadcast(lInfo);
        ScreenshotRules::Override(lInfo, InOver);

        // Cut now, so the game sees it in the log as it takes the shot.
        const OnlineCapabilities lCapabilities = GetContext().Online.GetCapabilities();
        if (lCapabilities.bScreenshots)
        {
            const OpaaxString lLocation = lInfo.Location;
            const OnlineScreenshotRules::LimitReport lReport = OnlineScreenshotRules::Limit(lInfo, lCapabilities);
            if (lReport.bLocationCut)
            {
                OPAAX_LOG(LogScreenshots, Warn, "Screenshot location \"{}\" cut to \"{}\": the store keeps {} bytes",
                          lLocation.CStr(), lInfo.Location.CStr(), lCapabilities.MaxScreenshotLocationBytes);
            }
            if (lReport.PlayersDropped > 0)
            {
                OPAAX_LOG(LogScreenshots, Warn, "Screenshot of \"{}\": {} players dropped, the store tags {}",
                          lInfo.Location.CStr(), lReport.PlayersDropped, lCapabilities.MaxScreenshotPlayers);
            }
        }
        return lInfo;
    }

    void ScreenshotSubsystem::TakeScreenshot(const ScreenshotRequest& InRequest, FOnScreenshotTaken InDone)
    {
        TSharedPtr<PendingShot> lShot = MakeShared<PendingShot>();
        lShot->Content     = InRequest.Content;
        lShot->Done        = Move(InDone);

        if (!m_bEnabled)
        {
            OPAAX_LOG(LogScreenshots, Warn, "No screenshot in the editor: play the game on its own (Sandbox, TestWorld)");
            Finish(lShot);
            return;
        }

        lShot->Result.Info = BuildInfo(InRequest.Info);
        m_Pending.push_back(lShot);

        GetContext().Frames.ReadFrame([this, lShot](const TDynArray<Uint8>& InRGBA, const Uint32 InWidth, const Uint32 InHeight)
        {
            if (!lShot->bCancelled)
            {
                OnFrameRead(lShot, InRGBA, InWidth, InHeight);
            }
        }, ToCapturePoint(InRequest.Content));
    }

    void ScreenshotSubsystem::OnFrameRead(const TSharedPtr<PendingShot>& InShot, const TDynArray<Uint8>& InRGBA,
                                          const Uint32 InWidth, const Uint32 InHeight)
    {
        if (InRGBA.empty())
        {
            OPAAX_LOG(LogScreenshots, Warn, "Screenshot not taken: no frame to read (no render device)");
            Finish(InShot);
            return;
        }

        InShot->Result.bTaken = true;
        InShot->Result.Width  = InWidth;
        InShot->Result.Height = InHeight;

        const bool        bLibrary = GetContext().Online.GetCapabilities().bScreenshots;
        const OpaaxString lFile    = ScreenshotRules::WritesFileAtOnce(m_Config.LocalCopy, bLibrary) ? ReserveFile() : OpaaxString();

        // The conversion and the file off the main thread: a 4K frame is 33 MB of RGBA.
        TSharedPtr<TDynArray<Uint8>> lRGBA = MakeShared<TDynArray<Uint8>>(InRGBA);
        TSharedPtr<bool>             lWrote = MakeShared<bool>(false);
        GetContext().Jobs.Submit(
            [InShot, lRGBA, lWrote, lFile, InWidth, InHeight]()
            {
                InShot->RGB = ImageConvert::RgbaToRgb(*lRGBA, InWidth, InHeight);
                if (!lFile.IsEmpty())
                {
                    *lWrote = PngWriter::Write(lFile, InWidth, InHeight, 3, InShot->RGB.data());
                }
            },
            [this, InShot, lWrote, lFile]()
            {
                if (InShot->bCancelled)
                {
                    return;
                }
                if (!lFile.IsEmpty())
                {
                    Algo::RemoveIf(m_FilesInFlight, [&lFile](const OpaaxString& InFile) { return InFile == lFile; });
                    if (*lWrote)
                    {
                        InShot->Result.File = lFile;
                    }
                    else
                    {
                        OPAAX_LOG(LogScreenshots, Error, "Screenshot '{}' could not be written", lFile.CStr());
                    }
                }
                SendToLibrary(InShot);
            });
    }

    void ScreenshotSubsystem::SendToLibrary(const TSharedPtr<PendingShot>& InShot)
    {
        IOnlineServices& lOnline = GetContext().Online;
        if (!lOnline.GetCapabilities().bScreenshots)
        {
            InShot->Result.Library = lOnline.IsAvailable() ? EOnlineResult::Unsupported : EOnlineResult::Unavailable;
            Finish(InShot);
            return;
        }

        ScreenshotImage lImage;
        lImage.RGB    = InShot->RGB;
        lImage.Width  = InShot->Result.Width;
        lImage.Height = InShot->Result.Height;

        InShot->Request = lOnline.AddScreenshot(lImage, InShot->Result.Info,
            [this, InShot](const EOnlineResult InResult, const OnlineScreenshotId& InId)
            {
                if (InShot->bCancelled)
                {
                    return;
                }
                InShot->Result.Library = InResult;
                InShot->Result.Id      = InId;

                // The store could not keep it (Steam without its overlay): the player still gets a file.
                if (InShot->Result.File.IsEmpty() && ScreenshotRules::WritesFileAfter(m_Config.LocalCopy, InResult))
                {
                    WriteFileThenFinish(InShot);
                    return;
                }
                Finish(InShot);
            });
    }

    void ScreenshotSubsystem::WriteFileThenFinish(const TSharedPtr<PendingShot>& InShot)
    {
        const OpaaxString lFile = ReserveFile();
        if (lFile.IsEmpty())
        {
            Finish(InShot);
            return;
        }

        TSharedPtr<bool> lWrote = MakeShared<bool>(false);
        GetContext().Jobs.Submit(
            [InShot, lWrote, lFile]()
            {
                *lWrote = PngWriter::Write(lFile, InShot->Result.Width, InShot->Result.Height, 3, InShot->RGB.data());
            },
            [this, InShot, lWrote, lFile]()
            {
                if (InShot->bCancelled)
                {
                    return;
                }
                Algo::RemoveIf(m_FilesInFlight, [&lFile](const OpaaxString& InFile) { return InFile == lFile; });
                if (*lWrote)
                {
                    InShot->Result.File = lFile;
                }
                else
                {
                    OPAAX_LOG(LogScreenshots, Error, "Screenshot '{}' could not be written", lFile.CStr());
                }
                Finish(InShot);
            });
    }

    void ScreenshotSubsystem::Finish(const TSharedPtr<PendingShot>& InShot)
    {
        Algo::RemoveIf(m_Pending, [&InShot](const TSharedPtr<PendingShot>& InPending) { return InPending == InShot; });
        InShot->RGB.clear();

        const ScreenshotResult& lResult = InShot->Result;
        if (lResult.bTaken)
        {
            OPAAX_LOG(LogScreenshots, Info, "Screenshot {}x{} \"{}\" ({}): library {}{}{}, file {}", lResult.Width,
                      lResult.Height, lResult.Info.Location.CStr(), ToString(InShot->Content), ToString(lResult.Library),
                      lResult.Id.IsValid() ? " " : "", lResult.Id.Value.CStr(),
                      lResult.File.IsEmpty() ? "none" : lResult.File.CStr());
        }

        ++m_Answered;
        m_LastResult = lResult;

        if (InShot->Done)
        {
            InShot->Done(lResult);
        }
    }

    OpaaxString ScreenshotSubsystem::ReserveFile()
    {
        const OpaaxString lFolder = GetFolder();
        const OpaaxString lName   = ScreenshotFileName::FirstFree(DateTime::Now(), [this, &lFolder](const OpaaxString& InName)
        {
            const OpaaxString lPath = PathString::Join(lFolder.View(), InName.View());
            return FileSystem::Exists(lPath) || Algo::Contains(m_FilesInFlight, lPath);
        });

        if (lName.IsEmpty())
        {
            OPAAX_LOG(LogScreenshots, Error, "No free screenshot file name in '{}' this second", lFolder.CStr());
            return {};
        }

        OpaaxString lPath = PathString::Join(lFolder.View(), lName.View());
        m_FilesInFlight.push_back(lPath);
        return lPath;
    }

    void ScreenshotSubsystem::OnStoreShot(const OnlineScreenshotId& InId)
    {
        // The store did not ask: the tags are the game's as the store's shot comes in.
        GetContext().Online.TagScreenshot(InId, BuildInfo({}), [InId](const EOnlineResult InResult)
        {
            OPAAX_LOG(LogScreenshots, Info, "Store's screenshot {} tagged: {}", InId.Value.CStr(), ToString(InResult));
        });
    }

    // =========================================================================
    // Commands
    // =========================================================================
    void ScreenshotSubsystem::RegisterCommands()
    {
        m_Commands.push_back(GetContext().Commands.Register(
            CommandSpec("screenshot.info",
                "The game's screenshots: {enabled (off in the editor), key, ownKeyOn (off while the store has a key), "
                "storeKeyTakenOver, content (what a key press takes), location (SetLocation's), folder, localCopy, "
                "pending, answered (since the game started), last: {taken, library, id, file, width, height, "
                "location, players}}."),
            [this](const nlohmann::json&)
            {
                return CommandResult::Ok(nlohmann::json{
                    { "enabled",           m_bEnabled },
                    { "key",               ToString(m_Config.Key) },
                    { "ownKeyOn",          IsOwnKeyOn() },
                    { "storeKeyTakenOver", m_bEnabled && GetContext().Online.IsGameTakingScreenshots() },
                    { "content",           ToString(m_DefaultContent) },
                    { "location",          m_Location },
                    { "folder",            GetFolder() },
                    { "localCopy",         ToString(m_Config.LocalCopy) },
                    { "pending",           GetPendingCount() },
                    { "answered",          m_Answered },
                    { "last",              ResultJson(m_LastResult) } });
            }));

        m_Commands.push_back(GetContext().Commands.Register(
            CommandSpec("screenshot.take",
                "Takes a screenshot as the player's key does: to the store's library, and to a PNG in the player's "
                "folder when no library keeps it (Screenshots.config). {content}: WithUI (the game's UI, no console) "
                "or WorldOnly; the default content when not given. {location} replaces the shot's. Answers once it "
                "is kept: {taken, library, id, file, width, height, location, players}.")
                .Param("content", ECommandParamType::String, "WithUI or WorldOnly").Choices({ "WithUI", "WorldOnly" }).Optional()
                .Param("location", ECommandParamType::String, "where the shot was taken").Optional(),
            [this](const nlohmann::json& InParams)
            {
                if (!m_bEnabled)
                {
                    return CommandResult::Fail("no screenshots in the editor: run the game itself (TestWorld, Sandbox)");
                }

                ScreenshotRequest lRequest{ m_DefaultContent, {} };
                const OpaaxString lContent = InParams.value("content", OpaaxString());
                if (lContent == "WorldOnly")
                {
                    lRequest.Content = EScreenshotContent::WorldOnly;
                }
                else if (lContent == "WithUI")
                {
                    lRequest.Content = EScreenshotContent::WithUI;
                }
                else if (!lContent.IsEmpty())
                {
                    return CommandResult::Fail("\"content\" is WithUI or WorldOnly");
                }
                lRequest.Info.Location = InParams.value("location", OpaaxString());

                struct TakeAnswer
                {
                    bool             bDone = false;
                    ScreenshotResult Result;
                };
                TSharedPtr<TakeAnswer> lAnswer = MakeShared<TakeAnswer>();
                TakeScreenshot(lRequest, [lAnswer](const ScreenshotResult& InResult)
                {
                    lAnswer->Result = InResult;
                    lAnswer->bDone  = true;
                });

                const double lDeadline = Clock::NowSeconds() + TAKE_TIMEOUT_SECONDS;
                CommandResult lResult;
                lResult.WaitUntil = [lAnswer, lDeadline]() { return lAnswer->bDone || Clock::NowSeconds() >= lDeadline; };
                lResult.Answer    = [lAnswer]()
                {
                    if (!lAnswer->bDone)
                    {
                        return CommandResult::Fail("the shot was not kept in 10 s: see the Screenshots log lines");
                    }
                    return CommandResult::Ok(ResultJson(lAnswer->Result));
                };
                return lResult;
            }));
    }
}
