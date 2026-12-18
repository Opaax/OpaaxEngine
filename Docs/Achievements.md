# Stats and achievements

A game reports facts as named stats ("one more win", "a level done in 41 s"). A schema says which stat
unlocks which achievement, and at what value. The player's state is kept in their save folder, and the
player's store (Steam today, others later) gets a copy when it runs.

Game code never names an achievement it does not unlock by hand: adding one is an edit of the schema.

## The model

- **The engine holds the truth; the store is a mirror.** The schema and the player's state are the
  game's. A DRM-free game runs without a store, so what a player earned cannot live only in one: it is
  kept in their save, and sent to the store when one is there.
- **Opt-in.** A game with no schema has no achievements: nothing is kept, sent or registered.
- **Any store.** A store's differences (how it counts stats, whether it shows progress) are the
  backend's business, never the game's. An id can take another name in a store's portal.

How other engines do it, for reference: Unreal has an achievements interface beside a stats one, and its
newer online services unlock achievements from stat thresholds. Epic Online Services aggregates stats
(SUM, MAX, MIN, LATEST) and unlocks an achievement when a stat reaches its threshold. Steam links an
achievement to a stat for its progress bar. Unity and Godot have nothing built in.

## The schema

An **Achievement Schema** asset (New Asset > Online > Achievement Schema) holds two lists:

| Stat field | Means |
|---|---|
| `Id` | The name game code reports (`NumWins`), and the store's stat name |
| `Aggregation` | `Sum`: each report is added (a count). `Max`: the highest is kept (a best). `Min`: the lowest is kept (a best time). `Latest`: the last is kept; no store unlocks from it |
| `StoreNames` | Another name in a store's portal, when the id cannot be it |

| Achievement field | Means |
|---|---|
| `Id` | The achievement's id, and the store's API name |
| `Name`, `Description` | What the player sees in the game |
| `bHidden` | Shown as unknown until unlocked |
| `Stat` | The stat that unlocks it. Empty: game code unlocks it by its id |
| `Target` | The stat's value that unlocks it: at or over it, at or under it for a `Min` stat |
| `NoticeStep` | A store's progress notice each time the stat passes a multiple of it (Steam's popup); 0: none |
| `Icon`, `LockedIcon` | Its pictures for the game's own screens. Empty `LockedIcon`: the game greys `Icon` |
| `StoreNames` | Another name in a store's portal, when the id cannot be it |

Only integer stats: Epic takes nothing else, so every store gets the same.

The schema's window lists what is wrong under the fields: an id empty or listed twice, an achievement
naming a stat that does not exist, a `Latest` stat driving an achievement (no store unlocks from it), a
name Steam refuses (letters, digits and `_` only, under 128 characters).

The game names its schema in `Configs/Achievements.config` (the Config panel edits it):

```json
{
    "Schema": "Achievements/Game.opaaxasset"
}
```

Empty, the game has no achievements.

## Reporting

A game whose `Achievements.config` names a schema has an `AchievementSubsystem`; a game without one
has none, so guard the call:

```cpp
if (Opaax::AchievementSubsystem* lAchievements = GetGameSubsystem<Opaax::AchievementSubsystem>())
{
    lAchievements->ReportStat("NumWins", 1);      // Sum: one more
    lAchievements->ReportStat("BestTime", 41);    // Min: kept when lower
    lAchievements->Unlock("DEMO_SECRET");         // a one-off, with no stat
}
```

`ReportStat` changes the stat by its kind, then unlocks every achievement on it that reached its
target. `Unlock` unlocks any achievement by its id. Both return false, and log once, for an id the
schema does not list.

For a game's own screens:

| Call | Gives |
|---|---|
| `GetAll()` | Every achievement in the schema's order: its definition, `bUnlocked`, its stat's `Value`, `Progress` (0 to 1), `UnlockedAt` |
| `IsUnlocked(Id)`, `GetStat(Id)` | One achievement, one stat |
| `OnUnlocked()` | Broadcast with the id when an achievement unlocks: the game's toast |
| `OnStatChanged()` | Broadcast with the id and value when a stat changes |

A hidden achievement is the game's to show as unknown until unlocked; the engine only says which are.

## What is kept

The player's state is a save in the engine's own slot, `Achievements` (`<UserDir>/SaveGames/Achievements.opaaxsave`,
[Saving.md](Saving.md#where-the-files-go)). In a dev build it is text a person can read; a ship build
encrypts and signs it, so editing the file unlocks nothing ([Saving.md](Saving.md#protected-saves)):

```json
{
    "Class": "AchievementSave",
    "Properties": {
        "Achievements": [
            { "Id": "ACH_WIN_ONE_GAME", "UnlockedAt": "2026-12-17 20:15:00", "bPushed": false, "bUnlocked": true }
        ],
        "Stats": [
            { "Id": "NumWins", "PushedValue": 0, "Value": 21, "bPushedSet": false, "bSet": true }
        ]
    }
}
```

It is written at the end of a frame that unlocked something, at most once a second when only stats
changed, and when the game ends. A file it cannot read (cut short, from a newer version) is left as it
is: that run keeps the state in memory only. Records of ids no longer in the schema stay in the file.
A game's own save in the `Achievements` slot is refused.

## The player's store

When a store runs, it gets a copy:

- **At the start, and when the store changes** (it started late, `online.use`): the store's unlocks
  are read. One the player has there but not here (earned on another computer) is taken, without
  `OnUnlocked`: the player saw it then. One here but not there (earned offline, or the game ended
  before the store answered) is sent.
- **Each unlock** is sent at once. Until the store takes it, its record says `bPushed: false`, and it
  goes again at the next start. `GetAll()` gives `bPushed`, for a game that shows what waits.
- **A progress notice** is sent each time a stat passes a multiple of the
  achievement's `NoticeStep`, below its target, on a store that shows them (`bProgressNotice`; Epic and
  GOG have none). Only for a `Sum` or `Max` stat: a store follows nothing that goes down. Steam draws
  it: a popup with the achievement's grey icon, name and description. It is given the count and the
  target, but showed neither on app 480, so a game that wants "30/100" on screen draws it itself.
- **Stats** are reconciled the same way at the start: a count (Sum) becomes the store's value plus
  what was counted here since the last send, so a count made offline adds to one made on another
  computer; Max and Min keep the better. They are then sent with each unlock and every 5 seconds
  (stores ask games not to write too often), one write at a time. What is unsent when the game ends
  goes at the next start: sending it as the game quits, with no answer heard, could count it twice.
- **A reset** (`achievements.reset`) clears the store's copy too, where the store allows it (Steam,
  for development).

The names sent are each id's name for that store (`StoreNames`). An achievement the store does not know
answers `NotFound`, logged once with what to do: add it to the store's portal.

## Commands

| Command | Does |
|---|---|
| `achievements.list` | The player's stats and achievements, as kept |
| `achievements.stat {id, value}` | Reports a value, as game code does (a cheat) |
| `achievements.unlock {id}` | Unlocks one (a cheat) |
| `achievements.sync` | Reads the store and sends it what it lacks, as at the start |
| `achievements.reset {id}` | Locks one achievement or clears one stat; all without `id` (dev builds only) |

They exist only in a game with a schema, in scripts and the console ([Automation.md](Automation.md)).

## Trying it

TestWorld's `Levels/Achievements.opaaxlevel` shows its schema (`Achievements/Demo.opaaxasset`): one
achievement of each kind, with placeholder icons, greyed while locked, a progress bar, and a toast on
each unlock. Keys report each kind of stat: 1 a win, 2 ten wins (Sum), 3 a thousand feet (Sum),
4 a longer jump (Max), 5 a faster run (Min), 6 the hidden one-off, R resets everything.
A line under the list says which store runs, and each unlock says whether the store took it.
The schema uses Spacewar's four achievement ids and its `NumWins` stat, so with Steam running the same
level talks to app 480 (`set SteamAppId=480`, `TestWorld --online steam`); its other stats are not on
Spacewar, and the log says so once.
`TestWorld/Tests/Achievements.json` plays it; `AchievementsOnline.json` unlocks one without a store
(`online.use none`), then starts the fake Steam store and checks it was sent, with the progress
notices.

## Filling a store's portal

A store's portal (Steam's Stats & Achievements pages) has no API to fill it: each stat and achievement
is typed there by hand, and its name must be the game's to the letter. The schema's window has a
**Store pages** section for it:

- **Store**: the portal to fill (Steam today).
- One row per stat, in the order of Steam's "New Stat" form: its **API Name** with a **Copy** button, then
  what to set by hand (Type `INT`, Set By Client, Increment Only ticked for `Sum` and `Max`, Default 0).
- One row per achievement, in the order of Steam's "New Achievement" form: **API Name**, **Display
  Name**, **Description** and **Progress Stat**, each with a **Copy** button, then what to set by hand
  (Hidden, Set By Client, the progress range from 0 to `Target`).
- **Copy all as a checklist**: every row as Markdown tables, to keep beside the browser and check each
  page against.

A `Min` or `Latest` stat names no progress stat: a store follows only a stat that goes up, so the game
unlocks those achievements itself.

On Steam, add the stats first (an achievement's progress stat must exist), then the achievements. Each
achievement takes an achieved icon (256×256 PNG recommended, 64×64 at least) and an unachieved one, which
Steam can generate in grey from the first. Publish the changes when done.

`asset.achievements.copy` copies the same text from a script ([Automation.md](Automation.md)).

On Steam, in short:

1. **Stats tab**, for each stat: New Stat, paste its API Name, Type `INT`, Set By Client, Increment Only
   for a Sum or Max stat. Give a Min stat (a best time) a default of 0: on Steam 0 reads as no value.
2. **Achievements tab**, for each achievement: New Achievement, paste its API Name, Display Name and
   Description, tick Hidden if it is, and for a Sum or Max stat paste its Progress Stat with the range
   0 to its target (Steam then shows a bar, and unlocks it itself at the target).
3. Upload each icon, Generate the unachieved one, then **Publish**: nothing is live before.

Epic and GOG, when their backends come: the same lists in their portals (Epic: stats with SUM, MAX or
MIN aggregation, achievements unlocked at a stat's threshold; GOG: achievements and stats by API key),
by the names the schema's Store pages give for them.

## How it is built

`Achievements/AchievementTypes.h` holds the definitions, `Achievements/Assets/AchievementSchema.h` the
asset, `Achievements/AchievementSubsystem.h` the player's state and `Achievements/AchievementSave.h` its
file. A game subsystem is made only when its class's `ShouldCreate` accepts the game's context, which
carries the project's configs (`GameInstanceContext::Configs`). What is decided without a game or a store is in pure functions, unit tested:
`AchievementRules.h` (the schema's problems, how a report changes a stat, targets, notices, store names,
merging with a store's copy) and `AchievementStorePage.h` (each portal field, the checklist).
