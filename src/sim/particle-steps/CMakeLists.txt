# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

add_library(oa-sim-particle-steps INTERFACE)
add_library(oa::sim::particle_steps ALIAS oa-sim-particle-steps)
target_include_directories(oa-sim-particle-steps INTERFACE include)
target_compile_features(oa-sim-particle-steps INTERFACE cxx_std_20)
