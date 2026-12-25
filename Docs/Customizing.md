# Customizing the engine and the editor

How to extend Opaax: the types a game adds, the renderer's settings and shaders, and the editor's
extension points. The engine itself is written the same way, so its sources are the reference
(Sandbox and TestWorld are complete examples).

## A game's types

Every type registers itself with one line next to its definition, in a header or a `.cpp`
(`Engine/Registries/AutoRegistration.h`). The engine runs the registrations at startup, before any
world exists; a game module is linked whole, so nothing else is needed. An Object class (an asset, a
subsystem) always registers with `OPAAX_REGISTER_OBJECT`: what the engine does with it follows from
the class it derives from ([Objects.md](Objects.md)).

| Line | Adds | Example |
|---|---|---|
| `OPAAX_REGISTER_COMPONENT(Health)` | Data on an entity, saved in maps, edited in the Inspector | QuickStart step 2 |
| `OPAAX_REGISTER_BEHAVIOUR(Spinner)` | Gameplay code on an entity | QuickStart step 2, `TestWorld/Source` |
| `OPAAX_REGISTER_OBJECT(ScoreSubsystem)` | A world subsystem (`Opaax::WorldSubsystem`): code that lives as long as a world and ticks with it | below |
| `OPAAX_REGISTER_OBJECT(ScoreKeeper)` | A game instance subsystem (`Opaax::GameInstanceSubsystem`): lives as long as a game session, across levels | below |
| `OPAAX_REGISTER_OBJECT(ProgressSave)` | What the game keeps for a player between launches: an `Opaax::SaveGame` subclass, its fields as properties, saved in a slot by the game's `SaveGameSubsystem` | [Saving.md](Saving.md), `TestWorld/Source/TestWorld/Probes/SaveProbes.h` |
| `OPAAX_REGISTER_OBJECT(MyGame)` | The game's own `Opaax::GameInstance` class, named in the project file: code run when the game starts and ends | below |
| `OPAAX_REGISTER_OBJECT(EnemyStats)` | An asset class (an `Opaax::Asset` with `OPAAX_OBJECT`): `.opaaxasset` files, made and edited in the editor | `Renderer/Materials/Material2D.h`, `Sandbox/Source/Sandbox/Data` |
| `OPAAX_REGISTER_OBJECT(EnemyWave)` | A file format of the game: an asset class read from its own files (`OPAAX_ASSET_SOURCE(".wave")`), loaded and cached like any asset | `Sandbox/Source/Sandbox/Data/EnemyWave.h` |
| `OPAAX_REGISTER_OBJECT(Config_Gameplay)` | A config: settings saved in `Configs/`, edited in the Config panel | below |
| `OPAAX_REGISTER_OBJECT(HealthBar)` | A UI widget for `.opaaxui` canvases: a `UIWidget` subclass, its fields as properties | `UI/Widgets` |
| `OPAAX_REGISTER_TAG("UI.Layer.Popup", "Pop-ups")` | A gameplay tag, offered by the editor's tag pickers; a project lists more in `Configs/Tags.config` | [Tags.md](Tags.md) |
| `OPAAX_REGISTER_OBJECT(SwimMoveMode)` | A movement mode of the Mover: a `MoveMode` subclass, its tuning as properties and its step as `Tick` | `Movement/Modes` |

A component or behaviour is saved under its type name: rename the C++ type and maps no longer find
it. `OPAAX_REGISTER_NAMED_COMPONENT(Type, "Name")` keeps a stable name, and
`OPAAX_REGISTER_COMPONENT_ALIAS("Old", "New")` lets old maps load after a rename.

A type only tests use, such as a probe that only test maps carry, registers with
`OPAAX_REGISTER_UNLISTED_BEHAVIOUR(LifecycleProbe)` or `OPAAX_REGISTER_UNLISTED_COMPONENT(Type)`
(as Unity's `[AddComponentMenu("")]`). The editor's **Add Component** menu leaves it out
(`IComponentEntry::IsOffered()` is false); nothing else changes: it is saved and loaded with its map,
drawn by the Inspector, removed and copied there, and scripts still add it by name (`component.add`,
`component.set`, `entity.create`). Keep it in the editor build: a map loaded without its type drops
it, and the next save loses it. Register a type with one macro only, since registrations of the same
type collapse into one. TestWorld's probes (`TestWorld/Source/TestWorld/TestWorldRegistration.cpp`)
register this way.

Fields listed in `OPAAX_PROPERTIES` are saved and drawn by the Inspector with no other code;
`SetRange`, `SetDragStep` and `SetTooltip` shape the editing. A float field (or a vector of floats)
with a range and `SetFlags(EPropertyFlags::Slider)` is a slider instead of a drag (a 0-1 fraction,
say); Ctrl+click on it still types a value.

### An asset class

Data shared by many entities (a kind of enemy, a weapon, a tuning) is an asset class:

```cpp
class EnemyStats final : public Opaax::Asset
{
    OPAAX_OBJECT(EnemyStats, Opaax::Asset)

public:
    float Speed = 120.f;

    OPAAX_PROPERTIES(EnemyStats, OPAAX_PROP(Speed).SetRange(0.f, 2000.f))
};

OPAAX_REGISTER_OBJECT(EnemyStats);
```

Its `.opaaxasset` files are made in the editor (New Asset in the Resource Browser), by `asset.new`, or
by hand. A component or another asset names one with a `TAssetRef<EnemyStats>` field; `LoadAsset`
loads it, shared, and the `TAssetHandle` it returns reads the new values when the file is saved.
`PostEditChange` fixes values after an edit, `IsPropertyVisible` hides fields that do not apply.
[Objects.md](Objects.md) covers the file, the hooks, custom editors and old files.

### A subsystem

```cpp
class ScoreSubsystem final : public Opaax::WorldSubsystem
{
    OPAAX_OBJECT(ScoreSubsystem, Opaax::WorldSubsystem)

public:
    // Optional: without it, every world gets one (the editor's edit worlds too).
    bool ShouldCreate(const Opaax::World& InWorld) const override { return InWorld.GetMode() == Opaax::EWorldMode::Play; }

    // Optional: Default otherwise.
    Opaax::Int32 GetTickOrder() const override { return Opaax::WorldSubsystemOrder::Gameplay; }

    bool Startup() override { return true; }   // GetContext() is valid from here to Shutdown
    void Update(double InDeltaTime) override { /* the world's frame */ }

    // Optional: every frame, paused or not. Drawing and readouts only.
    void Present(double InRealDeltaTime) override { /* debug shapes, a debug HUD */ }
};

OPAAX_REGISTER_OBJECT(ScoreSubsystem);
```

Every world makes one of each registered `WorldSubsystem` class whose `ShouldCreate` accepts it
(asked on the class's default object), then starts them all: a `Startup` can find a sibling that has
not started yet. They tick in `GetTickOrder()` order (`WorldSubsystemOrder`: Input, Gameplay before
physics, Physics, PostPhysics, Default, Presentation for camera, animation and HUD, Debug), equal
orders by class name. The constructor makes nothing: the default object is built with it, outside any
world. `GetContext()` gives the world's services (its events, input actions, audio, resources, the
running game), and a behaviour finds the subsystem with `GetSubsystem<ScoreSubsystem>()`.

`Update` and `FixedUpdate` stop while the world is paused (the editor's Pause, a game's pause
screen); `Present` does not. It runs every frame, after the frame's fixed steps and before the frame
is drawn, with the frame's real delta (a time scale does not slow it). Use it for **drawing and
readouts only**: debug shapes (`GetContext().Debug`, cleared after every frame, so queued every
frame), a debug HUD's numbers and which page shows. Never change game state there: it would move a
paused world, and a step would no longer be one frame of the game. A behaviour's shapes drawn in
`OnUpdate` are gone while paused; to keep them, draw them from a subsystem's `Present`.

A game instance subsystem derives from `Opaax::GameInstanceSubsystem` and registers the same way.
Every game makes one of each class, in `GetTickOrder()` order, and it lives from the start of the game
to its end, across level changes (a score, a save); `GetContext()` gives the game's services. A
behaviour finds it with `GetGameSubsystem<ScoreKeeper>()`, null while no game runs (in the editor
outside Play). `TestWorld/Source/TestWorld/Probes/LevelProbes.h` has one, and the engine's own
`SaveGameSubsystem` keeps the player's saves ([Saving.md](Saving.md)).

The game session itself can be a class of the game: a `GameInstance` subclass with `OPAAX_OBJECT`,
registered, and named in the project file (`"gameInstanceClass": "MyGame"`). `OnStart` runs once its
subsystems have started, before the first world; `OnEnd` once its Play worlds are gone, before its
subsystems stop. A behaviour reaches it through `GetContext().Game`. Most session features are better
as game instance subsystems, which every game makes. `ProbeGame` in
`TestWorld/Source/TestWorld/Probes/ExtensionProbes.h` is one.

### A config

Settings a game reads (difficulty, a spawn rate) and edits in the editor's Config panel are a config:
a data struct saved in `Configs/<Name>.config`, held by a `Config` class.

```cpp
struct GameplayConfigData
{
    float SpawnRate = 2.f;

    NLOHMANN_DEFINE_TYPE_INTRUSIVE_WITH_DEFAULT(GameplayConfigData, SpawnRate)
    OPAAX_PROPERTIES(GameplayConfigData, OPAAX_PROP(SpawnRate).SetRange(0.f, 10.f))
};

DECLARE_T_CONFIG(Gameplay, GameplayConfigData)   // Config_Gameplay, saved as Gameplay.config

OPAAX_REGISTER_OBJECT(Config_Gameplay);           // in a .cpp
```

`IConfigSystem::Get<Config_Gameplay>().GetData()` reads it. The engine makes one of each registered
config class at startup and loads its file, so the Config panel lists it before the game first reads
it, draws its values from their properties, and saves or resets them. A dev build writes a missing file
with the defaults; a ship build never writes one, and `Save` answers false there. A missing key keeps
its default. Subscribe to `OnChanged()` to follow edits made while the game runs.

What a player changes in a settings menu goes over the project's values without touching its file:
`GetUserSettings().SetConfigValues("Gameplay", R"({"SpawnRate": 3})")`, then `GetData()` reads 3 and
`GetProjectData()` the file's value ([Settings.md](Settings.md)).

### Events, input and sound

From a behaviour: `Send(entity, event)` / `Listen<&Class::OnEvent>()` for an entity's events,
`Broadcast(event)` / `Subscribe<&Class::OnEvent>()` for everyone's, `SetTimer<&Class::OnTimer>(seconds)`,
`BindAction<&Class::OnJump>("Jump", EInputTrigger::Started)` for input actions (`InputActionAsset`
assets, bound to keys and gamepad buttons by `InputMappingContextAsset` assets: [Input.md](Input.md)), `PlaySound("Audio/Coin.wav")`. Handlers
can be `const` members.

### Sound

- **Play:** `PlaySound(path)` takes a sound file or a clip definition (`"Audio/Steps.opaaxasset"`: its
  clips are variations, one chosen per play, with its bus, volume, pitch spread, loop and space).
  `PlaySoundAt(path, position)` places it in the world; `StopSound(handle, fadeSeconds)` fades it out.
  A handle stays harmless once its sound ended. An `AudioSource` component plays with its entity
  (`Sound` for a definition, or `Clip` with its own settings) and an `AudioListener` hears for the
  level (else the camera).
- **Buses:** `Audio.Buses` in `Engine.config` is the mix tree under the master, `Audio.Bus`. A bus is
  a gameplay tag under it ([Tags.md](Tags.md)): `Audio.Bus.Music`, `.SFX`, `.Dialogue`, `.Ambience`,
  `.UI` by default, and any of yours (`Audio.Bus.SFX.Footsteps` is under SFX), registered in the
  project's `Tags.config`. From code: `GetSubsystem<AudioSubsystem>()->GetAudio()` gives the
  `AudioManager`, with `SetBusVolume`, `FadeBus(OpaaxTag("Audio.Bus.Music"), 0.f, 2.f)` (a fade apart
  from the player's volume), `SetBusMuted`, `SetBusSolo`.
- **Banks:** an `AudioBank` asset lists clip definitions and sound files to load before they
  play. A level lists its banks in an `AudioBanks` component on any entity of its map; `Audio.GlobalBank`
  in `Engine.config` is held for the whole game (menus, the player). A sound in no bank is logged,
  loads in the background and plays once loaded.
- **Tests:** `AudioManager::SetRandomSeed` makes the choices (variations, spread) repeat. Without a
  device (`Audio.bEnabled` off, a server) the mix runs headless and sounds still end on time.
- **Another audio library:** implement `IAudioDevice` and `IAudioDecoder` in `Audio/<Library>`, add its
  `EAudioBackend` value and its case in `AudioBackendFactory.cpp`; `Audio.Backend` picks it.

### UI

- **Layers:** `UI.Layers` in `Engine.config` orders the game canvas's trees. A layer is a gameplay
  tag under `UI.Layer` (Hud, Menu, Debug, Loading by default, and any of yours, registered in the
  project's `Tags.config`; `UI.Layer.Menu.Pause` is a sub-layer inside Menu). A screen is mounted
  in one: `GetContext().UI->MountAsset("UI/Pause.opaaxui", nullptr, UILayerMenu())`. A higher layer
  draws on top and takes the pointer first, whatever the mount order ([UI.md](UI.md)).
- **The pointer:** `UISubsystem::SetPointerEnabled(false)` turns the UI's pointer off and leaves the
  keys to it; the mouse buttons still reach the input mapping. `UI.bMoveOnMotion` (on) routes a
  pointer move only when the mouse moves, so a menu sliding in under a still pointer is not hovered
  ([UI.md](UI.md#the-pointer-across-layers)).
- **Menu keys:** `Navigation` in `Input.config` names the mapping context that moves in menus, how fast a held
  direction repeats, and whether Accept and Back are exchanged on a Switch gamepad. To change a key, copy
  `/Engine/Input/UINavigation.opaaxasset` into the game, edit it and name the copy
  ([UI.md](UI.md#menus-with-the-keys-and-a-gamepad)).
- **Key pictures:** `Icons` in `Input.config` names an icon set each device, for the `UIActionIcon` widgets
  ([Input.md](Input.md#icon-sets)).

### The mouse cursor

`Cursor.config` holds the game's cursor and when it shows, so the common cases need no code:

| Value | Default | Does |
|---|---|---|
| `Default` | unset | The cursor when no widget and no call sets one: a `Shape` (`None`, `Arrow`, `Hand`, `Text`, `Crosshair`) or an `Asset` (a `UICursor`, which wins). Unset: the OS's arrow |
| `bHideInGame` | `true` | Hidden while the UI's input mode is `GameOnly`: no UI takes the pointer. Every other mode shows it |
| `bShowOnMove` | `true` | A mouse move shows it again while hidden |
| `HideAfterIdle` | `2.0` | Seconds still before it hides again; `0`: never |
| `bHideOnKey` | `true` | A keyboard key press hides it again |
| `bHideOnGamepad` | `true` | Hidden while the player uses a gamepad, in every mode, until the mouse or the keyboard is used ([Input.md](Input.md#which-device-the-player-uses)) |
| `bConfineInFullscreen` | `true` | Kept inside the window in Borderless and Fullscreen (never in a plain window), freed while another program has the focus, held again when it comes back |

A cursor picture is a `UICursor` asset ("UI Cursor" in the editor): an `Image` (any texture file), its
`HotSpot` (the point that clicks, a 0-1 fraction of the picture from its top-left: `(0.5, 0.5)` is
the centre; a slider in the editor, and it holds when the picture or `Size` changes) and its `Size` (its height in UI reference
pixels, 32 by default): it keeps its size on screen at any resolution, scaled by the window's height
over the project's `uiReferenceHeight`. A widget can set its own (`Cursor`, [UI.md](UI.md#the-cursor)).

From code, `CursorSubsystem` (a game instance subsystem: `GetGameSubsystem<CursorSubsystem>()`):

- `SetCursor(CursorChoice)` shows another one (a drawing tool picked) when no widget sets one;
  `ResetCursor()` goes back to the default.
- `SetVisible(bool)` forces it shown or hidden, `ReleaseVisible()` gives it back to the policy. A
  hidden cursor turns the UI's pointer off until it shows again.
- `GetCursorInUse()` says which one shows and where it comes from (widget, game or default).

It drives the game's own window only. In the editor the game runs in a viewport of the editor's
window: the editor's cursor and ImGui's stay, nothing is hidden or confined, and the game's picture
is not shown over the viewport (ImGui sets the cursor every frame). `cursor.info` still says which one
the game would show.

### Online

- **The game's boards and stores:** `Configs/Online.config` (`Config_Online`) lists the stores a game
  tries (`Backends`), its leaderboards (name, sort, display) and each store's settings (`Steam.AppId`).
  The editor's Config panel edits it; it is read once at startup.
- **Calls:** `GetGameSubsystem<OnlineSubsystem>()` uploads scores, reads boards and files, and broadcasts
  the overlay's opening (`OnOverlayChanged`) for the game to pause. Answers come at a later frame.
- **Another store:** a backend in `Online/<Store>/` behind `IOnlineBackend`, its SDK declared with
  `opaax_add_online_sdk` and its case in `OnlineBackendFactory.cpp` ([Online.md](Online.md#adding-a-store)).

### Screenshots

`Configs/Screenshots.config` (`Config_Screenshots`) says how the player takes screenshots
([Screenshots.md](Screenshots.md)):

| Value | Default | Does |
|---|---|---|
| `Key` | `F12` | The game's key. Off while the store has a key of its own (Steam's F12), so one press takes one shot. `None`: no key |
| `bHookStoreKey` | `true` | The store's key asks the game: its shots have no dev console and follow a photo mode. Off: the store takes its own, with its overlay. Read when the game starts |
| `LocalCopy` | `WithoutLibrary` | When a PNG is written in the player's folder: when no store library keeps the shot (no store, a store without one, the store failed), `Always`, or `Never` |
| `Folder` | `Screenshots` | Where the PNGs go, under the player's folder unless absolute |

From code, `ScreenshotSubsystem` (`GetGameSubsystem<ScreenshotSubsystem>()`): `TakeScreenshot` for a
photo button, `SetDefaultContent(WorldOnly)` while a photo mode is open, `SetLocation` or
`OnScreenshotInfo` for the shot's tags.

## The renderer

A level is framed by a **Camera** entity: its world position and `OrthoSize` (half the visible
height, in world units). A camera parented to the player follows it. With several cameras, the
highest `Priority` frames the level: raise another's (a map view, a cutscene) to switch to it.

How a camera moves smoothly at any frame rate (follows, zooms, shakes, respawns), the rules it
follows and how to check one: [Cameras.md](Cameras.md).

A level is lit when it has an **Environment** (any entity): it is then drawn in HDR, lit by its
**Light2D**s and the ambient light, then bloomed, exposed and tonemapped. Without one, sprites are
drawn as they are and lights do nothing (the log says so once).

| Component or asset | What it does |
|---|---|
| Environment | Ambient light, ambient occlusion (`bAmbientOcclusion`, radius, strength), bloom (threshold, softness, intensity), exposure, tonemapper (ACES, Reinhard, None) |
| Light2D | Point, Spot (along the entity's rotation) or Global; colour, intensity, radius, falloff, height (how low lights graze normal maps); shadows (`bCastShadows`, softness, strength) |
| ShadowCaster2D | The entity's sprite (by its alpha) or quad blocks lights that cast shadows, and darkens the ambient light around it |
| Material2D (an asset) | On a Sprite: lit or not, a normal map (tangent space, Y up, the sprite's layout), an emissive colour and strength; a game's own shader with its parameters ([Shaders](#a-games-sprite-shader)) |

### Smooth edges: which setting

Jagged or shimmering pictures have several causes in a 2D game, and each has its own cure. All four
are in `Renderer.config`, apply at once, and are off by default (today's pictures).

| What you see | Why | Setting |
|---|---|---|
| Art drawn smaller than its pixels shimmers and loses thin strokes | A reduced texture is read at too few texels | `TextureFilter` `Smooth` (mipmaps) |
| Art drawn larger than its pixels is blocky | The nearest texel is read when enlarged | `TextureFilter` `Smooth` |
| Stair steps on the edge of a turned quad, a tile, a solid sprite | One sample per pixel | `Multisampling` |
| Stair steps inside a texture, on a sprite's transparent border, a hollow quad, an edge brighter than white | Multisampling only sees the edges of what is drawn | `bFXAA` |
| Everything, at a price; or a GPU too slow for the screen's pixels | | `RenderScale` (above or below 1) |

For a sprite game the texture filter is the largest gain: a sprite's edge is in its texture, where
multisampling does nothing. The player can choose the last three ([Settings.md](Settings.md#the-picture)).

### Textures

`TextureFilter` in `Renderer.config` (Config panel, Renderer) says how every sprite and UI image is
read when it is drawn at another size than its pixels. It applies at once, without a restart.

| `TextureFilter` | Drawn smaller | Drawn larger | For |
|---|---|---|---|
| `Nearest` | the nearest texel | the nearest texel | Hard pixels at any size; shimmers when small or moving slowly |
| `Pixel` (the default) | blended | the nearest texel | Pixel art |
| `Smooth` | blended, through the texture's mipmaps | blended | Drawn or painted art: thin strokes stay when small, no blocks when large |

Every colour texture gets its mipmaps when it is uploaded (a third more video memory), so the choice
can change while the game runs. Text is not concerned: a font atlas is always blended. Neither is a
paintable runtime texture ([AssetFormats.md](AssetFormats.md#painting)): it is always blended and read
through its mipmaps, which are made again after it is painted, and the brushes painted into it are read
the same way.

Two things hold under every filter:

- A texture is clamped at its edges: a sprite's border takes nothing from the opposite side.
- When an image is loaded, its fully transparent texels take the colour of the nearest texel that is
  not (their alpha stays 0). A paint program leaves any colour there, often black, and a blended read
  at a sprite's edge would draw it as a dark line. An image that keeps data under alpha 0 loses it.

A sprite or a UI image drawn from a sheet frame reads inside its frame only: each quad carries its
frame's rectangle and the sprite shader keeps blended reads half a texel inside it, so frames that
touch do not take colour from each other, enlarged or reduced. One case is left, with `Smooth` and a
frame drawn much smaller: a mipmap texel covers 2, 4, 8... texels of the sheet, and one that lies
across two frames holds both colours. Frames whose position and size are multiples of 8 or 16 texels
(a grid of such cells) stay clean down to an eighth or a sixteenth of their size; otherwise leave a
few empty texels between frames (the sheet's `Spacing`). Code that draws from a frame itself passes
it to `Renderer2D::DrawSprite` (`InUVFrame`, from `MakeUVBounds`).

`renderer.info` answers the filter in use (`textureFilter`), and `TestWorld/Levels/Filtering` shows
the three side by side.

### Multisampling

`Multisampling` in `Renderer.config` (`Off`, `X2`, `X4`, `X8`; `Off` by default) draws the world
with that many samples per pixel, then averages them, so the edges of shapes lose their stair steps:
a turned quad, a tile, a solid sprite. It applies at once. A driver that gives fewer samples uses
its most; `renderer.info` answers the samples given for each world view (`views`), and the log says
it at each change.

It only sees the edges of what is drawn, not what a texture holds:

- A sprite whose border is transparent texels is not changed: its edge is in the texture (the
  texture filter decides how it looks).
- What the sprite shader cuts out with `discard` (hollow quads, masks) stays hard.
- In a lit world the samples are averaged before the tonemap: on an edge brighter than white (an
  emissive above 1) the mean still clips, and the edge stays hard.
- Overlays drawn over the world and the UI are drawn after it, into the view's target, at one sample.

With it on, an unlit world is drawn into a scene target of its own (RGBA8) and copied into the view;
a lit world's HDR target is multisampled. Its cost is memory and fill: X4 draws four times the
pixels of the world. `TestWorld/Levels/AntiAliasing` and `AntiAliasingLit` show each case.

### FXAA

`bFXAA` in `Renderer.config` (off by default) smooths the finished world picture after the tonemap
(fast approximate anti-aliasing, after Lottes' FXAA 3.11). It looks for sharp changes of brightness
in the picture itself, so it sees what multisampling cannot: a sprite's transparent border, a
`discard` edge, an edge brighter than white. It applies at once, and can be used with multisampling.

- The overlays drawn over the world and the UI come after it: text and editor gizmos stay sharp.
- It blurs a little: thin lines and small text drawn in the world soften.
- Its cost is one full-screen pass and one more target of the view's size (RGBA8): the world is
  written there, then FXAA writes the view.

`renderer.info` answers `fxaa` (asked) and, per world view, `fxaaTarget` (used). Without
`Engine/Assets/Shaders/FXAA.glsl` the setting does nothing, and the log says so at startup.

### Render scale

`RenderScale` in `Renderer.config` (0.5 to 2; 1 by default) draws the world into a scene target of
that scale of the view, then fits it to the view with a blended read. It applies at once.

- Below 1, for a slow GPU: fewer pixels, a softer world. Shadows and ambient occlusion follow the
  scene's density, so at 0.5 they cost a quarter too.
- Above 1: every edge is smoothed, inside textures too, at the full price: 2 draws four times the
  pixels (2 to 1 averages each 2x2 block exactly).
- The overlays drawn over the world and the UI keep the view's own pixels.
- In a lit world the fit to the view is made before the tonemap: a coloured emissive above 1 looks
  white inside, but where its edge is blended with the background its own hue shows as a thin
  fringe (multisampling does the same, more faintly).

`renderer.info` answers `renderScale` (asked, clamped) and each world view's scene target size.

A player can choose multisampling, FXAA and the render scale in a settings menu; their values go over
the project's ([Settings.md](Settings.md#the-picture)). The texture filter stays the project's.

### How a world view is drawn

A world view with every setting off and no Environment is drawn straight into its target, as before
these settings existed. Otherwise it goes through a scene target: RGBA16F when lit, RGBA8 otherwise,
of the view's size times `RenderScale`, with the samples asked. The world and the overlays behind it
are drawn there; the samples are averaged; a lit world is bloomed, exposed and tonemapped, an unlit
one copied; with FXAA that lands in a middle target, which FXAA reads to write the view. The overlays
over the world and the UI are then drawn into the view's target.

`PlanSceneTarget` (`Renderer/Post/SceneTargetPlan.h`) makes that choice for each view, alone and
tested. The targets are kept per size, format and samples (`TRenderTargetCache`,
`Renderer/Post/RenderTargetCache.h`) and dropped once unused for a few frames, so two views of different sizes (the editor's viewport and its camera preview)
recreate nothing from frame to frame: `renderer.info` answers `targets.recreated`, 0 in a steady frame.

### Shaders

The shaders are in `Engine/Assets/Shaders`, one file per program with `#type vertex` and
`#type fragment` sections. They are written in GLSL 4.50 with explicit `layout(binding = N)`, and
ported to GLSL 4.10 at load time (`RHI/OpenGL/GLSLPort`), since macOS stops at OpenGL 4.1.

| Binding | Block or sampler | Shader |
|---|---|---|
| 0..15 | `u_Textures[16]`: the batch's textures. In lit passes, 14 is the ambient occlusion map and 15 the shadow map | Sprite |
| 1 | `CameraUBO`: view-projection, pass flags (`u_PassParams.w`: one bit per slot holding premultiplied colour) | Sprite |
| 2 | `PostUBO`: exposure, tonemapper, bloom | Tonemap |
| 3 | `LightsUBO`: ambient, ambient occlusion, up to 32 lights | Sprite |
| 4 | `ShadowUBO`: up to 16 shadowed lights | Shadow2D |
| 5 | `AmbientOcclusionUBO` | AmbientOcclusion2D |
| 6 | `BloomUBO` | Bloom2D |
| 7 | `FXAAUBO`: one texel, the sub-pixel blend | FXAA |
| 8 | `MaterialUBO`: the times, a material's parameters and colours; its textures in `u_Textures[12]` and `[13]` | A game's sprite shader (SpriteMaterial) |

A pass reads its blocks and its textures through its bind group (`IBindGroup`): the group lists the
binding points of its blocks, and binding it before the draw is what puts each buffer and each
texture in place. Creating a uniform buffer binds nothing, so a block a shader reads must be in the
group of every pass that uses that shader, or the shader reads whatever the pass before left there.

**Blending.** A pipeline blends with an `EBlendMode`; the factors of each are a table in
`RHI/BlendState.h` (the backend only maps them), with the same maths on the CPU for tests:

| `EBlendMode` | Colour | Alpha | Used by |
|---|---|---|---|
| `None` | the source | the source | post passes |
| `Alpha` | `src·a + dst·(1−a)` | the same | sprites, text, UI (straight alpha) |
| `Additive` | `src + dst` | the same | bloom |
| `Paint` | `src·a + dst·(1−a)` | `a + dst·(1−a)` | stamps painted into a paintable texture: its alpha stays right and its colour premultiplied |
| `Erase` | `dst·(1−a)` | `dst·(1−a)` | erasing stamps |

A pass's quads drawn with the engine's sprite shader blend as its `RenderView::Blend` says (`Alpha`
for every view, `Paint` or `Erase` in the passes painting a texture); a material's batch as its
`QuadMaterial::Blend`. A paintable texture holds
premultiplied colour: `Renderer2D` sets the bit of each sampler slot holding one in `u_PassParams.w`,
re-uploading the camera block only when a batch's bits change, and the sprite shader divides those
slots' colour back (`Straight`), so everything after the read sees straight colour.

C++ mirrors of these blocks are in `Renderer/Lighting/Lighting2D.h` and `Renderer/Post`; the constants
a shader repeats from C++ (light counts, slots, sizes) are checked by `EngineShaderTests`, so change
both sides together. The passes after the world is drawn (shadow and ambient occlusion maps, bloom,
the tonemap composite) are in `Renderer/Post/ScenePipeline2D`: a new post effect is a pass there, with
its settings on the Environment.

To see a change, play a level and take a screenshot: `TestWorld --exec TestWorld/Tests/Lighting.json`
writes `Lighting.png`, or `Sandbox --capture shot.png --capture-frame 30`. A script checks a picture
by itself with `frame.sample`, which counts the colours of a part of the frame, and `renderer.info`
says what the renderer is using: the GPU, the driver and its limits
([Automation.md](Automation.md#commands)).

### A game's sprite shader

A sprite can be drawn with a shader of the game's own: a fog cut with a soft edge, a chalk grain, a
wobble, anything a fragment shader can do. The shader is named by the sprite's material (a
`Material2D`), as Unity's material, Godot's ShaderMaterial or Paper2D's sprite material do, so the
sprites sharing a material share its shader and its values.

1. Copy `Engine/Assets/Shaders/SpriteMaterial.glsl` under the game's `Assets` (`Assets/Shaders/Fog.glsl`).
   As it is, it draws exactly like the engine's sprite shader; change the end of `main()`, where
   `FragColor` holds the sprite as the engine draws it (lit in a lit level). Keep the vertex stage
   and the bindings: the engine feeds them.
2. In a `Material2D`, drop the file on `Shader` and set the values it reads.
3. Name the material in the sprite's `Material`.

What the shader reads, besides the sprite's texture (`u_Textures[int(v_TexIndex)]`, read through
`SampleSlot` as `main()` does, which gives a paintable texture's colour straight) and its tint
(`v_Color`). A copy without `Straight` (taken from an older template) reads a paintable texture's
premultiplied colour, with darker soft edges: take the template's `Straight` and `SampleSlot` into it.

| Input | What |
|---|---|
| `u_Time.x` | The world's time in seconds, where the world is drawn: smooth at any frame rate, follows the time scale, stands still while the world is paused. For what belongs to the game |
| `u_Time.y` | The app's time in seconds: always runs, in the editor too and while the world is paused. For what moves in a pause menu or in a map opened from one |
| `u_Params[0]`, `u_Params[1]` | The material's `Param0..3` (`x, y, z, w`) and `Param4..7` |
| `u_Colors[0]`, `u_Colors[1]` | `Color0` and `Color1` as picked, in screen colour: decode them with `pow(c, vec3(2.2))` in a lit level, where `u_PassParams.x` is 1 and colours are linear |
| `u_Textures[MATERIAL_SLOT_0]`, `[MATERIAL_SLOT_1]` | `Texture0` and `Texture1` (slots 12 and 13; white when empty). A one-channel texture (an R8 runtime texture) reads as `(1, 1, 1, value)`: its value is in `.a`. A paintable runtime texture holds premultiplied colour: pass what you read through `Straight(sample, MATERIAL_SLOT_0)` |
| `v_WorldPosition` | Each pixel's place in the world. A pattern read from it is fixed to the world: it has no seam between two tiles and stays put while the camera pans and zooms |
| `v_TexCoord` | The sprite's own texture coordinates (0..1 over a whole texture); `fwidth(v_TexCoord)` is how much they change across one pixel, for an edge a pixel wide at every zoom |

**Naming the values.** A shader says which of the material's values it reads, one comment line per
value, anywhere in its file (Unity's Properties block, Godot's uniform hints):

```glsl
// @param Param0   EdgeCut   "Where the fog is cut"   range(0, 1) default(0.5)
// @param Param1   EdgeWidth "Edge width in pixels"   range(0, 8) default(1.5)
// @param Color0   Ink       "The colour of the strokes"
// @param Texture0 Noise     "Chalk grain"
```

The slot first (`Param0..7`, `Color0..1`, `Texture0..1`), then the name, an optional tooltip in
quotes, and for a number an optional `range(min, max)` and `default(value)`. Then:

- the code can use the names: `EdgeCut` stands for `u_Params[0].x`, `Ink` for `u_Colors[0]`, `Noise`
  for `u_Textures[MATERIAL_SLOT_0]` (each is a `#define` the engine puts after the `#version` line);
- the material's window shows only the declared values, under these names, with the tooltip and the
  range; the file keeps the slot names (`"Param0": 0.5`), so renaming a value in the shader loses
  nothing. A shader that declares nothing shows all twelve; a material with no shader shows none;
- picking a shader in a material's window gives its values their `default()`.

A line the engine cannot read (an unknown slot, a name used twice or starting with `u_`, `v_` or
`gl_`, a range on a colour) is logged once and shown in red in the material's window; the shader
still loads, without that name.

**The material's window** shows the material on a square at the top, drawn as the game draws it, and
under it what it is drawn with: no shader, the shader and how many values it declares, or, in red, why
it fell back. The preview's own settings (not saved): the texture the square shows (white; drop a
stand-in for a runtime texture), **World time runs** (its own clock moves `u_Time.x`; **Restart time**
puts it at 0; `u_Time.y` always moves) and **Lit** (as in a level with an Environment).

The values reach what is drawn while they are edited, saved or not: the preview, the viewport and a
game played in the editor change while a value is dragged. Closing the window without saving puts
the file's values back. A `.glsl` file itself is compiled once: restart to see an edit of it.

Sprites with a shader of their own are drawn in batches of their own (one per material), and the
order by layer and order in layer holds across shaders: a material sprite between two others is drawn
between them. Such a batch keeps 12 samplers for its sprites' textures (the engine's keeps 16).

A shader that does not load, has no `#type` sections or does not compile is logged once (the
compiler's own error, then which file falls back) and its sprites are drawn with the engine's sprite
shader, lit by the material as before. `renderer.info` lists the material shaders, whether each
compiled and why not (`materialShaders`, with the compiler's text); the material's window shows the
same. The compiler's line numbers count from the stage's `#version` line.

Not covered: UI images (they have no material), a shadow caster's silhouette (it is the sprite's
alpha, drawn by the engine's shader), reloading a `.glsl` file while the game runs.
`TestWorld/Tests/MaterialShader.json` plays a level of material shaders and checks each of the above;
`TestWorld/EditorTests/MaterialPreview.json` checks the material's window (`asset.preview`).

In a dev build, a wrong graphics call is an Error line in the log, in the `OpenGL` category, with
the driver's own text; doubtful use the driver rates medium or high is a Warn line. Each message is
logged once. Where the driver cannot report calls (macOS), the error flags are read once a frame:
the line then says that a call was wrong, not which. `renderer.info` says which of the two is in use
(`errorChecks`). A ship build checks neither.

## The editor

A game's editor module (`Editor/Source/<Game>Editor/<Game>EditorModule.cpp`) registers its
extensions in `OnRegister`:

```cpp
void MyGameEditorModule::OnRegister(Opaax::Editor::EditorExtensionRegistrar& InRegistrar)
{
    // A command (a struct with Params and Execute), then a menu entry that runs it by tag.
    InRegistrar.Commands().Register<ValidateLevelCommand>(MY_VALIDATE_TAG);
    InRegistrar.TitleBar().Category("Tools").SubCategory("Checks").AddCommand("Validate Level", MY_VALIDATE_TAG);

    // A panel: derives from IEditorPanel and is built from the EditorContext.
    InRegistrar.Panels().Register<WaveEditorPanel>(Opaax::Editor::PanelDesc{ OPAAX_ID("Waves") });

    // An Inspector drawer replacing the one made from the component's OPAAX_PROPERTIES.
    InRegistrar.Drawers().Register<HealthComponent, HealthComponentDrawer>();

    // How an asset class shows: its New Asset category, its glyph, and an editor of its own (optional:
    // without one, its window lists its properties).
    InRegistrar.AssetTypes().Register<EnemyStats>()
        .SetCategory(Opaax::OpaaxString("Gameplay"))
        .SetGlyph(Opaax::OpaaxString("[E]"))
        .SetEditor<EnemyStatsEditor>();
}
```

An asset editor derives from `IAssetEditor` and edits the asset directly in `DrawContents`; the
asset's window around it records each change as an undo step and has the Save button
([Objects.md](Objects.md)).

Also available: `ViewportTools()` (buttons over the viewport). A UI widget needs no drawer: the
UI panel draws any widget from its class's properties, and the Config panel draws any config from
its values' properties. A subsystem for edit worlds only is a `WorldSubsystem` like any other,
registered with `OPAAX_REGISTER_OBJECT`, whose `ShouldCreate` accepts edit worlds.
`Sandbox/Editor/Source/SandboxEditor` has a working command, drawer and asset type (the `.wave` files).

A command receives the `EditorContext`: the worlds, the selection, undo, the open documents, the
dialogs. Edits made through `EntityOps` (create, destroy, add or remove a component) and
`EntityComponentsEdit` (property changes) are undoable. The editor's own commands are in
`Editor/Commands/EditorNativeCommands.h`; any of them can be bound to a menu or run by tag.

## Automation

Every command a script or an agent can send lives in the app's command registry
(`ICommandRegistry`, an app service there in every run): the engine's are in
`Automation/EngineAutomationCommands.cpp`, the editor's in `Editor/Automation`. A game adds its own
in two ways.

For the whole run, by overriding `OnRegisterCommands(ICommandRegistry&)` in its application class
(called once the engine started; a name the engine has too runs the game's):

```cpp
void MyGameApp::OnRegisterCommands(Opaax::ICommandRegistry& InCommands)
{
    InCommands.Add("game.version", "The game's version: {version}.", [](const nlohmann::json&)
    {
        return Opaax::CommandResult::Ok(nlohmann::json{ { "version", "1.2" } });
    });
}
```

For the lifetime of a subsystem, from its context (`GetContext().Commands`: a reference in a game
instance subsystem, a pointer in a world subsystem, null in a bare test world). `Register` returns a
`CommandHandle`; keep it as a member, and the command is gone with the subsystem:

```cpp
bool ScoreSubsystem::Startup()
{
    m_ScoreCommand = GetContext().Commands.Register(
        Opaax::CommandSpec("game.score", "The current score: {score}."),
        [this](const nlohmann::json&) { return Opaax::CommandResult::Ok(nlohmann::json{ { "score", m_Score } }); });
    return true;
}
```

When two registrations share a name, the newest runs, and each handle removes only its own: the
next level's world can register its command before the last level's world is gone.

Declared parameters (`Param`, `Choices`, `Optional`) let the dev console check a typed line and
complete it with Tab; `Cheat()` marks a command that voids a run, `DevOnly()` one a ship build leaves
out ([Console.md](Console.md)).

See [Automation.md](Automation.md) for the protocol, and [AssetFormats.md](AssetFormats.md) for the
asset files a tool or an agent can write directly.

## Rules the engine follows

- Third-party APIs stay behind the code that wraps them: EnTT in `World`, GLFW in `Platform`, Box2D
  in `Physics/Box2D`, miniaudio in `Audio/Miniaudio`, OpenGL in `RHI/OpenGL`, tinyfiledialogs in the editor's
  dialogs. Type ids come from `Core/Reflection/TypeInfo.h`.
- The engine is a static library linked whole into each executable; a game is declared by
  `opaax_add_game(<Name>)` (`CMake/OpaaxGame.cmake`).
- Code style and the rest: [AGENTS.md](../AGENTS.md).
