# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# What a game tells the shared backends: how its pictures differ from another
# game's, and each frame's draws. Headers only. It links formats both games
# read and nothing of either game.
add_library(oa-present-scene INTERFACE)
add_library(oa::present::scene ALIAS oa-present-scene)
target_include_directories(oa-present-scene INTERFACE include)
target_compile_features(oa-present-scene INTERFACE cxx_std_20)
target_link_libraries(oa-present-scene INTERFACE oa-formats-gaf oa-formats-objects3d
  oa-sim-sprite-animation oa-base-game-math)
