# =============================================================================
# opaax_add_game(<Name>)
#
# Declares a game project from the standard layout of the calling folder:
#
#   <Name>.opaaxproj                  project file (startup level, ...)
#   Assets/  Configs/                 content
#   Save.key                          what its saves are protected with (CMake/MakeSaveKey.cmake); optional
#   Source/<Name>/                    game module      -> static library <Name>Module
#   Source/<Name>Runtime/             runtime host     -> executable <Name>
#   Editor/Source/<Name>Editor/       editor host      -> executable <Name>Editor (editor builds only)
#
# The library of each online store whose SDK was found goes beside the game (CMake/OpaaxOnline.cmake).
# Ship builds (OPAAX_DEV_BUILD=OFF) copy the project and engine content next to the executable and
# declare install rules, so `cmake --install <build> --component <Name> --prefix <dir>` produces a
# folder that runs on another machine:
#
#   <Name>(.exe)                      the game
#   <Name>_Data/                      <Name>.opaaxproj, Assets/, Configs/
#   Engine/Assets/                    engine content
#
# The game's tests are declared after it: opaax_add_game_tests, opaax_add_game_feature_tests.
#
# With tests on, CTest also runs <Name>.AssetPaths: no asset path written in the game's code
# (CMake/CheckAssetPaths.cmake). ASSET_PATHS_ALLOWED lists the folders it skips, relative to the
# game's folder (test fixtures):
#
#   opaax_add_game(TestWorld ASSET_PATHS_ALLOWED Source/TestWorld/Probes)
#
# and <Name>.ContentReads: the game's code reads its content through ContentIO, as a shipped game must
# (CMake/CheckContentReads.cmake). CONTENT_READS_ALLOWED lists the files that read something else with
# FileIO (a file of the player's), relative to the game's folder.
# =============================================================================
function(opaax_add_game InName)
    cmake_parse_arguments(PARSE_ARGV 1 lArg "" "" "ASSET_PATHS_ALLOWED;CONTENT_READS_ALLOWED")
    set(lRoot "${CMAKE_CURRENT_SOURCE_DIR}")

    if(NOT EXISTS "${lRoot}/${InName}.opaaxproj")
        message(FATAL_ERROR "opaax_add_game(${InName}): ${lRoot}/${InName}.opaaxproj not found.")
    endif()

    # --- Game module -----------------------------------------------------------------------------
    file(GLOB_RECURSE lModuleSources CONFIGURE_DEPENDS
        "${lRoot}/Source/${InName}/*.cpp"
        "${lRoot}/Source/${InName}/*.h"
        "${lRoot}/Source/${InName}/*.hpp")

    add_library(${InName}Module STATIC ${lModuleSources})
    opaax_configure_target(${InName}Module)
    target_link_libraries(${InName}Module PUBLIC OpaaxEngine)
    target_include_directories(${InName}Module PUBLIC "${lRoot}/Source/${InName}")

    # A type that registers itself in its header (OPAAX_REGISTER_*) must be compiled somewhere,
    # even when no .cpp uses it (a component only placed in maps). This generated file includes
    # every header of the module, so each one also has to compile on its own.
    _opaax_generate_module_types(${InName} "${lRoot}/Source/${InName}")
    _opaax_generate_save_key(${InName} "${lRoot}/Save.key")

    # --- Runtime executable ----------------------------------------------------------------------
    file(GLOB_RECURSE lRuntimeSources CONFIGURE_DEPENDS
        "${lRoot}/Source/${InName}Runtime/*.cpp"
        "${lRoot}/Source/${InName}Runtime/*.h")

    add_executable(${InName} ${lRuntimeSources})
    opaax_configure_target(${InName})
    # Linked whole: the module's types register themselves from files nothing else references.
    target_link_libraries(${InName} PRIVATE "$<LINK_LIBRARY:WHOLE_ARCHIVE,${InName}Module>")
    target_include_directories(${InName} PRIVATE "${lRoot}/Source/${InName}Runtime")
    # F5 boots straight in: no splash screens (Docs/Splash.md). Remove the argument to see them.
    set_target_properties(${InName} PROPERTIES
        VS_DEBUGGER_WORKING_DIRECTORY "$<TARGET_FILE_DIR:${InName}>"
        VS_DEBUGGER_COMMAND_ARGUMENTS "--nosplash")

    # A store's library beside the game, installed with it in a ship build.
    if(OPAAX_DEV_BUILD)
        opaax_deploy_online_runtimes(${InName} FALSE)
    else()
        opaax_deploy_online_runtimes(${InName} TRUE)
    endif()

    if(NOT OPAAX_DEV_BUILD)
        # A shipped game opens no console window on Windows.
        if(WIN32)
            set_target_properties(${InName} PROPERTIES WIN32_EXECUTABLE ON)
            if(MSVC)
                target_link_options(${InName} PRIVATE /ENTRY:mainCRTStartup)
            endif()
        endif()

        _opaax_deploy_game_content(${InName} "${lRoot}")
        _opaax_install_game(${InName} "${lRoot}")
    endif()

    # --- Editor executable -----------------------------------------------------------------------
    if(OPAAX_EDITOR_SUPPORT AND EXISTS "${lRoot}/Editor/Source/${InName}Editor")
        file(GLOB_RECURSE lEditorSources CONFIGURE_DEPENDS
            "${lRoot}/Editor/Source/${InName}Editor/*.cpp"
            "${lRoot}/Editor/Source/${InName}Editor/*.h")

        add_executable(${InName}Editor ${lEditorSources})
        opaax_configure_target(${InName}Editor)
        target_link_libraries(${InName}Editor PRIVATE OpaaxEditorLib "$<LINK_LIBRARY:WHOLE_ARCHIVE,${InName}Module>")
        target_include_directories(${InName}Editor PRIVATE "${lRoot}/Editor/Source/${InName}Editor")
        set_target_properties(${InName}Editor PROPERTIES
            VS_DEBUGGER_WORKING_DIRECTORY "$<TARGET_FILE_DIR:${InName}Editor>")
    endif()

    # --- Checks on the code ------------------------------------------------------------------------
    if(OPAAX_BUILD_TESTS)
        # Comma-separated: a semicolon would split the command.
        string(REPLACE ";" "," lAllowed "${lArg_ASSET_PATHS_ALLOWED}")
        add_test(NAME ${InName}.AssetPaths
                 COMMAND ${CMAKE_COMMAND} "-DOPAAX_ROOT=${lRoot}" "-DOPAAX_SCAN_DIRS=Source,Editor/Source"
                         "-DOPAAX_ALLOWED=${lAllowed}"
                         -P "${CMAKE_CURRENT_FUNCTION_LIST_DIR}/CheckAssetPaths.cmake")

        string(REPLACE ";" "," lAllowed "${lArg_CONTENT_READS_ALLOWED}")
        add_test(NAME ${InName}.ContentReads
                 COMMAND ${CMAKE_COMMAND} "-DOPAAX_ROOT=${lRoot}" "-DOPAAX_SCAN_DIRS=Source"
                         "-DOPAAX_ALLOWED=${lAllowed}"
                         -P "${CMAKE_CURRENT_FUNCTION_LIST_DIR}/CheckContentReads.cmake")
    endif()
endfunction()

# =============================================================================
# opaax_add_game_tests(<Name> <sources...>)
#
# The game's unit tests: one executable, <Name>Tests, of doctest cases from the sources (relative to
# the calling folder, listed so that a new suite is a deliberate edit). It links the game module
# whole, as the game does, so every type the module registers is there. Registered in CTest as
# <Name>Tests; built with OPAAX_BUILD_TESTS.
# =============================================================================
function(opaax_add_game_tests InName)
    if(NOT OPAAX_BUILD_TESTS)
        return()
    endif()
    if(NOT TARGET ${InName}Module)
        message(FATAL_ERROR "opaax_add_game_tests(${InName}): declare the game first, with opaax_add_game(${InName}).")
    endif()
    if(NOT ARGN)
        message(FATAL_ERROR "opaax_add_game_tests(${InName}): no test sources given.")
    endif()

    add_executable(${InName}Tests ${ARGN})
    opaax_configure_target(${InName}Tests)
    target_link_libraries(${InName}Tests PRIVATE OpaaxTestMain "$<LINK_LIBRARY:WHOLE_ARCHIVE,${InName}Module>")

    add_test(NAME ${InName}Tests COMMAND ${InName}Tests)
endfunction()

# =============================================================================
# opaax_add_game_feature_tests(<Name> <dir>)
#
# A CTest test per automation script <dir>/*.json (relative to the calling folder), named
# <Name>.<Script>: the game's runtime plays it (--exec) and fails when a check fails
# (Docs/Automation.md), or when a resource or a GPU texture is still held at quit (a "Leak at"
# line). The answers and screenshots go to <build>/<Name>Results, and the saves the scripts make
# to <build>/<Name>Results/User (--user-dir), never the project's own. They run on the
# fake online store (--online fake), never a real one, even where one is installed. They open a
# window, so they need a display: labelled "feature" (`ctest -LE feature` leaves them out). Built
# with OPAAX_BUILD_TESTS. The scripts of <dir>/Dev run only in a dev build (they use dev-only
# commands, like time.scale), those of <dir>/Ship only in a ship build.
# =============================================================================
function(opaax_add_game_feature_tests InName InDir)
    if(NOT OPAAX_BUILD_TESTS)
        return()
    endif()
    if(NOT TARGET ${InName})
        message(FATAL_ERROR "opaax_add_game_feature_tests(${InName}): declare the game first, with opaax_add_game(${InName}).")
    endif()

    get_filename_component(lDir "${InDir}" ABSOLUTE BASE_DIR "${CMAKE_CURRENT_SOURCE_DIR}")
    file(GLOB lScripts CONFIGURE_DEPENDS "${lDir}/*.json")
    if(OPAAX_DEV_BUILD)
        file(GLOB lKindScripts CONFIGURE_DEPENDS "${lDir}/Dev/*.json")
    else()
        file(GLOB lKindScripts CONFIGURE_DEPENDS "${lDir}/Ship/*.json")
    endif()
    list(APPEND lScripts ${lKindScripts})
    list(FILTER lScripts EXCLUDE REGEX "[.]out[.]json$")   # answers a run wrote beside its script

    set(lResults "${CMAKE_BINARY_DIR}/${InName}Results")
    file(MAKE_DIRECTORY "${lResults}")

    foreach(lScript IN LISTS lScripts)
        get_filename_component(lFeature "${lScript}" NAME_WE)
        add_test(NAME ${InName}.${lFeature}
                 COMMAND ${InName} --exec "${lScript}" --exec-out "${lResults}/${lFeature}.out.json"
                                   --user-dir "${lResults}/User" --online fake
                 WORKING_DIRECTORY "${lResults}")
        set_tests_properties(${InName}.${lFeature} PROPERTIES LABELS feature TIMEOUT 120
                             FAIL_REGULAR_EXPRESSION "Leak at flush;Leak at device end")
    endforeach()
endfunction()

# Writes <Name>ModuleTypes.cpp, which includes every header of the module, and adds it to the module.
# Rewritten only when the header list changes, so it does not trigger rebuilds.
function(_opaax_generate_module_types InName InModuleDir)
    file(GLOB_RECURSE lHeaders CONFIGURE_DEPENDS "${InModuleDir}/*.h" "${InModuleDir}/*.hpp")
    list(SORT lHeaders)

    set(lContent "// Generated by opaax_add_game. Includes every header of the ${InName} module so the types\n")
    string(APPEND lContent "// they register with OPAAX_REGISTER_* macros are always linked. Do not edit.\n")
    foreach(lHeader ${lHeaders})
        file(RELATIVE_PATH lRelative "${InModuleDir}" "${lHeader}")
        string(APPEND lContent "#include \"${lRelative}\"\n")
    endforeach()

    set(lFile "${CMAKE_CURRENT_BINARY_DIR}/${InName}ModuleTypes.cpp")
    set(lPrevious "")
    if(EXISTS "${lFile}")
        file(READ "${lFile}" lPrevious)
    endif()
    if(NOT lPrevious STREQUAL lContent)
        file(WRITE "${lFile}" "${lContent}")
    endif()

    target_sources(${InName}Module PRIVATE "${lFile}")
endfunction()

# Writes <Name>SaveKey.cpp, which gives the game the key of its Save.key (Save/SaveKey.h), and adds it
# to the module. The key is cut in two halves whose xor gives it back. Save.key is 64 hex digits; lines
# starting with # are comments. Without the file the game's saves are plain text.
function(_opaax_generate_save_key InName InKeyFile)
    # Added, changed or removed: configured again.
    file(GLOB lKeyFile CONFIGURE_DEPENDS "${InKeyFile}")
    if(NOT lKeyFile)
        if(NOT OPAAX_DEV_BUILD)
            message(WARNING "[Opaax] ${InName} has no Save.key: a player can edit its saves. "
                            "cmake -DGAME=<game folder> -P CMake/MakeSaveKey.cmake makes one (Docs/Saving.md).")
        endif()
        return()
    endif()
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${InKeyFile}")

    file(STRINGS "${InKeyFile}" lKey REGEX "^[^#]")
    string(STRIP "${lKey}" lKey)
    string(LENGTH "${lKey}" lLength)
    if(NOT lLength EQUAL 64 OR NOT lKey MATCHES "^[0-9a-fA-F]+$")
        message(FATAL_ERROR "${InKeyFile} does not hold a save key: 64 hex digits on one line.")
    endif()

    string(SHA256 lMask "${lKey}.mask")
    set(lFirst "")
    set(lSecond "")
    foreach(lByte RANGE 31)
        math(EXPR lAt "${lByte} * 2")
        string(SUBSTRING "${lKey}" ${lAt} 2 lKeyByte)
        string(SUBSTRING "${lMask}" ${lAt} 2 lMaskByte)
        math(EXPR lMixed "0x${lKeyByte} ^ 0x${lMaskByte}")
        string(APPEND lFirst "${lMixed}, ")
        string(APPEND lSecond "0x${lMaskByte}, ")
    endforeach()

    set(lContent "// Generated by opaax_add_game from ${InName}'s Save.key. Do not edit, do not commit.\n")
    string(APPEND lContent "#include \"Save/SaveKey.h\"\n\nnamespace\n{\n")
    string(APPEND lContent "    const Opaax::SaveProtection::GameKey FIRST{ ${lFirst}};\n")
    string(APPEND lContent "    const Opaax::SaveProtection::GameKey SECOND{ ${lSecond}};\n\n")
    string(APPEND lContent "    const Opaax::SaveKey::Registration REGISTRATION(FIRST, SECOND);\n}\n")

    set(lFile "${CMAKE_CURRENT_BINARY_DIR}/${InName}SaveKey.cpp")
    file(CONFIGURE OUTPUT "${lFile}" CONTENT "${lContent}" @ONLY)   # rewritten only when it changes
    target_sources(${InName}Module PRIVATE "${lFile}")
endfunction()

# Copies the project and the engine content next to the executable after each build. The project
# goes in <Name>_Data (see SHIPPED_PROJECT_DIR_SUFFIX in IPaths.h): on Linux and macOS the
# executable has no extension, so a <Name> folder would collide with it.
function(_opaax_deploy_game_content InName InRoot)
    set(lProjectDest "$<TARGET_FILE_DIR:${InName}>/${InName}_Data")

    add_custom_command(TARGET ${InName} POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E make_directory "${lProjectDest}"
        COMMAND ${CMAKE_COMMAND} -E copy_if_different "${InRoot}/${InName}.opaaxproj" "${lProjectDest}/"
        COMMENT "Deploying ${InName} project file")

    # An empty folder is not tracked by git, so a fresh clone may lack one.
    foreach(lDir Assets Configs)
        if(EXISTS "${InRoot}/${lDir}")
            add_custom_command(TARGET ${InName} POST_BUILD
                COMMAND ${CMAKE_COMMAND} -E copy_directory "${InRoot}/${lDir}" "${lProjectDest}/${lDir}"
                COMMENT "Deploying ${InName} ${lDir}")
        endif()
    endforeach()

    add_custom_command(TARGET ${InName} POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_directory "${OPAAX_ENGINE_ASSETS_DIR}" "$<TARGET_FILE_DIR:${InName}>/Engine/Assets"
        COMMENT "Deploying engine content for ${InName}")
endfunction()

# Install rules used by the export: one install component per game.
function(_opaax_install_game InName InRoot)
    install(TARGETS ${InName} RUNTIME DESTINATION . COMPONENT ${InName})
    install(FILES "${InRoot}/${InName}.opaaxproj" DESTINATION ${InName}_Data COMPONENT ${InName})

    foreach(lDir Assets Configs)
        if(EXISTS "${InRoot}/${lDir}")
            install(DIRECTORY "${InRoot}/${lDir}" DESTINATION ${InName}_Data COMPONENT ${InName})
        endif()
    endforeach()

    install(DIRECTORY "${OPAAX_ENGINE_ASSETS_DIR}/" DESTINATION Engine/Assets COMPONENT ${InName})
endfunction()
