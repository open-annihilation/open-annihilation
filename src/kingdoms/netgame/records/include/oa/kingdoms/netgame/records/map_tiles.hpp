// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Match bit streams and map tile actions.
#pragma once

#include <array>
#include <string_view>

namespace oa::kingdoms::netgame::records {

/// The shared bit writer reports overflow when a full word needs a successor.
/// Kingdoms doubles the storage there, even for an exact fit.
inline constexpr std::array<std::string_view, 2> map_tile_not_implemented = {
    "net_grow_bit_writer",
    "net_write_bits",
};

} // namespace oa::kingdoms::netgame::records
