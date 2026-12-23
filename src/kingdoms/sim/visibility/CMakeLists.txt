# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# Kingdoms visibility: sight cells, the sight queue, the shroud and seen markers.
add_library(oa-kingdoms-sim-visibility src/sim-los-02.cpp src/refill.cpp src/sight_queue.cpp)
add_library(oa::kingdoms::sim::visibility ALIAS oa-kingdoms-sim-visibility)
target_include_directories(oa-kingdoms-sim-visibility PUBLIC include)
target_link_libraries(oa-kingdoms-sim-visibility
  PUBLIC
    oa::kingdoms::core::combat
    oa::kingdoms::core::unit
    oa::kingdoms::core::game
    oa::kingdoms::sim::core_effect
    oa::kingdoms::sim::map
    oa::sim::sight
  PRIVATE
    oa::base::geometry
    oa::base::game_math
    oa-options)
target_compile_features(oa-kingdoms-sim-visibility PUBLIC cxx_std_20)

if(BUILD_TESTING)
  add_executable(oa-kingdoms-sim-visibility-test tests/sim-los-02_test.cpp)
  target_link_libraries(oa-kingdoms-sim-visibility-test
    PRIVATE
      oa-kingdoms-sim-visibility
      oa-test-support
      oa-options)
  add_test(NAME kingdoms-sim-visibility COMMAND oa-kingdoms-sim-visibility-test)
endif()
