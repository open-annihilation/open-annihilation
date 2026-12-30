# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# Feature definitions read the same way by both games.
add_library(oa-data-feature-defs INTERFACE)
add_library(oa::data::feature_defs ALIAS oa-data-feature-defs)
target_include_directories(oa-data-feature-defs INTERFACE include)
target_compile_features(oa-data-feature-defs INTERFACE cxx_std_20)
target_link_libraries(oa-data-feature-defs INTERFACE oa-formats-tdf oa-base-text oa-base-game-math)
