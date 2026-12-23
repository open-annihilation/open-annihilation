# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# An installed brain's package read from its folder, and the level, options
# and networks a seat of it plays with. The module holds no Total Annihilation
# types: each game passes the words and rules it refuses a package by, and
# binds the seat's world itself.
add_library(oa-app-brain-package src/brain_package.cpp)
add_library(oa::app::brain_package ALIAS oa-app-brain-package)
target_include_directories(oa-app-brain-package PUBLIC include)
target_link_libraries(oa-app-brain-package PUBLIC oa-sim-brains oa-formats-oabrain
  PRIVATE oa-formats-hpi oa-formats-oamut oa-formats-oamod oa-base-sha256 oa-base-text
    oa-platform-shims oa-options)
target_compile_features(oa-app-brain-package PUBLIC cxx_std_20)
