# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# Kingdoms battle effects: texture emitters, the world-effect list, wake,
# flame, smoke, spray, hail and circle particles, the effect grid, the
# piece-effect dispatch and lightning. One source and one test per unit.
add_library(oa-kingdoms-present-effects
  src/match_emitters.cpp
  src/render-effects-03.cpp
  src/render-effects-04.cpp
  src/render-effects-05.cpp
  src/render-effects-06.cpp
  src/render-effects-07.cpp
  src/render-effects-08.cpp
  src/render-effects-09.cpp
  src/render-effects-10.cpp)
add_library(oa::kingdoms::present::effects ALIAS oa-kingdoms-present-effects)
target_include_directories(oa-kingdoms-present-effects PUBLIC include)
target_link_libraries(oa-kingdoms-present-effects
  PUBLIC oa-kingdoms-present-view oa-kingdoms-present-core oa-kingdoms-sim-combat
         oa-kingdoms-sim-script oa-kingdoms-sim-visibility oa-kingdoms-sim-map
         oa-kingdoms-core-combat oa-kingdoms-data-defs-effects oa-base-geometry
         oa-kingdoms-core-game oa-sim-sprite-animation oa-formats-tdf
         oa-kingdoms-core-unit oa-kingdoms-sim-core oa-kingdoms-sim-orders
  PRIVATE oa-kingdoms-sim-features
  PRIVATE oa::sim::particle_steps oa::sim::particles_shared oa-base-game-math
          oa-base-rand15 oa-formats-gaf oa-base-bytes oa-present-model-pipeline oa-options)
target_compile_features(oa-kingdoms-present-effects PUBLIC cxx_std_20)

if(BUILD_TESTING)
  add_executable(oa-kingdoms-present-effects-emitters-test tests/match_emitters_test.cpp)
  target_link_libraries(oa-kingdoms-present-effects-emitters-test
    PRIVATE oa-kingdoms-present-effects oa-base-bytes oa-formats-hpi oa-test-support
      oa-test-game-data oa-options)
  add_test(NAME kingdoms-present-effects-emitters COMMAND oa-kingdoms-present-effects-emitters-test)
  oa_add_kingdoms_game_data_test(kingdoms-present-effects-emitters-data
    oa-kingdoms-present-effects-emitters-test --data)
  add_executable(oa-kingdoms-present-effects-test tests/effects_test.cpp)
  target_link_libraries(oa-kingdoms-present-effects-test
    PRIVATE oa-kingdoms-present-effects oa-test-support oa-options)
  add_test(NAME kingdoms-present-effects COMMAND oa-kingdoms-present-effects-test)
  add_executable(oa-kingdoms-present-effects-03-test tests/render-effects-03_test.cpp)
  target_link_libraries(oa-kingdoms-present-effects-03-test
    PRIVATE oa-kingdoms-present-effects oa-test-support oa-options)
  add_test(NAME kingdoms-present-effects-03 COMMAND oa-kingdoms-present-effects-03-test)
  add_executable(oa-kingdoms-present-effects-04-test
    tests/render-effects-04_test.cpp tests/effect_releases.cpp)
  target_link_libraries(oa-kingdoms-present-effects-04-test
    PRIVATE oa-kingdoms-present-effects oa-ui-range-rings oa-test-support oa-options)
  add_test(NAME kingdoms-present-effects-04 COMMAND oa-kingdoms-present-effects-04-test)
  add_executable(oa-kingdoms-present-effects-05-test tests/render-effects-05_test.cpp)
  target_link_libraries(oa-kingdoms-present-effects-05-test
    PRIVATE oa-kingdoms-present-effects oa-base-rand15 oa-test-support oa-options)
  add_test(NAME kingdoms-present-effects-05 COMMAND oa-kingdoms-present-effects-05-test)
  add_executable(oa-kingdoms-present-effects-06-test tests/render-effects-06_test.cpp)
  target_link_libraries(oa-kingdoms-present-effects-06-test
    PRIVATE oa-base-rand15 oa-kingdoms-present-effects oa-test-support oa-options)
  add_test(NAME kingdoms-present-effects-06 COMMAND oa-kingdoms-present-effects-06-test)
  add_executable(oa-kingdoms-present-effects-07-test tests/render-effects-07_test.cpp)
  target_link_libraries(oa-kingdoms-present-effects-07-test
    PRIVATE oa-kingdoms-present-effects oa-test-support oa-options)
  add_test(NAME kingdoms-present-effects-07 COMMAND oa-kingdoms-present-effects-07-test)
  add_executable(oa-kingdoms-present-effects-08-test tests/render-effects-08_test.cpp)
  target_link_libraries(oa-kingdoms-present-effects-08-test
    PRIVATE oa-kingdoms-present-effects oa-test-support oa-options)
  add_test(NAME kingdoms-present-effects-08 COMMAND oa-kingdoms-present-effects-08-test)
  add_executable(oa-kingdoms-present-effects-09-test tests/render-effects-09_test.cpp)
  target_link_libraries(oa-kingdoms-present-effects-09-test
    PRIVATE oa-kingdoms-present-effects oa-test-support oa-options)
  add_test(NAME kingdoms-present-effects-09 COMMAND oa-kingdoms-present-effects-09-test)
  add_executable(oa-kingdoms-present-effects-10-test tests/render-effects-10_test.cpp)
  target_link_libraries(oa-kingdoms-present-effects-10-test
    PRIVATE oa-kingdoms-present-effects oa-test-support oa-options)
  add_test(NAME kingdoms-present-effects-10 COMMAND oa-kingdoms-present-effects-10-test)
endif()
