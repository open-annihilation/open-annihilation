# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# Kingdoms unit records. Header-only: unit.h is the layout, and it compiles
# as C11 and as C++20.
enable_language(C)

add_library(oa-kingdoms-core-unit INTERFACE)
add_library(oa::kingdoms::core::unit ALIAS oa-kingdoms-core-unit)
target_include_directories(oa-kingdoms-core-unit INTERFACE include)
target_compile_features(oa-kingdoms-core-unit INTERFACE cxx_std_20)
target_link_libraries(oa-kingdoms-core-unit INTERFACE oa-base-layout)

if(BUILD_TESTING)
  add_executable(oa-kingdoms-core-unit-c-test tests/records_test.c)
  set_target_properties(oa-kingdoms-core-unit-c-test PROPERTIES
    C_STANDARD 11 C_STANDARD_REQUIRED ON C_EXTENSIONS OFF)
  target_link_libraries(oa-kingdoms-core-unit-c-test PRIVATE oa-kingdoms-core-unit oa-kingdoms-core-game
    oa-core-types oa-options)
  add_test(NAME kingdoms-core-unit-c COMMAND oa-kingdoms-core-unit-c-test)

  add_executable(oa-kingdoms-core-unit-cpp-test tests/records_test.cpp)
  target_link_libraries(oa-kingdoms-core-unit-cpp-test PRIVATE oa-kingdoms-core-unit
    oa-kingdoms-core-game oa-core-types oa-options)
  add_test(NAME kingdoms-core-unit-cpp COMMAND oa-kingdoms-core-unit-cpp-test)
endif()
