# =============================================================================
# OpaaxEngine — the engine, as a static library (OpaaxEngineLib) linked whole through the
# OpaaxEngine target. Game executables, the editor and the tests link OpaaxEngine.
# Every third-party library it uses lives in Engine/Vendors.
# =============================================================================

file(GLOB_RECURSE OPAAX_ENGINE_SOURCES CONFIGURE_DEPENDS
    "Source/*.cpp"
    "Source/*.h"
    "Source/*.hpp"
    "Source/*.inl"
)

# Fails early with a readable message when a vendor folder is missing (usually: submodules not
# initialized).
function(opaax_require_vendor InPath InHint)
    if(NOT EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/Vendors/${InPath}")
        message(FATAL_ERROR "Missing vendor file Engine/Vendors/${InPath}.\n${InHint}")
    endif()
endfunction()

set(OPAAX_SUBMODULE_HINT "Run: git submodule update --init --recursive")

# ==================================
# GLFW — window, input and GL context
# ==================================
opaax_require_vendor("GLFW/CMakeLists.txt" "GLFW is vendored as a folder; restore Engine/Vendors/GLFW.")
set(GLFW_BUILD_DOCS     OFF CACHE BOOL "" FORCE)
set(GLFW_BUILD_TESTS    OFF CACHE BOOL "" FORCE)
set(GLFW_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
set(GLFW_INSTALL        OFF CACHE BOOL "" FORCE)
# Laptops with two GPUs run the game on the fast one.
set(GLFW_USE_HYBRID_HPG ON  CACHE BOOL "" FORCE)
add_subdirectory(Vendors/GLFW)

# ==================================
# glad — OpenGL function loader
# ==================================
opaax_require_vendor("glad/include/glad/glad.h" "Restore Engine/Vendors/glad (OpenGL core loader).")
add_library(glad STATIC Vendors/glad/src/glad.c)
target_include_directories(glad PUBLIC Vendors/glad/include)

# ==================================
# Header-only libraries
# ==================================
opaax_require_vendor("spdlog/include/spdlog/spdlog.h" "${OPAAX_SUBMODULE_HINT}")
set(SPDLOG_FMT_EXTERNAL   OFF CACHE BOOL "" FORCE)
set(SPDLOG_BUILD_SHARED   OFF CACHE BOOL "" FORCE)
set(SPDLOG_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
set(SPDLOG_BUILD_TESTS    OFF CACHE BOOL "" FORCE)
set(SPDLOG_INSTALL        OFF CACHE BOOL "" FORCE)
add_subdirectory(Vendors/spdlog)

opaax_require_vendor("glm/glm/glm.hpp" "${OPAAX_SUBMODULE_HINT}")
add_library(glm INTERFACE)
target_include_directories(glm SYSTEM INTERFACE Vendors/glm)

# stb_image and stb_truetype. Each implementation is compiled in exactly one engine .cpp.
opaax_require_vendor("stb/stb_image.h" "Restore Engine/Vendors/stb.")
add_library(stb INTERFACE)
target_include_directories(stb SYSTEM INTERFACE Vendors)

opaax_require_vendor("Entt/entt/single_include/entt/entt.hpp" "${OPAAX_SUBMODULE_HINT}")
add_library(entt INTERFACE)
target_include_directories(entt SYSTEM INTERFACE Vendors/Entt/entt/single_include)

opaax_require_vendor("nlohmann/include/nlohmann/json.hpp" "Restore Engine/Vendors/nlohmann.")
add_library(nlohmann_json INTERFACE)
target_include_directories(nlohmann_json SYSTEM INTERFACE Vendors/nlohmann/include)

# miniaudio. The implementation is compiled in exactly one engine .cpp. Only its device and
# decoders are used (the engine mixes itself), so its engine, node graph and resource manager are off.
opaax_require_vendor("miniaudio/miniaudio.h" "Restore Engine/Vendors/miniaudio.")
add_library(miniaudio INTERFACE)
target_include_directories(miniaudio SYSTEM INTERFACE Vendors/miniaudio)
target_compile_definitions(miniaudio INTERFACE MA_NO_ENGINE MA_NO_NODE_GRAPH MA_NO_RESOURCE_MANAGER MA_NO_GENERATION)

# ==================================
# Box2D — 2D physics
# ==================================
opaax_require_vendor("box2d/include/box2d/box2d.h" "${OPAAX_SUBMODULE_HINT}")
set(BOX2D_SAMPLES    OFF CACHE BOOL "" FORCE)
set(BOX2D_BENCHMARKS OFF CACHE BOOL "" FORCE)
set(BOX2D_UNIT_TESTS OFF CACHE BOOL "" FORCE)
set(BOX2D_DOCS       OFF CACHE BOOL "" FORCE)
add_subdirectory(Vendors/box2d)

# ==================================
# Online store SDKs — optional, never committed, loaded while the game runs (CMake/OpaaxOnline.cmake)
# ==================================
include(OpaaxOnline)
opaax_add_online_sdk(Steam
    CACHE OPAAX_STEAMWORKS_SDK ENV STEAMWORKS_SDK FOLDER steamworks
    HEADER public/steam/steam_api_flat.h INCLUDE public
    RUNTIME_WINDOWS redistributable_bin/win64/steam_api64.dll
    RUNTIME_LINUX   redistributable_bin/linux64/libsteam_api.so
    RUNTIME_MACOS   redistributable_bin/osx/libsteam_api.dylib)
opaax_filter_online_sources(OPAAX_ENGINE_SOURCES)

# ==================================
# OpenGL
# ==================================
set(OpenGL_GL_PREFERENCE GLVND)
find_package(OpenGL REQUIRED)

# ==================================
# The engine library
# ==================================
add_library(OpaaxEngineLib STATIC ${OPAAX_ENGINE_SOURCES})
opaax_configure_target(OpaaxEngineLib)
opaax_use_online_sdks(OpaaxEngineLib)

target_include_directories(OpaaxEngineLib PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/Source)

# Engine headers expose glm, entt, nlohmann and spdlog types, so those are PUBLIC.
# The others are implementation details: no engine header includes them.
target_link_libraries(OpaaxEngineLib
    PUBLIC
        glm
        entt
        nlohmann_json
        spdlog::spdlog_header_only
        Threads::Threads
    PRIVATE
        glfw
        glad
        stb
        box2d
        miniaudio
        OpenGL::GL
        ${CMAKE_DL_LIBS}
)

if(WIN32)
    # Crash handler: minidumps and symbolized stacks. The command line split from its wide form.
    # OpenGL frames shown through a DXGI swapchain (Platform/Windows/DxgiGLPresenter).
    target_link_libraries(OpaaxEngineLib PRIVATE dbghelp shell32 d3d11 dxgi)
endif()

if(APPLE)
    # OpenGL is deprecated on macOS but still the portable backend.
    target_compile_definitions(OpaaxEngineLib PRIVATE GL_SILENCE_DEPRECATION)
endif()

# A dev build bakes the source roots, so paths resolve to the source assets and configs: the
# workspace (the top-level project, which holds the games) and this folder (the engine's content).
# They differ when a game repository adds the engine as a subdirectory (External/OpaaxEngine).
# A ship build bakes nothing and resolves everything next to the executable.
# OPAAX_DEV_BUILD (1 or 0) is what code tests for a dev build: Core/Build/BuildInfo.h.
if(OPAAX_DEV_BUILD)
    target_compile_definitions(OpaaxEngineLib PUBLIC OPAAX_DEV_BUILD=1)
    target_compile_definitions(OpaaxEngineLib PUBLIC OPAAX_WORKSPACE_DIR="${CMAKE_SOURCE_DIR}")
    target_compile_definitions(OpaaxEngineLib PRIVATE OPAAX_ENGINE_DIR="${CMAKE_CURRENT_SOURCE_DIR}")
    message(STATUS "[Opaax] Dev build: workspace root ${CMAKE_SOURCE_DIR}, engine ${CMAKE_CURRENT_SOURCE_DIR}")
else()
    target_compile_definitions(OpaaxEngineLib PUBLIC OPAAX_DEV_BUILD=0)
    message(STATUS "[Opaax] Ship build: paths resolve next to the executable")
endif()

target_compile_definitions(OpaaxEngineLib PUBLIC $<$<CONFIG:Debug>:OPAAX_DEBUG>)

# What everything links: the engine library, linked whole. Types register themselves from files
# nothing else references (OPAAX_REGISTER_* macros), and a plain static link would drop those files.
add_library(OpaaxEngine INTERFACE)
target_link_libraries(OpaaxEngine INTERFACE "$<LINK_LIBRARY:WHOLE_ARCHIVE,OpaaxEngineLib>")

# Where the engine's own content lives (shaders, fonts, prototype textures). Games deploy it next
# to their executable in ship builds (see opaax_add_game).
set(OPAAX_ENGINE_ASSETS_DIR "${CMAKE_CURRENT_SOURCE_DIR}/Assets" CACHE INTERNAL "Engine assets folder")

# ==================================
# Unit tests: the test main every test executable links, and the engine's own suites
# ==================================
if(OPAAX_BUILD_TESTS)
    add_subdirectory(Tests)
endif()
