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
  oa_add_module_test(kingdoms-core-game-c tests/records_test.c
    PRIVATE oa-kingdoms-core-game oa-core-types oa-options)
  set_target_properties(oa-kingdoms-core-game-c-test PROPERTIES
    C_STANDARD 11 C_STANDARD_REQUIRED ON C_EXTENSIONS OFF)

  oa_add_module_test(kingdoms-core-game-cpp tests/records_test.cpp
    PRIVATE oa-kingdoms-core-game oa-core-types oa-options)

  oa_add_module_test(kingdoms-core-terrain-layout tests/terrain_layout_test.cpp
    PRIVATE oa-kingdoms-core-game oa-test-support oa-options)
  set_tests_properties(kingdoms-core-terrain-layout PROPERTIES LABELS engine-layout)
endif()
