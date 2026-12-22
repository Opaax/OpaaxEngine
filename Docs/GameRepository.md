# A game in its own repository

A game can live in a repository of its own, with the engine as a git submodule: the game keeps its
history, issues and CI, and takes a new engine when it chooses to. The engine's repository holds its
own games the same way (Sandbox, TestWorld), so the rest of these docs applies as it is.

## Layout

```
MyGame/                          the game repository: the top-level CMake project, the workspace
  CMakeLists.txt                 adds the engine, then each game
  CMakePresets.json              the engine's presets: debug-editor, debug, release
  External/OpaaxEngine/          the engine, a git submodule
  MyGame/                        the game, as MakeOpaax makes it (QuickStart.md)
    MyGame.opaaxproj
    Save.key                     what its saves (Saving.md) and its pak (Packaging.md) are protected with: keep the repository private
    Licenses/                    the licences of what the game brings itself, optional (Packaging.md)
    Assets/  Configs/  Source/  Editor/  Tests/
```

A workspace holds one folder per game. A dev build finds a game at
`<workspace>/<Game>/<Game>.opaaxproj`, and the engine's content in the engine's own folder, wherever
the workspace keeps it; `app.info` answers both.

## Create it

```
git init MyGame
cd MyGame
git submodule add https://github.com/Opaax/OpaaxEngine.git External/OpaaxEngine
git submodule update --init --recursive
External\OpaaxEngine\MakeOpaax MyGame .
```

`MakeOpaax <Name> <Folder>` (`./MakeOpaax.sh` on Linux and macOS) creates the game in
`<Folder>/<Name>` and adds it to `<Folder>/CMakeLists.txt`. A folder without a `CMakeLists.txt` yet
gets one that adds the engine by its path from the folder, with the presets and a `.gitignore`
(`OpaaxCreator/Workspace` in the engine); a file already there is kept. A second game is another
`MakeOpaax` with the same folder. Give the folder every time: without one, the game goes into the
engine's own checkout.

A game made before `Save.key` existed gets one with
`cmake -DGAME=MyGame -P External/OpaaxEngine/CMake/MakeSaveKey.cmake`, before its first release
([Saving.md](Saving.md#the-games-key)).

The two files, written by hand:

```cmake
cmake_minimum_required(VERSION 3.24)
project(MyGame LANGUAGES C CXX)
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
enable_testing()
add_subdirectory(External/OpaaxEngine OpaaxEngine)
add_subdirectory(MyGame)
```

```json
{ "version": 4, "include": [ "External/OpaaxEngine/CMakePresets.json" ] }
```

## Build, run, test

```
cmake --preset debug-editor
cmake --build build/debug-editor --config Debug
ctest --test-dir build/debug-editor -C Debug
```

The editor is `build/debug-editor/bin/Debug/MyGameEditor` (`bin/` without Visual Studio). `release`
is the ship build; **File > Export Game...** works as in the engine's repository. What is built: the
engine, its editor and the repository's games. The engine's own games and unit tests are left out:

| Option | In a game repository | Builds |
|---|---|---|
| `OPAAX_BUILD_SAMPLES` | OFF | Sandbox, TestWorld |
| `OPAAX_BUILD_ENGINE_TESTS` | OFF | OpaaxTests and the standard library check |
| `OPAAX_BUILD_TESTS` | ON | the tests, the games' included |

The first two are on when the engine is the top-level project. Turn them on
(`cmake --preset debug-editor -DOPAAX_BUILD_ENGINE_TESTS=ON`) to check the engine itself from the
game's repository; OpaaxTests then writes its run's files in `OpaaxTests/` at the top of the
repository, which the `.gitignore` MakeOpaax writes leaves out.

## A store's SDK

A store's SDK (Steamworks) is never committed, to the game's repository or the engine's: its
agreement forbids publishing it ([Online.md](Online.md#steam)). Keep it outside both and point the
build at it, once per machine:

```
set STEAMWORKS_SDK=D:\SDKs\steamworks_sdk
cmake --preset debug-editor
```

or `-DOPAAX_STEAMWORKS_SDK=<folder>` on the configure line. The engine's own folder for it,
`External/OpaaxEngine/Engine/Vendors/steamworks/sdk`, works too: the engine's `.gitignore` leaves it out
and configuring stops if it is tracked there. A game repository that keeps it in its own tree
git-ignores it itself; nothing checks that. Without the SDK (CI, a teammate who has none) the games
build without Steam and play offline. With it, the build copies `steam_api64.dll` beside each game
and a `release` build installs it there.

## Tests

A game made by MakeOpaax has both kinds, declared after the game in its `CMakeLists.txt`:

```cmake
opaax_add_game(MyGame)

opaax_add_game_tests(MyGame
    Tests/Unit/MyGameTests.cpp
    Tests/Unit/ScoreTests.cpp)

opaax_add_game_feature_tests(MyGame Tests)
```

- `opaax_add_game_tests(<Name> <sources...>)`: doctest cases in one executable, `<Name>Tests`, which
  links the game module whole as the game does, so every type the module registers is there. CTest
  runs it as `<Name>Tests`. How to write them: [Engine/Tests/README.md](../Engine/Tests/README.md).
- `opaax_add_game_feature_tests(<Name> <dir>)`: a test per script `<dir>/*.json`, named
  `<Name>.<Script>`: the game's runtime plays it and checks it with `expect.*`
  ([Automation.md](Automation.md)). The answers and screenshots go to `build/<preset>/<Name>Results`.
  They open a window, so they are labelled `feature` (`ctest -LE feature` leaves them out). The
  scripts of `<dir>/Dev` run only in a dev build (they use dev-only commands, like `time.scale`),
  those of `<dir>/Ship` only in a ship build.
- `opaax_add_game(<Name>)` itself adds `<Name>.AssetPaths`: no asset path written in the game's code
  (`Source/`, `Editor/Source/`). The paths go in data, a `TAssetRef` property of a config, an asset or
  a component, so the editor can rewrite them when a file moves
  ([AssetFormats.md](AssetFormats.md#referencing-assets)). Folders of test fixtures are skipped with
  `opaax_add_game(<Name> ASSET_PATHS_ALLOWED <folder>...)`.

## Continuous integration

The engine's CI helpers work from a game repository:

| Helper | Does |
|---|---|
| `External/OpaaxEngine/.github/scripts/report_errors.py <log>` | A build log's compiler and linker errors as annotations |
| `External/OpaaxEngine/.github/problem-matchers/doctest.json` | Failed doctest checks as annotations |
| `External/OpaaxEngine/.github/scripts/report_feature_failures.py <build> <game folder>` | Each failed request of the feature tests (the scripts of `<game folder>/Tests`) as an annotation |

A workflow (`.github/workflows/build.yml`) that builds and tests the game on Windows and Linux; the
feature tests need a screen, a virtual one on Linux. The engine's own CI runs the same steps on a
game repository that MakeOpaax makes (its `game-repository` job).

It runs only when started (`gh workflow run build.yml --ref <branch>`, or the Actions tab): a
private repository pays for its minutes, and a Windows or macOS minute costs several Linux ones.

```yaml
name: build
on: workflow_dispatch

jobs:
  build:
    strategy:
      fail-fast: false
      matrix:
        os: [windows-latest, ubuntu-24.04]
    runs-on: ${{ matrix.os }}
    defaults:
      run:
        shell: bash
    steps:
      - uses: actions/checkout@v5
        with:
          submodules: recursive

      - name: Linux packages
        if: runner.os == 'Linux'
        run: |
          sudo apt-get update
          sudo apt-get install -y --no-install-recommends \
            libx11-dev libxrandr-dev libxinerama-dev libxcursor-dev libxi-dev libxext-dev \
            libwayland-dev libwayland-bin wayland-protocols libxkbcommon-dev \
            libgl1-mesa-dev xvfb libgl1-mesa-dri

      - name: Configure
        run: cmake --preset debug-editor 2>&1 | tee configure.log

      # MSVC compiles a project's files in parallel already; elsewhere the job count is given.
      - name: Build
        run: |
          if [ "$RUNNER_OS" = "Windows" ]; then JOBS=""; else JOBS="--parallel 4"; fi
          cmake --build build/debug-editor --config Debug $JOBS 2>&1 | tee build.log

      - name: Report errors
        if: failure()
        run: |
          python3 External/OpaaxEngine/.github/scripts/report_errors.py configure.log || python External/OpaaxEngine/.github/scripts/report_errors.py configure.log
          python3 External/OpaaxEngine/.github/scripts/report_errors.py build.log || python External/OpaaxEngine/.github/scripts/report_errors.py build.log

      - name: Unit tests
        run: |
          echo "::add-matcher::External/OpaaxEngine/.github/problem-matchers/doctest.json"
          ctest --test-dir build/debug-editor -C Debug --output-on-failure -LE feature

      - name: Feature tests
        if: runner.os == 'Linux'
        run: xvfb-run -a -s "-screen 0 1280x720x24" ctest --test-dir build/debug-editor -C Debug -L feature --output-on-failure

      - name: Report feature failures
        if: runner.os == 'Linux' && failure()
        run: python3 External/OpaaxEngine/.github/scripts/report_feature_failures.py build/debug-editor MyGame
```

## A new engine

```
cd External/OpaaxEngine
git fetch
git checkout <tag or commit>
cd ../..
git add External/OpaaxEngine
git commit -m "Engine: <tag or commit>"
```

Then build again. Asset files of a format the new engine no longer loads are converted by starting
the game's editor once with `--upgrade-assets` ([Objects.md](Objects.md)).
