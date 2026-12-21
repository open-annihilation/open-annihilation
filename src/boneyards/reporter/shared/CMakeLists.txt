# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# The score report Kingdoms sends. Kingdoms supplies its own record.
add_library(oa-boneyards-reporter-shared STATIC src/score_send.cpp)
add_library(oa::boneyards::reporter_shared ALIAS oa-boneyards-reporter-shared)
target_include_directories(oa-boneyards-reporter-shared PUBLIC include)
target_link_libraries(oa-boneyards-reporter-shared PUBLIC oa-boneyards-client)
target_compile_features(oa-boneyards-reporter-shared PUBLIC cxx_std_20)

if(BUILD_TESTING)
  add_executable(oa-boneyards-reporter-shared-test tests/score_send_test.cpp)
  target_link_libraries(oa-boneyards-reporter-shared-test
    PRIVATE oa-boneyards-reporter-shared oa-boneyards-client oa-test-support oa-options)
  add_test(NAME boneyards-reporter-shared COMMAND oa-boneyards-reporter-shared-test)
  set_tests_properties(boneyards-reporter-shared PROPERTIES TIMEOUT 60)
endif()
