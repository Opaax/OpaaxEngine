# =============================================================================
# CheckShippedGame — a game as a player gets it (Docs/Packaging.md). Two steps, each a CTest test:
#
#   STEP=Content   exports the game into DEST and checks that it is the program, its pak, a store's
#                  library and the licences, nothing else; then the pak itself (CheckPak).
#   STEP=Run       plays SCRIPT in that export, then checks the game wrote nothing where it is
#                  installed, and that a copy with a damaged pak stops and says why. It opens a window.
#
#   Parameters (-D): GAME, DEST, and for Content: BUILD, CONFIG and CheckPak's TOOL, PROJECT, ENGINE, KEY,
#   SKIP, WORK; for Run: SCRIPT, RESULTS (the answers and the player's folder go there).
# =============================================================================
cmake_minimum_required(VERSION 3.24)

# The files of the export with their hashes, as one text.
function(describe_export OutText)
    file(GLOB_RECURSE lFiles RELATIVE "${DEST}" "${DEST}/*")
    list(SORT lFiles)
    set(lText "")
    foreach(lFile IN LISTS lFiles)
        file(SHA256 "${DEST}/${lFile}" lHash)
        string(APPEND lText "${lFile} ${lHash}\n")
    endforeach()
    set(${OutText} "${lText}" PARENT_SCOPE)
endfunction()

# The export's Licenses folder is the engine's licences and the game's Licenses folder, byte for byte.
function(check_licenses)
    include("${CMAKE_CURRENT_FUNCTION_LIST_DIR}/OpaaxLicenses.cmake")

    # Every file that should be there, as "<path in Licenses>|<source file>".
    set(lExpected "")
    foreach(lNotice IN LISTS OPAAX_ENGINE_NOTICES)
        string(REPLACE "|" "|${ENGINE}/../" lNotice "${lNotice}")
        list(APPEND lExpected "Engine/${lNotice}")
    endforeach()
    file(GLOB_RECURSE lFiles RELATIVE "${PROJECT}/Licenses" "${PROJECT}/Licenses/*")
    foreach(lFile IN LISTS lFiles)
        if(NOT "/${lFile}" MATCHES "/[.]")
            list(APPEND lExpected "Game/${lFile}|${PROJECT}/Licenses/${lFile}")
        endif()
    endforeach()

    # By name, whatever the list says: every game ships the engine's font.
    if(NOT EXISTS "${DEST}/Licenses/Engine/Roboto-OFL.txt")
        message(FATAL_ERROR "The export has no Licenses/Engine/Roboto-OFL.txt, the licence of the engine's font.")
    endif()

    file(GLOB_RECURSE lExported RELATIVE "${DEST}/Licenses" "${DEST}/Licenses/*")
    foreach(lPair IN LISTS lExpected)
        string(REPLACE "|" ";" lPair "${lPair}")
        list(GET lPair 0 lFile)
        list(GET lPair 1 lSource)
        if(NOT EXISTS "${DEST}/Licenses/${lFile}")
            message(FATAL_ERROR "Licenses/${lFile} is missing from the export.")
        endif()
        file(SHA256 "${lSource}" lWanted)
        file(SHA256 "${DEST}/Licenses/${lFile}" lGot)
        if(NOT lWanted STREQUAL lGot)
            message(FATAL_ERROR "Licenses/${lFile} is not the same as its source '${lSource}'.")
        endif()
        list(REMOVE_ITEM lExported "${lFile}")
    endforeach()
    if(lExported)
        message(FATAL_ERROR "The export's Licenses folder holds files that come from nowhere: ${lExported}")
    endif()
endfunction()

if(STEP STREQUAL "Content")
    file(REMOVE_RECURSE "${DEST}")
    execute_process(COMMAND "${CMAKE_COMMAND}" --install "${BUILD}" --config "${CONFIG}" --component "${GAME}" --prefix "${DEST}"
                    RESULT_VARIABLE lResult OUTPUT_VARIABLE lOutput ERROR_VARIABLE lOutput)
    if(NOT lResult EQUAL 0)
        message(FATAL_ERROR "The export failed (${lResult}): ${lOutput}")
    endif()

    file(GLOB_RECURSE lFiles RELATIVE "${DEST}" "${DEST}/*")
    foreach(lFile IN LISTS lFiles)
        if(NOT lFile MATCHES "^${GAME}([.]exe)?$" AND NOT lFile STREQUAL "${GAME}_Data/Game.pak"
           AND NOT lFile MATCHES "^[^/]+[.](dll|so|dylib)$" AND NOT lFile MATCHES "^Licenses/")
            message(FATAL_ERROR "The export holds '${lFile}', which a player should not get.")
        endif()
    endforeach()

    check_licenses()

    set(PAK "${DEST}/${GAME}_Data/Game.pak")
    set(PACK OFF)
    include("${CMAKE_CURRENT_LIST_DIR}/CheckPak.cmake")
elseif(STEP STREQUAL "Run")
    describe_export(lBefore)

    file(GLOB lProgram "${DEST}/${GAME}" "${DEST}/${GAME}.exe")
    if(NOT lProgram)
        message(FATAL_ERROR "No export in '${DEST}': the Content step makes it.")
    endif()
    execute_process(COMMAND "${lProgram}" --exec "${SCRIPT}" --exec-out "${RESULTS}/${GAME}Shipped.out.json"
                            --user-dir "${RESULTS}/UserShipped" --online fake
                    WORKING_DIRECTORY "${RESULTS}" RESULT_VARIABLE lResult OUTPUT_VARIABLE lOutput ERROR_VARIABLE lOutput)
    if(NOT lResult EQUAL 0)
        message(FATAL_ERROR "The shipped game failed (${lResult}): ${lOutput}")
    endif()

    describe_export(lAfter)
    if(NOT lBefore STREQUAL lAfter)
        message(FATAL_ERROR "The game changed the folder it is installed in.\nBefore:\n${lBefore}\nAfter:\n${lAfter}")
    endif()

    # The same export with its pak damaged: the game says so and stops, it does not start on nothing.
    file(REMOVE_RECURSE "${DEST}Damaged")
    file(COPY "${DEST}/" DESTINATION "${DEST}Damaged")
    file(APPEND "${DEST}Damaged/${GAME}_Data/Game.pak" "x")
    get_filename_component(lProgramName "${lProgram}" NAME)
    execute_process(COMMAND "${DEST}Damaged/${lProgramName}" --exec "${SCRIPT}" --exec-out "${RESULTS}/${GAME}Damaged.out.json"
                            --user-dir "${RESULTS}/UserDamaged" --online fake
                    WORKING_DIRECTORY "${RESULTS}" TIMEOUT 30 RESULT_VARIABLE lResult OUTPUT_QUIET ERROR_QUIET)
    if(NOT lResult EQUAL 1)
        message(FATAL_ERROR "With a damaged pak the game ended with '${lResult}', not 1.")
    endif()
    file(STRINGS "${RESULTS}/UserDamaged/Log/OpaaxEngine.log" lWhy REGEX "The game cannot start.*Game[.]pak")
    if(NOT lWhy)
        message(FATAL_ERROR "With a damaged pak the log does not say why the game stopped.")
    endif()

    message(STATUS "${GAME} ran from its export, wrote nothing there, and stops on a damaged pak.")
else()
    message(FATAL_ERROR "CheckShippedGame: STEP is Content or Run.")
endif()
