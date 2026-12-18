# =============================================================================
# CheckShippedGame — a game as a player gets it (Docs/Packaging.md). Two steps, each a CTest test:
#
#   STEP=Content   exports the game into DEST and checks that it is the program, its pak and a store's
#                  library, nothing else; then the pak itself (CheckPak).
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
           AND NOT lFile MATCHES "^[^/]+[.](dll|so|dylib)$")
            message(FATAL_ERROR "The export holds '${lFile}', which a player should not get.")
        endif()
    endforeach()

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
