# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

add_library(oa-sim-match-records INTERFACE)
add_library(oa::sim::match_records ALIAS oa-sim-match-records)
target_include_directories(oa-sim-match-records INTERFACE include)
target_compile_features(oa-sim-match-records INTERFACE cxx_std_20)
