# =============================================================================
# CheckPak — a game's pak holds exactly the files it is made from (Docs/Packaging.md): it is whole, what
#   is extracted from it is the game's and the engine's files byte for byte, none is missing and none is
#   added, and an encrypted one shows no file name.
#
#   Parameters (-D):
#     TOOL       the OpaaxPak program
#     PAK        the pak; with PACK=ON it is made first
#     PROJECT    the game's folder
#     ENGINE     the engine's Assets folder
#     KEY        the game's Save.key, when it has one
#     SKIP       the files left out of the pak, as OpaaxPak's --skip takes them
#     WORK       a folder of this check's own, emptied first: what is extracted goes there
# =============================================================================
cmake_minimum_required(VERSION 3.24)

foreach(lNeeded TOOL PAK PROJECT ENGINE WORK)
    if(NOT ${lNeeded})
        message(FATAL_ERROR "CheckPak: -D${lNeeded}=... is missing.")
    endif()
endforeach()

set(lKey "")
if(KEY)
    set(lKey --key "${KEY}")
endif()

function(run_tool)
    execute_process(COMMAND "${TOOL}" ${ARGN} RESULT_VARIABLE lResult OUTPUT_VARIABLE lOutput ERROR_VARIABLE lOutput)
    if(NOT lResult EQUAL 0)
        message(FATAL_ERROR "OpaaxPak ${ARGV0} failed (${lResult}): ${lOutput}")
    endif()
endfunction()

if(PACK)
    run_tool(pack "${PAK}" --project "${PROJECT}" --engine "${ENGINE}" --skip "${SKIP}" ${lKey})

    # Made again, it is the same to the byte.
    file(SHA256 "${PAK}" lFirst)
    file(REMOVE "${PAK}")
    run_tool(pack "${PAK}" --project "${PROJECT}" --engine "${ENGINE}" --skip "${SKIP}" ${lKey})
    file(SHA256 "${PAK}" lSecond)
    if(NOT lFirst STREQUAL lSecond)
        message(FATAL_ERROR "The same files made two different paks.")
    endif()
endif()

run_tool(verify "${PAK}" ${lKey})

file(REMOVE_RECURSE "${WORK}")
run_tool(extract "${PAK}" "${WORK}" ${lKey})

# Every file that should be there, as "<path in the pak>|<source file>".
set(lExpected "")
file(GLOB lProjectFile "${PROJECT}/*.opaaxproj")
get_filename_component(lName "${lProjectFile}" NAME)
list(APPEND lExpected "Project/${lName}|${lProjectFile}")
foreach(lDir Assets Configs)
    file(GLOB_RECURSE lFiles RELATIVE "${PROJECT}" "${PROJECT}/${lDir}/*")
    foreach(lFile IN LISTS lFiles)
        list(APPEND lExpected "Project/${lFile}|${PROJECT}/${lFile}")
    endforeach()
endforeach()
file(GLOB_RECURSE lFiles RELATIVE "${ENGINE}" "${ENGINE}/*")
foreach(lFile IN LISTS lFiles)
    list(APPEND lExpected "Engine/Assets/${lFile}|${ENGINE}/${lFile}")
endforeach()

string(REPLACE "," ";" lSkipped "${SKIP}")
set(lCount 0)
foreach(lPair IN LISTS lExpected)
    string(REPLACE "|" ";" lPair "${lPair}")
    list(GET lPair 0 lPakPath)
    list(GET lPair 1 lSource)

    string(REGEX REPLACE "^Project/" "" lProjectPath "${lPakPath}")
    if(lPakPath MATCHES "/[.]" OR lProjectPath IN_LIST lSkipped)
        if(EXISTS "${WORK}/${lPakPath}")
            message(FATAL_ERROR "${lPakPath} should not be in the pak.")
        endif()
        continue()
    endif()

    if(NOT EXISTS "${WORK}/${lPakPath}")
        message(FATAL_ERROR "${lPakPath} is missing from the pak.")
    endif()
    file(SHA256 "${lSource}" lWanted)
    file(SHA256 "${WORK}/${lPakPath}" lGot)
    if(NOT lWanted STREQUAL lGot)
        message(FATAL_ERROR "${lPakPath} is not the same in the pak.")
    endif()
    math(EXPR lCount "${lCount} + 1")
endforeach()

file(GLOB_RECURSE lExtracted RELATIVE "${WORK}" "${WORK}/*")
list(LENGTH lExtracted lExtractedCount)
if(NOT lExtractedCount EQUAL lCount)
    message(FATAL_ERROR "The pak holds ${lExtractedCount} files, ${lCount} were expected.")
endif()

if(KEY)
    file(STRINGS "${PAK}" lReadable REGEX "opaaxasset|opaaxmap|opaaxproj|Project/|Engine/")
    if(lReadable)
        message(FATAL_ERROR "File names can be read in the encrypted pak: ${lReadable}")
    endif()
endif()

message(STATUS "${PAK}: ${lCount} files, each the same as its source.")
