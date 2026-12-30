# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# Victory checks, the end of a match, condition accounts and condition registration.
# Both games call these with their own records.
add_library(oa-sim-victory INTERFACE)
add_library(oa::sim::victory ALIAS oa-sim-victory)
target_include_directories(oa-sim-victory INTERFACE include)
target_compile_features(oa-sim-victory INTERFACE cxx_std_20)
target_link_libraries(oa-sim-victory INTERFACE oa-options)

if(BUILD_TESTING)
  add_executable(oa-sim-victory-record tests/record_shape_test.cpp)
  target_link_libraries(oa-sim-victory-record PRIVATE oa-sim-victory oa-sim-scenario oa-test-support)
  add_test(NAME sim-victory-record COMMAND oa-sim-victory-record)
endif()
