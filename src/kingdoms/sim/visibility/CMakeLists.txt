# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# Kingdoms visibility: sight cells, the sight queue, the shroud and seen markers.
oa_add_module_library(oa-kingdoms-sim-visibility src/shroud_and_markers.cpp src/refill.cpp
  src/sight_queue.cpp
  PUBLIC
    oa::kingdoms::core::combat
    oa::kingdoms::core::unit
    oa::kingdoms::core::game
    oa::kingdoms::sim::core_effect
    oa::kingdoms::sim::map
    oa::sim::sight
  PRIVATE
    oa::sim::projectiles_shared
    oa::base::geometry
    oa::base::game_math
    oa-options)

if(BUILD_TESTING)
  oa_add_module_test(kingdoms-sim-visibility tests/shroud_and_markers_test.cpp
    PRIVATE oa-kingdoms-sim-visibility oa-test-support oa-options)
endif()
