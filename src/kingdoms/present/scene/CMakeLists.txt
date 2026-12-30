# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# A battlefield's draws of one frame, their replay on the 16-bit device, and
# the game's render profile.
oa_add_module_library(oa-kingdoms-present-scene
  include/oa/kingdoms/present/scene.hpp
  include/oa/kingdoms/present/scene/device_state.hpp
  include/oa/kingdoms/present/scene/frame.hpp
  include/oa/kingdoms/present/scene/materials.hpp
  include/oa/kingdoms/present/scene/model_archive.hpp
  include/oa/kingdoms/present/scene/render_profile.hpp
  include/oa/kingdoms/present/scene/replay.hpp
  include/oa/kingdoms/present/scene/terrain_source.hpp
  src/frame.cpp
  src/materials.cpp
  src/mesh_draws.cpp
  src/model_archive.cpp
  src/render_profile.cpp
  src/replay.cpp
  src/shroud.cpp
  src/terrain_source.cpp
  PUBLIC oa-present-scene oa-present-materials oa-kingdoms-present-core oa-kingdoms-present-palette
    oa-kingdoms-core-game oa-kingdoms-core-combat oa-formats-palette-sets oa-base-geometry
    oa-formats-gaf oa-present-colour-vision
  PRIVATE oa-kingdoms-present-blit oa-present-drawing oa-kingdoms-present-output
    oa-kingdoms-core-unit oa-present-model-pipeline
    oa-present-effects-shared oa-present-model-binding oa-base-game-math oa-base-text oa-options)

if(BUILD_TESTING)
  oa_add_module_test(kingdoms-present-scene tests/scene_test.cpp
    PRIVATE oa-kingdoms-present-scene oa-kingdoms-present-view oa-kingdoms-core-unit
      oa-kingdoms-sim-orders oa-kingdoms-sim-visibility oa-kingdoms-present-output
      oa-kingdoms-present-effects oa-present-drawing oa-test-support oa-options)
  # The team ramps are read from a texture index the test fills.
  target_link_libraries(oa-kingdoms-present-scene-test PRIVATE oa-present-model-pipeline)

  oa_add_module_test(kingdoms-present-scene-data tests/install.cpp
    PRIVATE oa-kingdoms-present-scene oa-formats-hpi oa-test-game-data oa-test-support oa-options)
  oa_kingdoms_game_data_tests(kingdoms-present-scene-data)

  # Installed maps through the terrain source and the shared atlas.
  oa_add_module_test(kingdoms-present-scene-terrain-data tests/terrain_source.cpp
    PRIVATE oa-kingdoms-present-scene oa-kingdoms-present-terrain oa-kingdoms-present-output
      oa-present-gpu-world oa-formats-tnt oa-formats-hpi oa-base-sha256 oa-test-game-data
      oa-test-support oa-options)
  oa_kingdoms_game_data_tests(kingdoms-present-scene-terrain-data)
endif()
