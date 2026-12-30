# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# Kingdoms battle effects: texture emitters, the world-effect list, wake,
# flame, smoke, spray, hail and circle particles, the effect grid, the
# piece-effect dispatch and lightning. One source and one test per unit.
oa_add_module_library(oa-kingdoms-present-effects
  src/airborne_particles.cpp
  src/flames_and_spray.cpp
  src/lightning.cpp
  src/match_emitters.cpp
  src/model_emitters.cpp
  src/texture_emitters.cpp
  src/world_effects.cpp
  PUBLIC oa-kingdoms-present-view oa-kingdoms-present-core oa-kingdoms-sim-combat
    oa-kingdoms-sim-script oa-kingdoms-sim-visibility oa-kingdoms-sim-map oa-kingdoms-core-combat
    oa-kingdoms-data-defs-effects oa-base-geometry oa-kingdoms-core-game oa-sim-sprite-animation
    oa-formats-tdf oa-kingdoms-core-unit oa-kingdoms-sim-core oa-kingdoms-sim-orders
  PRIVATE oa-kingdoms-sim-features oa::sim::particle_steps oa::sim::particles_shared
    oa-base-game-math oa-base-rand15 oa-formats-gaf oa-base-bytes oa-present-model-pipeline
    oa-options)

if(BUILD_TESTING)
  oa_add_module_test(kingdoms-present-effects-emitters tests/match_emitters_test.cpp
    PRIVATE oa-kingdoms-present-effects oa-base-bytes oa-formats-hpi oa-test-support
      oa-test-game-data oa-options)
  oa_add_kingdoms_game_data_test(kingdoms-present-effects-emitters-data
    oa-kingdoms-present-effects-emitters-test --data)
  oa_add_module_test(kingdoms-present-effects tests/effects_test.cpp
    PRIVATE oa-kingdoms-present-effects oa-test-support oa-options)
  oa_add_module_test(kingdoms-present-effects-03 tests/texture_emitters_test.cpp
    PRIVATE oa-kingdoms-present-effects oa-test-support oa-options)
  oa_add_module_test(kingdoms-present-effects-04 tests/world_effects_test.cpp
    tests/effect_releases.cpp
    PRIVATE oa-kingdoms-present-effects oa-ui-range-rings oa-test-support oa-options)
  oa_add_module_test(kingdoms-present-effects-05 tests/flames_and_spray_test.cpp
    PRIVATE oa-kingdoms-present-effects oa-base-rand15 oa-test-support oa-options)
  oa_add_module_test(kingdoms-present-effects-06 tests/airborne_particles_test.cpp
    PRIVATE oa-base-rand15 oa-kingdoms-present-effects oa-test-support oa-options)
  oa_add_module_test(kingdoms-present-effects-07 tests/model_emitters_test.cpp
    PRIVATE oa-kingdoms-present-effects oa-test-support oa-options)
  oa_add_module_test(kingdoms-present-effects-10 tests/lightning_test.cpp
    PRIVATE oa-kingdoms-present-effects oa-test-support oa-options)
endif()
