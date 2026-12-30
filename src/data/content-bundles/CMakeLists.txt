# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

add_library(oa-data-content-bundles src/content_bundles.cpp src/content_choice.cpp
  src/content_record.cpp src/expansion_package.cpp)
# The table checks every file against every earlier file while compiling.
# Kingdoms' rows push that past Clang's default constexpr step limit, and
# past the limit of the compiler that takes /constexpr:steps. GCC's default
# operation limit already covers it.
if(CMAKE_CXX_COMPILER_ID MATCHES "Clang")
  set_source_files_properties(src/content_bundles.cpp PROPERTIES
    COMPILE_OPTIONS "-fconstexpr-steps=16777216")
elseif(MSVC)
  set_source_files_properties(src/content_bundles.cpp PROPERTIES
    COMPILE_OPTIONS "/constexpr:steps16777216")
endif()
add_library(oa::data::content_bundles ALIAS oa-data-content-bundles)
target_include_directories(oa-data-content-bundles PUBLIC include)
target_compile_features(oa-data-content-bundles PUBLIC cxx_std_20)
target_link_libraries(oa-data-content-bundles PUBLIC oa-base-sha256 oa-formats-oamod
  oa-formats-content-needs oa-platform-preferences PRIVATE oa-options)
if(BUILD_TESTING)
  add_executable(oa-data-content-bundles-test tests/content_bundles_test.cpp)
  target_link_libraries(oa-data-content-bundles-test PRIVATE oa-data-content-bundles oa-test-support
    oa-app-game-files-includes)
  add_test(NAME data-content-bundles COMMAND oa-data-content-bundles-test)
  add_executable(oa-data-content-choice-test tests/content_choice_test.cpp)
  target_link_libraries(oa-data-content-choice-test PRIVATE oa-data-content-bundles oa-test-support)
  add_test(NAME data-content-choice COMMAND oa-data-content-choice-test)
  add_executable(oa-data-content-record-test tests/content_record_test.cpp)
  target_link_libraries(oa-data-content-record-test PRIVATE oa-data-content-bundles oa-test-support)
  add_test(NAME data-content-record COMMAND oa-data-content-record-test)
  add_executable(oa-data-content-expansion-test tests/expansion_package_test.cpp)
  target_link_libraries(oa-data-content-expansion-test PRIVATE oa-data-content-bundles oa-test-support)
  add_test(NAME data-content-expansion COMMAND oa-data-content-expansion-test)
  set_tests_properties(data-content-expansion PROPERTIES TIMEOUT 30)
endif()
