# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# What a game tells the shared backends about its pictures. Headers only.
add_library(oa-present-scene INTERFACE)
add_library(oa::present::scene ALIAS oa-present-scene)
target_include_directories(oa-present-scene INTERFACE include)
target_compile_features(oa-present-scene INTERFACE cxx_std_20)
