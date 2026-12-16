// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The terrain calls of game.map: the sight rule, the heights line of sight
// reads, the cells a unit of a type would see from a point, and how far its
// weapons reach from one height to another. Each one reads the match and
// changes nothing.
#pragma once

#include "lua.hpp"

#include <cstddef>

namespace oa::sim::brains {

struct Seat;

/// Returns the terrain method a key of game.map names.
///
/// The methods are `sight_heights`, `sight`, `sees`, `reaches` and `reach`.
///
/// @param key the key's bytes
/// @param length the key's length
/// @return the method, or null when the key names none of them
[[nodiscard]] lua_CFunction terrain_method(const char* key, std::size_t length) noexcept;

/// Pushes the terrain field a key of game.map names: `sight_rule`.
///
/// Outside a match the field is nil.
///
/// @param lua sandbox state
/// @param seat the seat reading the map
/// @param key the key's bytes
/// @param length the key's length
/// @return true when a value was pushed, false when the key names no field
bool push_terrain_field(lua_State* lua, const Seat& seat, const char* key, std::size_t length);

} // namespace oa::sim::brains
