# =============================================================================
# MakeSaveKey — gives a game the key its saves are protected with (Docs/Saving.md): writes
#   <game folder>/Save.key, 32 bytes from the system's random generator. Never replaces one: every
#   save written with the old key would be lost.
#
#   cmake -DGAME=<game folder> -P CMake/MakeSaveKey.cmake
#
# MakeOpaax does it for a new game.
# =============================================================================
cmake_minimum_required(VERSION 3.20)

if(NOT GAME)
    message(FATAL_ERROR "Give the game's folder: cmake -DGAME=<game folder> -P CMake/MakeSaveKey.cmake")
endif()
get_filename_component(lGame "${GAME}" ABSOLUTE)

file(GLOB lProjects "${lGame}/*.opaaxproj")
if(NOT lProjects)
    message(FATAL_ERROR "'${lGame}' is not a game's folder: it has no .opaaxproj.")
endif()

set(lFile "${lGame}/Save.key")
if(EXISTS "${lFile}")
    message(FATAL_ERROR "'${lFile}' exists: a new key would make every save written with it unreadable.")
endif()

if(CMAKE_HOST_WIN32)
    execute_process(
        COMMAND powershell -NoProfile -NonInteractive -Command
                "$b = New-Object byte[] 32; [Security.Cryptography.RandomNumberGenerator]::Create().GetBytes($b); -join ($b | ForEach-Object { $_.ToString('x2') })"
        OUTPUT_VARIABLE lKey OUTPUT_STRIP_TRAILING_WHITESPACE RESULT_VARIABLE lResult)
else()
    execute_process(COMMAND od -An -tx1 -N32 /dev/urandom OUTPUT_VARIABLE lKey RESULT_VARIABLE lResult)
    string(REGEX REPLACE "[ \t\r\n]" "" lKey "${lKey}")
endif()

string(LENGTH "${lKey}" lLength)
if(NOT lResult EQUAL 0 OR NOT lLength EQUAL 64 OR NOT lKey MATCHES "^[0-9a-f]+$")
    message(FATAL_ERROR "The system gave no random bytes (${lResult}).")
endif()

file(WRITE "${lFile}"
"# The key this game's saves are encrypted and signed with (the engine's Docs/Saving.md).
# Keep it in the game's private repository. Lost or changed, every player's save is unreadable.
${lKey}
")
message(STATUS "Wrote ${lFile}. Commit it, and never change it once players have saves.")
