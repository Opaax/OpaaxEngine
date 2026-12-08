# Screenshots

The player's screenshots: a key (F12) or a photo button takes the frame as the player sees it, or the
world alone, and the shot goes to the store's screenshot library (Steam's) tagged with where it was
taken and who is in it. With no store, or a store that keeps none, it is a PNG in the player's folder.
A game gets this with no code; a photo mode is a few calls.

## What happens on a press

| Store | The key | The shot goes to |
|---|---|---|
| None (offline, the editor's `--online none`) | `Screenshots.config`'s `Key` (F12) | A PNG in `<UserDir>/Screenshots` |
| Steam | Steam's own key (F12), taken over by the game | Steam's library, tagged; no file |
| A store without a library (Epic, GOG today) | `Key` | A PNG |

With a store that has a key of its own, the game's key is off, so one press takes one shot. The PNGs
are named `Screenshot_2026-12-08_09-05-07.png`, then `_2`, `_3`... for more shots in the same second,
so they sort in the order taken. They are stored uncompressed (about 6 MB at 1080p).

A shot the library cannot keep (Steam without its overlay, on Linux when Steam did not start the game)
is still written as a PNG. Each shot gives one log line: its size, its location, the library's
answer and the file.

The editor's Play takes no shots: the game's window is the editor's.

## What is in the shot

| Content | Shows | Read |
|---|---|---|
| `WithUI` (a key's default) | The world and the game's UI, as the player sees them, without the dev console | After the UI canvases below the console's layer |
| `WorldOnly` | The world alone, no HUD | After the world pass, before any canvas |

The frame is read at that point while it is drawn ([Architecture.md](Architecture.md#frames-captured-at-a-point-of-the-frame)):
the player keeps seeing the HUD and the photo mode's own UI, and nothing flickers.

## The tags

A shot's tags are asked when it is taken, so they match what is on screen, even though Steam takes
them only once it wrote the shot. Each one goes over the one before:

1. The level's name ("Main" for `Levels/Main.opaaxlevel`).
2. `SetLocation(text)`, kept for every shot until cleared (an empty text), for a game that names its
   areas.
3. The `OnScreenshotInfo()` listeners, in the order added: each fills or replaces the location and
   the players (a boss fight's script, a multiplayer system adding the players in view).
4. The request's own (`TakeScreenshot`): a location or players given replace the listeners'.

They are cut to the store's limits as the shot is taken (Steam: 255 bytes of location, cut on a
UTF-8 character; 32 players), with a warning naming the shot.

```cpp
// A level script names its area; m_Shots and m_Handle are members, removed again in OnDestroy.
m_Shots  = GetGameSubsystem<Opaax::ScreenshotSubsystem>();
m_Handle = m_Shots->OnScreenshotInfo().Add([](Opaax::ScreenshotInfo& InOutInfo)
{
    InOutInfo.Location = "Boss arena";
});
```

## A photo mode

```cpp
// Opening: F12 inside the photo mode takes the clean shot too.
m_Shots->SetDefaultContent(Opaax::EScreenshotContent::WorldOnly);

// The "take" button: its own tags, and what became of the shot.
m_Shots->TakeScreenshot({ Opaax::EScreenshotContent::WorldOnly, { "Photo mode", {} } },
    [](const Opaax::ScreenshotResult& InResult)
    {
        // InResult.Library (Ok in Steam's library), InResult.File (the PNG, or empty).
    });

// Closing.
m_Shots->SetDefaultContent(Opaax::EScreenshotContent::WithUI);
```

A shot answers a frame or more later, once it is kept. One not answered when the game ends is dropped,
and its callback never runs.

## The store's own key

`bHookStoreKey` (on) takes the store's key over: Steam's F12 asks the game, and the game takes the
shot with its content and its tags. Off, the store takes its own shot (with its overlay, the HUD, the
dev console if open) and the game tags it as it comes in. A game's `TriggerScreenshot` on the online
services presses the store's key from code.

## Settings

`Configs/Screenshots.config`: `Key`, `bHookStoreKey`, `LocalCopy` (`WithoutLibrary`, `Always`,
`Never`) and `Folder` ([Customizing.md](Customizing.md#screenshots)).

## Checking it

`screenshot.info` says what is on (the key, whether the store's key is taken over, the folder) and
what became of the last shot; `screenshot.take` takes one and answers it; with the fake store,
`online.screenshots` lists its library and `online.screenshot.key` presses its key
([Automation.md](Automation.md)). `TestWorld/Tests/Screenshots.json` checks them as Steam, as Epic and
with no store. Steam itself is checked by hand ([Online.md](Online.md#steam)).

## How it is built

- `ScreenshotSubsystem` (`Engine/Source/Screenshots`), a game instance subsystem: the key, the tags,
  the shots in flight. Its decisions are pure functions (`ScreenshotRules.h`), unit tested.
- The frame comes from the game context's `IFrameReader` (`Frames`), at the content's `CapturePoint`.
- The conversion to RGB and the PNG run on the job system; the answer comes back on the main thread.
- The store side is `IOnlineScreenshots`, one feature interface per backend, as leaderboards are
  ([Online.md](Online.md)): Steam's (`ISteamScreenshots`), the fake store's, none for the others.

Left for later: compressed PNGs, a photo larger than the window, the key in the input mapping
(rebinding, a gamepad button), Steam's `AddScreenshotToLibrary` from the written file.
