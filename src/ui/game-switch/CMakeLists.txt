# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# The game switch between the shell and the running game: the services
# for one game, the Library's Games rows and the OA buttons a menu wears
# (game_switch.hpp), with the one the keys rest on (menu_marks.hpp). It draws
# nothing and links no SDL, so a build without the platform layer links it too.
oa_add_module_library(oa-ui-game-switch src/game_switch.cpp src/menu_marks.cpp
  PUBLIC oa-ui-kit oa-ui-library oa-ui-engine-settings
  PRIVATE oa-data-languages oa-ui-game-picker oa-options)
