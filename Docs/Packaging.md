# Packaging

What a player gets: the program, one file, `Game.pak`, which holds the game's content and the
engine's, and the licences of what others made. It makes taking a game's pictures, sounds and levels harder, not impossible. The editor and
dev builds read the loose files; nothing changes in how a game is made.

## What ships

```
MyGame.exe
MyGame_Data/Game.pak
steam_api64.dll          when the build has a store's SDK (Online.md)
Licenses/Engine/         the licences of the engine's font and libraries
Licenses/Game/           the game's own Licenses folder, when it has one
```

`build release` and an export ([QuickStart.md](QuickStart.md)) make the pak, each time they run. It holds:

| In the pak | From |
|---|---|
| `Project/MyGame.opaaxproj` | the project file |
| `Project/Assets/`, `Project/Configs/` | the game's folders, whole |
| `Engine/Assets/` | the engine's content |

Left out: files and folders whose name starts with a dot, and the editor's own config
(`EditorImgui.config`). Everything else under `Assets` ships, used or not.

The build stops, and says why, when:

- two files have the same path but for upper and lower case: Windows takes them for one;
- a config holds values an older engine kept elsewhere. Start a dev build of the game once, it rewrites
  the file, then commit it: a shipped game never writes its configs.

An export refuses a folder that holds an older export with loose files: the player would get them too.
Pick an empty folder, or delete the old export.

## Licences

The engine's font and most of its libraries are free to use on one condition: each copy given away carries
their copyright line and licence text. An export puts them in `Licenses/Engine`, for every game, with nothing
to do.

A game does the same for what it brings itself (a font, a sound, a library): put the licence files in a
`Licenses` folder at the game's root, beside `Assets` and `Configs`. An export copies them as they are to
`Licenses/Game`, subfolders included; files whose name starts with a dot stay out. Name each file after what
it covers (`Oswald-OFL.txt`). A game without that folder exports as well.

These files are not in the pak, because a player must be able to read them. A name in the credits does not
replace the text. The credits can point to it: "Third-party licences: see the Licenses folder".

What the engine puts in a game:

| Part | Licence | In `Licenses/Engine` |
|---|---|---|
| Roboto (font) | OFL 1.1 | `Roboto-OFL.txt` |
| Box2D | MIT | `Box2D.txt`, and `Box2D-qsort.txt` for the sort it borrows |
| EnTT | MIT | `EnTT.txt` |
| glm | MIT | `glm.txt` |
| nlohmann/json | MIT | `nlohmann-json.txt` |
| spdlog | MIT | `spdlog.txt` |
| glad | MIT, Apache 2.0 for the OpenGL specification | `glad.txt`: not clearly asked for generated code, there to be safe |
| FXAA shader | BSD 3-clause | `FXAA.txt`: the shader follows NVIDIA's FXAA 3.11, there to be safe |
| fmt (in spdlog) | MIT | None: its licence makes an exception for compiled code |
| GLFW | zlib | None: asked in source copies only |
| stb, miniaudio | Public domain | None |

The list is `CMake/OpaaxLicenses.cmake`. A library added to the engine gets its line there when its licence
asks for one, and its row here. The text comes from the library's own licence file, or from
`Engine/Licenses` when its folder has none.

## The key

The pak is encrypted with a key made from the game's `Save.key` ([Saving.md](Saving.md#the-games-key)).
There is no other key to keep, and the pak's does not give `Save.key` back. A game with no `Save.key` has
a pak anyone can open; the release build warns about it.

## Looking into a pak

`OpaaxPak` is built beside the games (`build/<preset>/bin`):

```
OpaaxPak list    <Game.pak> --key MyGame/Save.key
OpaaxPak verify  <Game.pak> --key MyGame/Save.key
OpaaxPak extract <Game.pak> <folder> --key MyGame/Save.key
```

`extract` gives the files back exactly as they were packed. Without `--key` it opens the pak of a game
that has none. The build itself runs `OpaaxPak pack`.

## Reading content in a game's code

Content is read with `ContentIO` (`Application/Services/ContentIO.h`), never with `FileIO`: in a shipped
game there are no loose files to open. Assets, configs and levels do already; a class that reads files of
its own format does it in `LoadSource` ([Objects.md](Objects.md#assets-read-from-files-of-their-own)).
CTest's `<Game>.ContentReads` lists any `FileIO` read in the game's code. One that reads a file of the
player's is allowed by name:

```cmake
opaax_add_game(MyGame CONTENT_READS_ALLOWED Source/MyGame/Replay/ReplayFile.cpp)
```

A shipped game reads its own folder from the pak only: a loose file put there is ignored. It writes
nothing there either; what a player makes goes in their own folder ([Saving.md](Saving.md#where-the-files-go)).

## When it does not start

A pak that is missing, damaged or another game's stops the game with a message that says which, and the
exit code 1. A run driven by a script gets it in the log only. A single damaged file inside a good pak
fails as a missing one does, and the log names it.

## What it stops, and what it does not

It stops copying files out of the folder, and tools that look for known formats in a big file. It does
not stop someone who takes the key out of the program, who then opens the next versions too, nor one who
captures what the game draws and plays. A script run (`--exec`) can still print an asset's properties. It
is not copy protection: the folder still runs wherever it is copied.

## The file

| Offset | Size | Holds |
|---|---|---|
| 0 | 4 | `OPAK` |
| 4 | 2 | The format's version, 1. A higher one is refused |
| 6 | 2 | Flags. Bit 0: encrypted |
| 8 | 8 | Where the index starts |
| 16 | 8 | The index's size: it ends the file |
| 24 | 4 | The number of files |
| 28 | 12 | The index's nonce |
| 40 | 32 | HMAC-SHA256 of the 40 bytes above and the index as stored |
| 72 | | The files' bytes, sorted by path, then the index |

For each file the index has its path (2 bytes of length, then the text), offset, stored size, size (8
bytes each), codec (1 byte; 0: as it is), nonce (12) and the SHA-256 of its stored bytes (32). Numbers are
little endian. The encryption is ChaCha20.

The index's signature is checked when the game starts, each file's hash when it is read. The same files
always make the same pak, byte for byte, so a build that changed nothing changes nothing and a store's
update stays small.

## How it is built

`Core/Pak` is the format: `Pak::Build` writes one, `Pak::PakFile` reads one. `GamePak` (`Resources/Pak`)
says which files go in. `IContentFiles` (`Application/Services`) is the app service every content read
goes through, over the disk or a pak. `CMake/OpaaxGame.cmake` runs the tool in a ship build.
[Architecture.md](Architecture.md#one-pak-for-a-shipped-games-content) says why.

In CTest: `TestWorld.Pak` packs TestWorld and compares every file with its source. In a ship build,
`TestWorld.ShippedContent` exports the game and checks what is in the folder, each licence included, and `TestWorld.ShippedRun`
plays it from there, checks that it wrote nothing, and that a damaged pak stops it.

Not there yet: compression, conversion to faster formats, patch paks, loose files over a pak for mods.
