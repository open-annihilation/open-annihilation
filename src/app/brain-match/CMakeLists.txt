# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# A headless match between two brains: the seats the command names, when the
# match ends, and the lines it prints. The printers hold no Total Annihilation
# types, so Kingdoms links this library directly.
add_library(oa-app-brain-match src/brain_match.cpp)
add_library(oa::app::brain_match ALIAS oa-app-brain-match)
target_include_directories(oa-app-brain-match PUBLIC include)
target_link_libraries(oa-app-brain-match PRIVATE oa-formats-oabrain oa-options)
target_compile_features(oa-app-brain-match PUBLIC cxx_std_20)

if(BUILD_TESTING)
  add_executable(oa-app-brain-match-test tests/brain_match_test.cpp)
  target_link_libraries(oa-app-brain-match-test PRIVATE oa-app-brain-match oa-test-support
    oa-options)
  add_test(NAME app-brain-match COMMAND oa-app-brain-match-test)
  set_tests_properties(app-brain-match PROPERTIES TIMEOUT 30)
endif()
