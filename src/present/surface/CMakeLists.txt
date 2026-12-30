# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# The engine's 8-bit records (surface, sprite, palette and the frame sink)
# and what works on them alone, with no display and no game's tables.
add_library(oa-present-surface src/lines.cpp src/palette.cpp src/polygon.cpp src/surface.cpp)
add_library(oa::present::surface ALIAS oa-present-surface)
target_include_directories(oa-present-surface PUBLIC include)
target_compile_features(oa-present-surface PUBLIC cxx_std_20)
target_link_libraries(oa-present-surface PUBLIC oa-base-layout oa-present-drawing
  PRIVATE oa-base-game-math oa-options)

if(BUILD_TESTING)
  add_executable(oa-present-surface-c-test tests/surface_c_test.c)
  set_target_properties(oa-present-surface-c-test PROPERTIES C_STANDARD 11 C_STANDARD_REQUIRED ON C_EXTENSIONS OFF)
  target_link_libraries(oa-present-surface-c-test PRIVATE oa-present-surface oa-options)
  add_test(NAME present-surface-c COMMAND oa-present-surface-c-test)
endif()
