cmake_minimum_required(VERSION 3.16)
project(gd-autobot LANGUAGES CXX)

# C++ standard - Geode SDK requires C++23 (set BEFORE adding Geode SDK)
set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Geode SDK - add as subdirectory
# Disable PCH from Geode SDK to avoid namespace pollution issues
set(GEODE_DISABLE_PRECOMPILED_HEADERS ON CACHE BOOL "Disable precompiled headers from Geode SDK" FORCE)
# Disable unity build - it causes namespace pollution (Geode headers parsed inside gdautobot namespace)
set(GEODE_UNITY_BUILD OFF CACHE BOOL "Disable unity builds" FORCE)
# Disable Geode CLI calls (we don't have CLI installed)
set(GEODE_DISABLE_CLI_CALLS ON CACHE BOOL "Disable Geode CLI calls" FORCE)
# Resolve the SDK relative to this repository so this works on GitHub Actions
# as well as on the local development machine.
set(GEODE_SDK_PATH "${CMAKE_CURRENT_SOURCE_DIR}/geode-sdk" CACHE PATH "Path to Geode SDK" FORCE)
if(NOT EXISTS "${GEODE_SDK_PATH}/CMakeLists.txt")
    message(FATAL_ERROR "Geode SDK was not checked out at ${GEODE_SDK_PATH}. Initialise the geode-sdk submodule before configuring.")
endif()
add_subdirectory("${GEODE_SDK_PATH}" "${CMAKE_BINARY_DIR}/geode-sdk")

# Force-include cocos2d mapping header for GeodeBindings to provide full type definitions
# The mapping header cocos2d.hpp includes the main cocos2d.h which includes all cocos2d types
if(MSVC)
    target_compile_options(GeodeBindings PRIVATE /FI"Geode/mapping/cocos2d.hpp")
elseif(CMAKE_CXX_COMPILER_ID MATCHES "Clang")
    # GitHub Actions uses clang++ with GNU-style arguments, not clang-cl.
    # Force-include the complete cocos2d declarations for generated bindings.
    target_compile_options(GeodeBindings PRIVATE
        -include "${GEODE_SDK_PATH}/loader/include/Geode/mapping/cocos2d.hpp"
    )
endif()

# Mod target
add_library(gd-autobot MODULE
    src/main.cpp
    src/level_analyzer/level_analyzer.cpp
    src/physics_simulator/physics_simulator.cpp
    src/physics_simulator/collision.cpp
    src/physics_simulator/easing.cpp
    src/physics_simulator/game_modes.cpp
    src/physics_simulator/orb_pad_physics.cpp
    src/physics_simulator/portal_physics.cpp
    src/physics_simulator/time_warp.cpp
    src/pathfinder/pathfinder.cpp
    src/pathfinder/layer_dp.cpp
    src/pathfinder/beam_search.cpp
    src/pathfinder/state.cpp
    src/pathfinder/dedupe.cpp
    src/pathfinder/cap_waterfill.cpp
    src/pathfinder/search_key.cpp
    src/pathfinder/replay_gen.cpp
    src/difficulty_optimizer/difficulty_optimizer.cpp
    src/difficulty_optimizer/metrics.cpp
    src/difficulty_optimizer/click_analyzer.cpp
    src/difficulty_optimizer/precision_calc.cpp
    src/difficulty_optimizer/risk_assessor.cpp
    src/difficulty_optimizer/route_scorer.cpp
    src/gameplay_executor/gameplay_executor.cpp
    src/gameplay_executor/input_scheduler.cpp
    src/gameplay_executor/recovery_manager.cpp
    src/gameplay_executor/state_sync.cpp
    src/gameplay_executor/replay_player.cpp
    src/bot_ui/bot_ui.cpp
    src/bot_ui/main_button.cpp
    src/bot_ui/mode_selector.cpp
    src/bot_ui/route_display.cpp
    src/bot_ui/progress_tracker.cpp
    src/bot_ui/difficulty_display.cpp
    src/bot_ui/settings_panel.cpp
    src/bot_ui/debug_overlay.cpp
)

target_include_directories(gd-autobot PRIVATE
    src
    src/level_analyzer
    src/physics_simulator
    src/pathfinder
    src/difficulty_optimizer
    src/gameplay_executor
    src/bot_ui
    ${GEODE_SDK_PATH}/build/bindings/bindings
)

# Warning flags (after add_library so target exists)
if(MSVC)
    # Use absolute path for force include since PCH is compiled from build directory
    # Explicitly set C++23 for MSVC (required by Geode SDK)
    # /MP enables parallel compilation (separate processes) to avoid batch compilation namespace leaks
    # Removed /WX (warnings as errors) because Geode SDK headers generate warnings
    target_compile_options(gd-autobot PRIVATE /W4 /permissive- /FS /MP /std:c++23 "/FI${CMAKE_CURRENT_SOURCE_DIR}/src/prefix.hpp" /Y-)
else()
    target_compile_options(gd-autobot PRIVATE -Wall -Wextra -Wpedantic -Werror -std=c++23)
endif()

# Setup Geode mod (function from Geode SDK's GeodeFile.cmake)
setup_geode_mod(gd-autobot)

# Force disable PCH after Geode setup (Geode may re-enable it)
if(MSVC)
    target_compile_options(gd-autobot PRIVATE /Y-)
endif()

# Enable testing (for unit tests) - disabled for now, no tests directory
# enable_testing()
# add_subdirectory(tests)