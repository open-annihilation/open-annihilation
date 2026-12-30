# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

oa_add_module_library(oa-sim-match-brains
  src/deliver.cpp
  src/events.cpp
  src/failure.cpp
  src/logs.cpp
  src/lua_grids.cpp
  src/lua_sites.cpp
  src/lua_terrain.cpp
  src/lua_unit_sets.cpp
  src/match_chat.cpp
  src/match_classic.cpp
  src/match_definitions.cpp
  src/match_handles.cpp
  src/match_map.cpp
  src/match_orders.cpp
  src/match_profile.cpp
  src/match_seat.cpp
  src/match_seat_hooks.cpp
  src/match_shadow.cpp
  src/reach.cpp
  src/report.cpp
  src/route.cpp
  src/save.cpp
  src/seat_calls.cpp
  PUBLIC oa-sim-match-runtime oa-sim-brains
  PRIVATE oa-data-profile-lines oa-data-limits oa-base-game-math oa-base-sha256 oa-data-neural
    oa-formats-oann oa-sim-unit-movement oa-options oa-data-field-schema oa-data-mission-types
    oa-data-unit-definitions oa-sim-simulation-state)
