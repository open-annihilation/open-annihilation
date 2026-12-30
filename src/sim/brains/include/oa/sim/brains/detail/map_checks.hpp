// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#pragma once
#include <cstdint>
struct lua_State;

namespace oa::sim::brains {
/// Reads a cell number. Out-of-range integers denote a cell outside the map.
bool read_map_cell(lua_State* lua, int index, const char* method, int32_t* out);
/// Reads a world coordinate in fixed units.
bool read_map_coordinate(
    lua_State* lua, int index, const char* method, const char* axis, int32_t* out
);
} // namespace oa::sim::brains
