# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# Choosing a game and switching to the other one in this process.
add_library(oa-app-game-switch src/game_switch.cpp src/float_mode.cpp)
add_library(oa::app::game_switch ALIAS oa-app-game-switch)
target_include_directories(oa-app-game-switch PUBLIC include)
target_compile_features(oa-app-game-switch PUBLIC cxx_std_20)
target_link_libraries(oa-app-game-switch PUBLIC oa-base-float-precision PRIVATE oa-options)

if(BUILD_TESTING)
  add_executable(oa-app-game-switch-test tests/game_switch_test.cpp)
  target_link_libraries(oa-app-game-switch-test PRIVATE oa-app-game-switch
    oa-test-support oa-options)
  add_test(NAME app-game-switch COMMAND oa-app-game-switch-test)
endif()
