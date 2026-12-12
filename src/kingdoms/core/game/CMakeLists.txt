# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# The Kingdoms match record shared by the simulation. Registered empty; the behaviour is not here yet.
add_library(oa-kingdoms-core-game src/game.cpp)
add_library(oa::kingdoms::core::game ALIAS oa-kingdoms-core-game)
target_include_directories(oa-kingdoms-core-game PUBLIC include)
target_link_libraries(oa-kingdoms-core-game PRIVATE oa-options)
target_compile_features(oa-kingdoms-core-game PUBLIC cxx_std_20)

if(BUILD_TESTING)
  add_executable(oa-kingdoms-core-game-test tests/module_test.cpp)
  target_link_libraries(oa-kingdoms-core-game-test PRIVATE oa-kingdoms-core-game oa-test-support oa-options)
  add_test(NAME kingdoms-core-game COMMAND oa-kingdoms-core-game-test)
endif()
