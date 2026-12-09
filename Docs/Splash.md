# Splash screens

The logos a game shows when it starts: the studio's, the game's, the engine's. Each is a UI screen
(`.opaaxui`) listed in the engine config, played once, in order, before the first level opens. A press
skips them. The editor never plays them.

## The list

In the editor: **Config** panel, **Engine**, **Splash**, **Screens**. Add a row per logo, drop its
`.opaaxui` on **Screen** (from the Resource Browser), set its **Seconds**. Rows play top to bottom;
drag them to reorder.

| Field | |
|---|---|
| `Screen` | The UI screen: the game's own (`UI/Splash/Studio.opaaxui`) or the engine's (`/Engine/UI/Splash/OpaaxLogo.opaaxui`) |
| `Seconds` | How long it stays up once shown, before it hides. 2 when left out |
| `bSkippable` | Off: a press does not skip this screen. On when left out |

No row: no splash, the startup level opens at once. A row with no screen, or seconds not above 0, is
left out with a warning. A change is seen at the next start of the game.

It is saved in `Configs/Engine.config`:

```json
"Splash": {
    "Screens": [
        { "Screen": "UI/Splash/Studio.opaaxui" },
        { "Screen": "UI/Splash/OpaaxLogo.opaaxui", "Seconds": 2.5 }
    ]
}
```

## A screen

A splash screen is a canvas like any other, made in the UI panel. Its animation is its own: the
engine only shows it, waits, and hides it.

- **In:** `Show` tweens ([UIModifiers.md](UIModifiers.md#tweens)) play when the screen is shown: a logo
  slides, scales or fades in.
- **Out:** `Hide` tweens play when its `seconds` are up, or when the player skips: a fade, a logo
  leaving the screen. The next screen comes when they end.
- **Sound:** a `UISoundModifier` with a `Show` sound plays with it.

The UI panel's **Play** runs the screen's `Show` tweens: a screen is tuned there, without starting the
game.

Behind the screens is black. A screen that fades out ends on black, and the next one fades in from it.

## The engine's logo

The engine has a logo screen, `/Engine/UI/Splash/OpaaxLogo.opaaxui`: the mark and the name, sliding
in for 0.6 seconds and fading out in 0.4. A new project lists it. It is a screen like the others:

- **To keep it as it is:** leave its row.
- **To make it the game's own:** copy it under the game's `Assets/UI/Splash/`, animate it as the game
  wants (keep the engine's pictures), and drop the copy on its row's Screen.
- **To remove it:** remove its row.

## Skipping

A press of any key or mouse button skips the splash (a gamepad's buttons once the engine reads a gamepad): the screen up plays its `Hide`
tweens and the ones after it are not shown. Presses in the first 0.3 seconds do nothing, so a key still
held from the launcher does not skip it. A screen with `skippable` false ignores the press; the screens
after it are still skipped.

A screen whose `Hide` never ends (a looping tween) is taken down 2 seconds after its `seconds`.

## When it does not play

| Why | |
|---|---|
| The editor | Neither when it opens nor in Play |
| `--nosplash`, `--novid`, `-novid` | On the command line: `-novid` for players, as in Steam's launch options |
| A script runs the game | `--exec`, `--automation` or `--capture`: driven runs and TestWorld do not wait |
| The player's settings | `Splash.bSkip` in the engine config ([Settings.md](Settings.md)) |
| The list is empty | |
| The dev launch | Visual Studio's F5 on the game and `build.bat run` pass `--nosplash`; `build.bat run <preset> splash` does not |

The log says once why it did not play (`Splash: skipped (--nosplash)`), or how many screens it plays.

A settings menu's "Skip intro":

```cpp
GetUserSettings().SetConfigValues("Engine", R"({"Splash": {"bSkip": true}})");
GetUserSettings().Save();
```

## How it starts

Opening a level takes one frame, however long that frame is: nothing moves while it loads. So the
splash comes first, and the level after:

1. The game starts with an empty world.
2. The splash plays, on its own canvas, over everything.
3. When it ends, or is skipped, the startup level is asked for. The black behind the screens stays up
   while it loads, and goes when the level is ready.

The project's loading screen is not shown at start, with or without a splash: it is for the levels
opened after.

The splash plays once a run. Opening another level shows the loading screen, never the splash.

## Checking it from a script

`splash.info` answers whether it is up, the screen shown (`index`, `screen`, `elapsed`), and whether it
was skipped and why (`skipped`, `reason`). A scripted run answers `skipped: true`, `reason:
"automation"`. The commands are in [Automation.md](Automation.md#commands).

## How others do it

- **Godot:** one boot image in the project settings, shown while the main scene loads. An animated logo
  is a scene of its own. The list here is that, with screens instead of an image.
- **Unreal:** a still picture before the engine starts, then startup movies played on a thread of their
  own while the game loads. Levels here open in one frame, so the splash plays before, not during.
- **Unity:** a list of logos with durations in the player settings, the engine's own logo on top of it
  for years. Here the engine's logo is an entry like the others: kept, restyled or removed.
