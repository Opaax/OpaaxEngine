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
| `NoticeStep` | A store's progress notice each time the stat passes a multiple of it (Steam's "30/100"); 0: none |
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

## How it is built

`Achievements/AchievementTypes.h` holds the definitions, `Achievements/Assets/AchievementSchema.h` the
asset. What is decided without a game or a store is in pure functions, unit tested:
`AchievementRules.h` (the schema's problems, how a report changes a stat, targets, notices, store names,
merging with a store's copy) and `AchievementStorePage.h` (each portal field, the checklist).
