# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# Kingdoms map features in a battle. This library publishes the size of a
# feature-animation record, the link that ends a list, the three list heads,
# and the move of one record between those lists.
add_library(oa-kingdoms-sim-features
  src/features.cpp
  src/sim-features-01.cpp)
add_library(oa::kingdoms::sim::features ALIAS oa-kingdoms-sim-features)
target_include_directories(oa-kingdoms-sim-features PUBLIC include)
target_link_libraries(oa-kingdoms-sim-features
  PUBLIC oa::kingdoms::core::game oa::kingdoms::core::combat
  PRIVATE oa::sim::feature_lists oa-options)
target_compile_features(oa-kingdoms-sim-features PUBLIC cxx_std_20)

# Orders use the pool. Keep the operations that act on orders above it.
add_library(oa-kingdoms-sim-features-placement src/sim-features-02.cpp
  src/objects.cpp
  src/events.cpp
  src/scatter.cpp
  src/archive.cpp
  src/scan.cpp
  src/update.cpp)
add_library(oa::kingdoms::sim::features_placement ALIAS oa-kingdoms-sim-features-placement)
target_include_directories(oa-kingdoms-sim-features-placement PUBLIC include)
target_link_libraries(oa-kingdoms-sim-features-placement
  PUBLIC oa::kingdoms::sim::features oa::kingdoms::sim::orders oa::kingdoms::sim::core
         oa::kingdoms::sim::movement oa::kingdoms::sim::map oa::kingdoms::core::combat
         oa::kingdoms::core::unit oa::kingdoms::data::defs_movement
         oa::kingdoms::sim::combat oa::sim::match_records oa::data::save_bank
         oa::kingdoms::sim::script oa::sim::sprite_animation
  PRIVATE oa::formats::tdf oa::base::game_math oa::base::rand15 oa::sim::projectiles_shared
          oa::sim::features_shared oa-options)
target_compile_features(oa-kingdoms-sim-features-placement PUBLIC cxx_std_20)

if(BUILD_TESTING)
  add_executable(oa-kingdoms-sim-features-test tests/sim-features-01_test.cpp)
  target_link_libraries(oa-kingdoms-sim-features-test
    PRIVATE oa-kingdoms-sim-features oa-test-support oa-options)
  add_test(NAME kingdoms-sim-features COMMAND oa-kingdoms-sim-features-test)

  add_executable(oa-kingdoms-sim-features-placement-test tests/sim-features-02_test.cpp)
  target_link_libraries(oa-kingdoms-sim-features-placement-test
    PRIVATE oa-kingdoms-sim-features-placement oa-test-support oa-options)
  add_test(NAME kingdoms-sim-features-placement COMMAND oa-kingdoms-sim-features-placement-test)

  add_executable(oa-kingdoms-sim-features-scatter-test tests/scatter_test.cpp)
  target_link_libraries(oa-kingdoms-sim-features-scatter-test
    PRIVATE oa-kingdoms-sim-features-placement oa-test-support oa-options)
  add_test(NAME kingdoms-sim-features-scatter COMMAND oa-kingdoms-sim-features-scatter-test)

  add_executable(oa-kingdoms-sim-features-objects-test tests/objects_test.cpp)
  target_link_libraries(oa-kingdoms-sim-features-objects-test
    PRIVATE oa-kingdoms-sim-features-placement oa-test-support oa-options)
  add_test(NAME kingdoms-sim-features-objects COMMAND oa-kingdoms-sim-features-objects-test)

  add_executable(oa-kingdoms-sim-features-events-test tests/events_test.cpp)
  target_link_libraries(oa-kingdoms-sim-features-events-test
    PRIVATE oa::netgame::match_records oa-kingdoms-sim-features-placement oa-test-support oa-options)
  add_test(NAME kingdoms-sim-features-events COMMAND oa-kingdoms-sim-features-events-test)

  add_executable(oa-kingdoms-sim-features-archive-test tests/archive_test.cpp)
  target_link_libraries(oa-kingdoms-sim-features-archive-test
    PRIVATE oa-kingdoms-sim-features-placement oa-test-support oa-options)
  add_test(NAME kingdoms-sim-features-archive COMMAND oa-kingdoms-sim-features-archive-test)

  add_executable(oa-kingdoms-sim-features-scan-test tests/scan_test.cpp)
  target_link_libraries(oa-kingdoms-sim-features-scan-test
    PRIVATE oa::base::rand15 oa-kingdoms-sim-features-placement oa-test-support oa-options)
  add_test(NAME kingdoms-sim-features-scan COMMAND oa-kingdoms-sim-features-scan-test)

  add_executable(oa-kingdoms-sim-features-update-test tests/update_test.cpp)
  target_link_libraries(oa-kingdoms-sim-features-update-test
    PRIVATE oa-kingdoms-sim-features-placement oa-test-support oa-options)
  add_test(NAME kingdoms-sim-features-update COMMAND oa-kingdoms-sim-features-update-test)
endif()
