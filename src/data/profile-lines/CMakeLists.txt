# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# The shared split of a computer-player profile line.
add_library(oa-data-profile-lines INTERFACE)
add_library(oa::data::profile_lines ALIAS oa-data-profile-lines)
target_include_directories(oa-data-profile-lines INTERFACE include)
target_compile_features(oa-data-profile-lines INTERFACE cxx_std_20)
target_link_libraries(oa-data-profile-lines INTERFACE oa-options)

if(BUILD_TESTING)
  add_executable(oa-data-profile-lines-test tests/profile_lines_test.cpp)
  target_link_libraries(oa-data-profile-lines-test PRIVATE oa-data-profile-lines oa-test-support)
  add_test(NAME data-profile-lines COMMAND oa-data-profile-lines-test)
endif()
