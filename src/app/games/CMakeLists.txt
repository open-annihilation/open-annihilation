# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# The table of the games oa-game can start, written from the starts each
# game registered with oa_add_game_start (cmake/OaGameStarts.cmake). This is
# the one module that links a library of every game; tools/layout/tiers.txt
# tags it composition, and only the program links it. The engine adds this
# directory after the module of every game's start.
set(oa_game_starts_source "${CMAKE_CURRENT_BINARY_DIR}/generated/game_starts.cpp")
oa_write_game_starts("${oa_game_starts_source}" oa_game_start_libraries)
add_library(oa-app-games "${oa_game_starts_source}")
add_library(oa::app::games ALIAS oa-app-games)
target_compile_features(oa-app-games PUBLIC cxx_std_20)
target_link_libraries(oa-app-games PRIVATE oa-app-shell-game oa-options ${oa_game_start_libraries})
