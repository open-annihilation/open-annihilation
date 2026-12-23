# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# A battlefield's draws of one frame, their replay on the 16-bit device, and
# the game's render profile.
add_library(oa-kingdoms-present-scene
  include/oa/kingdoms/present/scene.hpp
  include/oa/kingdoms/present/scene/frame.hpp
  include/oa/kingdoms/present/scene/render_profile.hpp
  include/oa/kingdoms/present/scene/replay.hpp
  include/oa/kingdoms/present/scene/terrain_source.hpp
  src/device_state.hpp
  src/frame.cpp
  src/mesh_draws.cpp
  src/render_profile.cpp
  src/replay.cpp
  src/shroud.cpp
  src/terrain_source.cpp)
add_library(oa::kingdoms::present::scene ALIAS oa-kingdoms-present-scene)
target_include_directories(oa-kingdoms-present-scene PUBLIC include)
target_link_libraries(oa-kingdoms-present-scene
  PUBLIC oa-present-scene oa-present-materials oa-kingdoms-present-core oa-kingdoms-present-palette
         oa-kingdoms-core-game oa-kingdoms-core-combat oa-formats-palette-sets oa-base-geometry
         oa-formats-gaf
  PRIVATE oa-kingdoms-present-output oa-kingdoms-core-unit oa-present-model-pipeline
          oa-present-effects-shared oa-base-game-math oa-options)
target_compile_features(oa-kingdoms-present-scene PUBLIC cxx_std_20)

if(BUILD_TESTING)
  add_executable(oa-kingdoms-present-scene-test tests/scene_test.cpp)
  target_link_libraries(oa-kingdoms-present-scene-test
    PRIVATE oa-kingdoms-present-scene oa-kingdoms-present-view oa-kingdoms-core-unit
            oa-kingdoms-sim-orders oa-kingdoms-sim-visibility oa-kingdoms-present-output
            oa-kingdoms-present-effects oa-present-drawing oa-test-support oa-options)
  add_test(NAME kingdoms-present-scene COMMAND oa-kingdoms-present-scene-test)

  add_executable(oa-kingdoms-present-scene-install tests/install.cpp)
  target_link_libraries(oa-kingdoms-present-scene-install
    PRIVATE oa-kingdoms-present-scene oa-formats-hpi oa-test-game-data oa-test-support oa-options)
  add_test(NAME kingdoms-present-scene-data COMMAND oa-kingdoms-present-scene-install)
  oa_kingdoms_game_data_tests(kingdoms-present-scene-data)

  # Installed maps through the terrain source and the shared atlas.
  add_executable(oa-kingdoms-present-scene-terrain tests/terrain_source.cpp)
  target_link_libraries(oa-kingdoms-present-scene-terrain
    PRIVATE oa-kingdoms-present-scene oa-kingdoms-present-terrain oa-kingdoms-present-output
            oa-present-gpu-world
            oa-formats-tnt oa-formats-hpi oa-base-sha256 oa-test-game-data oa-test-support
            oa-options)
  add_test(NAME kingdoms-present-scene-terrain-data COMMAND oa-kingdoms-present-scene-terrain)
  oa_kingdoms_game_data_tests(kingdoms-present-scene-terrain-data)
endif()
