# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# The Full tier as a shared card backend: the stages that turn a frame's
# draws (oa/present/scene/frame.hpp) into a card command list
# (oa/app/card.hpp), which src/app/card's executor runs. The sprite stage,
# the model stage with its shadows, the fog passes, the effects pass and
# the supersampling rule and the terrain stage live here, with the battle
# stage that holds their pages and hands a frame's draws to them in order,
# and the function test a renderer passes first. The terrain
# stage draws pages built from a scene::TerrainSource. A stage reads the
# frame and the game's render profile values its caller hands it, and
# nothing of a game's world or runtime.
#
# The headers alone, for a caller that needs a declaration or an inline rule
# and none of the stages: what the turned views, the water and the bench
# share with the stages.
add_library(oa-present-card-scene-includes INTERFACE)
add_library(oa::present::card_scene_includes ALIAS oa-present-card-scene-includes)
target_include_directories(oa-present-card-scene-includes INTERFACE include)
target_compile_features(oa-present-card-scene-includes INTERFACE cxx_std_20)
target_link_libraries(oa-present-card-scene-includes INTERFACE oa-app-card
  oa-formats-objects3d oa-present-scene oa-sim-model-runtime)

add_library(oa-present-card-scene src/full_fog.cpp src/full_supersampling.cpp
  src/terrain_stage.cpp)
add_library(oa::present::card_scene ALIAS oa-present-card-scene)
target_include_directories(oa-present-card-scene PUBLIC include)
target_compile_features(oa-present-card-scene PUBLIC cxx_std_20)
target_link_libraries(oa-present-card-scene
  PUBLIC oa-present-card-scene-includes oa-app-card oa-present-gpu-world oa-present-scene
    oa-present oa-present-world-renderer oa-formats-gaf oa-sim-model-runtime
  PRIVATE oa-options)
if(OA_BUILD_PLATFORM)
  target_sources(oa-present-card-scene PRIVATE src/runtime_full_sprites.cpp
    src/runtime_full_models.cpp src/full_effects.cpp src/battle_stage.cpp src/function_test.cpp
    src/materials_stage.cpp
    src/world_target.cpp)
  target_link_libraries(oa-present-card-scene
    PUBLIC oa-app-card-executor
    PRIVATE oa-present-model oa-present-model-pipeline oa-present-renderer
      oa-present-effects-shared oa-sim-effect-particles oa-sim-visibility-state oa-platform-job-pool
      oa-base-float-precision oa-base-game-math SDL3::SDL3)
endif()

# The Full tier's fog of war on the card (full_fog.hpp): the fog grid's
# tiles as passes of quads with corner alphas, the greyed terrain pass from
# the greyed pages, its dithered form and the black pass, and the Classic
# fog's passes through the FOG.GAF tiles' shapes; pure, so that
# runtime_full.cpp draws from it and a test checks it alone.
if(BUILD_TESTING)
  # The fog passes over a seeded map's atlas and fog grids built over
  # synthetic sight: the greyed pass covering the ground out of sight once,
  # whole tiles and quarters at their texels and corner alphas, at two
  # levels and through a placement; the black and dithered passes with
  # their runs merged; the fog mask read LINEAR to the corner alphas; the
  # refusals; the Classic shapes and passes drawing the processor's tiles.
  add_executable(oa-app-full-fog-test tests/full_fog_test.cpp)
  target_link_libraries(oa-app-full-fog-test PRIVATE oa-present-card-scene oa-sim-visibility-state
    oa-test-support oa-options)
  add_test(NAME app-full-fog COMMAND oa-app-full-fog-test)
  set_tests_properties(app-full-fog PROPERTIES TIMEOUT 60)
endif()

if(BUILD_TESTING)
  # No target at a factor of 1; the whole texture resolved from zoom 1 up;
  # below zoom 1 an even part within the texture reduced by the two-level
  # blend at a scale within one half to 1, the destination covering the
  # battlefield, over battlefields of either parity and zooms across the
  # range, each reduction batch well formed.
  add_executable(oa-app-full-supersampling-test tests/full_supersampling_test.cpp)
  target_link_libraries(oa-app-full-supersampling-test PRIVATE oa-present-card-scene
    oa-test-support oa-options)
  add_test(NAME app-full-supersampling COMMAND oa-app-full-supersampling-test)
  set_tests_properties(app-full-supersampling PROPERTIES TIMEOUT 60)
endif()

if(BUILD_TESTING AND TARGET oa-app-card-executor)
  # A test's own card with a battle's stage on it, for each game's tests.
  add_library(oa-present-card-scene-test-card INTERFACE)
  add_library(oa::present::card_scene_test_card ALIAS oa-present-card-scene-test-card)
  target_include_directories(oa-present-card-scene-test-card INTERFACE tests/include)
  target_link_libraries(oa-present-card-scene-test-card INTERFACE oa-present-card-scene oa-test-support
    SDL3::SDL3)

  # One battle's stage on SDL's software renderer: sprites in the palettes of
  # their own sets, a picture of samples, one that fades by the game's steps,
  # and the fog of a game that darkens, over the draws before it alone.
  add_executable(oa-present-card-scene-stage-test tests/battle_stage_test.cpp)
  target_link_libraries(oa-present-card-scene-stage-test PRIVATE oa-present-card-scene-test-card oa-options)
  add_test(NAME present-card-scene-stage COMMAND oa-present-card-scene-stage-test)
  set_tests_properties(present-card-scene-stage PROPERTIES TIMEOUT 60)

  # A graphics pack's pictures of a face, a sprite and a map, in place of the
  # game's own, and gone with the pack.
  add_executable(oa-present-card-scene-materials-test tests/materials_stage_test.cpp)
  target_link_libraries(oa-present-card-scene-materials-test PRIVATE
    oa-present-card-scene-test-card oa-options)
  add_test(NAME present-card-scene-materials COMMAND oa-present-card-scene-materials-test)
  set_tests_properties(present-card-scene-materials PROPERTIES TIMEOUT 60)
endif()

if(BUILD_TESTING AND TARGET oa-app-card-executor)
  # Models drawn as two pictures over one depth plane, on SDL's software
  # renderer: which picture hides the other, one that fades, holes, ties,
  # light, water, a dying unit, a cover and the shadow's own draw.
  add_executable(oa-present-card-scene-layers-test tests/layered_models_test.cpp)
  target_link_libraries(oa-present-card-scene-layers-test PRIVATE oa-present-card-scene-test-card
    oa-present-model oa-present-model-pipeline oa-options)
  add_test(NAME present-card-scene-layers COMMAND oa-present-card-scene-layers-test)
  set_tests_properties(present-card-scene-layers PROPERTIES TIMEOUT 60)
endif()
