cmake_minimum_required(VERSION 3.20)
if (POLICY CMP0091)
    cmake_policy(SET CMP0091 NEW)
endif()
# Link MSVC CRT statically (/MT) so embercrest.exe never crashes on older MSVCP140.dll versions
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
project(embercrest VERSION 1.1.1 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

include(FetchContent)

# Configure raylib 5.5 graphics backend per target platform
set(BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
set(BUILD_GAMES OFF CACHE BOOL "" FORCE)

set(EC_IS_WEB OFF)
if (EMSCRIPTEN OR PLATFORM STREQUAL "Web")
    set(EC_IS_WEB ON)
    set(PLATFORM "Web" CACHE STRING "" FORCE)
    set(OPENGL_VERSION "ES 3.0" CACHE STRING "" FORCE)
elseif (ANDROID)
    set(OPENGL_VERSION "ES 3.0" CACHE STRING "" FORCE)
else()
    set(OPENGL_VERSION "3.3" CACHE STRING "" FORCE)
endif()

FetchContent_Declare(
    raylib
    GIT_REPOSITORY https://github.com/raysan5/raylib.git
    GIT_TAG 5.5
    GIT_SHALLOW TRUE
)
FetchContent_MakeAvailable(raylib)

# Phase 1-6 core library (zero stubs, zero external runtime assets)
set(EMBERCREST_CORE_SOURCES
    src/core/GameApp.cpp
    src/core/SaveSystem.cpp
    src/core/AutoUpdater.cpp
    src/render/ProceduralMesh.cpp
    src/render/ShaderPipeline.cpp
    src/render/CameraRig.cpp
    src/render/ChibiRig.cpp
    src/render/ChibiSpriteRenderer.cpp
    src/render/WorldTextures.cpp
    src/render/RibbonTrail.cpp
    src/entities/PlayerClass.cpp
    src/entities/EnemyAI.cpp
    src/entities/NPCQuestGiver.cpp
    src/entities/MountSystem.cpp
    src/story/VengeanceStoryManager.cpp
    src/story/ProceduralDialogue.cpp
    src/audio/AudioAnalyzerCore.cpp
    src/audio/SynthAudio.cpp
    src/coop/PartySession.cpp
    src/combat/WeaponCatalog.cpp
    src/combat/SkillTree.cpp
    src/combat/CombatSystem.cpp
    src/world/WorldGen.cpp
    src/world/SettlementBuilder.cpp
    src/world/CampBuilder.cpp
    src/ui/HudRenderer.cpp
    src/ui/TouchController.cpp
)

add_library(embercrest_core STATIC ${EMBERCREST_CORE_SOURCES})

target_include_directories(embercrest_core
    PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}/src
)

target_link_libraries(embercrest_core
    PUBLIC
        raylib
)

if (EC_IS_WEB)
    target_compile_definitions(embercrest_core PUBLIC PLATFORM_WEB)
elseif (ANDROID)
    target_compile_definitions(embercrest_core PUBLIC PLATFORM_ANDROID)
else()
    target_compile_definitions(embercrest_core PUBLIC PLATFORM_DESKTOP)
endif()

if (MSVC)
    target_compile_options(embercrest_core PRIVATE /W4 /permissive- /utf-8)
    target_compile_definitions(embercrest_core PUBLIC _CRT_SECURE_NO_WARNINGS NOMINMAX _USE_MATH_DEFINES _DISABLE_CONSTEXPR_MUTEX_CONSTRUCTOR)
else()
    target_compile_options(embercrest_core PRIVATE -Wall -Wextra -Wpedantic -Wno-missing-field-initializers)
endif()

if (WIN32)
    target_link_libraries(embercrest_core PUBLIC ws2_32 winmm)
elseif (UNIX AND NOT APPLE AND NOT EC_IS_WEB AND NOT ANDROID)
    target_link_libraries(embercrest_core PUBLIC m pthread dl)
endif()

add_executable(embercrest src/main.cpp)
target_link_libraries(embercrest PRIVATE embercrest_core)

if (MSVC)
    target_compile_options(embercrest PRIVATE /W4 /permissive- /utf-8)
else()
    target_compile_options(embercrest PRIVATE -Wall -Wextra -Wpedantic -Wno-missing-field-initializers)
endif()

if (EC_IS_WEB)
    set_target_properties(embercrest PROPERTIES SUFFIX ".html")
    target_link_options(embercrest PRIVATE
        "-sUSE_GLFW=3"
        "-sWASM=1"
        "-sINITIAL_MEMORY=64MB"
        "-sSTACK_SIZE=5MB"
        "-sALLOW_MEMORY_GROWTH=1"
        "-sASSERTIONS=1"
        "-sMAX_WEBGL_VERSION=2"
        "-sMIN_WEBGL_VERSION=2"
        "--shell-file" "${CMAKE_CURRENT_SOURCE_DIR}/src/web/shell.html"
        "--preload-file" "${CMAKE_CURRENT_SOURCE_DIR}/assets/portraits@/assets/portraits"
    )
elseif (NOT ANDROID)
    # Desktop: copy tiny 128x128 HUD hero portraits next to the compiled executable
    add_custom_command(TARGET embercrest POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_directory
            "${CMAKE_SOURCE_DIR}/assets/portraits"
            "$<TARGET_FILE_DIR:embercrest>/assets/portraits"
        COMMENT "Copying HUD hero portraits to output directory"
    )
endif()

# Standalone Reference Audio Analyzer CLI (native builds; gracefully skips if assets_dev/ missing)
if (NOT EC_IS_WEB AND NOT ANDROID)
    add_executable(embercrest_audio_analyzer
        tools/AudioAnalyzer.cpp
        src/audio/AudioAnalyzerCore.cpp
    )
    target_include_directories(embercrest_audio_analyzer PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
    target_link_libraries(embercrest_audio_analyzer PRIVATE raylib)
    if (MSVC)
        target_compile_options(embercrest_audio_analyzer PRIVATE /W4 /permissive- /utf-8)
    else()
        target_compile_options(embercrest_audio_analyzer PRIVATE -Wall -Wextra -Wpedantic -Wno-missing-field-initializers)
    endif()
endif()

# Headless CTest suites (native builds)
if (NOT EC_IS_WEB)
    enable_testing()
    add_executable(embercrest_tests tests/embercrest_tests.cpp)
    target_link_libraries(embercrest_tests PRIVATE embercrest_core)
    if (MSVC)
        target_compile_options(embercrest_tests PRIVATE /W4 /permissive- /utf-8)
    else()
        target_compile_options(embercrest_tests PRIVATE -Wall -Wextra -Wpedantic -Wno-missing-field-initializers)
    endif()
    add_test(NAME embercrest_phase1_tests COMMAND embercrest_tests)

    add_executable(embercrest_phase6_tests tests/phase6_verification_test.cpp)
    target_link_libraries(embercrest_phase6_tests PRIVATE embercrest_core)
    if (MSVC)
        target_compile_options(embercrest_phase6_tests PRIVATE /W4 /permissive- /utf-8)
    else()
        target_compile_options(embercrest_phase6_tests PRIVATE -Wall -Wextra -Wpedantic -Wno-missing-field-initializers)
    endif()
    add_test(NAME embercrest_phase6_tests COMMAND embercrest_phase6_tests)
endif()
