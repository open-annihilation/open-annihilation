# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# Movement costs over the caller's plot and grid records.
add_library(oa-sim-movement-grid INTERFACE)
add_library(oa::sim::movement_grid ALIAS oa-sim-movement-grid)
target_include_directories(oa-sim-movement-grid INTERFACE include)
target_compile_features(oa-sim-movement-grid INTERFACE cxx_std_20)
