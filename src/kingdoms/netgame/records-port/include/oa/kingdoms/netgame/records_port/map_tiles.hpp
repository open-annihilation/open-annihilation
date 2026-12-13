// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Map-tile records. The signatures are not firm, so only the names are here.
#pragma once

#include <array>
#include <string_view>

namespace oa::kingdoms::netgame::records_port {

/// Names this unit still has to implement.
inline constexpr std::array<std::string_view, 3> map_tile_not_implemented = {
    "net_send_map_tile_action",
    "net_send_map_tile_followup",
    "net_send_tile_damage",
};

} // namespace oa::kingdoms::netgame::records_port
