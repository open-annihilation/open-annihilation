# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# An installed brain's package read from its folder, and the level, options
# and networks a seat of it plays with. The module holds no Total Annihilation
# types: each game passes the words and rules it refuses a package by, and
# binds the seat's world itself. The brain that travels beside each game is
# read here too, and seated in place of an installed copy that differs.
oa_add_module_library(oa-app-brain-package src/brain_package.cpp src/shipped_brain.cpp
  PUBLIC oa-sim-brains oa-formats-oabrain
  PRIVATE oa-formats-hpi oa-formats-oamut oa-formats-oamod oa-formats-zip oa-base-sha256
    oa-base-text oa-platform-shims oa-options)
