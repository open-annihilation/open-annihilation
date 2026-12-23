# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# A game made for the check of the seams: two teams' towers on a made-up map,
# with no game data. It registers its start as every game does, so
# open-annihilation --game fixture runs it. The top CMakeLists.txt adds this
# folder only to a build with tests, so no program players get holds it.
add_library(oa-app-tests-fixture-game src/assets.cpp src/planner.cpp src/profile.cpp src/replay.cpp
  src/session.cpp src/start.cpp)
add_library(oa::app::tests_fixture_game ALIAS oa-app-tests-fixture-game)
target_include_directories(oa-app-tests-fixture-game PUBLIC include)
target_compile_features(oa-app-tests-fixture-game PUBLIC cxx_std_20)
target_link_libraries(oa-app-tests-fixture-game PUBLIC oa-app-shell-game
  PRIVATE oa-app-automation-device-events oa-app-automation-input oa-app-battle-card
  oa-app-content oa-app-shell-battle-camera oa-app-shell-game-surface oa-app-shell-game-window
  oa-app-shell-render-host oa-app-shell-screen oa-app-shell-settings-services
  oa-app-shell-user-folder oa-app-shell-window-services oa-app-shell-window-surface
  oa-formats-objects3d oa-options oa-platform-display-modes-sdl oa-platform-preferences
  oa-present-drawing oa-present-model-pipeline oa-present-output oa-present-scene
  oa-test-support oa-ui-display-layout oa-ui-engine-settings oa-ui-key-bindings oa-ui-kit
  oa-ui-library oa-ui-oa-layer SDL3::SDL3)

oa_add_game_start(fixture LIBRARY oa-app-tests-fixture-game
  START oa::fixture_game::fixture_game_start HEADER oa/app/tests_fixture_game/start.hpp
  UNIT_LIMITS oa::fixture_game::fixture_unit_limits)

# The real program plays the fixture: its battle in each renderer, the view
# zoomed and turned, and the OA layer over it. It reads no game data.
find_package(Python3 REQUIRED COMPONENTS Interpreter)
add_test(NAME fixture-game COMMAND ${Python3_EXECUTABLE}
  "${CMAKE_CURRENT_SOURCE_DIR}/tests/check_fixture_game.py" $<TARGET_FILE:oa-game>)
set_tests_properties(fixture-game PROPERTIES TIMEOUT 300)
