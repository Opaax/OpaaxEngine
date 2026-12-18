# =============================================================================
# CheckContentReads — every file a game ships is read through ContentIO (Docs/Objects.md).
#   FileIO reads the disk: in a shipped game the content is not there as loose files, so such a read
#   works in a dev build and finds nothing for a player. Lists every FileIO::Read... as file:line: text,
#   outside the files that read something else on purpose; fails when there is one. Comments are not
#   read.
#
#   Parameters (-D):
#     OPAAX_ROOT        folder the paths below are relative to (default: the engine's)
#     OPAAX_SCAN_DIRS   folders scanned, comma-separated (default: Engine/Source)
#     OPAAX_ALLOWED     files or folders skipped, comma-separated (default, for the engine: below)
#
#   CTest runs it for the engine (ContentReads) and for each game opaax_add_game declares
#   (<Name>.ContentReads). By hand: cmake -P CMake/CheckContentReads.cmake
# =============================================================================
cmake_minimum_required(VERSION 3.20)

if(NOT OPAAX_ROOT)
    get_filename_component(OPAAX_ROOT "${CMAKE_CURRENT_LIST_DIR}/.." ABSOLUTE)
    if(NOT DEFINED OPAAX_ALLOWED)
        string(CONCAT OPAAX_ALLOWED
            # The readers themselves.
            "Engine/Source/Core/IO/,"
            "Engine/Source/Application/Services/IContentFiles.cpp,"
            # A pak itself, and the files one is made from.
            "Engine/Source/Core/Pak/PakFile.cpp,"
            "Engine/Source/Resources/Pak/GamePak.cpp,"
            # The player's files.
            "Engine/Source/Application/Services/ISaveStorage.cpp,"
            "Engine/Source/Save/SaveFileDecoder.cpp,"
            "Engine/Source/Automation/SaveAutomationCommands.cpp,"
            "Engine/Source/DevConsole/DevConsoleSubsystem.cpp,"
            # A script's.
            "Engine/Source/Automation/AutomationTransports.cpp,"
            # What rewrites the source files, in a dev build.
            "Engine/Source/Engine/Config/ConfigKeyMoves.cpp,"
            "Engine/Source/Resources/Asset/AssetMigration.cpp,"
            "Engine/Source/Resources/Asset/AssetReferences.cpp")
    endif()
endif()
# A relative root is the caller's working folder's.
get_filename_component(OPAAX_ROOT "${OPAAX_ROOT}" ABSOLUTE)
if(NOT OPAAX_SCAN_DIRS)
    set(OPAAX_SCAN_DIRS "Engine/Source")
endif()

# Comma-separated on the command line: a semicolon would split the CTest command.
string(REPLACE "," ";" lScanDirs "${OPAAX_SCAN_DIRS}")
string(REPLACE "," ";" lAllowed "${OPAAX_ALLOWED}")

set(lFiles "")
foreach(lDir IN LISTS lScanDirs)
    file(GLOB_RECURSE lFound RELATIVE "${OPAAX_ROOT}"
         "${OPAAX_ROOT}/${lDir}/*.h" "${OPAAX_ROOT}/${lDir}/*.hpp"
         "${OPAAX_ROOT}/${lDir}/*.inl" "${OPAAX_ROOT}/${lDir}/*.cpp")
    list(APPEND lFiles ${lFound})
endforeach()

set(lReport "")
set(lCount 0)
set(lScanned 0)
foreach(lFile IN LISTS lFiles)
    set(bSkipped FALSE)
    foreach(lPrefix IN LISTS lAllowed)
        string(FIND "${lFile}" "${lPrefix}" lAt)
        if(lAt EQUAL 0)
            set(bSkipped TRUE)
            break()
        endif()
    endforeach()
    if(bSkipped)
        continue()
    endif()
    math(EXPR lScanned "${lScanned} + 1")

    file(READ "${OPAAX_ROOT}/${lFile}" lText)
    if(NOT lText MATCHES "FileIO::Read")
        continue()
    endif()

    # One list item per line: what a CMake list reads specially is set aside first, and put back
    # in a line that is reported.
    string(REPLACE "\\" "<bs>" lText "${lText}")
    string(REPLACE ";" "<sc>" lText "${lText}")
    string(REPLACE "[" "<lb>" lText "${lText}")
    string(REPLACE "]" "<rb>" lText "${lText}")
    string(REPLACE "\r" "" lText "${lText}")
    string(REPLACE "\n" ";" lLines "${lText}")

    set(lNumber 0)
    set(bInComment FALSE)
    foreach(lLine IN LISTS lLines)
        math(EXPR lNumber "${lNumber} + 1")

        # What a comment says is not code: block comments, then line comments.
        set(lCode "${lLine}")
        if(bInComment)
            string(FIND "${lCode}" "*/" lEnd)
            if(lEnd EQUAL -1)
                continue()
            endif()
            math(EXPR lEnd "${lEnd} + 2")
            string(SUBSTRING "${lCode}" ${lEnd} -1 lCode)
            set(bInComment FALSE)
        endif()
        string(REGEX REPLACE "/\\*.*\\*/" "" lCode "${lCode}")
        string(FIND "${lCode}" "/*" lStart)
        if(NOT lStart EQUAL -1)
            string(SUBSTRING "${lCode}" 0 ${lStart} lCode)
            set(bInComment TRUE)
        endif()
        string(REGEX REPLACE "//.*$" "" lCode "${lCode}")

        if(lCode MATCHES "FileIO::Read")
            string(STRIP "${lLine}" lShown)
            string(REPLACE "<bs>" "\\" lShown "${lShown}")
            string(REPLACE "<sc>" ";" lShown "${lShown}")
            string(REPLACE "<lb>" "[" lShown "${lShown}")
            string(REPLACE "<rb>" "]" lShown "${lShown}")
            string(APPEND lReport "${lFile}:${lNumber}: ${lShown}\n")
            math(EXPR lCount "${lCount} + 1")
        endif()
    endforeach()
endforeach()

if(lCount GREATER 0)
    message("${lReport}")
    message(FATAL_ERROR "${lCount} read(s) of the disk under ${OPAAX_ROOT}. Read the game's content with ContentIO "
                        "(Application/Services/ContentIO.h), same calls: a shipped game has no loose files. A "
                        "file that is not content (the player's) is allowed by name: CONTENT_READS_ALLOWED of "
                        "opaax_add_game, or the list in CMake/CheckContentReads.cmake for the engine.")
endif()

message(STATUS "Every content read goes through ContentIO in ${lScanned} files under ${OPAAX_ROOT}.")
