# The TestWorld game: module, runtime and editor executables (see CMake/OpaaxGame.cmake).
# One level per engine feature, each checked by a script in Tests/ (Docs/Automation.md).
# Probes are test fixtures: they name the test levels' assets directly.
opaax_add_game(TestWorld ASSET_PATHS_ALLOWED Source/TestWorld/Probes)

# A test per script: the runtime plays the feature's level and checks it, writing its answers and
# screenshot in <build>/TestWorldResults. They draw, so they need a display: labelled "feature"
# (CI runs them on a virtual screen; `ctest -LE feature` leaves them out).
opaax_add_game_feature_tests(TestWorld Tests)

# A dev build's saves are plain text: the ship script that checks the protected ones runs here too, with
# them asked for, in a player's folder of its own.
if(OPAAX_BUILD_TESTS AND OPAAX_DEV_BUILD)
    set(TESTWORLD_PROTECTED_RESULTS "${CMAKE_BINARY_DIR}/TestWorldResults")
    add_test(NAME TestWorld.SavesProtected
             COMMAND TestWorld --exec "${CMAKE_CURRENT_SOURCE_DIR}/Tests/Ship/SavesProtected.json"
                               --exec-out "${TESTWORLD_PROTECTED_RESULTS}/SavesProtected.out.json"
                               --user-dir "${TESTWORLD_PROTECTED_RESULTS}/UserProtected" --online fake
                               --protect-saves
             WORKING_DIRECTORY "${TESTWORLD_PROTECTED_RESULTS}")
    set_tests_properties(TestWorld.SavesProtected PROPERTIES LABELS feature TIMEOUT 120
                         FAIL_REGULAR_EXPRESSION "Leak at flush;Leak at device end")
endif()

# Its pak: made twice the same, whole, and holding exactly the game's and the engine's files.
if(OPAAX_BUILD_TESTS)
    add_test(NAME TestWorld.Pak
             COMMAND "${CMAKE_COMMAND}" -DPACK=ON "-DTOOL=$<TARGET_FILE:OpaaxPak>"
                     "-DPAK=${CMAKE_BINARY_DIR}/TestWorldPak/Game.pak" "-DWORK=${CMAKE_BINARY_DIR}/TestWorldPak/Extracted"
                     "-DPROJECT=${CMAKE_CURRENT_SOURCE_DIR}" "-DENGINE=${OPAAX_ENGINE_ASSETS_DIR}"
                     "-DKEY=${CMAKE_CURRENT_SOURCE_DIR}/Save.key" "-DSKIP=${OPAAX_PAK_SKIPPED}"
                     -P "${OPAAX_CMAKE_DIR}/CheckPak.cmake")
    set_tests_properties(TestWorld.Pak PROPERTIES TIMEOUT 120)
endif()

# The game as a player gets it: exported, its folder and its pak checked, then played from there.
if(OPAAX_BUILD_TESTS AND NOT OPAAX_DEV_BUILD)
    set(TESTWORLD_SHIPPED "${CMAKE_BINARY_DIR}/TestWorldShipped")
    add_test(NAME TestWorld.ShippedContent
             COMMAND "${CMAKE_COMMAND}" -DSTEP=Content -DGAME=TestWorld "-DDEST=${TESTWORLD_SHIPPED}/Export"
                     "-DBUILD=${CMAKE_BINARY_DIR}" -DCONFIG=$<CONFIG> "-DTOOL=$<TARGET_FILE:OpaaxPak>"
                     "-DPROJECT=${CMAKE_CURRENT_SOURCE_DIR}" "-DENGINE=${OPAAX_ENGINE_ASSETS_DIR}"
                     "-DKEY=${CMAKE_CURRENT_SOURCE_DIR}/Save.key" "-DSKIP=${OPAAX_PAK_SKIPPED}"
                     "-DWORK=${TESTWORLD_SHIPPED}/Extracted"
                     -P "${OPAAX_CMAKE_DIR}/CheckShippedGame.cmake")
    set_tests_properties(TestWorld.ShippedContent PROPERTIES TIMEOUT 120 FIXTURES_SETUP TestWorldExport)

    add_test(NAME TestWorld.ShippedRun
             COMMAND "${CMAKE_COMMAND}" -DSTEP=Run -DGAME=TestWorld "-DDEST=${TESTWORLD_SHIPPED}/Export"
                     "-DSCRIPT=${CMAKE_CURRENT_SOURCE_DIR}/Tests/Ship/PackedContent.json" "-DRESULTS=${CMAKE_BINARY_DIR}/TestWorldResults"
                     -P "${OPAAX_CMAKE_DIR}/CheckShippedGame.cmake")
    set_tests_properties(TestWorld.ShippedRun PROPERTIES LABELS feature TIMEOUT 120 FIXTURES_REQUIRED TestWorldExport)
endif()

# Quits while a painted texture is still held (released only when its world ends): no error at all in
# the log, a GL one included, to the very end.
if(TEST TestWorld.PaintTextureQuit)
    set_tests_properties(TestWorld.PaintTextureQuit PROPERTIES
                         FAIL_REGULAR_EXPRESSION "Leak at flush;Leak at device end;\\] \\[(error|critical)\\]")
endif()

# The editor driven by a script (EditorTests/*.json), when this build has the editor.
if(OPAAX_BUILD_TESTS AND TARGET TestWorldEditor)
    file(GLOB TESTWORLD_EDITOR_SCRIPTS CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/EditorTests/*.json")
    list(FILTER TESTWORLD_EDITOR_SCRIPTS EXCLUDE REGEX "[.]out[.]json$")
    set(TESTWORLD_RESULTS "${CMAKE_BINARY_DIR}/TestWorldResults")

    # The files the editor tests write (Assets/Scratch) are removed first: each run makes them anew.
    add_test(NAME TestWorldEditor.ClearScratch
             COMMAND "${CMAKE_COMMAND}" -E rm -rf "${CMAKE_CURRENT_SOURCE_DIR}/Assets/Scratch")
    set_tests_properties(TestWorldEditor.ClearScratch PROPERTIES LABELS feature FIXTURES_SETUP TestWorldScratch)

    foreach(TESTWORLD_SCRIPT IN LISTS TESTWORLD_EDITOR_SCRIPTS)
        get_filename_component(TESTWORLD_FEATURE "${TESTWORLD_SCRIPT}" NAME_WE)
        add_test(NAME TestWorldEditor.${TESTWORLD_FEATURE}
                 COMMAND TestWorldEditor --exec "${TESTWORLD_SCRIPT}"
                                         --exec-out "${TESTWORLD_RESULTS}/Editor${TESTWORLD_FEATURE}.out.json"
                 WORKING_DIRECTORY "${TESTWORLD_RESULTS}")
        set_tests_properties(TestWorldEditor.${TESTWORLD_FEATURE} PROPERTIES LABELS feature TIMEOUT 180
                             FIXTURES_REQUIRED TestWorldScratch
                             FAIL_REGULAR_EXPRESSION "Leak at flush;Leak at device end")
    endforeach()

    # Closing a window must not leave the frame drawing a texture it released.
    if(TEST TestWorldEditor.AssetWindowClose)
        set_tests_properties(TestWorldEditor.AssetWindowClose PROPERTIES
                             FAIL_REGULAR_EXPRESSION "Leak at flush;Leak at device end;\\[OpenGL\\] error")
    endif()
endif()
