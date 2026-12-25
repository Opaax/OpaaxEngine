# Asset file formats

Every Opaax asset other than images, sounds and fonts is a UTF-8 JSON file. The editor writes them,
but a person or an agent can write them too: a key that is missing keeps its default, so a short file
is enough. Open a level written by hand in the editor and use **File > Resave Level (All Maps)** (or
`level.save` with `all`) to put it in the engine's own form, so later saves change only what changed.

Paths inside assets are relative to the project's `Assets` folder (`Textures/Hero.png`), or name
engine content with `/Engine/` (`/Engine/Textures/T_Square_256_White.png`), or a texture the game
makes in code with `/Runtime/` (`/Runtime/Fog`, see [Textures made in code](#textures-made-in-code)).

| Extension | What | In the editor |
|---|---|---|
| `.opaaxproj` | The project: name, startup level, the game's class | (project root) |
| `.opaaxlevel` | A level: the maps it loads | File > New/Open/Save Level |
| `.opaaxmap` | A map: entities and placed prefabs | Hierarchy, Inspector |
| `.opaaxprefab` | A prefab, a nested prefab or a variant | Create Prefab, Prefab panel |
| `.opaaxui` | A UI canvas | UI editor |
| `.opaaxasset` | An asset of any registered class (a `Material2D`, a `SpriteSheet`, an `AudioClipDef` or `AudioBank`, a `Mover` or a move mode (`GroundMoveMode`, `FlyMoveMode`), an `InputActionAsset`, `InputMappingContextAsset` or `InputIconSet`, an `AnimationClip` or `AnimationLibrary`, a `FontFamily`, a `CameraShake`, a game's own classes) | Its own window: double-click it |
| `Configs/*.config` | Engine, renderer and editor settings | Config panel |

Images are `.png` (or `.jpg`, `.tga`, `.bmp`), sounds `.wav`, `.mp3` or `.flac`, fonts `.ttf` (or
`.otf`): put them under `Assets`. An image is a `Texture2D` asset, a font a `FontFace`, a sound an
`AudioClip` and a `.glsl` file a `SpriteShader` (a game's sprite shader, named by a material), each
read from the file itself, with nothing beside it; double-click opens it (a font
shows its baked glyphs and metrics, a sound plays). A sound up to 10 s is decoded when it loads; a longer one (music) keeps
its file and is decoded while it plays.

### Textures made in code

A game can make a texture from its own pixels and change them while it runs: a fog of war with one
texel per grid cell, a minimap, a mask. It is a `Texture2D` like an image file, put in the resource
manager under a path that starts with `/Runtime/`; a `Sprite`'s `Texture` (or a `UIImage`) names that
path like a file, so the component stays plain data. There is no file behind it: the path only finds
the texture while the game holds it.

```cpp
#include "Renderer/Textures/RuntimeTexture.h"

// Make: 32 x 18 cells, one byte each (1 channel), all hidden. Rows bottom first.
TDynArray<Uint8> lCells(32 * 18, 255);
m_Fog = RuntimeTexture::Create(GetContext().Resources, OpaaxString("/Runtime/Fog"),
                               RuntimeTextureDesc{ 32, 18, 1 }, lCells.data());

// Change: a rectangle of texels in place (X, Y from the bottom-left texel), or the whole texture.
const Uint8 lClear[4] = { 0, 0, 0, 0 };
m_Fog.UpdateRegion(TextureRegion{ 5, 3, 2, 2 }, lClear);
m_Fog.Update(lCells.data());

// Release: let go of every RuntimeTexture copy (or let them go with their owner). It is freed at
// the next resource update; a sprite still naming it draws nothing, with one warning.
m_Fog.Reset();
```

- **Channels:** 4 (RGBA8) or 1 (R8). One channel is read as white with that value as its alpha,
  `(1, 1, 1, value)`, and is always blended: tint it with the sprite's `Color` (black for a fog).
- **Filter:** a 4-channel texture follows the project's `TextureFilter` (nearest at `Pixel`) unless
  made with `bSmooth = true`, which reads it blended at any filter. Over a level, a 32 x 18 fog
  drawn blended gives soft cell edges.
- **Where:** the `Sprite` holding the path sits where the fog belongs among the others (`Layer`,
  `OrderInLayer`), since it is a world sprite, not UI.
- **Lifetime:** the `RuntimeTexture` handles are what keep it; copies share it. A path in use cannot
  be made again until the texture is released. Main thread only. One still held when the game ends
  or the app quits goes with its owner (a world subsystem, a behaviour) and is freed before the
  renderer shuts down; one held past that is a leak (`Leak at flush`, `Leak at device end`).
  `TestWorld/Tests/PaintTextureQuit.json` quits holding a painted texture.
- **Seen from outside:** `renderer.info` answers `textures.runtime`, how many are alive on the GPU.
  `TestWorld/Tests/RuntimeTexture.json` makes, fills and releases some from a script.

#### Painting

A texture made *paintable* is drawn into on the GPU instead of changed by pixels: brush stamps (the
textured, tinted, turned quads of a drawing) are painted over what it holds and stay there, as
Unity's `RenderTexture`, Godot's `SubViewport` that never clears or Unreal's canvas render target do.
A drawing kept as strokes is painted once per finished stroke into tiles (256 texels each, made where
the ink lands), one sprite per tile, the way paint programs do: the sprites cost the same however
much is drawn.

```cpp
#include "Renderer/Textures/RuntimeTexture.h"

// Make: transparent (or give straight RGBA pixels to start from).
RuntimeTextureDesc lDesc{ 256, 256 };
lDesc.bPaintable = true;
m_Tile = RuntimeTexture::Create(GetContext().Resources, OpaaxString("/Runtime/Draw/Tile_3_1"), lDesc, nullptr);

// Paint: stamps in the tile's texels, (0, 0) its bottom-left corner. One call per stroke and tile.
TDynArray<PaintStamp> lStamps;
PaintStamp lStamp;
lStamp.Texture.Path = OpaaxString("Textures/Brushes/Round.png");   // or Sheet + Frame; none: a solid quad
lStamp.Color        = { 0.1f, 0.1f, 0.12f, 0.8f };                  // straight alpha, times the brush
lStamp.Center       = { 40.f, 12.f };
lStamp.Size         = { 9.f, 9.f };
lStamp.Rotation     = 0.3f;                                         // radians, counter-clockwise
lStamps.push_back(lStamp);
m_Tile.Paint(lStamps);

// Erase: the same stamps take paint away (their alpha is how much).
m_Tile.Paint(lStamps, EPaintMode::Erase);

// Clear: all of it, or a rectangle of texels (cut to the texture), to a colour (transparent by default).
m_Tile.ClearRegion(TextureRegion{ 0, 0, 64, 64 });
m_Tile.Clear();

// Release, as any runtime texture.
m_Tile.Reset();
```

- **When:** calls are queued on the main thread and drawn at the start of the next frame, before its
  views: a sprite naming the texture shows them that same frame. A texture's paint is drawn in call
  order, stamps of one call in their order (each is drawn over the ones before it).
- **Blending:** the texture holds premultiplied colour (the colour already times its alpha). A stamp
  is drawn over it with `EBlendMode::Paint`, which keeps the alpha right on a transparent texture
  (plain alpha blending would square it and darken the edges); `Erase` takes away as much as the
  stamp's alpha. A sprite or a UI image showing the texture divides the colour back, so it blends as
  any other texture does.
- **Reading it:** blended at any size, through its mipmaps when drawn smaller, whatever the
  project's `TextureFilter`; the mipmaps are made again once a frame after the texture is painted.
  The brushes are read the same way while painting (through their mipmaps, blended when enlarged),
  so a stamp painted small keeps no aliasing.
- **Costs:** on a frame that paints, one pass per run of stamps or clear and texture (a target
  bound, then the stamps in batches like sprites, 16 brushes a draw call), and one mipmap rebuild per
  texture; nothing on frames that do not paint. Memory: width × height × 4 bytes, and a third more
  for the mipmaps (a 256 tile is about 350 KB).
- **Limits:** its pixels are never read back (keep the strokes, not the picture) and never replaced
  (`Update` refuses it). A brush that is missing, or the texture itself, is skipped with a warning; a
  brush that is a texture painted later in the same frame is read as it was. Tiles side by side are
  each filtered alone: enlarged, a soft stroke across a seam can show a hairline; paint a one-texel
  overlap into both tiles to hide it. A game's own sprite shader copied from an older template reads
  the texture's premultiplied colour ([Customizing.md](Customizing.md#a-games-sprite-shader)).
- **Seen from outside:** it counts in `textures.runtime`; `textures.paintedStamps` and
  `textures.paintPasses` count what was painted since the start, and the Stats panel shows a frame's
  `Paint Stamps`. `TestWorld/Tests/PaintTexture.json` paints, erases and clears one from a script.

## Project (`.opaaxproj`)

```json
{
    "name": "Tetris",
    "startupLevel": "Levels/Main.opaaxlevel",
    "loadingScreen": "UI/Loading.opaaxui",
    "loadingScreenMinSeconds": 0.5,
    "uiReferenceHeight": 1080,
    "gameInstanceClass": "TetrisGame"
}
```

`gameInstanceClass` names the game's own `GameInstance` class
([Objects.md](Objects.md#the-game-worlds-and-levels)); without it, the game runs a plain
`GameInstance`. `MakeOpaax.sh` (or `OpaaxCreator`) creates a project with this file, its folders and
its CMake target.

## Levels and maps (`.opaaxlevel`, `.opaaxmap`)

A level lists its maps; the persistent one is where new entities go.

```json
{ "name": "Main", "maps": ["Maps/Main.opaaxmap"], "persistentMap": "Maps/Main.opaaxmap", "version": 1 }
```

A map holds entities. Each has a `guid` (32 hex digits, unique in the project: references and prefab
overrides use it), a `name`, the map it belongs to (`ownerMap`, the map's `mapId`), an optional
`parent` (another entity's guid; absent for a root) and its components by type name. A behaviour is
saved like a component, under its class name, with its `OPAAX_PROPERTIES` fields.

```json
{
    "mapId": "Main",
    "version": 4,
    "entities": [
        {
            "guid": "5d0f6c1e2b3a4f5e8d7c6b5a49382716",
            "name": "Player",
            "ownerMap": "Main",
            "components": {
                "Transform": { "Position": { "x": 0.0, "y": -100.0 }, "Rotation": 0.0, "Scale": { "x": 1.0, "y": 1.0 } },
                "Sprite": { "Texture": "Textures/Hero.png", "Size": { "x": 64.0, "y": 64.0 } },
                "Collider": { "Shape": "Box", "Size": { "x": 64.0, "y": 64.0 }, "Channel": "Pawn" },
                "Rigidbody": { "Type": "Dynamic" },
                "PlayerController": { "JumpSpeed": 600.0 }
            }
        },
        {
            "guid": "8a1b2c3d4e5f60718293a4b5c6d7e8f9",
            "name": "Camera",
            "ownerMap": "Main",
            "parent": "5d0f6c1e2b3a4f5e8d7c6b5a49382716",
            "components": { "Camera": { "OrthoSize": 300.0, "Priority": 0 } }
        }
    ]
}
```

The engine's components: `Transform`, `Sprite`, `Quad`, `Text`, `Camera`, `Environment`, `Light2D`,
`ShadowCaster2D`, `SpriteAnimator`, `Collider`, `Rigidbody`, `Mover`, `AudioSource`, `AudioListener`,
`AudioBanks`, `TagsComponent` (and `PrefabInstance`, written by the editor on placed prefabs). Their fields are the ones the
Inspector shows; `entity.get` (Docs/Automation.md) prints an entity with every field and its value.
Enums are saved by name (`"Type": "Dynamic"`), colours as `{ "x", "y", "z", "w" }` (red, green, blue,
alpha from 0 to 1). Tags are dotted names saved as strings: `"TagsComponent": { "Tags": [ "Faction.Player" ] }`;
an entry that is not a tag (a space, an empty segment) is dropped on load. In code, `Tags.HasTag(OpaaxTag("Faction"))`
on an entity's `TagsComponent` (`World/Components/TagsComponent.h`) matches up the hierarchy: `Faction.Player` has `Faction`.

What is in front: a `Sprite` or a `Text` is drawn by its `Layer` (`Background`, `Default`, `Foreground`,
`Debug`, `UI`, back to front), then its `OrderInLayer` (lower is behind). A `Quad` has no order of its
own: it is drawn in `Default` at order 0. For a plain colour that must sit behind or in front of
something, use a `Sprite` of the engine's white square (`"Texture": "/Engine/Textures/T_Square_32_White.png"`)
with a `Color`. Engine content is named from `/Engine/` (`/Engine/Fonts/Roboto.opaaxasset`).

### Placed prefabs

A map places prefabs in `prefabInstances`. Each placement names the prefab, has its own `instanceId`
(a guid), and overrides what differs from the prefab, keyed by the prefab entity's guid:

```json
"prefabInstances": [
    {
        "prefab": "Prefabs/Coin.opaaxprefab",
        "instanceId": "0c1d2e3f405162738495a6b7c8d9eafb",
        "overrides": {
            "<the Coin entity's guid in Coin.opaaxprefab>": {
                "name": "BonusCoin",
                "components": { "Transform": { "Position": { "x": 200.0, "y": 50.0 } }, "Coin": { "Value": 10 } }
            }
        }
    }
]
```

An override is a JSON merge patch of that entity: the fields given change, the others follow the
prefab (so a later change to the prefab still reaches them). `null` for a component removes it;
`null` for a whole entity removes it from the placement; `"parent"` re-parents it (`""` detaches).
The placed entities get guids derived from the placement and the prefab's guids: place prefabs with
the editor (`prefab.place`) rather than by hand when their entities must be referenced.

## Prefabs (`.opaaxprefab`)

The same entities as a map, without `ownerMap`, version 3. A prefab can place other prefabs
(`prefabInstances`, as in a map): a nested prefab. A file with no entities and one placement is a
variant of that prefab, its overrides being what the variant changes. The editor writes one with
`prefab.variant`.

```json
{
    "version": 3,
    "entities": [
        {
            "guid": "d1e2f3a4b5c6d7e8f90a1b2c3d4e5f60",
            "name": "Coin",
            "components": {
                "Transform": { "Position": { "x": 0.0, "y": 0.0 } },
                "Sprite": { "Texture": "Textures/Coin.png", "Size": { "x": 32.0, "y": 32.0 } },
                "Collider": { "Shape": "Circle", "Radius": 16.0, "Mode": "Overlap", "Channel": "Trigger" },
                "Coin": { "Value": 1 }
            }
        }
    ]
}
```

Behaviours spawn prefabs with `Spawn("Prefabs/Coin.opaaxprefab", Position)`.

## UI canvases (`.opaaxui`)

A tree of widgets, designed at `ReferenceHeight` (the canvas scales to the screen's height):

```json
{
    "Version": 2,
    "ReferenceHeight": 1080.0,
    "Root": {
        "Type": "UIPanel", "Name": "Hud", "bHitTestable": false,
        "Rect": { "AnchorMin": { "x": 0.0, "y": 0.0 }, "AnchorMax": { "x": 1.0, "y": 1.0 } },
        "Children": [
            {
                "Type": "UIText", "Name": "Score", "Text": "Score: {}", "Binding": "Hud.Score",
                "Font": "/Engine/Fonts/Roboto/roboto-latin-700-normal.ttf", "Size": 48.0,
                "Rect": { "AnchorMin": { "x": 0.0, "y": 1.0 }, "AnchorMax": { "x": 0.0, "y": 1.0 },
                          "Pivot": { "x": 0.0, "y": 1.0 }, "AnchoredPosition": { "x": 40.0, "y": -40.0 },
                          "SizeDelta": { "x": 400.0, "y": 60.0 } }
            }
        ]
    }
}
```

`Type` is the widget's class and the other keys are its properties, the base's (`Name`, `Rect`,
`Opacity`, `bVisible`, `bHitTestable`, `StateSource`, `Cursor`, `Navigation`, which every widget has) then its own; `Children` holds the
widgets under it. `Navigation` is how the arrows and a gamepad use it (`bFocusable`, `Up`, `Down`, `Left`,
`Right`, `DefaultFocus`, `BackButton`: [UI.md](UI.md#what-a-widget-says)); a missing key keeps the class's
default, so a button of an older file is focusable. A game's widget class is written the same way, under its class name. A
`Rect` anchors the widget in its parent (`AnchorMin`/`AnchorMax`, fractions; equal = a point, apart =
stretch), places its `Pivot` at `AnchoredPosition` (canvas units, Y up) and gives its `SizeDelta`. A
mounted canvas's root sits in the screen, so a HUD's root stretches over it (anchors 0 to 1, `SizeDelta`
0), as the root of a new canvas does (`ui.new`); its widgets then anchor to the screen's corners. The
root is any widget, kept as written: a row prefab's root is the row (a button anchored top-left, its
own size), and the game mounts that root itself ([UI.md](UI.md#mounting-a-screen)). A file without
`Root` is an empty canvas (its root deleted in the editor); a `Root` that does not read is refused.

| Type | Its fields |
|---|---|
| `UIPanel` | none: a container |
| `UIImage` | `Brush` (below), `Style` (a UI Button Style: when it loads, the brush of the image's state is drawn instead of `Brush`), `Fill`, `FillAmount`, `FillBinding` |
| `UIText` | `Text`, `Binding`, `Font` (a `.ttf`), `Size`, `Color`, `HAlign` (`Left`, `Center`, `Right`), `VAlign` (`Top`, `Middle`, `Bottom`), `bWrap`, `LineHeightScale`, `bKerning` |
| `UIButton` | `bIsEnabled`, `Style` (a UI Button Style, [below](#ui-presets-uitransition-uitween-uibuttonstyle): when it loads, its brushes are drawn), `Brushes`: a brush (below) for each of `Normal`, `Hovered`, `Pressed`, `Focused`, `Disabled`, then `FadeDuration` (seconds the tint takes to reach a new state's; 0 jumps) and `FadeEase` |
| `UIStack` | `Axis` (`Vertical`, `Horizontal`), `Spacing`, `Padding`, `ChildAlign` (`Start`, `Center`, `End`, `Stretch`), `bFitContent`: lays its children out in a row or a column |
| `UIScrollBox` | `Axis`, `Spacing`, `Padding`, `ChildAlign` as a stack's (`Stretch` by default), `ScrollStep` (canvas units a notch of the wheel moves), `bDragToScroll`: a list that scrolls. Its children are laid out as in a stack and show only inside its rect; the wheel over it and a drag with the left button move them. When all of them show, it lets the wheel and presses through |
| `UIMask` | `Texture` (a shape; empty = the rect), `bShowMaskGraphic`: clips its children, which are hit only inside its rect |
| `UISafeArea` | `Insets`: keeps its children inside the screen's safe part |

A brush is what fills a widget's rect: `Tint` (the colour, multiplying the image), `Animation`, `Texture`
or `Sheet` + `Frame` (the clip wins, then the sheet; -1 is the sheet's default frame), `Border` and
`BorderScale` (nine-slice, [below](#sliced-art)). A brush with no image is a plain `Tint` rect.

`Animation` names an `AnimationClip`, the one sprites play: each step shows its frame of the clip's
sheet, found by name, or its own texture. An image plays it from its first step while it is shown on a
canvas that ticks (a running game; the UI panel's **Play**), and rebuilds only when the step changes;
a `Once` clip stops on its last step. Without Play the editor shows the first step. A clip that does not
load leaves the brush's `Sheet` or `Texture`, and a frame name its sheet lacks shows the sheet's
default frame; each says so once in the log (`UIBrush`). What a widget does with its brush, and a
game's widget drawing one: [UIStyles.md](UIStyles.md).

```json
{ "Type": "UIImage", "Name": "Icon",
  "Brush": { "Tint": { "x": 1.0, "y": 1.0, "z": 1.0, "w": 1.0 }, "Sheet": "UI/Icons.opaaxasset", "Frame": 3 } }
```

`Version` is 2. A version 1 file (or one with no `Version`) is upgraded when read: an image's
`Color`, `Texture`, `Sheet`, `Frame`, `Border` and `BorderScale` move into its `Brush`, `Color` as
`Tint`, a missing key keeping its default, and a button's colours and frames into its `Brushes`
([below](#sliced-art)); saving it writes version 2. A file of a newer version is
refused, as is a widget pasted from a newer editor. A widget copied in the editor carries the version
beside its `Type`; one with none is read as version 1.

A binding (`"Hud.Score"`) reads a property of a source the game registers on the canvas
(`Bindings().Add(OPAAX_ID("Hud"), MakeBindingReader(*this))`); with a binding, `Text` is the format and `{}`
the value. A game mounts a canvas with `GetContext().UI->MountAsset("UI/Hud.opaaxui")`, in a layer
(`MountAsset("UI/Pause.opaaxui", nullptr, UILayerMenu())`: [UI.md](UI.md)), and finds a widget with
`FindByName`.

The pointer reaches widgets as events, asked of the widget under it first, then of its parents, until
one handles it: a press (`Down`, which captures the pointer until its `Up`) and the wheel (`Scroll`,
its notches in `UIPointerEvent::Scroll`). A widget class handles them in `OnPointerEvent`. What a
widget handles, the game does not get: a list that scrolled with the wheel leaves the game's wheel
actions alone. A scroll box's code moves it with `SetScroll` and reads `GetScroll` and `GetMaxScroll`.
While a controls menu waits for a key (`BeginKeyCapture`, [Settings.md](Settings.md#press-a-key)),
the UI gets no input at all, until the key taken is released.

### Modifiers

A node may hold a `Modifiers` list, after its own fields and before its `Children`: each a `Type`
(the modifier's class) and its fields, in the order they apply. A node without the key has none, so
files written before modifiers read as they did, and an older build skips the key.

```json
{
    "Type": "UIButton", "Name": "Play",
    "Modifiers": [
        { "Type": "UITransitionModifier", "Name": "Feel", "bEnabled": true, "bMovesHitArea": false,
          "Pivot": { "x": 0.5, "y": 0.5 }, "Preset": "UI/Presets/ButtonFeel.opaaxasset" },
        { "Type": "UIShadowModifier", "Offset": { "x": 4.0, "y": -4.0 },
          "Color": { "x": 0.0, "y": 0.0, "z": 0.0, "w": 0.5 } }
    ],
    "Children": []
}
```

An unknown modifier type is skipped with a warning and the rest loads; a value of the wrong type
refuses the file, as a widget's does. What each modifier holds: [UIModifiers.md](UIModifiers.md).

### Sliced art

An image, a button or a world sprite drawn bigger than its art can keep the art's corners and stretch
the rest: it is cut in nine (a nine-slice). UI images and buttons are below; world sprites have
[their own section](#sliced-world-sprites).

An image or a button drawn bigger than its art keeps the art's corners and stretches the rest. Where it is cut is a border in texture pixels, set once on the sheet frame
([below](#sprites-and-animation-spritesheet-animationclip-animationlibrary)), so every widget showing
that frame slices it the same way. A widget's own `Border`, when it is not all zero, wins over the
frame's (and is the only way to slice a plain `Texture`). Without any border the art is one stretched
quad.

`BorderScale` says how many canvas units a border pixel takes: 1 draws the corners at the art's size,
0.4 draws 256 px art on a 90 unit tall button with corners 2.5 times smaller, showing the same pixels.
When the scaled borders do not fit the widget, each axis is shrunk in proportion (the corners are
squeezed). Art drawn smaller than its pixels is filtered without mipmaps, so it softens below about
half its size; drawn larger, it turns blocky.

A frame's `SliceMode` says how its edges and centre fill the widget. `Stretch` (the default) stretches
them. `Tile` repeats them at their size on screen (their pixels times `BorderScale`), from the left
and bottom edges, the last tile of each run cut; corners are unchanged, and a frame with no border
repeats whole, both ways. A hatch or a pattern keeps its angle and spacing at any widget size this way.
`TileFit` repeats them too, but a whole number of times: as many as the nearest whole count,
`max(1, round(length / tile))`, each tile stretched or squeezed a little so the last one ends on the
edge and none is cut. Tiles are quads (a frame is a part of its sheet), so an image that would take
more than 1024 is stretched instead, with one warning: raise `BorderScale` or use bigger art. A plain
`Texture` always stretches.

A button draws the brush of its state: `Normal`, `Hovered`, `Pressed`, `Focused` or `Disabled`, each
sliced with its own frame's border. A state brush that names no image (no clip, sheet or texture)
shows Normal's image and border in its own `Tint`, so one art with a colour per state needs one image.
On a state change the image swaps at once, the tint fades from the one on screen over `FadeDuration`,
and the state's clip starts again from its first step:

```json
{ "Type": "UIButton", "Name": "Play", "Brushes": {
    "Normal":  { "Sheet": "UI/Buttons.opaaxasset", "Frame": 0, "BorderScale": 0.4 },
    "Hovered": { "Sheet": "UI/Buttons.opaaxasset", "Frame": 1, "BorderScale": 0.4 },
    "Pressed": { "Tint": { "x": 0.8, "y": 0.8, "z": 0.8, "w": 1.0 } },
    "FadeDuration": 0.1 } }
```

`StateSource` says whose interaction state a widget shows: `Self` (the default), or `Button`, the
nearest button above it, whatever lies between. An icon or a label inside a button set to `Button`
reacts to the button's hover, press and disabled: its transitions and state tweens play on them, an
image with a `Style` swaps its art, and its own pointer state does not count. A button inside a button
keeps its own followers.

A button written before it had brushes (version 1, with `Normal`... colours and `Frame`,
`HoveredFrame`... frames) is read into them: each state takes its colour and frame (-1 is `Frame`),
`Focused` takes Normal's (so it shows Hovered's when focused), and `FadeDuration` is 0, so it looks as it did.

A game's own button derives from `UIButtonBase` (`UI/UIButtonBase.h`), which takes the presses and
fires the events. Its `Rebuild` draws what `GetInteractionState()` says, for instance a `UIBrush` per
state with `DrawBrush` (`UI/UIBrush.h`), as `UIButton` does: [UIStyles.md](UIStyles.md#a-games-widget-that-draws-a-brush).

### Sliced world sprites

A `Sprite` says itself how its image fills its `Size`, with `DrawMode`:

| `DrawMode` | Draws |
|---|---|
| `Simple` (the default) | the whole image stretched over `Size`, as before slicing existed |
| `Sliced` | corners kept, edges and centre stretched |
| `Tiled` | corners kept, edges and centre repeated from the left and bottom, the last tile cut |
| `TileFit` | corners kept, edges and centre repeated a whole number of times, stretched a little to fit |

The border is the sprite's own `Border` (texture pixels) when it is not all zero, else its sheet
frame's. `Sliced` without any border draws whole; `Tiled` and `TileFit` without one repeat the whole
image. A plain `Texture` has no frame: give the sprite a `Border` to slice it. `BorderScale` is the
world units a border pixel takes, and so the size of the corners and of a tile: 1 draws them at the
art's pixel size.

The frame's `SliceMode` is for UI images only: a world sprite ignores it and follows its `DrawMode`,
so the same frame can be a stretched panel in one place and a tiled ledge in another. The sheet
window's **Fill** previews a frame as a world sprite would draw it.

`Size` is what resizes a sliced sprite: the corners keep their size. The Transform's `Scale` scales
the whole result, corners included, and a negative scale mirrors it, as in Unity. The sprite covers
the same rectangle in every mode, so picking and the selection outline do not change.

A sliced sprite is drawn as several quads, built again each frame it is drawn (in every view, and in
the shadow pass when it casts a shadow), which share their corners exactly: no crack opens along a
slice line, rotated or scaled. A tiled sprite that would take more than 256 quads (the UI allows 1024,
built once) is drawn whole instead, with one warning: raise `BorderScale`, use bigger art or a tilemap.
Every quad keeps the sprite's tint, layer, order and material, and reads the normal map with its own
UVs. A material shader that uses its UV as a position across the sprite sees each piece's UVs: a
pattern across the whole sprite uses `v_WorldPosition`. An animated sprite slices each frame with that
frame's border (or its own, when it has one).

```json
"Sprite": { "Sheet": "Sheets/Panels.opaaxasset", "Frame": 2, "Size": { "x": 320.0, "y": 64.0 },
            "DrawMode": "Tiled", "BorderScale": 2.0 }
```

A plain texture sliced by the sprite: `"Texture": "Textures/Rock.png", "DrawMode": "Sliced",
"Border": { "Left": 8.0, "Right": 8.0, "Bottom": 8.0, "Top": 8.0 }`. What a sprite draws is in the
Inspector's **Drawn** line and in `sprite.info` ([Automation.md](Automation.md)).

## Input (`InputActionAsset`, `InputMappingContextAsset`)

Both are assets. An action is what the game reads (`GetAction`, `BindAction`); a mapping context
binds keys to actions.

```json
{ "Class": "InputActionAsset", "Properties": {
    "Name": "Move", "ValueType": "Axis2D", "HoldSeconds": 0.5, "Description": "Walk and climb",
    "Modifiers": [ { "Type": "Normalize" } ] } }
```

```json
{ "Class": "InputMappingContextAsset", "Properties": {
    "Priority": 0, "bRebindable": true,
    "Mappings": [
        { "Action": "Input/Move.opaaxasset", "Key": "D", "Modifiers": [], "bConsume": true },
        { "Action": "Input/Move.opaaxasset", "Key": "A", "Modifiers": [ { "Type": "Negate" } ], "bConsume": true },
        { "Action": "Input/Move.opaaxasset", "Key": "W", "Modifiers": [ { "Type": "Swizzle" } ], "bConsume": true },
        { "Action": "Input/Move.opaaxasset", "Key": "S", "Modifiers": [ { "Type": "Swizzle" }, { "Type": "Negate" } ], "bConsume": true },
        { "Action": "Input/Jump.opaaxasset", "Key": "Space", "Modifiers": [], "bConsume": true }
    ] } }
```

`Name` is what gameplay binds (`OPAAX_ID("Move")`); left empty, it is the file's name. `ValueType` is
`Bool`, `Axis1D` or `Axis2D`. Modifiers apply in order: `Negate`, `Swizzle` (x and y swapped),
`DeadZone` (`DeadZoneLower`, `DeadZoneUpper`), `Scalar` (`Scale`), `Normalize`. Keys are named as in
`EKeyCode` (`A`...`Z`, `Space`, `Escape`, `Left`, `Mouse_Left`, `Gamepad_FaceButton_Bottom`...); an action
takes as many mappings as you give it, keyboard and gamepad side by side ([Input.md](Input.md)). The wheel is never held:
`Mouse_WheelUp` and `Mouse_WheelDown` are pressed and released in the frame of a notch, and
`Mouse_WheelAxis` gives an `Axis1D` the notches of the frame (up positive, a fraction from a
touchpad; `Scalar` turns them into units). An action on the wheel starts again on every frame the
wheel turns. A game adds a context with
`GetContext().Actions->AddContextAsset(OPAAX_ID("Gameplay"), "Input/Gameplay.opaaxasset")`; a mapping
whose action does not load is skipped, with a warning. A context's window lists its mappings, key
first; **2D Composite (WASD)** and **Arrows** replace the selected one with the four that make an
`Axis2D` of its action. `bRebindable` (on by default) lets the player change the context's keys in a
controls menu; off, they are fixed and no rebind takes one of them ([Settings.md](Settings.md#the-keys)).

### Input icons (`InputIconSet`)

The pictures of one device's keys, for a `UIActionIcon` ([Input.md](Input.md#icon-sets)):

```json
{ "Class": "InputIconSet", "Properties": {
    "Sheet": "UI/Icons/XboxSheet.opaaxasset",
    "Icons": [ { "Key": "Gamepad_FaceButton_Bottom", "Frame": "A" },
               { "Key": "Gamepad_Left2D", "Frame": "LeftStick" } ] } }
```

`Frame` is a frame's name in the sheet. A key not listed is written instead. `Input.config` names the set of each
device in `Icons`.

## Sprites and animation (`SpriteSheet`, `AnimationClip`, `AnimationLibrary`)

All three are assets. A sheet cuts a texture into named frames (pixels, from the top-left corner);
`Grid` only records how the editor sliced it:

```json
{ "Class": "SpriteSheet", "Properties": {
    "Texture": "Textures/Hero.png",
    "DefaultFrame": 0,
    "Frames": [
        { "Name": "Idle", "Offset": { "x": 0.0, "y": 0.0 }, "Size": { "x": 64.0, "y": 64.0 } },
        { "Name": "Run_0", "Offset": { "x": 64.0, "y": 0.0 }, "Size": { "x": 64.0, "y": 64.0 } },
        { "Name": "Panel", "Offset": { "x": 128.0, "y": 0.0 }, "Size": { "x": 64.0, "y": 64.0 },
          "Border": { "Left": 12.0, "Right": 12.0, "Bottom": 10.0, "Top": 12.0 } }
    ] } }
```

A frame's `Border` is its slice border for UI images, buttons and world sprites ([Sliced art](#sliced-art)),
in texture pixels inside the frame, `Top` being the top of the art as seen; all zero (or missing) is not
sliced. Its `SliceMode` is `Stretch` (the default), `Tile` or `TileFit`, and is read by UI images and
buttons only: a world sprite fills by its own `DrawMode` ([Sliced world sprites](#sliced-world-sprites)).
An edit keeps the border inside its frame: no side negative, and two opposite sides that add up to
more than the frame shrink in proportion.

A sprite, a `UIImage` or a `UIButton` shows a sheet frame by index (`Frame`; -1 is the sheet's
`DefaultFrame`), a clip by name. A sheet's window draws its frames over the image: a click selects
one, dragging it moves it, dragging an edge resizes it. **Slice** replaces the frames with the grid's
cells (a grid that cuts nothing is refused; the new frames have no names and no borders), and
**Auto-Name** names the unnamed ones `Frame_<index>`. An edit that leaves `DefaultFrame` past the last
frame sets it back to 0.

Under the selected frame's fields, **Slice border** shows that frame alone, enlarged, with its
border's four lines (the image above shows them too, smaller). Dragging a line sets that side in whole
pixels, never past the opposite line; a press where two lines cross takes both, and a side at zero is
taken on the frame's edge. **Preview** draws the frame as a UI image or button of `Size` canvas units
at `BorderScale`, stretched or tiled as its `SliceMode` says; **Fill** draws it instead as a world sprite
set to `Sliced` (Stretch), `Tiled` (Tile) or `TileFit` would. These fields are the window's own and are
not saved.

A clip plays frames of a sheet (or whole textures) in order;
`PlayMode` is `Once`, `Loop` or `PingPong`, and `Hold` keeps a step for that many ticks:

```json
{ "Class": "AnimationClip", "Properties": {
    "Sheet": "Sprites/Hero.opaaxasset", "Fps": 8.0, "PlayMode": "Loop",
    "Steps": [ { "Frame": "Run_0", "Hold": 1 }, { "Frame": "Run_1", "Hold": 1 } ] } }
```

A clip's window plays it (Play, Pause, Restart, a scrub bar), picks each step's frame among the
sheet's names, and adds a step for each texture dropped on a clip without a sheet.

A library names clips for a `SpriteAnimator` to switch between:

```json
{ "Class": "AnimationLibrary", "Properties": {
    "DefaultClip": "Run",
    "Entries": [ { "Name": "Idle", "Clip": "Anims/Hero_Idle.opaaxasset" },
                 { "Name": "Run",  "Clip": "Anims/Hero_Run.opaaxasset" } ] } }
```

Names resolve by first match, as in a `Mover`: an edit clears a repeated name, names an entry after
its clip's file when it has none, and clears a default that names no entry (the first entry plays).

## Referencing assets

Files name each other by path: asset-relative (`"Input/Gameplay.opaaxasset"`, under the project's
`Assets/`) or through the engine's mount (`"/Engine/Fonts/Roboto/roboto-latin-700-normal.ttf"`). A field
that names an asset is a `TAssetRef<T>` (`Resources/Asset/AssetRef.h`): it is saved as its path, the
editor draws it as a drop target that refuses other classes, and `LoadAsset` loads it.

**No asset path is written in code.** The editor rewrites the paths in data when a file is renamed or
moved; it cannot rewrite C++. Code takes the path from data instead: a `TAssetRef` property of a
config, an asset or a component, set in the editor. The APIs that load an asset take a `TAssetRef` as
well as a string (`UISubsystem::MountAsset`, `InputMappingSubsystem::AddContextAsset`,
`AudioSubsystem::PlaySound`, `UIText::SetFont`, `UIImage::SetTexturePath`, `WorldSpec::Of`):

```cpp
// Config/SandboxConfigData.h: the game's config names the assets its code uses.
struct SandboxConfigData
{
    Opaax::TAssetRef<Opaax::UICanvasAsset> HudCanvas;
    Opaax::TAssetRef<Opaax::LevelAsset>    MainLevel;
    // ... NLOHMANN_DEFINE_TYPE_INTRUSIVE_WITH_DEFAULT and OPAAX_PROPERTIES
};

// The code reads it: the path is in Configs/Sandbox.config, never here.
m_Root = GetContext().UI->MountAsset(GetSandboxConfig().HudCanvas);
GetAppService<IEngine>().RequestOpenLevel(WorldSpec::Of(GetSandboxConfig().MainLevel));
```

A check enforces it: `CMake/CheckAssetPaths.cmake` lists every string literal ending in an asset
extension (`.opaaxasset`, `.opaaxlevel`, `.png`, `.wav`, `.ttf`...) as `file:line: text`, and fails
when there is one. CTest runs it on the engine (`AssetPaths`, where only `/Engine/...` literals are
allowed: the engine's own content) and on each game `opaax_add_game` declares (`<Name>.AssetPaths`, its
`Source/` and `Editor/Source/`). Test fixtures are skipped by naming their folder:
`opaax_add_game(TestWorld ASSET_PATHS_ALLOWED Source/TestWorld/Probes)`. By hand:
`cmake -P CMake/CheckAssetPaths.cmake`, or for a game
`cmake -DOPAAX_ROOT=<game folder> -DOPAAX_SCAN_DIRS=Source -P CMake/CheckAssetPaths.cmake`.

## Assets (`.opaaxasset`)

One format for every asset class (`OPAAX_REGISTER_OBJECT` of an `Asset` subclass): the class's name,
its properties by field name, and the format's version:

```json
{ "Class": "Material2D",
  "Properties": { "bLit": true, "NormalMap": "Textures/Bricks_N.png",
                  "EmissiveColor": { "x": 0.0, "y": 0.0, "z": 0.0, "w": 1.0 }, "EmissiveStrength": 1.0 },
  "Version": 1 }
```

A missing property keeps its default, so `{ "Class": "Material2D" }` is a whole asset. A value of the
wrong type makes the file fail to load (the log names the field). A sprite uses a material through its
`Material` field.

Files written by an older engine (`.opaaxdata`, `.opaaxmover`, `.opaaxmovemode`,
`.opaaxaction`, `.opaaxinputmap`, `.opaaxclip`, `.opaaxanim`, `.opaaxfont`, `.opaaxsheet`) are
converted once by starting the editor with `--upgrade-assets`: each becomes an `.opaaxasset` of the
same name (its class appended when that name is taken), and the paths that named it in levels, maps,
prefabs, canvases, assets and configs are rewritten. Paths written in game code are not: one that
still names an old file loads the converted one, with a warning to update it.

### A material with a game's shader

A material drawn with a game's own shader names its `.glsl` file and the values the shader reads:

```json
{ "Class": "Material2D",
  "Properties": { "Shader": "Shaders/Fog.glsl",
                  "Param0": 0.5, "Param1": 1.5, "Param7": 0.02,
                  "Color0": { "x": 0.9, "y": 0.9, "z": 1.0, "w": 1.0 },
                  "Texture0": "Textures/ChalkNoise.png", "Texture1": "/Runtime/HelpMap/Fog" },
  "Version": 1 }
```

`Shader` is a `.glsl` file under the game's `Assets` (a `SpriteShader` asset, read from the file
itself, in the `#type vertex` / `#type fragment` form of the engine's shaders). `Param0` to `Param7`
are numbers (0 by default), `Color0` and `Color1` colours (white by default), `Texture0` and
`Texture1` textures (none by default: the shader reads white), a runtime texture included. The file
always keeps these slot names; the shader gives them names of its own with `// @param` lines
(`// @param Param0 EdgeCut "Where the fog is cut" range(0, 1) default(0.5)`), which the material's
window shows instead, hiding the slots the shader does not declare. What the shader reads and how to
declare it: [Customizing.md](Customizing.md#a-games-sprite-shader).

## UI presets (`UITransition`, `UITween`, `UIButtonStyle`, `UISoundSet`)

Four asset classes hold what widgets share, made with New Asset > UI. A **UI Sounds** (`UISoundSet`)
is what a `UISoundModifier` names as its `Preset`: `Sounds`, with `Hover`, `Focus` (empty:
`Hover`'s), `Press`, `Click`, `Show`, `Hide` (each a sound file or a clip definition, empty for none) and
`Volume`. A **UI Button Style**
(`UIButtonStyle`) is what a `UIButton` names as its `Style`: `Brushes`, the same fields as a button's
own (a brush per state, `FadeDuration`, `FadeEase`; a state's `Tint` defaults to a new button's grey, so
art meant to show as drawn gives it white). A button naming one draws it and not its own
`Brushes`, which show again when the style does not load (said once in the log). Saving a style reaches
every button showing it, in the editor's canvas and in a running game.

```json
{ "Class": "UIButtonStyle", "Version": 1, "Properties": { "Brushes": {
    "Normal":  { "Sheet": "UI/SlicedButtons.opaaxasset", "Frame": 0, "BorderScale": 0.4 },
    "Hovered": { "Animation": "Anims/Glow.opaaxasset", "BorderScale": 0.4 },
    "FadeDuration": 0.15 } } }
```

A **UI Transition**
(`UITransition`) is what a `UITransitionModifier` names as its `Preset`: `Duration`, `Ease`, and a
pose for `Hovered`, `Pressed`, `Focused` and `Disabled`. A **UI Tween** (`UITween`) is what a
`UITweenModifier` names as its `Tween`: `Keys` in time order, each a `Time`, the `Ease` into it and a
`Pose`, then `Loop` (`Once`, `Loop`, `PingPong`) and `bHoldEnd`. A pose is `Translation`, `Scale`,
`Rotation` (degrees), `Opacity` and `Tint`; a missing field keeps its rest value.

```json
{ "Class": "UITween", "Version": 1, "Properties": { "Loop": "Once", "bHoldEnd": true, "Keys": [
    { "Time": 0.0,  "Ease": "Linear",  "Pose": { "Scale": { "x": 0.8, "y": 0.8 }, "Opacity": 0.0 } },
    { "Time": 0.18, "Ease": "BackOut", "Pose": { "Scale": { "x": 1.0, "y": 1.0 }, "Opacity": 1.0 } } ] } }
```

The curves (`EEase`) are `Linear`; `Quad`, `Cubic`, `Sine` and `Back`, each `In`, `Out` and `InOut`
(`QuadOut`, `BackInOut`...); `ElasticOut` and `BounceOut`.

## Cursors (`UICursor`)

A **UI Cursor** (`UICursor`, New Asset > UI) is a mouse cursor picture: `Image` (a texture file),
`HotSpot` (the point that clicks, a 0-1 fraction of the picture from its top-left: `(0, 0)` the
top-left corner, `(0.5, 0.5)` the centre, `(1, 1)` the bottom-right) and `Size` (its height in UI reference
pixels). It reads the picture's file itself and keeps its pixels. A widget's `Cursor` and
`Cursor.config`'s `Default` name one as `Asset`, or an OS `Shape`
([Customizing.md](Customizing.md#the-mouse-cursor)).

```json
{ "Class": "UICursor", "Version": 1, "Properties": {
    "Image": "Textures/Chalk.png", "HotSpot": { "x": 0.1, "y": 0.9 }, "Size": 32.0 } }
```

## Sound (`AudioClipDef`, `AudioBank`)

Both are assets. A clip definition says how a sound plays; one of its `Clips` is chosen each time:

```json
{ "Class": "AudioClipDef", "Properties": {
    "Clips": [ { "Clip": "Audio/Step0.wav" }, { "Clip": "Audio/Step1.wav", "Weight": 2.0, "VolumeScale": 0.8 } ],
    "Selection": "RandomNoRepeat", "Bus": "Audio.Bus.SFX", "Volume": 0.6, "Pitch": 1.0,
    "VolumeSpread": 0.1, "PitchSpread": 0.05, "bLoop": false,
    "bSpatial": true, "MinDistance": 100.0, "MaxDistance": 1500.0, "Attenuation": "Linear", "Priority": 128 } }
```

`Selection`: `Single` (the first), `Random` (by `Weight`), `RandomNoRepeat` (never the last one again),
`Sequential`, `Shuffle` (each once per round). The spreads move each play's volume and pitch by up to
that much, up or down. `Attenuation`: `Linear` or `InverseSquare`, full within `MinDistance`, silent
from `MaxDistance`. When every voice plays, the lowest `Priority` is replaced first. `Bus` is a bus's
tag ([Tags.md](Tags.md)); a short name from before tags (`"SFX"`) plays in `Audio.Bus.SFX`, with a
warning to resave the file.

A bank lists what to load before it plays: `{ "Class": "AudioBank", "Properties": { "ClipDefs":
["Audio/Steps.opaaxasset"], "Clips": ["Audio/Jump.wav"] } }`. A level holds its banks with an
`AudioBanks` component (`{ "Banks": ["Audio/Level1.opaaxasset"] }`) on any entity of its map;
`Audio.GlobalBank` in `Engine.config` names the bank held for the whole game.

An `AudioSource` plays either `Sound` (a clip definition: its `Volume` and `Pitch` then scale the
definition's) or `Clip` with its own `Bus`, `Volume`, `Pitch`, `bLoop`, `bSpatial`, distances and
`Attenuation`. `bPlayOnStart` starts it with its entity; `bStopOnDestroy` off lets it play to its end
after the entity is gone.

## Movement (`Mover`, move modes)

Both are assets. A `Mover` lists the modes a `Mover` component can switch between; each mode is an
asset of a `MoveMode` class, which is a way of moving and its tuning:

```json
{ "Class": "Mover", "Properties": {
    "DefaultMode": "Ground",
    "Entries": [ { "Name": "Ground", "ModeAsset": "Movers/Hero_Ground.opaaxasset" },
                 { "Name": "Fly",    "ModeAsset": "Movers/Hero_Fly.opaaxasset" } ] } }
```

```json
{ "Class": "GroundMoveMode", "Properties": {
    "MaxSpeed": 420.0, "Acceleration": 12.0, "GroundDeceleration": 9.0, "AirSteer": 0.35,
    "JumpSpeed": 620.0, "GravityScale": 1.0, "MaxSlopeAngleDeg": 50.0, "MinSpeed": 10.0,
    "StopSpeed": 100.0 } }
{ "Class": "FlyMoveMode", "Properties": { "MaxSpeed": 600.0, "MaxSlopeAngleDeg": 50.0 } }
```

The class is the mode: `GroundMoveMode` walks, jumps and falls, `FlyMoveMode` flies, and a game adds
its own as a `MoveMode` subclass. Each lists only the fields it reads; `MaxSlopeAngleDeg`, the
steepest slope that counts as ground, belongs to every mode. A mode that does not load walks with
`GroundMoveMode`'s defaults. A file written before the modes were classes (`"Class": "MoveMode"` with a
`"Mode": "GroundMove"` field) loads as the class its `Mode` names, `GroundMoveMode` here, with a
warning; `--upgrade-assets` rewrites it. In a Mover, names resolve by first match: an edit clears a
repeated name, names an entry after its mode's file when it has none, and clears a default that names
no entry. Gameplay drives a mover through its component: `Input.MoveDir`, `Input.bJump`, `PendingMode`.

The `Mover` component saves `Mover` (the asset), `ModeName` (the mode to start in, empty for the
default), the capsule it sweeps and its `Channel`. The capsule stands along y (`"Axis": "Vertical"`,
the default) or lies along x (`"Horizontal"`). `Height` is its length along that axis and `Radius`
the radius of its caps. Below twice the radius it is a circle. A save without `Axis` loads
`Vertical`. A body wider than tall:

```json
"Mover": { "Mover": "Movers/Rabbit.opaaxasset", "Axis": "Horizontal", "Height": 70.0, "Radius": 18.0,
           "Channel": "Pawn" }
```

The capsule does not turn with the entity's rotation: the sweep ignores it. In code,
`MoverComponent::HalfExtents()` gives the capsule's half width and half height, and `BuildCapsule()`
its two cap centres. With the `Physics` debug channel on, the capsule is drawn in blue at the entity's
position, in the editor too, next to the collider outlines.

## Fonts (`FontFamily`)

A family is an asset that maps styles to font files, so text asks for "Bold Italic" rather than a
file:

```json
{ "Class": "FontFamily", "Properties": { "Entries": [
    { "Face": "Fonts/Title-Bold.ttf",
      "Style": { "Subset": "Latin", "Weight": "Bold", "Width": "Normal", "Slant": "Normal" } } ] } }
```

A `TextComponent` names a family in `Font` (the engine's is `/Engine/Fonts/Roboto.opaaxasset`) and
the style it wants in `Style`. The script (`Subset`) never falls back: a family without it draws
boxes. The other axes do, in CSS's order: width, then slant, then weight (the nearest). Each style is
written once; of two equal ones the first is drawn, and the editor refuses the second. A family's
window shows it as a matrix (script across, weight down, for one width and slant), with a sample of
text in the selected face and what a style request resolves to.

## Configs (`Configs/*.config`)

`Engine.config` holds the window (vsync included), time (the fixed steps' rate `Time.FixedRate`, and
`Time.bSnapToRefresh` to count frames as whole refreshes of the screen), rendering
backend, physics (gravity, world bounds) and audio settings; `Renderer.config` the renderer's;
`Cursor.config` the game's mouse cursor (its default, when it hides, whether it stays in the window:
[Customizing.md](Customizing.md#the-mouse-cursor)); `Input.config` how a gamepad's sticks and triggers are
read and which keys move in menus ([Input.md](Input.md#settings-inputconfig)); `EditorImgui.config` the editor's look. They are edited in the editor's Config panel; a missing key
keeps its default. Automation reads them with `config.get` and changes one for a run with `config.set`.

The audio settings name the mix tree under the master, `Audio.Bus` (a listed `Buses` replaces the
default five; a bus's tree comes from its tag, `Audio.Bus.SFX.Footsteps` under `Audio.Bus.SFX`) and the
global bank:

```json
"Audio": { "bEnabled": true, "Backend": "Miniaudio", "MasterVolume": 1.0, "MaxVoices": 64,
           "GlobalBank": "Audio/Global.opaaxasset",
           "Buses": [ { "Name": "Audio.Bus.Music" }, { "Name": "Audio.Bus.SFX" },
                      { "Name": "Audio.Bus.SFX.Footsteps", "Volume": 0.8 } ] }
```

A file from before bus tags still reads: `{ "Name": "Footsteps", "Parent": "SFX" }` is
`Audio.Bus.SFX.Footsteps`, and `"Master"` the master.

The UI settings name the game canvas's layers by their `UI.Layer` tags, a higher order on top (a listed
`Layers` replaces the default four; a tag one deeper is a sub-layer, ordered inside its parent:
[UI.md](UI.md#layers)):

```json
"UI": { "Layers": [ { "Name": "UI.Layer.Hud", "Order": 0 }, { "Name": "UI.Layer.Menu", "Order": 100 },
                    { "Name": "UI.Layer.Menu.Pause", "Order": 10 }, { "Name": "UI.Layer.Debug", "Order": 500 },
                    { "Name": "UI.Layer.Loading", "Order": 900 } ] }
```

`Tags.config` lists the project's own gameplay tags, each with what it is for
([Tags.md](Tags.md#registering-a-tag)): `{ "Tags": [ { "Tag": "UI.Layer.Menu.Pause", "Comment": "The pause menu" } ] }`.
