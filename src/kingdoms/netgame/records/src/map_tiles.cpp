// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The feature simulation sends map actions.

#include "oa/kingdoms/netgame/records/map_tiles.hpp"

#include <bit>

namespace oa::kingdoms::netgame::records {

int32_t map_coordinate_bits(int32_t cells) noexcept {
    return 1 + static_cast<int32_t>(std::bit_width(static_cast<uint32_t>(cells - 1)));
}

} // namespace oa::kingdoms::netgame::records
