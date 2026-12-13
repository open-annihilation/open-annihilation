// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Path packing and the setup records a seat sends before play.
#pragma once

#include <array>
#include <string_view>

namespace oa::kingdoms::netgame::records {

/// Names this unit still has to implement.
inline constexpr std::array<std::string_view, 2> setup_not_implemented = {
    "net_pack_path_state",
    "net_send_player_setup",
};

/// Sends the 157-byte player-setup record for each seat whose setup changed.
void net_send_player_setup();

} // namespace oa::kingdoms::netgame::records
