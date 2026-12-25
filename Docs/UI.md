# The game UI

A game's UI (the HUD, menus, a debug panel) is one canvas, owned by the game's `UISubsystem` from start
to quit, across levels. Gameplay reaches it through `GetContext().UI`. The canvas file format is in
[AssetFormats.md](AssetFormats.md#ui-canvases-opaaxui), what widgets draw in [UIStyles.md](UIStyles.md),
and how they move in [UIModifiers.md](UIModifiers.md).

## Mounting a screen

A screen is a `.opaaxui` canvas mounted in a layer:

```cpp
UISubsystem& lUI = *GetContext().UI;

UIWidget* lHud   = lUI.MountAsset("UI/Hud.opaaxui");                             // Hud: the default
UIWidget* lPause = lUI.MountAsset("UI/Pause.opaaxui", nullptr, UILayerMenu());
UIWidget* lStats = lUI.MountAsset("UI/Stats.opaaxui", nullptr, OpaaxTag("UI.Layer.Debug"));

UIButton* lResume = static_cast<UIButton*>(lPause->FindByName("Resume"));

lUI.GetCanvas().Root().RemoveChild(*lPause);   // closed: the tree is gone
```

`MountAsset(path, parent, layer)` loads the canvas and adds its tree under `parent` (the canvas's root
when null) and returns the tree's root, which the canvas owns. Under the root, the tree draws in
`layer`, Hud when none is given.

A canvas file is one widget and its subtree, and its root is a widget like the others: `MountAsset`
adds that root itself, with its type, name, rect, brushes and modifiers. A screen's root is often a
panel stretched over the screen (what `ui.new` makes); a row prefab's root is the row, say a 920x54
button anchored top-left, mounted many times in a scroll box; code finds a screen by its root's name
(`FindByName("Hud")`). The UI panel edits the root as the top of its tree ([Editor.md](Editor.md#ui-panel)).
A canvas whose root was deleted is empty: `MountAsset` mounts nothing, returns null and warns.

## Layers

The trees under the root draw by layer, a higher layer on top, whatever the order they were mounted in:
a pause menu mounted after a debug panel still draws under it. Within one layer the tree mounted last is
on top. `BringToFront()` puts a tree over the others of its layer, never over a higher one;
`SetLayer(tag)` moves it to another layer, last in it. Neither takes the tree out: what is hovered,
pressed or focused stays.

A layer is a gameplay tag under `UI.Layer` ([Tags.md](Tags.md)). The layers are a list in the project's
`Engine.config`, `UI.Layers`, edited in the editor's Config panel (Engine, UI, Layers) like the audio
buses, each name picked from the registered `UI.Layer` tags. A new project has:

| Layer | Order | For |
|---|---|---|
| `UI.Layer.Hud` | 0 | What is on screen while playing |
| `UI.Layer.Menu` | 100 | Menus: pause, options |
| `UI.Layer.Debug` | 500 | Debug panels, over the menus |
| `UI.Layer.Loading` | 900 | A game's own loading or fade screens, over everything of its own |

```json
"UI": { "Layers": [ { "Name": "UI.Layer.Hud", "Order": 0 }, { "Name": "UI.Layer.Menu", "Order": 100 },
                    { "Name": "UI.Layer.Menu.Pause", "Order": 10 }, { "Name": "UI.Layer.Popup", "Order": 300 },
                    { "Name": "UI.Layer.Debug", "Order": 500 }, { "Name": "UI.Layer.Loading", "Order": 900 } ] }
```

A higher order draws on top; equal orders are level, so their trees draw in mount order. A listed list
replaces the default one: a game adds its own layers (`UI.Layer.Popup` above), renames or moves them,
and registers the ones it adds in its `Tags.config` (a listed layer that is not registered is drawn, with
a warning). An edit applies at once, while the game runs: the trees move. A player's settings can set
one by its name (`{"UI": {"Layers": {"UI.Layer.Menu": {"Order": 600}}}}`), as for a bus.

A short name written before layers were tags (`"Menu"`, in a config or a `MountAsset` call) still reads
as `UI.Layer.Menu`.

Code names a layer by its tag: `UILayerHud()`, `UILayerMenu()`, `UILayerDebug()` and
`UILayerLoading()` for the default ones, `OpaaxTag("UI.Layer.Popup")` for a game's own. A tag interns its text:
keep one used every frame in a member or a static.

### Sub-layers

A name one deeper is a sub-layer: `UI.Layer.Menu.Pause` draws in Menu's place, ordered among Menu's own trees, which
are at 0. At 10 it is over them, at -10 under them. Whatever its order, a sub-layer never leaves its
parent's place: `UI.Layer.Menu.Pause` at 9999 still draws under Debug, and moves with Menu when Menu's order
changes. A layer is at most four names deep under `UI.Layer`.

### Names not listed

A tree mounted in a layer the list does not name draws in its nearest listed parent
(`UI.Layer.Menu.Options` in Menu), and the log says so once. A tree with no layer (added with `Root().AddChild`) is at 0, where Hud
is by default. What is wrong with the list (a layer without a name, a name listed twice, a sub-layer
whose parent is not listed) is logged when the list is read.

## The pointer across layers

The canvas finds what is under the pointer as one tree, the topmost first:

- Where trees overlap, the higher layer takes the pointer. The widgets under it hear nothing: they are
  not hovered, pressed or clicked.
- A widget that is hit but handles nothing (an image) still covers what is under it, and the click then
  goes to the game. `bHitTestable` off lets the pointer through it.
- A tree that hides (`Hide()` with Hide tweens) is drawn until its tweens end, but takes no pointer: a
  click passes to the layers under it.
- One widget is hovered, one pressed and one focused, for the whole canvas.

### When the pointer moves

The pointer is routed to the canvas only when the mouse moves, a button goes down or up, or the
wheel turns (`UI.bMoveOnMotion` in `Engine.config`, on by default). A menu that slides in under a
still pointer is not hovered as it passes (no hover sound): its button is hovered at the next real
move. A press or a scroll without a move still lands, on what is under the pointer.

A hovered widget that slides away from a still pointer, hides, or is covered is left at once (it
hears Leave), but what is now under the pointer is not hovered until the mouse moves. A pressed
widget keeps its hover while it holds the press. With `UI.bMoveOnMotion` off, the pointer is routed
every frame, as before: a widget passing under it is hovered at once.

### The pointer on or off

`UISubsystem::SetPointerEnabled(false)` turns the UI's pointer off, apart from the input mode: the UI
hears no move, hover, press, click or scroll, lets go of what was hovered or pressed, and keeps its
keys (a focused widget still gets Enter). Only the UI's routing changes: the mouse buttons and the
wheel still reach the input mapping, so a jump bound to the left button still jumps over a button.
On again, the widget under the pointer is hovered at the next move. A cursor hidden by
[Cursor.config](Customizing.md#the-mouse-cursor) or `CursorSubsystem::SetVisible(false)` turns the
pointer off too, until it shows again. `GameOnly` routes no pointer and no key, whatever the switch.

## Menus with the keys and a gamepad

A menu is opened for them with one call, on any shown tree of the canvas:

```cpp
UIWidget* lMenu = lUI.MountAsset("UI/PauseMenu.opaaxui");
lUI.GetCanvas().FocusScreen(*lMenu);
```

It focuses the widget the menu had last, else its `DefaultFocus`, else its first button. The directions
then move the focus inside it, Accept clicks the focused button and Back the menu's `BackButton`. When the
menu hides, is removed or is given to `ReleaseScreen`, the one opened before it has its focus back, on the
widget it had: a popup over a pause menu needs nothing more. A menu that fades out in its own way calls
`ReleaseScreen` as it starts.

Without an open screen the arrows and the gamepad stay the game's: a HUD's buttons never take them.

### What a widget says

`Navigation`, in the UI panel's inspector:

| Field | Does |
|---|---|
| `bFocusable` | The directions can bring the focus here. On for buttons |
| `Up`, `Down`, `Left`, `Right` | The widget that direction goes to, by name, looked for in the open screen. Empty: the nearest one that way. Its own name: the focus stays. One that is hidden or disabled is passed over |
| `DefaultFocus` | On a screen's root: the widget focused when it opens |
| `BackButton` | On a screen's root: the button Back clicks. Empty: Back does nothing |

The nearest one is first among the widgets in line with the focused one, then among the others. Name a
neighbour where that guess is not the one you want, to go round from the last button to the first, or to stop
at the end of a list (the last row's `Down` names itself).

### The keys

| | Keyboard | Gamepad |
|---|---|---|
| Directions | Arrows | D-pad, left stick |
| Accept | Enter, Numpad Enter, Space | Bottom button, the right one on a Switch gamepad |
| Back | Escape | Right button, the bottom one on a Switch gamepad |

They come from a mapping context, `/Engine/Input/UINavigation.opaaxasset`: `Input.config`'s `Navigation`
names another one ([Input.md](Input.md#settings-inputconfig)), as Sandbox does to close its menu with the
gamepad's Menu button too. Its actions are named `UI.Up`, `UI.Down`, `UI.Left`, `UI.Right`, `UI.Accept` and
`UI.Back`. A held direction repeats.

- Accept and Back press the button, and click when released. Moving away while holding Accept cancels it.
- A key held when a menu opens does nothing in it until pressed again, and one used in a menu stays from
  the game until released: closing a menu with Accept does not make the character jump.

### Mouse and focus

One button is lit at a time: the focused one while the keys or a gamepad are used, the one under the
pointer while the mouse is. The focus follows the mouse from button to button, so a gamepad goes on from
the one it was on: that button stays lit, and the first press acts on it. With the mouse on no button,
nothing is lit, and the first direction or Accept only shows where the focus is; Back works at once.
Passing over a button does not take the keys from a widget the directions skip (a text field); a click does.

A focused button draws its `Focused` brush, or `Hovered`'s when that one is left as `Normal`'s
([UIStyles.md](UIStyles.md#a-buttons-brushes)). A direction plays the `Focus` sound
([UIModifiers.md](UIModifiers.md#sounds)). A scroll box scrolls to show the focused widget; one that holds
only texts has nothing to focus, so the gamepad does not scroll it.

### A widget that takes the directions

A widget class overrides `OnNavEvent` to use a direction before the focus moves (a slider takes `Left` and
`Right`), or Accept and Back; `Handled` keeps it. The event starts at the focused widget and goes up to
the screen's root. `RevealBounds` is what a container overrides to bring a focused widget into view.

## Action icons

`UIActionIcon` draws the key that plays its `Action` on the device in use, from the device's icon set
([Input.md](Input.md#icon-sets)). The picture is as tall as the widget and keeps its proportions; an action
with a key each way draws them in a row, `Spacing` apart. A key without a picture is written with `Font`,
`Size` and `Color`: set them even with a full set, for the keys a player may choose. When one key of a
row has no picture, the whole row is written.

For the key inside a sentence, use a text with a `UIInputTextModifier` ([UIModifiers.md](UIModifiers.md#input-prompts)).

## The cursor

A widget's `Cursor` sets the mouse cursor while the pointer is over it, as CSS's `cursor`: an OS
`Shape` (`Arrow`, `Hand`, `Text`, `Crosshair`) or an `Asset` (a `UICursor` picture, which wins). Unset
(the default), the nearest parent's shows, else the game's (`CursorSubsystem::SetCursor`), else
`Cursor.config`'s `Default`. While a widget holds a press, its cursor stays, wherever the pointer goes
(a drag). The UI panel's inspector edits it with the widget's other fields. The cursor, its policy and
the editor's case are in [Customizing.md](Customizing.md#the-mouse-cursor).

## Over the game's canvas

The engine's own canvases draw over all of the game's layers: the loading screen, while a level loads,
the splash screens when the game starts ([Splash.md](Splash.md)), and the dev console. A game's
`UI.Layer.Loading` layer is for its own screens, inside its canvas.

## Checking it from a script

- `ui.layers` answers the layers, bottom to top, with the trees drawn in each.
- `ui.list` answers each widget's `layer`, in draw order: the top layer last.
- `ui.click` and `ui.hover` answer `hit`: the widget on top where they point, which is another one when
  a higher layer covers the widget. They fail while the UI's pointer is off.
- `ui.focus` answers the open screen and its focused widget, opens a screen or focuses a widget; `ui.list`
  answers `focused`. `input.key` plays the menu (`TestWorld/Tests/Navigation.json`).
- `ui.list` answers the `text` a prompt shows, or the `brush` of an action icon's pictures; `input.gamepad` and
  `input.key` change the device (`TestWorld/Tests/Prompts.json`).
- `cursor.info` answers the cursor shown, where it comes from, and whether the UI's pointer is on.
- `config.set` and `settings.set` change the layers while the game runs.

The commands are in [Automation.md](Automation.md#commands).
