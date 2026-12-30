// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Match bit streams and map tile actions.
#pragma once

#include <cstdint>

namespace oa::kingdoms::netgame::records {

/// Computes the bit count for a map axis in 16-pixel attribute cells.
///
/// Movement deltas pack each waypoint axis as an attribute-cell index using
/// this bit count, one bit wider than the minimum unsigned count for the
/// axis's cells.
///
/// @param cells positive map dimension in 16-pixel attribute cells
/// @return bit count written to KingdomsGame::map_bits_x or map_bits_y
[[nodiscard]] int32_t map_coordinate_bits(int32_t cells) noexcept;

} // namespace oa::kingdoms::netgame::records
