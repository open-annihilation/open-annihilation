# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# Kingdoms map features in a battle. This library publishes the size of a
# feature-animation record, the link that ends a list, the three list heads,
# and the move of one record between those lists.
oa_add_module_library(oa-kingdoms-sim-features src/features.cpp src/pool.cpp
  PUBLIC oa::kingdoms::core::game oa::kingdoms::core::combat
  PRIVATE oa::sim::feature_lists oa-options)

# Orders use the pool. Keep the operations that act on orders above it.
oa_add_module_library(oa-kingdoms-sim-features-placement
  src/placement.cpp
  src/objects.cpp
  src/events.cpp
  src/scatter.cpp
  src/archive.cpp
  src/scan.cpp
  src/update.cpp
  PUBLIC oa::kingdoms::sim::features oa::kingdoms::sim::orders oa::kingdoms::sim::core
    oa::kingdoms::sim::movement oa::kingdoms::sim::map oa::kingdoms::core::combat
    oa::kingdoms::core::unit oa::kingdoms::data::defs_movement oa::kingdoms::sim::combat
    oa::sim::match_records oa::data::save_bank oa::kingdoms::sim::script oa::sim::sprite_animation
  PRIVATE oa::formats::tdf oa::base::game_math oa::base::rand15 oa::sim::projectiles_shared
    oa::sim::features_shared oa-options)

if(BUILD_TESTING)
  oa_add_module_test(kingdoms-sim-features tests/pool_test.cpp
    PRIVATE oa-kingdoms-sim-features oa-test-support oa-options)
  oa_add_module_test(kingdoms-sim-features-placement tests/placement_test.cpp
    PRIVATE oa-kingdoms-sim-features-placement oa-test-support oa-options)
  oa_add_module_test(kingdoms-sim-features-scatter tests/scatter_test.cpp
    PRIVATE oa-kingdoms-sim-features-placement oa-test-support oa-options)
  oa_add_module_test(kingdoms-sim-features-objects tests/objects_test.cpp
    PRIVATE oa-kingdoms-sim-features-placement oa-test-support oa-options)
  oa_add_module_test(kingdoms-sim-features-events tests/events_test.cpp
    PRIVATE oa::netgame::match_records oa-kingdoms-sim-features-placement oa-test-support
      oa-options)
  oa_add_module_test(kingdoms-sim-features-archive tests/archive_test.cpp
    PRIVATE oa-kingdoms-sim-features-placement oa-test-support oa-options)
  oa_add_module_test(kingdoms-sim-features-scan tests/scan_test.cpp
    PRIVATE oa::base::rand15 oa-kingdoms-sim-features-placement oa-test-support oa-options)
  oa_add_module_test(kingdoms-sim-features-update tests/update_test.cpp
    PRIVATE oa-kingdoms-sim-features-placement oa-test-support oa-options)
endif()
