# =============================================================================
# OpaaxTestMain — doctest and its main(), which every test executable links: OpaaxTests and the
# games' (opaax_add_game_tests).
# =============================================================================
add_library(OpaaxTestMain STATIC Main.cpp)
opaax_configure_target(OpaaxTestMain)

target_link_libraries(OpaaxTestMain PUBLIC OpaaxEngine)
target_include_directories(OpaaxTestMain PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/../Vendors/doctest)

# doctest includes the real standard headers instead of forward-declaring std types
# (recent MSVC rejects re-declaring standard templates).
target_compile_definitions(OpaaxTestMain PUBLIC DOCTEST_CONFIG_USE_STD_HEADERS)

# =============================================================================
# OpaaxTests — the engine's unit tests (doctest). Links the engine library like a game does.
# One folder per engine module. Sources are listed explicitly, so adding a suite is a
# deliberate edit. Left out of a game repository's build (OPAAX_BUILD_ENGINE_TESTS).
# =============================================================================
if(NOT OPAAX_BUILD_ENGINE_TESTS)
    return()
endif()

set(OPAAX_TEST_SOURCES
    SmokeTest.cpp
    LegacyAssetFile.cpp
    TestTempDir.cpp

    # Achievements
    Achievements/AchievementRulesTests.cpp
    Achievements/AchievementSchemaTests.cpp
    Achievements/AchievementStorePageTests.cpp
    Achievements/AchievementSubsystemTests.cpp

    # Audio
    Audio/AudioBankTests.cpp
    Audio/AudioClipDefTests.cpp
    Audio/AudioMixerTests.cpp
    Audio/AudioTests.cpp

    # Automation
    Automation/AutomationTests.cpp
    Automation/CursorAutomationTests.cpp
    Automation/InputAutomationTests.cpp
    Automation/SaveAutomationTests.cpp

    # Commands
    Commands/CommandRegistryTests.cpp
    Commands/CommandTextTests.cpp

    # DevConsole
    DevConsole/DevConsoleCompletionTests.cpp
    DevConsole/DevConsoleHistoryTests.cpp
    DevConsole/DevConsoleLineEditTests.cpp
    DevConsole/DevConsoleOutputTests.cpp
    DevConsole/DevConsoleTests.cpp

    # Core
    Core/AlgoTests.cpp
    Core/BuildInfoTests.cpp
    Core/ColorTests.cpp
    Core/Crypto/CryptoTests.cpp
    Core/CStringTests.cpp
    Core/GuidTests.cpp
    Core/Image/ImageSampleTests.cpp
    Core/Image/PngWriterTests.cpp
    Core/IO/FileIOTests.cpp
    Core/IO/FileSystemTests.cpp
    Core/Pak/GamePakTests.cpp
    Core/Pak/PakTests.cpp
    Core/Log/LogHistoryTests.cpp
    Core/Log/LoggerTests.cpp
    Core/Maths/Affine2DTests.cpp
    Core/Maths/AngleTests.cpp
    Core/Maths/Bounds2DTests.cpp
    Core/Maths/EasingTests.cpp
    Core/Maths/MarginTests.cpp
    Core/Maths/MathsTests.cpp
    Core/Maths/RandomStreamTests.cpp
    Core/PathStringTests.cpp
    Core/Profiling/StatsTests.cpp
    Core/Reflection/EnumTests.cpp
    Core/Reflection/PropertyJsonTests.cpp
    Core/Reflection/PropertyTests.cpp
    Core/Reflection/PropertyVisitorTests.cpp
    Core/StdInteropTests.cpp
    Core/StringIDTests.cpp
    Core/StringTests.cpp
    Core/StringViewTests.cpp
    Core/TagContainerTests.cpp
    Core/TagRegistryTests.cpp
    Core/TagTests.cpp
    Core/DateTimeFormatTests.cpp
    Core/TokenTextTests.cpp
    Core/TimeTests.cpp
    Core/TypesTests.cpp
    Core/TypeTraitsTests.cpp
    Core/UniqueNameTests.cpp

    # Application services and platform
    Application/AppServiceLocatorTests.cpp
    Application/CommandLineTests.cpp
    Application/CrashHandlerTests.cpp
    Application/DynamicLibraryTests.cpp
    Application/ContentFilesPakTests.cpp
    Application/ContentFilesTests.cpp
    Application/FileSystemTests.cpp
    Application/IConfigSystemTests.cpp
    Application/IJobSystemTests.cpp
    Application/IProjectManagerTests.cpp
    Application/ISaveStorageTests.cpp
    Application/IUserSettingsTests.cpp
    Application/IWindowManagerTests.cpp
    Application/OpaaxApplicationBootTests.cpp
    Application/PathsTests.cpp
    Application/ProcessTests.cpp
    Application/Utf8PathTests.cpp
    Platform/CursorTypesTests.cpp
    Platform/DxgiPresentRulesTests.cpp

    # Engine
    Engine/AutoRegistrationTests.cpp
    Engine/ConfigLayerTests.cpp
    Engine/EngineConfigDataTests.cpp
    Engine/EngineEventsTests.cpp
    Engine/EngineQuitOrderTests.cpp
    Engine/FrameClockTests.cpp
    Engine/FrameLimiterTests.cpp
    Engine/FramePacerTests.cpp
    Engine/FrameTimingTests.cpp
    Engine/ConfigKeyMovesTests.cpp
    Engine/GameInstanceTests.cpp
    Engine/ModuleRegistrarTests.cpp

    # Object
    Object/ObjectClassRegistryTests.cpp
    Object/ObjectTests.cpp
    Object/OwnedObjectTests.cpp

    # Particles
    Particles/ParticleSimulationTests.cpp
    Particles/ParticleSubsystemTests.cpp
    Online/FakeOnlineBackendTests.cpp
    Online/OnlineAutomationTests.cpp
    Online/OnlineBackendChoiceTests.cpp
    Online/OnlineLeaderboardRulesTests.cpp
    Online/OnlineScreenshotsTests.cpp
    Online/OnlineServicesTests.cpp
    Online/OnlineSubsystemTests.cpp
    Online/SteamRulesTests.cpp
    Screenshots/ScreenshotFilesTests.cpp
    Screenshots/ScreenshotSubsystemTests.cpp

    # Resources
    Resources/AssetMigrationTests.cpp
    Resources/AssetReferencesTests.cpp
    Resources/AssetSourceTests.cpp
    Resources/RuntimeAssetTests.cpp
    Resources/AssetTests.cpp
    Resources/ResourceFormatRegistryTests.cpp
    Resources/ResourceSystemTests.cpp

    # Save
    Save/ProtectedSaveStorageTests.cpp
    Save/SaveGameFileTests.cpp
    Save/SaveGameSubsystemTests.cpp
    Save/SaveProtectionTests.cpp

    # World
    World/BehaviourRuntimeTests.cpp
    World/BehaviourStorageTests.cpp
    World/ComponentIdentityTests.cpp
    World/ComponentRegistryTests.cpp
    World/EntityCloneTests.cpp
    World/EntityHierarchyTests.cpp
    World/EntityRefTests.cpp
    World/EntityQueryTests.cpp
    World/HardReferencesTests.cpp
    World/LevelFileTests.cpp
    World/LevelTests.cpp
    World/MapFileTests.cpp
    World/MapJsonTests.cpp
    World/MapRestoreTests.cpp
    World/MapSnapshotTests.cpp
    World/PrefabNestingTests.cpp
    World/PrefabOverrideTests.cpp
    World/PrefabTests.cpp
    World/TransformInterpolationTests.cpp
    World/TypeNameStabilityTests.cpp
    World/WorldCloneTests.cpp
    World/WorldEntityTests.cpp
    World/WorldEventsTests.cpp
    World/WorldModeTests.cpp
    World/WorldObjectTests.cpp
    # Two TUs on purpose: they check "one tag per type", not "one tag per TU".
    World/WorldSubsystemIdentityTests.cpp
    World/WorldSubsystemIdentityTU2.cpp
    World/WorldSubsystemTests.cpp
    World/WorldTickGateTests.cpp

    # Input
    Input/GamepadTests.cpp
    Input/InputAssetTests.cpp
    Input/InputDeviceTests.cpp
    Input/InputManagerTests.cpp
    Input/InputMappingGroupsTests.cpp
    Input/InputMappingTests.cpp
    Input/InputPromptTests.cpp
    Input/InputRebindingTests.cpp

    # Animation
    Animation/AnimationTests.cpp

    # Movement
    Movement/MoverAssetTests.cpp
    Movement/MoverModeTests.cpp

    # Physics (no GL context needed)
    Physics/ColliderDebugSubsystemTests.cpp
    Physics/PhysicsEventTests.cpp
    Physics/PhysicsMotionTests.cpp
    Physics/PhysicsQueryTests.cpp
    Physics/PhysicsSeamTests.cpp
    Physics/PhysicsSubsystemTests.cpp

    # RHI
    RHI/BindGroupLayoutTests.cpp
    RHI/TextureSamplingTests.cpp
    RHI/BlendStateTests.cpp
    RHI/GLSLPortTests.cpp
    RHI/OpenGLDebugTests.cpp
    RHI/GraphicsContextTests.cpp
    RHI/RHIDeviceLifetimeTests.cpp

    # Renderer (the parts that need no GL context)
    Renderer/BatchPlanTests.cpp
    Renderer/RuntimeTextureTests.cpp
    Renderer/FrameCaptureTests.cpp
    Renderer/TexturePaintTests.cpp
    Renderer/CameraBlendTests.cpp
    Renderer/CameraDirectorTests.cpp
    Renderer/CameraShakeTests.cpp
    Renderer/CameraInterpolationTests.cpp
    Renderer/CameraResolveTests.cpp
    Renderer/CameraRigTests.cpp
    Renderer/CameraTraceTests.cpp
    Renderer/CameraViewTests.cpp
    Renderer/DebugDrawTests.cpp
    Renderer/EngineShaderTests.cpp
    Renderer/EnvironmentTests.cpp
    Renderer/FontTests.cpp
    Renderer/Lighting2DTests.cpp
    Renderer/Material2DTests.cpp
    Renderer/MaterialShaderCacheTests.cpp
    Renderer/RenderTargetCacheTests.cpp
    Renderer/RenderTargetTests.cpp
    Renderer/SceneTargetPlanTests.cpp
    Renderer/ShaderParamsTests.cpp
    Renderer/SliceGeometryTests.cpp
    Renderer/SpriteSlicingTests.cpp
    Renderer/SortKeyTests.cpp
    Renderer/SpriteSheetTests.cpp
    Renderer/SpriteShaderTests.cpp
    Renderer/Texture2DTests.cpp

    # Runtime UI (layout, events, serialization; no GL context needed)
    UI/CursorPolicyTests.cpp
    UI/CursorTests.cpp
    UI/SplashSequenceTests.cpp
    UI/UIBindingTests.cpp
    UI/UIBrushTests.cpp
    UI/UIDateModifierTests.cpp
    UI/UIButtonStyleTests.cpp
    UI/UIButtonTests.cpp
    UI/UICanvasFileTests.cpp
    UI/UILayerTests.cpp
    UI/UILayerTableTests.cpp
    UI/UICanvasTests.cpp
    UI/UIEventTests.cpp
    UI/UIFocusSearchTests.cpp
    UI/UIImageSourceTests.cpp
    UI/UIInputPromptTests.cpp
    UI/UIInputRouterTests.cpp
    UI/UILayoutModifierTests.cpp
    UI/UIMaskTests.cpp
    UI/UIModifierTests.cpp
    UI/UINavigationTests.cpp
    UI/UINavigatorTests.cpp
    UI/UIPoseTests.cpp
    UI/UIQuadEffectTests.cpp
    UI/UITransitionTests.cpp
    UI/UITweenTests.cpp
    UI/UIRectTests.cpp
    UI/UISafeAreaTests.cpp
    UI/UIScrollBoxTests.cpp
    UI/UISoundModifierTests.cpp
    UI/UISliceTests.cpp
    UI/UIStackTests.cpp
    UI/UITextModifierTests.cpp
    UI/UIStateBrushesTests.cpp
    UI/UIStateSourceTests.cpp
    UI/UITextTests.cpp
    UI/UIWidgetClassTests.cpp
    UI/UIWidgetNamesTests.cpp

    # Editor logic that needs no ImGui (header-only editor types)
    Editor/AnimationClipEditingTests.cpp
    Editor/AssetDocumentTests.cpp
    Editor/CurveEditingTests.cpp
    Editor/AssetFileClassTests.cpp
    Editor/AssetTypeRegistryTests.cpp
    Editor/TagPickerTests.cpp
    Editor/AssetWindowPlacementTests.cpp
    Editor/CameraStatsHistoryTests.cpp
    Editor/ClipboardPayloadTests.cpp
    Editor/DialogTextTests.cpp
    Editor/FileNameRulesTests.cpp
    Editor/FolderColorsTests.cpp
    Editor/ConfigChangeTrackerTests.cpp
    Editor/DrawerRegistryTests.cpp
    Editor/EditorGizmoTests.cpp
    Editor/EditorRectGeometryTests.cpp
    Editor/FontFamilyEditingTests.cpp
    Editor/GameExportPlanTests.cpp
    Editor/GuardedEditorDialogsTests.cpp
    Editor/LogFilterTests.cpp
    Editor/LogSelectionTests.cpp
    Editor/MaterialEditingTests.cpp
    Editor/NewLevelPlanTests.cpp
    Editor/ResourceDragPayloadTests.cpp
    Editor/SpriteSheetEditingTests.cpp
    Editor/UIAuthoredTreeTests.cpp
    Editor/UIPreviewAspectTests.cpp

    # Micro-benchmarks: doctest suite "perf", skipped by default. Run them in Release with
    # OpaaxTests --test-suite=perf --no-skip.
    Perf/AudioPerf.cpp
    Perf/EcsPerf.cpp
    Perf/MapCapturePerf.cpp
    Perf/PakPerf.cpp
    Perf/ParticlePerf.cpp
)

add_executable(OpaaxTests ${OPAAX_TEST_SOURCES})
opaax_configure_target(OpaaxTests)

target_link_libraries(OpaaxTests PRIVATE OpaaxTestMain)

# Header-only editor types only: nothing here may pull in ImGui.
target_include_directories(OpaaxTests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/../../Editor/Source)

# The engine's own asset files, read by the tests that check them (shaders), in every build.
target_compile_definitions(OpaaxTests PRIVATE OPAAX_TEST_ENGINE_ASSETS="${CMAKE_CURRENT_SOURCE_DIR}/../Assets")

add_test(NAME OpaaxTests COMMAND OpaaxTests)
# A resource still held when its manager flushes fails the run, whatever the checks said.
set_tests_properties(OpaaxTests PROPERTIES FAIL_REGULAR_EXPRESSION "Leak at flush")

# std stays behind the core types: lists any use outside the files that wrap it (AGENTS.md).
add_test(NAME StdUse COMMAND ${CMAKE_COMMAND} -P ${CMAKE_CURRENT_SOURCE_DIR}/../../CMake/CheckStdUse.cmake)

# No asset path written in the engine's code but its own content's ("/Engine/..."). Each game runs
# the same check on itself (<Name>.AssetPaths, declared by opaax_add_game).
add_test(NAME AssetPaths COMMAND ${CMAKE_COMMAND} -P ${CMAKE_CURRENT_SOURCE_DIR}/../../CMake/CheckAssetPaths.cmake)

# The engine reads the content through ContentIO, as a shipped game must. Each game runs the same check
# on itself (<Name>.ContentReads). The second test plants a read and expects the check to name it.
add_test(NAME ContentReads COMMAND ${CMAKE_COMMAND} -P ${CMAKE_CURRENT_SOURCE_DIR}/../../CMake/CheckContentReads.cmake)

file(WRITE "${CMAKE_CURRENT_BINARY_DIR}/PlantedRead/Source/Planted.cpp"
"// FileIO::ReadAllText in a comment is not a read\n/* nor\n   FileIO::ReadAllBytes here */\nauto a = Opaax::FileIO::ReadAllText(p);\n")
add_test(NAME ContentReads.Planted
         COMMAND ${CMAKE_COMMAND} "-DOPAAX_ROOT=${CMAKE_CURRENT_BINARY_DIR}/PlantedRead" -DOPAAX_SCAN_DIRS=Source
                 -P ${CMAKE_CURRENT_SOURCE_DIR}/../../CMake/CheckContentReads.cmake)
set_tests_properties(ContentReads.Planted PROPERTIES PASS_REGULAR_EXPRESSION "Planted.cpp:4: .*1 read")
