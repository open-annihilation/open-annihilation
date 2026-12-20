// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Match bit streams and map tile actions.
#pragma once

#include <array>
#include <cstdint>
#include <string_view>

namespace oa::kingdoms::netgame::records {

/// The shared bit writer reports overflow when a full word needs a successor.
/// Kingdoms doubles the storage there, even for an exact fit.
inline constexpr std::array<std::string_view, 2> map_tile_not_implemented = {
    "net_grow_bit_writer",
    "net_write_bits",
};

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
