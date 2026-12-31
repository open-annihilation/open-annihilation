# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# How many structures a player may give away at once. Both games keep one state a match.
add_library(oa-sim-structure-gifts STATIC src/structure_gifts.cpp)
add_library(oa::sim::structure_gifts ALIAS oa-sim-structure-gifts)
target_include_directories(oa-sim-structure-gifts PUBLIC include)
target_link_libraries(oa-sim-structure-gifts PUBLIC oa::data::match_rules PRIVATE oa-options)
