# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# Spoken lobby, chat and ticker lines (spoken_rules.hpp). Both games link it.
add_library(oa-present-spoken-rules src/spoken_rules.cpp)
add_library(oa::present::spoken_rules ALIAS oa-present-spoken-rules)
target_include_directories(oa-present-spoken-rules PUBLIC include)
target_link_libraries(oa-present-spoken-rules PUBLIC oa-data-languages oa-platform-screen-reader
  PRIVATE oa-options)
target_compile_features(oa-present-spoken-rules PUBLIC cxx_std_20)

if(BUILD_TESTING)
  add_executable(oa-app-spoken-rules-test tests/spoken_rules_test.cpp)
  target_link_libraries(oa-app-spoken-rules-test PRIVATE oa-present-spoken-rules oa-test-support oa-options)
  add_test(NAME app-spoken-rules COMMAND oa-app-spoken-rules-test)
endif()
