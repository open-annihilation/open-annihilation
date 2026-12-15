# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# Kingdoms match records. Header-only: game.h is the layout, and it compiles
# as C11 and as C++20.
enable_language(C)

add_library(oa-kingdoms-core-game INTERFACE)
add_library(oa::kingdoms::core::game ALIAS oa-kingdoms-core-game)
target_include_directories(oa-kingdoms-core-game INTERFACE include)
target_compile_features(oa-kingdoms-core-game INTERFACE cxx_std_20)
target_link_libraries(oa-kingdoms-core-game INTERFACE oa-base-layout)

if(BUILD_TESTING)
  add_executable(oa-kingdoms-core-game-c-test tests/records_test.c)
  set_target_properties(oa-kingdoms-core-game-c-test PROPERTIES
    C_STANDARD 11 C_STANDARD_REQUIRED ON C_EXTENSIONS OFF)
  target_link_libraries(oa-kingdoms-core-game-c-test PRIVATE oa-kingdoms-core-game oa-core-types
    oa-options)
  add_test(NAME kingdoms-core-game-c COMMAND oa-kingdoms-core-game-c-test)

  add_executable(oa-kingdoms-core-game-cpp-test tests/records_test.cpp)
  target_link_libraries(oa-kingdoms-core-game-cpp-test PRIVATE oa-kingdoms-core-game oa-core-types
    oa-options)
  add_test(NAME kingdoms-core-game-cpp COMMAND oa-kingdoms-core-game-cpp-test)

  add_executable(oa-kingdoms-core-terrain-layout-test tests/terrain_layout_test.cpp)
  target_link_libraries(oa-kingdoms-core-terrain-layout-test PRIVATE oa-kingdoms-core-game
    oa-test-support oa-options)
  add_test(NAME kingdoms-core-terrain-layout COMMAND oa-kingdoms-core-terrain-layout-test)
  set_tests_properties(kingdoms-core-terrain-layout PROPERTIES LABELS engine-layout)
endif()
