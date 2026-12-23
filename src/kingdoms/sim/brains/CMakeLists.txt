# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# A digest of a Kingdoms match. A brain is seated by the shared host.
add_library(oa-kingdoms-sim-brains src/match.cpp)
add_library(oa::kingdoms::sim::brains ALIAS oa-kingdoms-sim-brains)
target_include_directories(oa-kingdoms-sim-brains PUBLIC include)
target_link_libraries(oa-kingdoms-sim-brains PRIVATE oa-base-fnv1a oa-options)
target_compile_features(oa-kingdoms-sim-brains PUBLIC cxx_std_20)

if(BUILD_TESTING)
  add_executable(oa-kingdoms-sim-brains-match-test tests/match_test.cpp)
  target_link_libraries(oa-kingdoms-sim-brains-match-test
    PRIVATE oa-kingdoms-sim-brains oa-test-support oa-options)
  add_test(NAME kingdoms-sim-brains-match COMMAND oa-kingdoms-sim-brains-match-test)
endif()
