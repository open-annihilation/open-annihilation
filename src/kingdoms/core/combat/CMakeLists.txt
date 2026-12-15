# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# Kingdoms combat records. Header-only: combat.h is the layout, and it compiles
# as C11 and as C++20.
enable_language(C)

add_library(oa-kingdoms-core-combat INTERFACE)
add_library(oa::kingdoms::core::combat ALIAS oa-kingdoms-core-combat)
target_include_directories(oa-kingdoms-core-combat INTERFACE include)
target_compile_features(oa-kingdoms-core-combat INTERFACE cxx_std_20)
target_link_libraries(oa-kingdoms-core-combat INTERFACE oa-base-layout)

if(BUILD_TESTING)
  add_executable(oa-kingdoms-core-combat-c-test tests/records_test.c)
  set_target_properties(oa-kingdoms-core-combat-c-test PROPERTIES
    C_STANDARD 11 C_STANDARD_REQUIRED ON C_EXTENSIONS OFF)
  target_link_libraries(oa-kingdoms-core-combat-c-test PRIVATE oa-kingdoms-core-combat
    oa-kingdoms-core-game oa-core-types oa-options)
  add_test(NAME kingdoms-core-combat-c COMMAND oa-kingdoms-core-combat-c-test)

  add_executable(oa-kingdoms-core-combat-cpp-test tests/records_test.cpp)
  target_link_libraries(oa-kingdoms-core-combat-cpp-test PRIVATE oa-kingdoms-core-combat
    oa-kingdoms-core-game oa-core-types oa-options)
  add_test(NAME kingdoms-core-combat-cpp COMMAND oa-kingdoms-core-combat-cpp-test)

  add_executable(oa-kingdoms-core-model-layout-test tests/model_layout_test.cpp)
  target_link_libraries(oa-kingdoms-core-model-layout-test PRIVATE oa-kingdoms-core-combat
    oa-kingdoms-core-unit oa-core-types oa-test-support oa-options)
  add_test(NAME kingdoms-core-model-layout COMMAND oa-kingdoms-core-model-layout-test)
  set_tests_properties(kingdoms-core-model-layout PROPERTIES LABELS engine-layout)
endif()
