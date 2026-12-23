# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# The game switch between the shell and the running game: the shell's hooks
# for one game, the Library's Games rows and the OA buttons a menu wears
# (game_switch.hpp), with the one the keys rest on (menu_marks.hpp). It draws
# nothing and links no SDL, so a build without the platform layer links it too.
add_library(oa-ui-game-switch src/game_switch.cpp src/menu_marks.cpp)
add_library(oa::ui::game_switch ALIAS oa-ui-game-switch)
target_include_directories(oa-ui-game-switch PUBLIC include)
target_compile_features(oa-ui-game-switch PUBLIC cxx_std_20)
target_link_libraries(oa-ui-game-switch PUBLIC oa-ui-kit oa-ui-library oa-ui-engine-settings
  PRIVATE oa-data-languages oa-ui-game-picker oa-options)
