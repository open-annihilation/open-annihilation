# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# Moving a feature-pool record between the lists that thread it. The record
# type supplies the stride and the link positions; the caller supplies the heads.
add_library(oa-sim-feature-lists INTERFACE)
add_library(oa::sim::feature_lists ALIAS oa-sim-feature-lists)
target_include_directories(oa-sim-feature-lists INTERFACE include)
target_compile_features(oa-sim-feature-lists INTERFACE cxx_std_20)
target_link_libraries(oa-sim-feature-lists INTERFACE oa-base-bytes oa-options)
if(BUILD_TESTING)
  add_executable(oa-sim-feature-lists-test tests/feature_list_move_test.cpp)
  target_link_libraries(oa-sim-feature-lists-test PRIVATE oa-sim-feature-lists oa-test-support)
  add_test(NAME feature-list-move COMMAND oa-sim-feature-lists-test)
endif()
