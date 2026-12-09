# =============================================================================
# CheckAssetPaths — no asset path written in code (AGENTS.md, Docs/AssetFormats.md).
#   A path in code is invisible to the editor: renaming or moving the file breaks it at run time.
#   Code takes the path from data instead (a TAssetRef property of a config, an asset or a
#   component), which the editor rewrites when the file moves.
#   Lists every string literal ending in an asset extension as file:line: text; fails when there is
#   one. Comments are not read.
#
#   Parameters (-D):
#     OPAAX_ROOT                  folder the paths below are relative to (default: the engine's)
#     OPAAX_SCAN_DIRS             folders scanned, comma-separated (default: Engine/Source)
#     OPAAX_ALLOWED               files or folders skipped, comma-separated (default: none)
#     OPAAX_ALLOW_ENGINE_MOUNT    ON: "/Engine/..." literals are allowed (the engine's own content)
#
#   CTest runs it for the engine (AssetPaths) and for each game opaax_add_game declares
#   (<Name>.AssetPaths). By hand: cmake -P CMake/CheckAssetPaths.cmake
#   or, for a game: cmake -DOPAAX_ROOT=<game folder> -DOPAAX_SCAN_DIRS=Source -P CMake/CheckAssetPaths.cmake
# =============================================================================
cmake_minimum_required(VERSION 3.20)

if(NOT OPAAX_ROOT)
    get_filename_component(OPAAX_ROOT "${CMAKE_CURRENT_LIST_DIR}/.." ABSOLUTE)
    if(NOT DEFINED OPAAX_ALLOW_ENGINE_MOUNT)
        set(OPAAX_ALLOW_ENGINE_MOUNT ON)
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

# The extensions of the files an asset can be read from (OPAAX_ASSET_SOURCE and the asset formats).
set(lExtensions "opaaxasset|opaaxlevel|opaaxmap|opaaxprefab|opaaxui|png|jpg|jpeg|tga|bmp|wav|mp3|flac|ttf|otf|glsl")

# A literal holding a file name: at least one name character before the extension, so an extension
# alone (".png") or a filter ("*.png") is not a path.
set(lLiteral "\"[^\"]*[a-z0-9_]\\.(${lExtensions})\"")

set(lFiles "")
foreach(lDir IN LISTS lScanDirs)
    if(NOT IS_DIRECTORY "${OPAAX_ROOT}/${lDir}")
        continue()
    endif()
    file(GLOB_RECURSE lFound RELATIVE "${OPAAX_ROOT}"
         "${OPAAX_ROOT}/${lDir}/*.h" "${OPAAX_ROOT}/${lDir}/*.hpp"
         "${OPAAX_ROOT}/${lDir}/*.inl" "${OPAAX_ROOT}/${lDir}/*.cpp")
    list(APPEND lFiles ${lFound})
endforeach()
list(FILTER lFiles EXCLUDE REGEX "(^|/)(Vendors|build|Scratch|Save)/")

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

    # One list item per line: what a CMake list reads specially is set aside first, and put back
    # in a line that is reported.
    file(READ "${OPAAX_ROOT}/${lFile}" lText)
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

        string(TOLOWER "${lCode}" lCode)
        string(REGEX MATCHALL "${lLiteral}" lMatches "${lCode}")

        set(bFound FALSE)
        foreach(lMatch IN LISTS lMatches)
            if(OPAAX_ALLOW_ENGINE_MOUNT AND lMatch MATCHES "^\"/engine/")
                continue()
            endif()
            set(bFound TRUE)
        endforeach()

        if(bFound)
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
    message(FATAL_ERROR "${lCount} asset path(s) written in code under ${OPAAX_ROOT}. Take the path from "
                        "data instead: a TAssetRef property of a config, an asset or a component (see "
                        "Docs/AssetFormats.md, Referencing assets). The editor rewrites paths in data when a "
                        "file is renamed or moved; it cannot rewrite code.")
endif()

message(STATUS "No asset path in code in ${lScanned} files under ${OPAAX_ROOT}.")
