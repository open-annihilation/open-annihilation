# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# The game's 15-bit random sequence: one process stream and a step on a
# caller's own state, which both games' interfaces draw from.
add_library(oa-base-rand15 src/rand15.cpp)
add_library(oa::base::rand15 ALIAS oa-base-rand15)
target_include_directories(oa-base-rand15 PUBLIC include)
target_compile_features(oa-base-rand15 PUBLIC cxx_std_20)
target_link_libraries(oa-base-rand15 PRIVATE oa-options)

if(BUILD_TESTING)
  add_executable(oa-base-rand15-test tests/rand15_test.cpp)
  target_link_libraries(oa-base-rand15-test PRIVATE oa-base-rand15 oa-test-support oa-options)
  add_test(NAME base-rand15 COMMAND oa-base-rand15-test)
endif()
