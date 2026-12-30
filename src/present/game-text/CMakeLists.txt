# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# Text read from the 8-bit code page, and lines drawn in the modern fonts.
add_library(oa-present-game-text src/game_text.cpp)
add_library(oa::present::game_text ALIAS oa-present-game-text)
target_include_directories(oa-present-game-text PUBLIC include)
target_compile_features(oa-present-game-text PUBLIC cxx_std_20)
target_link_libraries(oa-present-game-text PUBLIC oa-present-drawing oa-present-surface
  PRIVATE oa-base-text oa-base-threads oa-options)

if(BUILD_TESTING)
  add_executable(oa-present-game-text-test tests/game_text_test.cpp)
  target_link_libraries(oa-present-game-text-test PRIVATE oa-present-game-text oa-options oa-test-support)
  add_test(NAME present-game-text COMMAND oa-present-game-text-test)
  set_tests_properties(present-game-text PROPERTIES TIMEOUT 120)
endif()
