# Lessons

What working on this repository taught, kept short so the next session starts from it.

## Tools and shell

- Every change reaches main through its branch and a PR the user merges. Never push or
  fast-forward main, even when a request says "pushed to main": push the branch, open the PR.

- The file-writing tools turn a `\uXXXX` sequence (four hex digits) into its character. A file that
  must keep such an escape (a C++ `u8` literal in the UTF-8 tests) is edited around it: match or
  cut by a nearby line, never by the escaped text.
- MSVC's "compiler is out of heap space" (C1060) during `build.bat` is memory pressure, not the code:
  build again before changing anything.
- Run `build.bat` from the PowerShell tool as `& .\build.bat fast OpaaxTests` (with
  `$env:OPAAX_NO_PAUSE = '1'`): `cmd /c build.bat` from either shell answers "not recognized".
- A Python edit script with `'''` strings breaks the Bash tool's heredoc ("unexpected EOF"), and a
  heredoc eats backslashes (a C++ `"\n"` in the script lands as a line break): write edit scripts with
  the Write tool into the scratchpad and run them with `python -I <file>`.
- `TestWorld --exec <script>` writes its answers beside the script unless `--exec-out` says where: by
  hand, give `--exec-out` (and run from `TestWorldResults`), or `TestWorld/Tests` gets an `.out.json`.
  Screenshots and traces go to the working directory: from PowerShell, `Push-Location` into
  `build/debug-editor/TestWorldResults` first, or they land in the repo root.
- A probe that moves something back and forth on alternate frames cancels out over an even number of
  frames: at 120 Hz every step sees it unmoved. Move it one way and let the step reset it.
- Vsync does not hold back this machine's test runs (an unpaced Following runs at about 3000 frames a
  second): pace anything that depends on timing (`time.pace`, `--frame-pacing`).
- CI cancels a branch's running workflow when a newer commit is pushed: push the last commit, then
  watch that run (`Scratch/tools/ci_watch.py <sha>`).
- A full build once hung on one `cl.exe` (log stopped, CPU flat for minutes): stop the build's
  processes and `mspdbsrv.exe`, then build again in the background.
- No Clang compiler is installed, but Visual Studio's `clang-tidy` is Clang's front end: with a Ninja
  compile db (`Scratch/clangcheck/configure.bat`), `Scratch/clangcheck/run_tidy.py` compiles every own
  file as Clang does in about two minutes, and reproduced the macOS CI errors exactly. Run it before
  pushing; ImGui's `static_assert` errors there are clang-cl noise. When `Scratch/clangcheck` is gone,
  one file still compiles with `clang-tidy --checks=-*,misc-unused-alias-decls
  --extra-arg-before=--driver-mode=cl --extra-arg=-I<repo>/<dir>... --extra-arg=/std:c++20 <file> --`
  (includes as `--extra-arg=-I` with forward slashes: `/I` after `--` is not read). No output is a pass.
  From Git Bash write every flag with a dash (`-std:c++20`, `-EHsc`, `-DOPAAX_DEV_BUILD=1`): Bash
  turns `/flags` into paths, and the errors ("exceptions disabled", `OPAAX_DEV_BUILD`) look like code
  bugs. The defines and includes are in the target's `.vcxproj` (editor: `Editor/Vendors/imgui`).
  Add `--extra-arg=--target=x86_64-pc-windows-msvc`: clang-cl's default is 32-bit, and every file
  then stops on `EngineAPI.h`'s "32-bit Windows is not supported".
- `build.bat test` builds `OpaaxTests` only: after an engine change the feature tests run on the
  games built before it (a new command answers "unknown command"). Run `build.bat` first, then
  `build.bat test`.
- A feature test that waits for a job (a PNG written on a worker) waits in game time
  (`world.wait`), not frames: an unpaced test run does thousands of frames a second.
- A failed CI job's log needs admin rights through the API, but its annotations (the compiler errors)
  are public: `api.github.com/repos/Opaax/OpaaxEngine/check-runs/<job id>/annotations`.
- From the PowerShell tool (5.1), `git commit -F -` fed by a here-string gets nothing on stdin: the
  text lands as a pathspec and the commit fails. Write the message to `Scratch/` with the Write tool
  and `git commit -F Scratch\commit_msg.txt`.
- Bash calls sent together share one shell: the `cd` of one moved the other, whose `cmake -S . -B build`
  then configured a CMake tree in the repository's `build/` itself. Give CMake absolute `-S` and `-B`
  paths, and never count on a `cd` when calls run side by side.
- A script in a game's `Tests/` (or `Tests/Ship`, `Tests/Dev`) is the CTest test `<Game>.<Script>`: an
  `add_test` of that name in its CMakeLists.txt fails the configure, and for a ship script only in the
  release preset. Look for the name in both before adding one.
- Ask before running any `.bat`. While a build or the tests run, the source tree stays as it is: the next
  change is drafted in a copy and compiled there with Visual Studio 2022's `clang-tidy` (the 2019 one
  stops on the current headers), which finds most errors before the next build.

## Code

- A `TUnorderedMap` or `TUnorderedSet` keyed by `OpaaxString` needs `Core/Hash/OpaaxHash.h`; without it the
  errors are inside `<xhash>`.

- nlohmann 3.12's `NLOHMANN_DEFINE_TYPE_*` macros write templated friends: they compile where the
  type is saved, not where it is defined. A break check that moves a declaration below such a struct
  proves nothing; disable the code under test instead.

- A header shared by the tests stays minimal: what it includes reaches every suite under
  `using namespace Opaax` (TestTempDir.h pulled `Clock` in and clashed with a test's `Clock`). Put
  the body in a source file.
- When a standard header leaves a widely included header (as `<filesystem>` left `OpaaxTypes.h`), the
  full build on Windows proves little: GCC and Clang include less transitively, so wait for CI.
- A CMake script that reads source lines must set aside `;`, `[`, `]` and `\` before splitting the
  text into a list, or the line numbers drift (`CMake/CheckStdUse.cmake`).
- A `TAssetRef<T>` field is visited through `T::StaticClass()`: wherever the owner registers or draws
  its properties, `T` must be complete (the editor's NativeComponentDrawers.cpp needed the asset
  headers of the components it draws).
- `/Engine/...` is an absolute path on Linux and macOS: test the engine mount before `IsAbsolute`.
- Clang refuses `const T x;` when T or one of its members has a defaulted default constructor and an
  anonymous union with an uninitialized member; MSVC and GCC accept it. OpaaxString had one, so every
  type holding a string was caught: its constructor is written out (`constexpr OpaaxString() noexcept {}`).
- A test that a module's type is registered proves nothing about linking the module whole when the
  test includes the type's header: a registration in a header runs in the test's own file. Check from
  a file that does not include it; linked plainly, that check fails.

## Running the games

- A game run with `--exec` writes a screenshot's relative path into its working directory: run it from
  `build/debug-editor/TestWorldResults`, as CTest does, or a run from the repository root leaves PNGs there.
- A map written by hand (Python's `json`) re-serializes differently (floats as typed, not as the engine
  writes them; entities in another order than their guids'), and the editor warns on open. Resave it
  once: `level.open`, then `level.save` with `all`.

## Looking at the editor

- The editor's layout is local (`TestWorld/Editor/Save/imgui.ini`) and can hide a panel in a
  screenshot. For a check, copy it aside, give the run a small layout of its own, and put the user's
  file back afterwards.
- A window restored from that layout draws on its second frame: `frames.wait` before a screenshot.
- The UI Canvas panel can sit in its own OS window in the local layout (`ViewportPos` in imgui.ini):
  `editor.panel` shows it, but a screenshot of the main window misses it. For a check, give the run a
  `Pos`/`Size` inside the main window and put the user's file back afterwards.
- Automation cannot click inside a window. A custom asset editor's selected view is checked with a
  local build that starts with a selection, then reverted.
- An automation step checking a `PostEditChange` fix-up must end on values that differ from the
  file: a fix-up that gives back the file's own values leaves the asset clean (`unsaved` false).
- A path compared across frame rates needs a run that is the same from step 0: a value set by a
  request after `level.play` lands a step apart at 60 and 144 Hz. Put it in the level instead.
- A copied map keeps the original's `mapId`: its entities (`ownerMap` renamed) are then dropped on
  load. Give it its own id. And resave a map only with an editor built after a new field: an older
  one drops what it does not know.
- Asset windows never showed in a screenshot of the editor, whatever their size (multi-viewport
  ImGui). A window that draws a picture (a material's preview) is checked by reading its framebuffer
  back (`asset.preview`, `png` to look at it), not by a screenshot.
- Writing C++ or JSON through a bash heredoc or a Python string still turns `\n` into a real line
  break: three times on sprite-shaders, twice more on the file operations. Any edit whose text holds
  a backslash goes through Edit or Write, never a heredoc, or keep the snippet in a file read as is.
- MSVC's preprocessor misreads a raw string holding `\"` inside a macro argument (`CHECK(R"(...)")`):
  "illegal escape sequence". Put the raw string in a local, then check the local.
