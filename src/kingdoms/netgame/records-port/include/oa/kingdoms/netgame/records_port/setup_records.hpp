// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Path packing and the setup records a seat sends before play.
#pragma once

#include <array>
#include <string_view>

namespace oa::kingdoms::netgame::records_port {

/// Names this unit still has to implement.
inline constexpr std::array<std::string_view, 3> setup_not_implemented = {
    "net_pack_path_state",
    "net_exchange_machine_group",
    "net_send_player_setup",
};

/// Prints not implemented: and the name, then ends the program.
void net_exchange_machine_group();

/// Prints not implemented: and the name, then ends the program.
void net_send_player_setup();

} // namespace oa::kingdoms::netgame::records_port
