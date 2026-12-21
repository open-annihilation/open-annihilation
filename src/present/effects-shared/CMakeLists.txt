# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# The effect draws both games share, and the shape of a bolt and a beam.
add_library(oa-present-effects-shared src/effects.cpp)
add_library(oa::present::effects_shared ALIAS oa-present-effects-shared)
target_include_directories(oa-present-effects-shared PUBLIC include)
target_compile_features(oa-present-effects-shared PUBLIC cxx_std_20)
target_link_libraries(oa-present-effects-shared
  PUBLIC oa-present-scene oa-formats-gaf oa-base-game-math
  PRIVATE oa-options)

if(BUILD_TESTING)
  # A pixel square coloured from the palette the caller passed and kept as
  # the caller clipped it, and a sprite taking its scale and opacity from a style row.
  add_executable(oa-present-effects-shared-test tests/effects_test.cpp)
  target_link_libraries(oa-present-effects-shared-test PRIVATE oa-present-effects-shared
    oa-formats-gaf oa-test-support oa-options)
  add_test(NAME present-effects-shared COMMAND oa-present-effects-shared-test)
  set_tests_properties(present-effects-shared PROPERTIES TIMEOUT 60)
endif()
