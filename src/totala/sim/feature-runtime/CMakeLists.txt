# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# Live map features over the canonical World: placement and removal,
# burning, death and reclaim, falling wrecks and tree reproduction.
oa_add_module_library(oa-sim-feature-runtime src/feature_runtime.cpp
  PUBLIC oa-core-types oa-options oa-sim-features-shared
  PRIVATE oa-base-bytes oa-sim-feature-lists oa::sim::occupancy_shared oa::sim::sprite_animation)
if(MSVC)
  target_compile_options(oa-sim-feature-runtime PRIVATE /W4)
else()
  target_compile_options(oa-sim-feature-runtime PRIVATE -Wall -Wextra -Wpedantic -Wconversion -Wsign-conversion)
endif()
if(BUILD_TESTING)
  # The match's wreck test starts and compares the recorded scenes this way too.
  add_library(oa-sim-feature-runtime-test-cases INTERFACE)
  add_library(oa::sim::feature_runtime_test_cases ALIAS oa-sim-feature-runtime-test-cases)
  target_include_directories(oa-sim-feature-runtime-test-cases INTERFACE tests)
  target_link_libraries(oa-sim-feature-runtime-test-cases INTERFACE oa-sim-feature-runtime
    oa-sim-features-shared-test-cases)
  oa_add_module_test(feature-runtime tests/feature_runtime_test.cpp
    PRIVATE oa-base-text oa-sim-feature-runtime-test-cases)
endif()
